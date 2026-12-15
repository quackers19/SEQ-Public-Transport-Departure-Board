#include "display_manager.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7796.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "lvgl.h"

// #define DISPLAY_H_RES 320
// #define DISPLAY_V_RES 480

#define DISPLAY_H_RES 480
#define DISPLAY_V_RES 320

#define DISPLAY_BUFFER_LINES 40
#define DISPLAY_SPI_CLOCK_HZ (20 * 1000 * 1000)

#if CONFIG_DEPARTURE_DISPLAY_BGR
#define DISPLAY_RGB_ORDER LCD_RGB_ELEMENT_ORDER_BGR
#else
#define DISPLAY_RGB_ORDER LCD_RGB_ELEMENT_ORDER_RGB
#endif

#if CONFIG_DEPARTURE_DISPLAY_SWAP_XY
#define DISPLAY_SWAP_XY true
#else
#define DISPLAY_SWAP_XY false
#endif

#if CONFIG_DEPARTURE_DISPLAY_MIRROR_X
#define DISPLAY_MIRROR_X true
#else
#define DISPLAY_MIRROR_X false
#endif

#if CONFIG_DEPARTURE_DISPLAY_MIRROR_Y
#define DISPLAY_MIRROR_Y true
#else
#define DISPLAY_MIRROR_Y false
#endif

static const char *TAG = "display";

esp_err_t display_manager_init(void)
{
#if !CONFIG_DEPARTURE_DISPLAY_ENABLED
    ESP_LOGI(TAG, "Display disabled; enable it in menuconfig to initialize the panel");
    return ESP_OK;
#else
    if (CONFIG_DEPARTURE_DISPLAY_SCLK_GPIO < 0 ||
        CONFIG_DEPARTURE_DISPLAY_MOSI_GPIO < 0 ||
        CONFIG_DEPARTURE_DISPLAY_CS_GPIO < 0 ||
        CONFIG_DEPARTURE_DISPLAY_DC_GPIO < 0) {
        ESP_LOGE(TAG, "Set the display SCLK, MOSI, CS, and DC GPIOs in menuconfig");
        return ESP_ERR_INVALID_ARG;
    }

    spi_bus_config_t bus_config = {
        .sclk_io_num = CONFIG_DEPARTURE_DISPLAY_SCLK_GPIO,
        .mosi_io_num = CONFIG_DEPARTURE_DISPLAY_MOSI_GPIO,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = DISPLAY_H_RES * DISPLAY_BUFFER_LINES * sizeof(uint16_t),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus_config, SPI_DMA_CH_AUTO),
                        TAG, "Failed to initialize display SPI bus");

    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = CONFIG_DEPARTURE_DISPLAY_DC_GPIO,
        .cs_gpio_num = CONFIG_DEPARTURE_DISPLAY_CS_GPIO,
        .spi_mode = 0,
        .pclk_hz = DISPLAY_SPI_CLOCK_HZ,
        .trans_queue_depth = 10,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(
                            (esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io_handle),
                        TAG, "Failed to create display SPI panel IO");

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = CONFIG_DEPARTURE_DISPLAY_RESET_GPIO,
        .rgb_ele_order = DISPLAY_RGB_ORDER,
        .bits_per_pixel = 16,
    };
    esp_lcd_panel_handle_t panel_handle = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7796(io_handle, &panel_config, &panel_handle),
                        TAG, "Failed to create ST7796 panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel_handle), TAG, "Failed to reset display");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel_handle), TAG, "Failed to initialize display");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel_handle, true),
                        TAG, "Failed to turn on display");

    if (CONFIG_DEPARTURE_DISPLAY_BACKLIGHT_GPIO >= 0) {
        gpio_config_t backlight_config = {
            .pin_bit_mask = 1ULL << CONFIG_DEPARTURE_DISPLAY_BACKLIGHT_GPIO,
            .mode = GPIO_MODE_OUTPUT,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&backlight_config), TAG, "Failed to configure backlight GPIO");
        ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_DEPARTURE_DISPLAY_BACKLIGHT_GPIO,
                                           CONFIG_DEPARTURE_DISPLAY_BACKLIGHT_ACTIVE_LEVEL),
                            TAG, "Failed to enable display backlight");
    }

    const lvgl_port_cfg_t lvgl_config = ESP_LVGL_PORT_INIT_CONFIG();
    ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_config), TAG, "Failed to initialize LVGL port");

    const lvgl_port_display_cfg_t display_config = {
        .io_handle = io_handle,
        .panel_handle = panel_handle,
        .buffer_size = DISPLAY_H_RES * DISPLAY_BUFFER_LINES,
        .double_buffer = false,
        .hres = DISPLAY_H_RES,
        .vres = DISPLAY_V_RES,
        .monochrome = false,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy = DISPLAY_SWAP_XY,
            .mirror_x = DISPLAY_MIRROR_X,
            .mirror_y = DISPLAY_MIRROR_Y,
        },
        .flags = {
            .buff_dma = true,
            .swap_bytes = false,
        },
    };
    lv_display_t *display = lvgl_port_add_disp(&display_config);
    if (display == NULL) {
        ESP_LOGE(TAG, "Failed to register display with LVGL");
        return ESP_FAIL;
    }

    if (!lvgl_port_lock(portMAX_DELAY)) {
        ESP_LOGE(TAG, "Failed to acquire LVGL lock");
        return ESP_FAIL;
    }

    lv_obj_t *label = lv_label_create(lv_screen_active());
    lv_label_set_text(label, "LVGL ready\nST7796 / 320x480");
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    lv_obj_center(label);
    lvgl_port_unlock();

    ESP_LOGI(TAG, "ST7796 display initialized at %dx%d", DISPLAY_H_RES, DISPLAY_V_RES);
    return ESP_OK;
#endif
}

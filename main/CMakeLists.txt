idf_component_register(SRCS "schedule_db_manager.c" "main.c" "wifi_manager.c"
                             "display_manager.c"
                    INCLUDE_DIRS "."
                    REQUIRES esp_http_client esp_rom mbedtls nvs_flash
                             esp_event esp_netif esp_timer esp_sqlite3
                             fatfs wear_levelling esp_wifi
                             esp_driver_gpio esp_driver_spi esp_lcd
                             esp_lcd_st7796 esp_lvgl_port)

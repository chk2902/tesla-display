file(GLOB FONT_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/fonts/*.c")

# Board-Paket (waveshare__esp32_s3_touch_amoled_2_16) und LVGL kommen über idf_component.yml
idf_component_register(
    SRCS
        "main.cpp"
        "panda_link.c"
        "demo_source.c"
        "thermal.c"
        "ui.c"
        "car_image.c"
        "car_image_charge.c"
        "charger_image.c"
        "icons.c"
        "buttons.c"
        "driver_page.c"
        "car_fade.c"
        "power_avg.c"
        "display.c"
        "ota_join.c"
        ${FONT_SRCS}
    INCLUDE_DIRS "."
    REQUIRES
        td_core
        esp_wifi
        esp_netif
        esp_event
        esp_timer
        esp_driver_i2c
        esp_driver_gpio
        esp_driver_tsens
        nvs_flash
        lwip)

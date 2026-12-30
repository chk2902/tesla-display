idf_component_register(
    SRCS
        "main.c"
        "can_twai.c"
        "mcp2518fd.c"
        "spi_can_stub.c"
        "usb_link.c"
        "sim.c"
        "ota.c"
        "watch.c"
        "crash.c"
    INCLUDE_DIRS "."
    REQUIRES
        td_core
        driver
        esp_driver_gpio
        esp_driver_spi
        esp_driver_usb_serial_jtag
        esp_timer
        esp_wifi
        esp_system
        esp_app_format
        esp_http_server
        app_update
        nvs_flash)

# crash.c hält die Absturzstelle fest, bevor der Panic-Handler von ESP-IDF neu startet
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")

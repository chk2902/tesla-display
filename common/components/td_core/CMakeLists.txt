# Gemeinsamer Kern für Anzeige-Firmware (firmware/) und CAN-Gateway (can-gateway/):
# Auto-Zustand, CAN-Dekoder, ESP-NOW-Weitergabe, WLAN-Grundlage, Update über WLAN.
idf_component_register(
    SRCS
        "car_state.c"
        "can_decode.c"
        "demo_model.c"
        "espnow_link.c"
        "net.c"
        "ota_server.c"
        "ota_pull.c"
        "ota_progress.c"
    INCLUDE_DIRS "."
    REQUIRES
        esp_wifi
        esp_netif
        esp_event
        esp_timer
        esp_http_server
        app_update
        esp_app_format
        esp_http_client
        mbedtls
        nvs_flash)

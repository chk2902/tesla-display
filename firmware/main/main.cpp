// Tesla-Zusatzanzeige: Waveshare ESP32-S3-Touch-AMOLED-2.16.
// Ablauf: Temperatur prüfen (thermal.c), Display + LVGL (display.c, Panel aus dem Board-Paket
// von Waveshare), dann je nach Rolle ESP-NOW-Empfang (Empfänger,
// Normalfall mit dem CAN-Gateway, dazu Update über dessen WLAN), Commander-Verbindung (Gateway, alter Weg) oder Demo-Daten.

#include <stdlib.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "bsp/esp-bsp.h"
#include "esp_lv_adapter.h"

#include "buttons.h"
#include "car_state.h"
#include "demo_source.h"
#include "display.h"
#include "driver_page.h"
#include "espnow_link.h"
#include "net.h"
#include "ota_join.h"
#include "panda_link.h"
#include "thermal.h"
#include "ui.h"

static const char *TAG = "main";

// bsp_display_lock() aus dem Board-Paket liefert den esp_err_t des Adapters als bool, also
// false bei Erfolg. Deshalb direkt über den Adapter sperren.
static bool display_lock(int32_t timeout_ms)
{
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
}

static void display_unlock(void)
{
    esp_lv_adapter_unlock();
}

static uint8_t s_brightness = 0;     // eingestellte Helligkeit, beim Start dunkel
static uint8_t s_thermal_pct = 100;  // davon erlaubt der Temperaturwächter

static void apply_brightness(void)
{
    // Helligkeit per Panel-Befehl 0x51 (AMOLED, kein Backlight-Pin)
    bsp_display_brightness_set(s_brightness * s_thermal_pct / 100);
}

// Aufruf nur unter display_lock() (Start, LVGL-Kontext)
static void set_brightness(uint8_t pct)
{
    s_brightness = pct;
    apply_brightness();
}

// Aufruf aus der Task des Temperaturwächters
static void thermal_scale(uint8_t pct)
{
    s_thermal_pct = pct;
    if (display_lock(1000)) {
        apply_brightness();
        display_unlock();
    } else if (pct == 0) {
        apply_brightness();  // vor dem Hitzeschlaf auch ohne Sperre dunkel schalten
    }
}

extern "C" void app_main(void)
{
    // Zu heiß? Dann gar nicht erst starten (kehrt in dem Fall nicht zurück).
    thermal_boot_check();

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    setenv("TZ", CONFIG_TD_TZ, 1);
    tzset();
    car_state_init();

#if CONFIG_TD_LAYOUT_POWER || CONFIG_TD_LAYOUT_DRIVE
    driver_page_init();  // vor ui_init: liefert die Startseite
#endif

    // Panel und LVGL-Task. Das Panel bleibt dunkel, bis die Oberfläche das erste Bild gezeichnet hat.
    if (display_start() == nullptr) {
        ESP_LOGE(TAG, "Display-Start fehlgeschlagen");
    }
    if (display_lock(-1)) {
        ui_init(set_brightness);
        display_unlock();
    }
    thermal_start(thermal_scale);
#if CONFIG_TD_LAYOUT_POWER || CONFIG_TD_LAYOUT_DRIVE
    buttons_start();  // Seitenwahl
#endif

    net_wifi_start();

#if CONFIG_TD_DEMO
    ESP_LOGI(TAG, "Demo-Modus");
#if CONFIG_TD_ROLE_GATEWAY
    net_set_channel(CONFIG_TD_DEMO_CHANNEL);
    espnow_link_start_sender();
    demo_source_start();
#else
    demo_source_start();  // Empfänger: Demo nur für sich, ohne ESP-NOW
#endif
#elif CONFIG_TD_ROLE_GATEWAY
    ESP_LOGI(TAG, "Gateway: verbinde mit %s", CONFIG_TD_WIFI_SSID);
    espnow_link_start_sender();
    panda_link_start();
#else
    ESP_LOGI(TAG, "Empfänger: warte auf ESP-NOW");
    espnow_link_start_receiver();
    ota_join_start();  // Update über das WLAN des Gateways
#endif

    // Speicherstand nach dem Start: internes RAM (WLAN, DMA) ist das, was knapp werden kann
    vTaskDelay(pdMS_TO_TICKS(3000));
#if CONFIG_TD_ROLE_RECEIVER && !CONFIG_TD_DEMO
    vTaskDelay(pdMS_TO_TICKS(2000));
    ota_join_confirm();  // neue Firmware nach OTA: läuft stabil, behalten
#endif
    ESP_LOGI(TAG, "intern frei %u Byte (Minimum %u), PSRAM frei %u Byte",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

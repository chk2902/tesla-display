#include "ota_join.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "sdkconfig.h"

#include "espnow_link.h"
#include "net.h"
#include "ota_pull.h"
#include "ota_server.h"

static const char *TAG = "ota_join";

// Name in der Infozeile; das Upload-Skript sucht ihn auch in der .bin, damit jedes Display nur
// seine eigene Firmware bekommt
#if CONFIG_TD_LAYOUT_DRIVE
#define NAME "anzeige-links"
#elif CONFIG_TD_LAYOUT_POWER
#define NAME "anzeige-rechts"
#else
#define NAME "anzeige-trip"
#endif

#if CONFIG_TD_HOTSPOT_ALWAYS
#define HOT_ALWAYS 1  // Schreibtischtest ohne Gateway
#else
#define HOT_ALWAYS 0
#endif

#define RETRY_US (15 * 1000000LL)  // neuer Versuch, wenn das Einwählen nicht klappt
#define CHECK_US (60 * 1000000LL)  // im Hotspot: Inhaltsliste prüfen
#define LOST_US (30 * 1000000LL)         // so lange kein Paket: Gateway gilt als ausgefallen
#define VISIT_RETRY_US (60 * 1000000LL)  // dann selbst nach dem Hotspot suchen
#define VISIT_AGAIN_US (600 * 1000000LL)  // und nach einem Besuch so lange warten
#define HOT_HOLD_US (30 * 1000000LL)  // im Hotspot bleiben, solange das letzte Paket "Hotspot" sagte

typedef enum { NET_NONE, NET_GATEWAY, NET_HOTSPOT } target_t;

static bool s_running;
static volatile bool s_boot_ok;  // Display läuft stabil (ota_join_confirm)

// Gateway im Hotspot: dorthin (Updates aus dem Internet). Sonst ins WLAN des Gateways, solange
// der Laptop die Displays sucht.
static target_t wanted(target_t joined)
{
    // Schon im Hotspot: eine Pause der Pakete (Gateway lädt gerade selbst die Inhaltsliste) ist
    // kein Grund zu gehen; erst wenn das Gateway "nicht mehr im Hotspot" sendet oder 30 s schweigt
    bool hold = joined == NET_HOTSPOT && espnow_link_hotspot_recent(HOT_HOLD_US);
    if (ota_pull_configured() && (espnow_link_hotspot() || hold || HOT_ALWAYS)) {
        return NET_HOTSPOT;
    }
    return espnow_link_ota_window() ? NET_GATEWAY : NET_NONE;
}

// Nur den Kanal des Gateways absuchen: ein Suchlauf über alle Kanäle unterbräche ESP-NOW
static esp_err_t join(target_t t)
{
    wifi_config_t wc = {0};
    bool hot = t == NET_HOTSPOT;
    strlcpy((char *)wc.sta.ssid, hot ? CONFIG_TD_HOTSPOT_SSID : CONFIG_TD_OTA_SSID, sizeof wc.sta.ssid);
    strlcpy((char *)wc.sta.password, hot ? CONFIG_TD_HOTSPOT_PASSWORD : CONFIG_TD_OTA_PASSWORD,
            sizeof wc.sta.password);
    wc.sta.channel = HOT_ALWAYS ? 0 : net_channel();
    wc.sta.scan_method = HOT_ALWAYS ? WIFI_ALL_CHANNEL_SCAN : WIFI_FAST_SCAN;
    wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wc.sta.pmf_cfg.capable = true;
    esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wc);
    if (err == ESP_OK) {
        err = esp_wifi_connect();
    }
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "%s: wähle mich ein (Kanal %u)", hot ? "Gateway im Hotspot" : "Update-WLAN offen",
                 wc.sta.channel);
    } else {
        ESP_LOGW(TAG, "Einwählen nicht möglich: %s, neuer Versuch in 15 s", esp_err_to_name(err));
    }
    return err;
}

// Ohne Gateway fehlt das Bit "im Hotspot". Dann sucht das Display den Hotspot selbst, meldet den
// Ausfall und holt ein wartendes Update. Nur ein kurzer Besuch: Solange es im Hotspot ist, hört
// es das Gateway nicht, falls das auf einem anderen Kanal wieder sendet.
// true: Inhaltsliste gültig geladen. *reported: Ausfall ist gemeldet
static bool visit_hotspot(bool *reported)
{
    espnow_link_hold_channel(true);
    wifi_scan_config_t sc = {
        .ssid = (uint8_t *)CONFIG_TD_HOTSPOT_SSID,
        .scan_type = WIFI_SCAN_TYPE_ACTIVE,
        .scan_time.active = {.min = 40, .max = 80},
    };
    wifi_ap_record_t ap;
    uint16_t n = 1;
    bool found = esp_wifi_scan_start(&sc, true) == ESP_OK &&
                 esp_wifi_scan_get_ap_records(&n, &ap) == ESP_OK && n > 0;
    bool ok = false;
    if (found) {
        wifi_config_t wc = {0};
        strlcpy((char *)wc.sta.ssid, CONFIG_TD_HOTSPOT_SSID, sizeof wc.sta.ssid);
        strlcpy((char *)wc.sta.password, CONFIG_TD_HOTSPOT_PASSWORD, sizeof wc.sta.password);
        wc.sta.channel = ap.primary;
        wc.sta.scan_method = WIFI_FAST_SCAN;
        wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
        wc.sta.pmf_cfg.capable = true;
        if (esp_wifi_set_config(WIFI_IF_STA, &wc) == ESP_OK && esp_wifi_connect() == ESP_OK) {
            for (int i = 0; i < 60 && !net_is_connected(); i++) {
                vTaskDelay(pdMS_TO_TICKS(200));
            }
        }
        if (net_is_connected()) {
            bool announce = !*reported;
            if (announce) {
                unsigned s = (unsigned)(espnow_link_rx_age_us() / 1000000);
                if (espnow_link_gateway_state() == GW_NO_DATA) {
                    *reported = ota_pull_report(NAME, "WARNUNG Gateway schläft seit %u s, keine Daten vom Auto", s);
                } else {
                    *reported = ota_pull_report(NAME, "WARNUNG kein Gateway zu hören seit %u s", s);
                }
            }
            ok = ota_pull_check(NAME, announce) == ESP_OK;  // startet bei neuer Firmware neu
        }
    }
    return ok;
}

static void leave_hotspot(void)
{
    esp_wifi_disconnect();
    espnow_link_hold_channel(false);
}

static void join_task(void *arg)
{
    target_t joined = NET_NONE;
    bool confirmed = false;
    bool via_pull = ota_pull_came_via_pull();
    bool pull_ok = false;    // Inhaltsliste seit dem Start einmal gültig geholt
    bool announced = false;  // je Einwahl einmal "erreichbar" melden
    int64_t next_try = 0;
    int64_t next_check = 0;
    int64_t next_visit = 0;
    bool lost_reported = false;  // Ausfall des Gateways gemeldet, bis es wieder zu hören ist
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        target_t want = wanted(joined);
        int64_t now = esp_timer_get_time();
        bool busy = ota_server_updating() || ota_pull_busy();
        bool visiting = false;
        if (espnow_link_rx_age_us() < LOST_US) {
            lost_reported = false;
        } else if (want == NET_NONE && joined == NET_NONE && !busy && now >= next_visit &&
                   ota_pull_configured() && !espnow_link_gateway_updating()) {
            visiting = true;
            if (visit_hotspot(&lost_reported)) {
                pull_ok = true;
                next_visit = esp_timer_get_time() + VISIT_AGAIN_US;
            } else {
                next_visit = esp_timer_get_time() + VISIT_RETRY_US;
            }
        }
        if (joined != NET_NONE && want != joined && !busy) {
            esp_wifi_disconnect();
            ESP_LOGI(TAG, "%s: verlasse es", joined == NET_HOTSPOT ? "Hotspot" : "Update-WLAN");
            joined = NET_NONE;
            next_try = 0;
            announced = false;
            continue;
        }
        if (want != NET_NONE && !net_is_connected() && now >= next_try) {
            next_try = now + RETRY_US;
            if (join(want) == ESP_OK) {
                joined = want;
            }
        }
        if (joined == NET_HOTSPOT && net_is_connected() && now >= next_check && !busy) {
            next_check = now + CHECK_US;
            if (ota_pull_check(NAME, !announced) == ESP_OK) {  // startet bei neuer Firmware neu
                announced = true;
                pull_ok = true;
            }
        }
        // Neue Firmware erst behalten, wenn sie auch wieder ins WLAN kommt, aus dem sie kam
        // (aus dem Internet: gültige Inhaltsliste geholt); sonst wäre das Display nur noch per
        // USB zu aktualisieren. Ohne das nimmt der Bootloader beim nächsten Neustart die alte.
        if (!confirmed && s_boot_ok && net_is_connected() && (!via_pull || pull_ok)) {
            ota_server_confirm();
            ota_pull_confirmed(NAME);
            confirmed = true;
        }
        if (visiting) {
            leave_hotspot();
        }
    }
}

void ota_join_start(void)
{
    if (!ota_server_enabled()) {
        ESP_LOGW(TAG, "kein OTA-Passwort (sdkconfig.local): Update nur per USB");
        return;
    }
    if (ota_server_start(NAME, NULL) &&
        xTaskCreate(join_task, "ota_join", 8192, NULL, 3, NULL) == pdPASS) {
        s_running = true;
    }
}

void ota_join_confirm(void)
{
    if (!s_running) {
        ota_server_confirm();  // ohne OTA gleich; mit OTA, aber ohne Server gar nicht (Rückfall)
        return;
    }
    if (ota_server_pending()) {
        ESP_LOGI(TAG, "neue Firmware: bestätige nach dem ersten Einwählen%s",
                 ota_pull_came_via_pull() ? " und gültiger Inhaltsliste" : "");
    }
    s_boot_ok = true;
}

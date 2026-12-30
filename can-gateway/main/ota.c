#include "ota.h"

#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "can_bus.h"
#include "can_decode.h"
#include "can_twai.h"
#include "spi_can.h"
#include "espnow_link.h"
#include "net.h"
#include "ota_pull.h"
#include "ota_server.h"
#include "watch.h"

static const char *TAG = "ota";

// So lange nach der letzten Anfrage an das Gateway bleiben die Displays im Update-WLAN
#define WINDOW_US (10 * 60 * 1000000LL)

static volatile int s_stations;     // Geräte im WLAN des Gateways
static volatile int64_t s_window_until;
static esp_netif_t *s_ap;
static bool s_started;
static volatile bool s_confirm_wait;  // neue Firmware aus dem Internet: erst nach gültiger Liste

#define NAME "gateway"
#define HOT_STEP_MS 3000                     // je Schritt ein Kanal: ESP-NOW fehlt nur ~80 ms
#define HOT_CHECK_US (60 * 1000000LL)        // Inhaltsliste prüfen
#define CONFIRM_US (45 * 1000000LL)          // neue Firmware erst danach bestätigen: länger als die
                                             // Fristen in watch.c, sonst gäbe es kein Zurück mehr
#define HOT_CONNECT_US (15 * 1000000LL)      // so lange auf das Einwählen warten

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        s_stations++;
        ESP_LOGI(TAG, "Gerät im Gateway-WLAN");
    } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        if (s_stations > 0) {
            s_stations--;
        }
        ESP_LOGI(TAG, "Gerät hat das Gateway-WLAN verlassen");
    }
}

static bool window_open(void)
{
    return esp_timer_get_time() < s_window_until;
}

// "GET /?anzeigen" öffnet das Update-WLAN für die Displays (Bit in den ESP-NOW-Paketen); ein
// schlichtes "GET /" (Update nur des Gateways, --info) hält sie draußen. Jede Anfrage nennt die
// Adressen der Geräte im WLAN; welches welches Display ist, sagt deren eigene Infozeile.
static void extra_info(char *buf, size_t n, bool displays)
{
    if (displays) {
        s_window_until = esp_timer_get_time() + WINDOW_US;
        espnow_link_set_ota_window(true);
    }

    wifi_sta_list_t list;
    esp_netif_pair_mac_ip_t pairs[ESP_WIFI_MAX_CONN_NUM];
    size_t len = strlcpy(buf, ", Geräte", n);
    if (esp_wifi_ap_get_sta_list(&list) != ESP_OK || list.num == 0) {
        return;
    }
    int num = list.num < ESP_WIFI_MAX_CONN_NUM ? list.num : ESP_WIFI_MAX_CONN_NUM;
    for (int i = 0; i < num; i++) {
        memcpy(pairs[i].mac, list.sta[i].mac, 6);
    }
    if (esp_netif_dhcps_get_clients_by_mac(s_ap, num, pairs) != ESP_OK) {
        return;
    }
    for (int i = 0; i < num && len < n; i++) {
        if (pairs[i].ip.addr) {
            len += snprintf(buf + len, n - len, " " IPSTR, IP2STR(&pairs[i].ip));
        }
    }
}

static void window_tick(void *arg)
{
    if (!window_open()) {
        espnow_link_set_ota_window(false);
    }
}

// Diagnose: Kamen die Tempomat-Frames an (Wunschgeschwindigkeit laut DBC nur auf dem Party-Bus)?
// Je Einwahl einmal, und nur wenn der Tempomat seit dem Start einmal an war.
static void acc_report(void)
{
    can_decode_acc_diag_t a;
    can_decode_acc_diag(&a);
    if (!a.cruise_was_on) {
        return;
    }
    static const char *const names[3] = {"1E5", "286", "2B9"};
    char buf[160];
    int n = 0;
    for (int i = 0; i < 3 && n < (int)sizeof buf; i++) {
        n += snprintf(buf + n, sizeof buf - n, "%s0x%s %lu (%lu falsch, %s%s)", i ? ", " : "",
                      names[i], (unsigned long)a.n[i], (unsigned long)a.bad[i],
                      (a.bus[i] & (1u << BUS_VEHICLE)) ? "V" : "",
                      (a.bus[i] & (1u << BUS_CHASSIS)) ? "C" : "");
    }
    ota_pull_report(NAME, "Tempomat war an: %s; Wunsch %d km/h", buf, a.set_kph);
}

// Nach dem Start einmal melden, in welcher Betriebsart beide CAN-Controller laufen. Beide
// müssen nur mithören (Listen-only): nie senden, nie bestätigen. Gelesen wird direkt aus den
// Registern der Chips, nicht aus der eigenen Konfiguration.
static void can_mode_report(void)
{
    static const char *const opmod[8] = {
        "Normal CAN FD", "Sleep", "Internal Loopback", "Listen Only",
        "Konfiguration", "External Loopback", "Normal CAN 2.0", "Restricted",
    };
    int op = spi_can_opmod();
    int mr = can_twai_mode_reg();
    bool ok = op == 3 && mr >= 0 && (mr & 0x07) == 0x02;  // MOD: kein Reset, Listen-only, kein Selbsttest

    char a[64], b[80];
    if (op < 0) {
        snprintf(a, sizeof a, "%s nicht gestartet", spi_can_name());
    } else {
        snprintf(a, sizeof a, "%s OPMOD %d %s", spi_can_name(), op, opmod[op & 7]);
    }
    if (mr < 0) {
        snprintf(b, sizeof b, "TWAI nicht gestartet");
    } else {
        snprintf(b, sizeof b, "TWAI MOD 0x%X%s%s%s", mr, (mr & 1) ? " Reset" : "",
                 (mr & 2) ? " Listen-only" : " SENDEFÄHIG", (mr & 4) ? " Selbsttest" : "");
    }
    ota_pull_report(NAME, "%sCAN-Modus: Chassis %s, Vehicle %s", ok ? "" : "WARNUNG ", a, b);
}

// Handy-Hotspot: nur in P suchen, einen Kanal je Schritt, damit die Displays nichts merken.
// Eingewählt folgen AP und ESP-NOW dem Kanal des Hotspots; die Displays suchen ihn und wählen
// sich auf das Bit in den Paketen hin selbst ein.
static void hotspot_task(void *arg)
{
    uint8_t ch = ota_pull_last_channel();
    uint8_t try_ch = ch;
    if (!ch) {
        ch = 1;
    }
    int64_t next_check = 0;
    int64_t connect_until = 0;
    bool announced = false;
    int gap_reports = 0;  // Diagnose je Einwahl höchstens dreimal melden
    bool acc_reported = false;
    bool mode_reported = false;  // einmal je Start, nicht je Einwahl
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(HOT_STEP_MS));
        int64_t now = esp_timer_get_time();
        if (net_is_connected()) {
            espnow_link_set_hotspot(true);
            ota_pull_set_last_channel(net_channel());
            if (now >= next_check && !ota_server_updating()) {
                next_check = now + HOT_CHECK_US;
                esp_err_t err = ota_pull_check(NAME, !announced);  // startet bei neuer Firmware neu
                // Diagnose: Bleiben die Pakete an die Displays aus (über 1 s), mit Grund melden
                uint32_t gap_ms, no_mem;
                espnow_link_tx_stats(&gap_ms, &no_mem);
                if (gap_ms > 1000 && gap_reports < 3) {
                    gap_reports++;
                    ota_pull_report(NAME, "ESP-NOW %u ms ohne Senden, %u x kein Speicher, "
                                    "Heap frei %u KB, min. %u KB", (unsigned)gap_ms,
                                    (unsigned)no_mem, (unsigned)(esp_get_free_heap_size() / 1024),
                                    (unsigned)(esp_get_minimum_free_heap_size() / 1024));
                }
                if (err == ESP_OK) {
                    watch_report(NAME);
                }
                if (err == ESP_OK && !mode_reported) {
                    mode_reported = true;
                    can_mode_report();
                }
                if (err == ESP_OK && !acc_reported) {
                    acc_reported = true;
                    acc_report();
                }
                if (err == ESP_OK) {
                    announced = true;
                    if (s_confirm_wait && esp_timer_get_time() < CONFIRM_US) {
                        next_check = CONFIRM_US;
                    } else if (s_confirm_wait) {
                        s_confirm_wait = false;
                        ota_server_confirm();
                        ota_pull_confirmed(NAME);
                    }
                }
            }
            continue;
        }
        espnow_link_set_hotspot(false);
        next_check = 0;
        announced = false;
        gap_reports = 0;
        acc_reported = false;
        if (now < connect_until || ota_server_driving() || ota_server_updating() || s_stations > 0) {
            continue;  // nie während der Fahrt oder wenn der Laptop im Gateway-WLAN ist
        }
        if (try_ch) {
            ch = try_ch;  // zuerst der Kanal vom letzten Mal
            try_ch = 0;
        }
        wifi_scan_config_t sc = {
            .ssid = (uint8_t *)CONFIG_TD_HOTSPOT_SSID,
            .channel = ch,
            .scan_type = WIFI_SCAN_TYPE_ACTIVE,
            .scan_time.active = {.min = 40, .max = 80},
        };
        uint16_t found = 0;
        if (esp_wifi_scan_start(&sc, true) == ESP_OK) {
            esp_wifi_scan_get_ap_num(&found);
            esp_wifi_clear_ap_list();
        }
        if (found) {
            wifi_config_t wc = {0};
            strlcpy((char *)wc.sta.ssid, CONFIG_TD_HOTSPOT_SSID, sizeof wc.sta.ssid);
            strlcpy((char *)wc.sta.password, CONFIG_TD_HOTSPOT_PASSWORD, sizeof wc.sta.password);
            wc.sta.channel = ch;
            wc.sta.scan_method = WIFI_FAST_SCAN;
            wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
            wc.sta.pmf_cfg.capable = true;
            esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &wc);
            if (err == ESP_OK) {
                err = esp_wifi_connect();
            }
            ESP_LOGI(TAG, "Hotspot auf Kanal %u: %s", ch, err == ESP_OK ? "wähle mich ein" : esp_err_to_name(err));
            connect_until = now + HOT_CONNECT_US;
            continue;
        }
        ch = (uint8_t)(ch % 13 + 1);
    }
}

void ota_start(void)
{
    if (!ota_server_enabled()) {
        ESP_LOGW(TAG, "kein OTA-Passwort (sdkconfig.local): Update nur per USB");
        return;
    }
    s_ap = esp_netif_create_default_wifi_ap();
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STACONNECTED, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_AP_STADISCONNECTED, on_wifi_event, NULL));

    wifi_config_t ap = {0};
    strlcpy((char *)ap.ap.ssid, CONFIG_TD_OTA_SSID, sizeof ap.ap.ssid);
    ap.ap.ssid_len = strlen(CONFIG_TD_OTA_SSID);
    strlcpy((char *)ap.ap.password, CONFIG_TD_OTA_PASSWORD, sizeof ap.ap.password);
    ap.ap.channel = CONFIG_TD_ESPNOW_CHANNEL;  // gleicher Kanal wie ESP-NOW, sonst springt das Funkteil
    ap.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap.ap.max_connection = 4;                  // Laptop und zwei Displays
    ap.ap.pmf_cfg.capable = true;
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));

    if (!ota_server_start("gateway", extra_info)) {
        return;
    }
    const esp_timer_create_args_t targs = {.callback = window_tick, .name = "ota_window"};
    esp_timer_handle_t t;
    ESP_ERROR_CHECK(esp_timer_create(&targs, &t));
    ESP_ERROR_CHECK(esp_timer_start_periodic(t, 1000 * 1000));
    s_started = true;
    ESP_LOGI(TAG, "OTA bereit: WLAN \"%s\", http://192.168.4.1/", CONFIG_TD_OTA_SSID);
    if (ota_pull_configured()) {
        s_confirm_wait = ota_pull_came_via_pull();
        xTaskCreate(hotspot_task, "hotspot", 12288, NULL, 3, NULL);
        ESP_LOGI(TAG, "Updates aus dem Internet über Hotspot \"%s\"", CONFIG_TD_HOTSPOT_SSID);
    }
}

bool ota_busy(void)
{
    return ota_server_updating() || ota_pull_busy() || s_stations > 0 || window_open();
}

void ota_confirm(void)
{
    if (s_confirm_wait) {
        return;  // aus dem Internet: bestätigt der Hotspot-Task nach gültiger Inhaltsliste
    }
    ota_server_confirm();
}

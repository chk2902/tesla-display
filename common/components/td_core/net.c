#include "net.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "sdkconfig.h"

static const char *TAG = "net";

#define BIT_CONNECTED BIT0

static EventGroupHandle_t s_events;
static bool s_want_commander;
static esp_timer_handle_t s_retry_timer;

static void retry_connect(void *arg)
{
    if (s_want_commander) {
        esp_wifi_connect();
    }
}

static void on_wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        if (s_want_commander) {
            esp_wifi_connect();
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        xEventGroupClearBits(s_events, BIT_CONNECTED);
        if (!s_want_commander) {
            const wifi_event_sta_disconnected_t *e = (const wifi_event_sta_disconnected_t *)data;
            // 201 = nicht gefunden (5 GHz? aus?), 15/204 = Passwort falsch
            ESP_LOGW(TAG, "WLAN \"%.32s\" getrennt oder nicht erreicht (Grund %d)",
                     e ? (const char *)e->ssid : "?", e ? e->reason : -1);
        }
        if (s_want_commander) {
            const wifi_event_sta_disconnected_t *e = (const wifi_event_sta_disconnected_t *)data;
            ESP_LOGW(TAG, "Commander-WLAN getrennt (Grund %d), neuer Versuch in 2 s", e ? e->reason : -1);
            // Auto schläft oder ist außer Reichweite: nicht im Takt fluten
            esp_timer_stop(s_retry_timer);
            esp_timer_start_once(s_retry_timer, 2000 * 1000);
        }
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *e = (const ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "im WLAN, IP " IPSTR ", Kanal %u", IP2STR(&e->ip_info.ip), net_channel());
        xEventGroupSetBits(s_events, BIT_CONNECTED);
    }
}

void net_wifi_start(void)
{
    s_events = xEventGroupCreate();
    const esp_timer_create_args_t targs = {.callback = retry_connect, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&targs, &s_retry_timer));
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi_event, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));  // Latenz vor Stromsparen
}

void net_connect_commander(void)
{
    wifi_config_t wc = {0};
    strlcpy((char *)wc.sta.ssid, CONFIG_TD_WIFI_SSID, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, CONFIG_TD_WIFI_PASSWORD, sizeof(wc.sta.password));
    wc.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wc.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    s_want_commander = true;
    esp_wifi_connect();
}

bool net_is_connected(void)
{
    return s_events && (xEventGroupGetBits(s_events) & BIT_CONNECTED);
}

uint8_t net_channel(void)
{
    uint8_t primary = 0;
    wifi_second_chan_t second;
    if (esp_wifi_get_channel(&primary, &second) != ESP_OK) {
        return 0;
    }
    return primary;
}

void net_set_channel(uint8_t ch)
{
    esp_err_t err = esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Kanal %u nicht gesetzt: %s", ch, esp_err_to_name(err));
    }
}

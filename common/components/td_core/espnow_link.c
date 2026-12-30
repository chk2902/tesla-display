#include "espnow_link.h"

#include <stddef.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_now.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "car_state.h"
#include "net.h"
#include "ota_progress.h"

static const char *TAG = "espnow";

#define PKT_MAGIC0 'T'
#define PKT_MAGIC1 'D'
#define PKT_VERSION 13 // 2: Leistung, 3: Totwinkel, 4: Temperaturen, 5: Tempolimit der Kamera,
                       // 6: Helligkeit, 7: Bits für Update-WLAN und Hotspot,
                       // 8: Temperaturen von Bordlader und Ladebuchse,
                       // 9: Kühlmittel am Akku statt Ladebuchse,
                       // 10: Tempomat, Wunschgeschwindigkeit, Autosteer,
                       // 11: Rohframes 0x389 DAS_status2 und 0x239 DAS_lanes,
                       // 12: Kennung des Fahrers,
                       // 13: Leistung in W statt 0,1 kW
#define PKT_FLAGS_OFS 10

// Funkformat, bewusst fest gepackt. Sender (CAN-Gateway oder Display-Gateway) und
// Empfänger bauen es aus derselben Datei; bei Änderungen PKT_VERSION erhöhen.
// Die ersten 11 Byte (magic bis flags) bleiben in jeder Version gleich: Die Bits für Update-WLAN
// und Hotspot lesen die Displays auch aus Paketen einer anderen Version, sonst kämen sie nach
// dem Update nur eines Teils (Gateway oder Display) nicht mehr an neue Firmware.
typedef struct __attribute__((packed)) {
    uint8_t magic[2];
    uint8_t version;
    uint8_t channel;
    uint32_t seq;
    int16_t speed;
    uint8_t flags;            // bit0 speed_kph, bit1 nav_active, bit2 Quelle live, bit3 Update-WLAN,
                              // bit4 Gateway im Handy-Hotspot (Displays folgen),
                              // bit5 Gateway lädt neue Firmware oder startet dafür neu,
                              // bit6 Gateway geht in den Tiefschlaf (Busse still)
    uint8_t ind_left;
    uint8_t ind_right;
    uint8_t hazard;
    int8_t gear;
    int8_t soc;
    int16_t speed_limit;
    int16_t nav_minutes;
    int16_t energy_dest_10wh;
    uint32_t unix_time;
    uint16_t unix_age_ms;     // Alter von unix_time beim Senden
    int32_t power_w;
    int16_t drive_max_kw;
    int16_t regen_max_kw;
    uint8_t bsd_left;
    uint8_t bsd_right;
    uint8_t hands_on;
    int16_t motor_temp_c;
    int16_t inverter_temp_c;
    int16_t batt_tmin_c;
    int16_t batt_tmax_c;
    int16_t das_speed_limit;
    int8_t ui_brightness;
    int8_t sun_up;
    int16_t charger_temp_c;
    int16_t coolant_bat_c;
    uint8_t ap_state;
    uint8_t cruise_state;
    int16_t acc_set_kph;
    uint8_t das2_raw[8];
    uint8_t das2_age_ds;      // Alter beim Senden in 0,1 s, 255 = nie bzw. zu alt
    uint8_t lanes_raw[8];
    uint8_t lanes_age_ds;
    uint16_t driver_id;
} td_packet_t;
_Static_assert(offsetof(td_packet_t, flags) == PKT_FLAGS_OFS, "flags muss an Byte 10 bleiben");

static const uint8_t BROADCAST[ESP_NOW_ETH_ALEN] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static TaskHandle_t s_sender_task;
static volatile int64_t s_last_rx_us;
static volatile int64_t s_gw_update_us;  // letztes Paket mit Bit 5

// ---------- Sender ----------

static volatile bool s_ota_window;  // Gateway: Laptop will Displays aktualisieren
static volatile bool s_hotspot;     // Gateway ist im Handy-Hotspot

void espnow_link_set_ota_window(bool on)
{
    s_ota_window = on;
}

void espnow_link_set_hotspot(bool on)
{
    s_hotspot = on;
}

static volatile bool s_sleeping;    // Gateway geht gleich in den Tiefschlaf

void espnow_link_set_sleeping(bool on)
{
    s_sleeping = on;
}

static volatile int64_t s_tx_done_us;  // Funkteil hat zuletzt ein Paket abgearbeitet

static void on_sent(const esp_now_send_info_t *info, esp_now_send_status_t status)
{
    s_tx_done_us = esp_timer_get_time();
}

int64_t espnow_link_tx_age_us(void)
{
    return esp_timer_get_time() - s_tx_done_us;
}

static int64_t s_tx_ok_us;            // letztes gesendetes Paket
static volatile uint32_t s_tx_gap_max_us, s_tx_no_mem;

// Alter eines Rohframes in 0,1 s, 255 = nie empfangen oder älter als 25 s
static uint8_t age_ds(int64_t rx_us, int64_t now)
{
    if (!rx_us) {
        return 255;
    }
    int64_t ds = (now - rx_us) / 100000;
    return ds >= 255 ? 255 : (uint8_t)ds;
}

static void sender_task(void *arg)
{
    uint32_t seq = 0;
    esp_task_wdt_add(NULL);
    for (;;) {
        esp_task_wdt_reset();
        // alle 200 ms, oder früher, wenn notify() weckt
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(200));
        car_state_t s;
        car_state_get(&s);
        int64_t now = esp_timer_get_time();
        td_packet_t p = {
            .magic = {PKT_MAGIC0, PKT_MAGIC1},
            .version = PKT_VERSION,
            .channel = net_channel(),
            .seq = ++seq,
            .speed = s.speed,
            .flags = (uint8_t)((s.speed_kph ? 1 : 0) | (s.nav_active ? 2 : 0) |
                               ((s.link == LINK_LIVE || s.link == LINK_DEMO) ? 4 : 0) |
                               (s_ota_window ? 8 : 0) | (s_hotspot ? 16 : 0) |
                               (ota_progress_active() ? 32 : 0) |
                               (s_sleeping ? 64 : 0)),
            .ind_left = s.ind_left,
            .ind_right = s.ind_right,
            .hazard = s.hazard,
            .gear = s.gear,
            .soc = s.soc,
            .speed_limit = s.speed_limit,
            .nav_minutes = s.nav_minutes,
            .energy_dest_10wh = s.energy_dest_10wh,
            .unix_time = s.unix_time,
            .unix_age_ms = s.unix_time ? (uint16_t)((now - s.unix_time_rx_us) / 1000 > 65535
                                                        ? 65535 : (now - s.unix_time_rx_us) / 1000)
                                       : 0,
            .power_w = s.power_w,
            .drive_max_kw = s.drive_max_kw,
            .regen_max_kw = s.regen_max_kw,
            .bsd_left = s.bsd_left,
            .bsd_right = s.bsd_right,
            .hands_on = s.hands_on,
            .motor_temp_c = s.motor_temp_c,
            .inverter_temp_c = s.inverter_temp_c,
            .batt_tmin_c = s.batt_tmin_c,
            .batt_tmax_c = s.batt_tmax_c,
            .das_speed_limit = s.das_speed_limit,
            .ui_brightness = s.ui_brightness,
            .sun_up = s.sun_up,
            .charger_temp_c = s.charger_temp_c,
            .coolant_bat_c = s.coolant_bat_c,
            .ap_state = s.ap_state,
            .cruise_state = s.cruise_state,
            .acc_set_kph = s.acc_set_kph,
            .das2_age_ds = age_ds(s.das2_rx_us, now),
            .lanes_age_ds = age_ds(s.lanes_rx_us, now),
            .driver_id = s.driver_id,
        };
        memcpy(p.das2_raw, s.das2_raw, 8);
        memcpy(p.lanes_raw, s.lanes_raw, 8);
        esp_err_t err = esp_now_send(BROADCAST, (const uint8_t *)&p, sizeof(p));
        int64_t sent = esp_timer_get_time();
        if (err == ESP_OK) {
            if (s_tx_ok_us && sent - s_tx_ok_us > s_tx_gap_max_us) {
                s_tx_gap_max_us = (uint32_t)(sent - s_tx_ok_us);
            }
            s_tx_ok_us = sent;
        } else if (err == ESP_ERR_ESPNOW_NO_MEM) {
            s_tx_no_mem++;
        } else {
            ESP_LOGD(TAG, "send: %s", esp_err_to_name(err));
        }
    }
}

static void add_broadcast_peer(void)
{
    esp_now_peer_info_t peer = {0};
    memcpy(peer.peer_addr, BROADCAST, ESP_NOW_ETH_ALEN);
    peer.channel = 0;  // aktueller Kanal
    peer.ifidx = WIFI_IF_STA;
    peer.encrypt = false;
    ESP_ERROR_CHECK(esp_now_add_peer(&peer));
}

void espnow_link_start_sender(void)
{
    ESP_ERROR_CHECK(esp_now_init());
    add_broadcast_peer();
    s_tx_done_us = esp_timer_get_time();
    ESP_ERROR_CHECK(esp_now_register_send_cb(on_sent));
    xTaskCreate(sender_task, "espnow_tx", 3072, NULL, 5, &s_sender_task);
}

void espnow_link_notify(void)
{
    if (s_sender_task) {
        xTaskNotifyGive(s_sender_task);
    }
}

// ---------- Empfänger ----------

static void apply_packet(car_state_t *s, void *ctx)
{
    const td_packet_t *p = (const td_packet_t *)ctx;
    int64_t now = esp_timer_get_time();
    s->speed = p->speed;
    s->speed_kph = p->flags & 1;
    s->nav_active = (p->flags & 2) != 0;
    s->ind_left = p->ind_left;
    s->ind_right = p->ind_right;
    s->hazard = p->hazard;
    s->gear = p->gear;
    s->soc = p->soc;
    s->speed_limit = p->speed_limit;
    s->nav_minutes = p->nav_minutes;
    s->energy_dest_10wh = p->energy_dest_10wh;
    s->unix_time = p->unix_time;
    s->power_w = p->power_w;
    s->drive_max_kw = p->drive_max_kw;
    s->regen_max_kw = p->regen_max_kw;
    s->bsd_left = p->bsd_left;
    s->bsd_right = p->bsd_right;
    s->hands_on = p->hands_on;
    s->motor_temp_c = p->motor_temp_c;
    s->inverter_temp_c = p->inverter_temp_c;
    s->batt_tmin_c = p->batt_tmin_c;
    s->batt_tmax_c = p->batt_tmax_c;
    s->das_speed_limit = p->das_speed_limit;
    s->ui_brightness = p->ui_brightness;
    s->sun_up = p->sun_up;
    s->charger_temp_c = p->charger_temp_c;
    s->coolant_bat_c = p->coolant_bat_c;
    s->ap_state = p->ap_state;
    s->cruise_state = p->cruise_state;
    s->acc_set_kph = p->acc_set_kph;
    memcpy(s->das2_raw, p->das2_raw, 8);
    s->das2_rx_us = p->das2_age_ds == 255 ? 0 : now - (int64_t)p->das2_age_ds * 100000;
    memcpy(s->lanes_raw, p->lanes_raw, 8);
    s->lanes_rx_us = p->lanes_age_ds == 255 ? 0 : now - (int64_t)p->lanes_age_ds * 100000;
    s->unix_time_rx_us = now - (int64_t)p->unix_age_ms * 1000;
    s->driver_id = p->driver_id;
    s->last_data_us = now;
    // Empfänger: "live" nur, wenn auch das Gateway echte Daten hat
    s->link = (p->flags & 4) ? LINK_LIVE : LINK_IDLE;
    s_ota_window = (p->flags & 8) != 0;
    s_hotspot = (p->flags & 16) != 0;
    if (p->flags & 32) {
        s_gw_update_us = now;
    }
}

// Gateway mit anderer Paketversion: Daten unbrauchbar, aber Kanal und Update-Bit gelten
static volatile int s_foreign_len;        // Länge des zuletzt verworfenen Pakets, für das Log
static volatile int64_t s_foreign_rx_us;
static volatile uint8_t s_foreign_flags;

static volatile int64_t s_gw_sleep_us;    // letztes Paket sagte "gehe schlafen"
static volatile bool s_hold_channel;

// Im Tiefschlaf wacht das Gateway alle 10 min kurz auf und meldet sich; erst danach gilt es als weg
#define GW_SLEEP_US (11 * 60 * 1000000LL)
#define GW_SEEN_US (5 * 1000000LL)

static bool fresh(int64_t rx_us, int64_t now)
{
    return rx_us && now - rx_us < 2000 * 1000;
}

static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len < 3 || data[0] != PKT_MAGIC0 || data[1] != PKT_MAGIC1) {
        return;
    }
    if (len != sizeof(td_packet_t) || data[2] != PKT_VERSION) {
        s_foreign_len = len;
        if (len > PKT_FLAGS_OFS) {
            s_foreign_flags = data[PKT_FLAGS_OFS];
            s_foreign_rx_us = esp_timer_get_time();
            s_gw_sleep_us = 0;
            if (s_foreign_flags & 32) {
                s_gw_update_us = s_foreign_rx_us;
            }
        }
        return;
    }
    td_packet_t p;
    memcpy(&p, data, sizeof(p));
    s_last_rx_us = esp_timer_get_time();
    s_gw_sleep_us = (p.flags & 64) ? s_last_rx_us : 0;
    car_state_update(apply_packet, &p);
}

gw_state_t espnow_link_gateway_state(void)
{
    int64_t now = esp_timer_get_time();
    if (s_last_rx_us && now - s_last_rx_us < GW_SEEN_US) {
        car_state_t s;
        car_state_get(&s);
        return s.link == LINK_LIVE ? GW_LIVE : GW_NO_DATA;
    }
    if (s_foreign_rx_us && now - s_foreign_rx_us < GW_SEEN_US) {
        return GW_FOREIGN;
    }
    return s_gw_sleep_us && now - s_gw_sleep_us < GW_SLEEP_US ? GW_NO_DATA : GW_NONE;
}

int64_t espnow_link_rx_age_us(void)
{
    int64_t own = s_last_rx_us, other = s_foreign_rx_us;
    return esp_timer_get_time() - (own > other ? own : other);
}

void espnow_link_hold_channel(bool on)
{
    s_hold_channel = on;
}

bool espnow_link_ota_window(void)
{
    int64_t now = esp_timer_get_time();
    return (s_ota_window && fresh(s_last_rx_us, now)) ||
           ((s_foreign_flags & 8) && fresh(s_foreign_rx_us, now));
}

bool espnow_link_gateway_updating(void)
{
    if (!s_gw_update_us) {
        return false;
    }
    int64_t now = esp_timer_get_time();
    int64_t age = now - s_gw_update_us;
    if (age < 2000 * 1000) {
        return true;  // beim Laden kommt das Bit laufend
    }
    // danach startet das Gateway neu und schweigt eine Weile: bis 60 s, solange nichts kommt
    return age < 60 * 1000000LL && !fresh(s_last_rx_us, now) && !fresh(s_foreign_rx_us, now);
}

void espnow_link_tx_stats(uint32_t *max_gap_ms, uint32_t *no_mem)
{
    *max_gap_ms = s_tx_gap_max_us / 1000;
    *no_mem = s_tx_no_mem;
    s_tx_gap_max_us = 0;
    s_tx_no_mem = 0;
}

bool espnow_link_hotspot_recent(int64_t max_age_us)
{
    int64_t now = esp_timer_get_time();
    return (s_hotspot && s_last_rx_us && now - s_last_rx_us < max_age_us) ||
           ((s_foreign_flags & 16) && s_foreign_rx_us && now - s_foreign_rx_us < max_age_us);
}

bool espnow_link_hotspot(void)
{
    int64_t now = esp_timer_get_time();
    return (s_hotspot && fresh(s_last_rx_us, now)) ||
           ((s_foreign_flags & 16) && fresh(s_foreign_rx_us, now));
}

static void set_none(car_state_t *s, void *ctx)
{
    s->link = LINK_NONE;
}

// Sucht den Kanal des Gateways: jeden Kanal 400 ms abhören, bis Pakete kommen.
static void receiver_task(void *arg)
{
    uint8_t ch = 1;
    bool found = false;
    bool foreign = false;
    net_set_channel(ch);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(400));
        int64_t now = esp_timer_get_time();
        int64_t age = now - s_last_rx_us;
        if (fresh(s_last_rx_us, now)) {
            if (!found) {
                ESP_LOGI(TAG, "Gateway gefunden, Kanal %u", ch);
                found = true;
            }
            foreign = false;
            continue;  // Daten kommen: Kanal halten
        }
        found = false;
        if (s_last_rx_us && age < 2400 * 1000) {
            ESP_LOGW(TAG, "keine Pakete mehr auf Kanal %u, suche", ch);
        }
        car_state_update(set_none, NULL);
        if (fresh(s_foreign_rx_us, now)) {
            // Kanal halten: Anzeige bleibt leer, das Update-WLAN aber erreichbar
            if (!foreign) {
                ESP_LOGW(TAG, "Paket vom Gateway passt nicht (%d statt %u Byte bzw. andere "
                         "Paketversion): Gateway und Displays zusammen flashen", s_foreign_len,
                         (unsigned)sizeof(td_packet_t));
                foreign = true;
            }
            continue;
        }
        foreign = false;
        if (s_hold_channel || net_is_connected()) {
            continue;  // im Update-WLAN: der Kanal gehört dem Gateway, wechseln ginge nicht
        }
        ch = (uint8_t)(ch % 13 + 1);
        net_set_channel(ch);
    }
}

void espnow_link_start_receiver(void)
{
    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));
    xTaskCreate(receiver_task, "espnow_rx", 3072, NULL, 5, NULL);
}

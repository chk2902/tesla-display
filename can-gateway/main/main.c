// CAN-Gateway für die Tesla-Zusatzanzeigen: LilyGO T-2CAN(-FD) (ESP32-S3) am
// Diagnoseanschluss der rechten A-Säule (docs/can-zugang.md).
//
// Liest Vehicle- und Chassis-CAN nur mit (Listen-only, kein Senden, kein ACK),
// dekodiert die Anzeige-Signale (td_core/can_decode.c) und schickt den Zustand per
// ESP-NOW an beide Displays. Schweigen die Busse (Auto schläft), geht das Board in
// den Tiefschlaf und wacht beim ersten Bit auf dem Bus wieder auf.

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/rtc_io.h"
#include "driver/twai.h"
#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "sdkconfig.h"

#include "board.h"
#include "can_bus.h"
#include "can_decode.h"
#include "can_twai.h"
#include "car_state.h"
#include "espnow_link.h"
#include "net.h"
#include "ota.h"
#include "ota_progress.h"
#include "ota_pull.h"
#include "ota_server.h"
#include "sim.h"
#include "spi_can.h"
#include "usb_link.h"
#include "watch.h"

static const char *TAG = "gateway";

#if CONFIG_TD_TWAI_BUS_CHASSIS
#define TWAI_BUS BUS_CHASSIS
#define SPI_BUS  BUS_VEHICLE
#else
#define TWAI_BUS BUS_VEHICLE
#define SPI_BUS  BUS_CHASSIS
#endif

#if CONFIG_TD_SIM
#define TWAI_OFF_TEXT     "aus"                // Simulation startet keine CAN-Treiber
#else
#define TWAI_OFF_TEXT     "FEHLER"
#endif
#define LIVE_TIMEOUT_US   (3 * 1000 * 1000)    // so lange ohne Frame: nicht mehr "live"
#define TIMER_WAKE_IDLE_S 10                   // nach Timer-Wecken nur kurz horchen
#define TX_DEAD_US        (30 * 1000000LL)     // so lange kein Paket gesendet: Funk hängt
#define BUS_DEAD_S        30                   // in Fahrt so lange nichts auf einem der Busse

static uint32_t s_rx_count[BUS_COUNT];
static int64_t s_last_rx_us;

// ---------- Frames ----------

typedef struct {
    uint32_t id;
    uint8_t bus;
    uint8_t len;
    const uint8_t *data;
    int64_t now;
    bool changed;
} frame_ctx_t;

static void apply_frame(car_state_t *s, void *ctx)
{
    frame_ctx_t *f = (frame_ctx_t *)ctx;
    f->changed = can_decode_frame((uint16_t)f->id, f->bus, f->data, f->len, s, f->now);
    s->last_data_us = f->now;
    s->link = LINK_LIVE;
}

// Aus den Empfangs-Tasks beider Busse
static void on_frame(uint8_t bus, uint32_t id, bool ext, uint8_t len, const uint8_t *data)
{
    int64_t now = esp_timer_get_time();
    __atomic_fetch_add(&s_rx_count[bus], 1, __ATOMIC_RELAXED);
    __atomic_store_n(&s_last_rx_us, now, __ATOMIC_RELAXED);

    bool wanted = !ext && id <= 0x7FF && can_decode_wanted((uint16_t)id);
    usb_link_frame(now, bus, id, ext, len, data, wanted);
    if (!wanted) {
        return;
    }
    frame_ctx_t f = {.id = id, .bus = bus, .len = len, .data = data, .now = now};
    car_state_update(apply_frame, &f);
    // Beim Laden genügt der feste Takt (200 ms): bei vollem CAN-Verkehr ginge sonst für jede
    // Änderung ein Paket raus und nähme dem Download Funkzeit und Speicher
    if (f.changed && !ota_progress_active()) {
        espnow_link_notify();
    }
}

static void on_capture_mode(bool all)
{
    spi_can_set_accept_all(all);
}

// ---------- Zustand, Statistik, Schlaf ----------

static void set_idle(car_state_t *s, void *ctx)
{
    (void)ctx;
    if (s->link == LINK_LIVE) {
        s->link = LINK_NONE;
    }
}

static void set_rate(car_state_t *s, void *ctx)
{
    s->frames_per_s = *(uint32_t *)ctx;
}

// Im Tiefschlaf treiben die digitalen Pins nichts mehr. Ein offener TXD am Transceiver
// könnte dominant auf den Bus legen, ein offenes CS dem CAN-Chip Zufallsbefehle geben.
// Deshalb über die RTC-Pads festhalten: TX rezessiv (high), CS inaktiv (high), SCLK low.
// (GPIO 7, 10, 12 sind RTC-fähig; nach dem Aufwachen gibt release_sleep_pins() sie frei.)
static const struct { gpio_num_t pin; uint32_t level; } SLEEP_PINS[] = {
    {PIN_TWAI_TX, 1},
    {PIN_SPI_CS, 1},
    {PIN_SPI_SCLK, 0},
};

static void hold_sleep_pins(void)
{
    for (size_t i = 0; i < sizeof SLEEP_PINS / sizeof SLEEP_PINS[0]; i++) {
        gpio_num_t p = SLEEP_PINS[i].pin;
        rtc_gpio_init(p);
        rtc_gpio_set_direction(p, RTC_GPIO_MODE_OUTPUT_ONLY);
        rtc_gpio_set_level(p, SLEEP_PINS[i].level);
        rtc_gpio_hold_en(p);
    }
}

static void release_sleep_pins(void)
{
    for (size_t i = 0; i < sizeof SLEEP_PINS / sizeof SLEEP_PINS[0]; i++) {
        rtc_gpio_hold_dis(SLEEP_PINS[i].pin);
        rtc_gpio_deinit(SLEEP_PINS[i].pin);
    }
}

static void go_sleep(bool spi_ok)
{
    ESP_LOGI(TAG, "Busse still: Tiefschlaf, Wecken über CAN oder spätestens nach %d s",
             CONFIG_TD_SLEEP_TIMER_S);
    // Den Displays sagen, dass das Schweigen gewollt ist (sonst zeigten sie "Kein Gateway").
    // Mehrmals: Broadcasts werden nicht bestätigt.
    espnow_link_set_sleeping(true);
    for (int i = 0; i < 5; i++) {
        espnow_link_notify();
        vTaskDelay(pdMS_TO_TICKS(30));
    }
    esp_wifi_stop();

    uint64_t mask = 1ULL << PIN_TWAI_RX;     // rezessiv high, erstes dominantes Bit weckt
    if (spi_ok) {
        int pin = spi_can_prepare_sleep();
        if (pin >= 0) {
            mask |= 1ULL << pin;             // nINT geht beim nächsten Frame low
        }
    }
    twai_stop();                             // TX-Pin vom TWAI lösen, dann festhalten
    hold_sleep_pins();
    esp_sleep_enable_ext1_wakeup_io(mask, ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_enable_timer_wakeup((uint64_t)CONFIG_TD_SLEEP_TIMER_S * 1000000ULL);
    vTaskDelay(pdMS_TO_TICKS(50));           // Log noch rausschreiben
    esp_deep_sleep_start();
}

// Hängt der Funk oder ein CAN-Treiber, hilft nur ein Neustart. Aufruf jede Sekunde
static void self_check(int uptime_s, const uint32_t fps[BUS_COUNT], bool driver_failed)
{
    if (ota_pull_busy() || ota_server_updating()) {
        return;
    }
    if (espnow_link_tx_age_us() > TX_DEAD_US) {
        watch_restart("Funk sendet nicht");
    }
    // Eine noch nicht bestätigte Firmware ginge beim Neustart auf die alte zurück: CAN-Fehler
    // sind dafür kein Grund, am Bus kann es auch am Auto liegen
    if (ota_server_pending()) {
        return;
    }
    if (driver_failed && uptime_s >= 10) {
        watch_restart("CAN-Treiber startet nicht");
    }
#if CONFIG_TD_SPI_CAN_MCP2518FD && !CONFIG_TD_SIM
    static int silent_s[BUS_COUNT];
    bool driving = ota_server_driving();
    for (int b = 0; b < BUS_COUNT; b++) {
        silent_s[b] = driving && fps[b] == 0 ? silent_s[b] + 1 : 0;
        if (silent_s[b] >= BUS_DEAD_S) {
            silent_s[b] = 0;
            watch_restart(b == BUS_VEHICLE ? "Vehicle-CAN schweigt in Fahrt"
                                           : "Chassis-CAN schweigt in Fahrt");
        }
    }
#endif
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    watch_start();

    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    bool timer_wake = cause == ESP_SLEEP_WAKEUP_TIMER;

    car_state_init();
    usb_link_start(on_capture_mode);

    net_wifi_start();
    net_set_channel(CONFIG_TD_ESPNOW_CHANNEL);
    espnow_link_start_sender();
    ota_start();

    // RTC-Funktion der Weck-Pins und der im Tiefschlaf gehaltenen Pins lösen, damit
    // TWAI/SPI/GPIO sie normal nutzen. Erst direkt vor dem Start der Treiber, damit TX und
    // CS über den Neustart hinweg festgehalten bleiben. Immer, nicht nur nach dem Wecken:
    // auch ein Reset per Taste kann einen gehaltenen Pin hinterlassen.
    release_sleep_pins();
    rtc_gpio_deinit(PIN_TWAI_RX);
    rtc_gpio_deinit(PIN_CAN_INT);
#if CONFIG_TD_SIM
    // Schreibtisch: keine CAN-Treiber, die Frames kommen aus der Simulation
    bool twai_ok = false, spi_ok = false, driver_failed = false;
    sim_start(on_frame);
    usb_link_info("SIMULATION: Testfahrt als CAN-Frames, kein CAN-Bus");
    ESP_LOGW(TAG, "SIMULATION: Testfahrt als CAN-Frames, kein CAN-Bus");
#else
    bool twai_ok = can_twai_start(TWAI_BUS, on_frame) == ESP_OK;
    esp_err_t spi_err = spi_can_start(SPI_BUS, on_frame);
    bool spi_ok = spi_err == ESP_OK;
    bool driver_failed = !twai_ok || (!spi_ok && spi_err != ESP_ERR_NOT_SUPPORTED);
#endif

    char info[96];
    snprintf(info, sizeof info, "CAN B (TWAI) Bus %d %s, CAN A (%s) Bus %d %s, ESP-NOW Kanal %d",
             TWAI_BUS, twai_ok ? "ok" : TWAI_OFF_TEXT, spi_can_name(), SPI_BUS,
             spi_ok ? "ok" : "aus",
             CONFIG_TD_ESPNOW_CHANNEL);
    usb_link_info(info);
    ESP_LOGI(TAG, "%s (Start durch %s)", info,
             cause == ESP_SLEEP_WAKEUP_EXT1 ? "CAN" : timer_wake ? "Timer" : "Einschalten");

    s_last_rx_us = esp_timer_get_time();
    uint32_t last[BUS_COUNT] = {0};
    int uptime_s = 0;
    esp_task_wdt_add(NULL);
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        esp_task_wdt_reset();
        if (++uptime_s == 5) {
            watch_flush();
            ota_confirm();  // neue Firmware nach OTA: läuft stabil, behalten
        }
        int64_t now = esp_timer_get_time();

        uint32_t fps[BUS_COUNT];
        for (int b = 0; b < BUS_COUNT; b++) {
            uint32_t c = __atomic_load_n(&s_rx_count[b], __ATOMIC_RELAXED);
            fps[b] = c - last[b];
            last[b] = c;
        }
        uint32_t total = fps[0] + fps[1];
        car_state_update(set_rate, &total);
        usb_link_stats(fps[BUS_VEHICLE], fps[BUS_CHASSIS], can_twai_missed() + spi_can_overflows());

        self_check(uptime_s, fps, driver_failed);

        int64_t quiet = now - __atomic_load_n(&s_last_rx_us, __ATOMIC_RELAXED);
        if (quiet > LIVE_TIMEOUT_US) {
            car_state_update(set_idle, NULL);
        }
        // Am PC (USB-Host fragt die Schnittstelle ab) nie schlafen: im Tiefschlaf verschwindet der
        // COM-Port, und Flashen ginge nur noch über die Reset-Taste. Im Auto hängt kein Host dran.
        int idle_s = timer_wake ? TIMER_WAKE_IDLE_S : CONFIG_TD_IDLE_SLEEP_S;
        if (CONFIG_TD_IDLE_SLEEP_S > 0 && !usb_link_capturing() && !usb_serial_jtag_is_connected() && !ota_busy() &&
            quiet > (int64_t)idle_s * 1000000) {
            go_sleep(spi_ok);
        }
        if (total > 0) {
            timer_wake = false;   // Bus lebt: ab jetzt normale Wartezeit
        }
    }
}

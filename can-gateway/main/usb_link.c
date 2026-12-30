#include "usb_link.h"

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "usb";

// Der PC wiederholt seinen Befehl (a/w) jede Sekunde; bleibt er länger aus: Mitschnitt aus
#define CAPTURE_TIMEOUT_US (5 * 1000 * 1000)

enum { CAP_OFF = 0, CAP_WANTED = 1, CAP_ALL = 2 };

static volatile int s_mode = CAP_OFF;
static volatile uint32_t s_dropped;
static usb_mode_fn s_on_mode;
static SemaphoreHandle_t s_lock;
static char s_info[96];

static void out(const char *line, int n)
{
    // Ohne Warten: liest der PC nicht schnell genug, geht die Zeile verloren (gezählt)
    xSemaphoreTake(s_lock, portMAX_DELAY);
    int w = usb_serial_jtag_write_bytes(line, n, 0);
    xSemaphoreGive(s_lock);
    if (w < n) {
        s_dropped++;
    }
}

static void set_mode(int m)
{
    int old = s_mode;
    s_mode = m;
    if ((old == CAP_ALL) != (m == CAP_ALL) && s_on_mode) {
        s_on_mode(m == CAP_ALL);
    }
}

static void cmd_task(void *arg)
{
    uint8_t c;
    int64_t last_cmd_us = 0;
    for (;;) {
        if (usb_serial_jtag_read_bytes(&c, 1, pdMS_TO_TICKS(200)) != 1) {
            // Mitschnitt endet von selbst, wenn der PC weg ist (Kabel ab, Laptop im
            // Standby, Skript abgestürzt): sonst bliebe das Gateway wach und die Filter offen.
            if (s_mode != CAP_OFF &&
                (!usb_serial_jtag_is_connected() ||
                 esp_timer_get_time() - last_cmd_us > CAPTURE_TIMEOUT_US)) {
                ESP_LOGI(TAG, "kein Lebenszeichen vom PC: Mitschnitt aus");
                set_mode(CAP_OFF);
            }
            continue;
        }
        last_cmd_us = esp_timer_get_time();
        switch (c) {
        case 'a': set_mode(CAP_ALL); break;
        case 'w': set_mode(CAP_WANTED); break;
        case 'q': set_mode(CAP_OFF); break;
        case 'i': {
            char line[128];
            int n = snprintf(line, sizeof line, "G %s\n", s_info);
            out(line, n);
            break;
        }
        default: break;
        }
    }
}

void usb_link_start(usb_mode_fn on_mode)
{
    s_on_mode = on_mode;
    s_lock = xSemaphoreCreateMutex();
    usb_serial_jtag_driver_config_t cfg = {
        .rx_buffer_size = 256,
        .tx_buffer_size = 8192,
    };
    esp_err_t err = usb_serial_jtag_driver_install(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "USB-Treiber: %s", esp_err_to_name(err));
        return;
    }
    usb_serial_jtag_vfs_use_driver();   // Logs laufen jetzt auch über den Treiber
    xTaskCreate(cmd_task, "usb_cmd", 3072, NULL, 5, NULL);
}

bool usb_link_capturing(void)
{
    return s_mode != CAP_OFF;
}

void usb_link_frame(int64_t now_us, uint8_t bus, uint32_t id, bool ext, uint8_t len,
                    const uint8_t *d, bool wanted)
{
    int m = s_mode;
    if (m == CAP_OFF || (m == CAP_WANTED && !wanted)) {
        return;
    }
    static const char hex[] = "0123456789ABCDEF";
    char data[17];
    for (int i = 0; i < len; i++) {
        data[2 * i] = hex[d[i] >> 4];
        data[2 * i + 1] = hex[d[i] & 0xF];
    }
    data[2 * len] = 0;
    char line[64];
    int n = snprintf(line, sizeof line, ext ? "F %lld %u %08lX %u %s\n" : "F %lld %u %03lX %u %s\n",
                     (long long)(now_us / 1000), bus, (unsigned long)id, len, data);
    out(line, n);
}

void usb_link_stats(uint32_t fps0, uint32_t fps1, uint32_t lost)
{
    if (s_mode == CAP_OFF) {
        return;
    }
    char line[64];
    int n = snprintf(line, sizeof line, "S %lu %lu %lu\n", (unsigned long)fps0,
                     (unsigned long)fps1, (unsigned long)(lost + s_dropped));
    out(line, n);
}

void usb_link_info(const char *text)
{
    snprintf(s_info, sizeof s_info, "%s", text);
}

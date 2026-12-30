#include "can_twai.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/twai.h"
#include "soc/twai_struct.h"
#include "esp_log.h"
#include "esp_task_wdt.h"

#include "board.h"

static const char *TAG = "twai";

static can_rx_fn s_cb;
static uint8_t s_bus;
static bool s_started;

static void rx_task(void *arg)
{
    twai_message_t m;
    esp_task_wdt_add(NULL);
    for (;;) {
        esp_task_wdt_reset();
        if (twai_receive(&m, pdMS_TO_TICKS(500)) != ESP_OK) {
            continue;
        }
        if (m.rtr) {
            continue;
        }
        uint8_t len = m.data_length_code > 8 ? 8 : m.data_length_code;
        s_cb(s_bus, m.identifier, m.extd, len, m.data);
    }
}

esp_err_t can_twai_start(uint8_t bus, can_rx_fn cb)
{
    s_cb = cb;
    s_bus = bus;

    // Listen-only: der Controller beeinflusst den Bus nicht (keine Sendungen, keine
    // Bestätigungen, keine Fehlerframes). Der TX-Pin bleibt dadurch rezessiv.
    twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(PIN_TWAI_TX, PIN_TWAI_RX,
                                                          TWAI_MODE_LISTEN_ONLY);
    g.tx_queue_len = 0;
    g.rx_queue_len = 128;
    twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t err = twai_driver_install(&g, &t, &f);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Treiber: %s", esp_err_to_name(err));
        return err;
    }
    err = twai_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Start: %s", esp_err_to_name(err));
        return err;
    }
    xTaskCreate(rx_task, "twai_rx", 4096, NULL, 10, NULL);
    s_started = true;
    ESP_LOGI(TAG, "Bus %u an CAN B: 500 kbit/s, nur mithören (RX %d, TX %d)", bus,
             PIN_TWAI_RX, PIN_TWAI_TX);
    return ESP_OK;
}

int can_twai_mode_reg(void)
{
    // direkt aus dem Register, nicht aus der Treiberkonfiguration
    return s_started ? (int)(TWAI.mode_reg.val & 0x0F) : -1;
}

uint32_t can_twai_missed(void)
{
    twai_status_info_t st;
    if (twai_get_status_info(&st) != ESP_OK) {
        return 0;
    }
    return st.rx_missed_count + st.rx_overrun_count;
}

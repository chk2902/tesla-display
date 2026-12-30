// Drei Tasten an der Gehäusekante, von links: BOOT (GPIO0), PWR, Key3 (GPIO18). PWR hängt nicht
// an einem GPIO, sondern am Power-Chip AXP2101 (PWRON); einen kurzen Druck meldet der Chip in
// seinem Interrupt-Status, den wir über I2C abfragen. Langes Drücken schaltet der Chip weiterhin
// selbst ab.

#include "buttons.h"

#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

#include "bsp/esp-bsp.h"

static const char *TAG = "buttons";

#define GPIO_KEY3        GPIO_NUM_18
#define GPIO_BOOT        GPIO_NUM_0
#define AXP2101_ADDR     0x34
#define AXP_REG_CHIP_ID  0x03    // 0x4A beim AXP2101
#define AXP_REG_IRQ_EN1  0x41
#define AXP_REG_IRQ_ST1  0x49
#define AXP_PKEY_SHORT   0x08    // IRQ 1 Bit 3: kurzer Druck auf PWRON
#define POLL_MS          20
#define PMU_POLL_MS      100

static atomic_int s_pressed = -1;
static i2c_master_dev_handle_t s_pmu;

static const char *const NAMES[BUTTON_COUNT] = {"GPIO18", "BOOT", "PWR"};

static bool pmu_read(uint8_t reg, uint8_t *val)
{
    return i2c_master_transmit_receive(s_pmu, &reg, 1, val, 1, 50) == ESP_OK;
}

static bool pmu_write(uint8_t reg, uint8_t val)
{
    uint8_t b[2] = {reg, val};
    return i2c_master_transmit(s_pmu, b, sizeof b, 50) == ESP_OK;
}

static void pmu_init(void)
{
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    if (!bus || i2c_master_probe(bus, AXP2101_ADDR, 50) != ESP_OK) {
        ESP_LOGW(TAG, "AXP2101 nicht gefunden, PWR-Taste aus");
        return;
    }
    i2c_device_config_t dc = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = AXP2101_ADDR,
        .scl_speed_hz = 400000,
    };
    if (i2c_master_bus_add_device(bus, &dc, &s_pmu) != ESP_OK) {
        s_pmu = NULL;
        return;
    }
    uint8_t id = 0, en = 0;
    if (!pmu_read(AXP_REG_CHIP_ID, &id) || id != 0x4A || !pmu_read(AXP_REG_IRQ_EN1, &en)) {
        ESP_LOGW(TAG, "Power-Chip meldet ID 0x%02X statt 0x4A, PWR-Taste aus", id);
        i2c_master_bus_rm_device(s_pmu);
        s_pmu = NULL;
        return;
    }
    pmu_write(AXP_REG_IRQ_EN1, en | AXP_PKEY_SHORT);
    pmu_write(AXP_REG_IRQ_ST1, AXP_PKEY_SHORT);  // alten Druck verwerfen
}

static void press(int b)
{
    ESP_LOGI(TAG, "Taste %s", NAMES[b]);
    atomic_store(&s_pressed, b);
}

static void buttons_task(void *arg)
{
    (void)arg;
    const gpio_num_t pins[2] = {GPIO_KEY3, GPIO_BOOT};
    bool down[2] = {false, false};
    int pmu_ticks = 0;
    for (;;) {
        // GPIO-Tasten: gegen GND, gedrückt = 0; zwei gleiche Lesungen hintereinander zählen
        for (int i = 0; i < 2; i++) {
            bool now = gpio_get_level(pins[i]) == 0;
            if (now != down[i]) {
                vTaskDelay(pdMS_TO_TICKS(POLL_MS));
                if ((gpio_get_level(pins[i]) == 0) == now) {
                    down[i] = now;
                    if (now) {
                        press(i == 0 ? BUTTON_KEY3 : BUTTON_BOOT);
                    }
                }
            }
        }
        if (s_pmu && ++pmu_ticks * POLL_MS >= PMU_POLL_MS) {
            pmu_ticks = 0;
            uint8_t st = 0;
            if (pmu_read(AXP_REG_IRQ_ST1, &st) && (st & AXP_PKEY_SHORT)) {
                pmu_write(AXP_REG_IRQ_ST1, AXP_PKEY_SHORT);  // Bit durch Schreiben einer 1 löschen
                press(BUTTON_PWR);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

void buttons_start(void)
{
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << GPIO_KEY3) | (1ULL << GPIO_BOOT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io);
    pmu_init();
    xTaskCreate(buttons_task, "buttons", 3072, NULL, 3, NULL);
}

int buttons_take(void)
{
    return atomic_exchange(&s_pressed, -1);
}

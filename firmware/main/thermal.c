// Temperaturwächter, siehe thermal.h.
//
// Die Sonne heizt Ober- und Rückseite des Gehäuses; die Wärme kommt von hinten über die
// Platine ans Panel. Der QMI8658 sitzt auf der Platine und wird deshalb eher früher warm als
// das Panel. Abschalten heißt: Panel dunkel, WLAN aus, Tiefschlaf mit Zeitwecker. Nach dem
// Aufwachen wird vor dem Display-Start gemessen (thermal_boot_check).

#include "thermal.h"

#include <stdbool.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2c_master.h"
#include "driver/temperature_sensor.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_wifi.h"
#include "sdkconfig.h"

#include "bsp/esp-bsp.h"
#include "qmi8658.h"

#if CONFIG_TD_TEMP_GUARD

_Static_assert(CONFIG_TD_TEMP_RESUME_C < CONFIG_TD_TEMP_OFF_C,
               "Einschalt-Schwelle muss unter der Abschalt-Schwelle liegen");
_Static_assert(CONFIG_TD_TEMP_DIM_C < CONFIG_TD_TEMP_OFF_C,
               "Dimm-Schwelle muss unter der Abschalt-Schwelle liegen");

#define POLL_MS      5000  // Messabstand im Betrieb
#define OFF_SAMPLES  3     // so oft hintereinander über der Abschalt-Schwelle (15 s)
#define DIM_HYST_C   5     // Dimmung endet 5 K unter der Dimm-Schwelle
#define DIM_PERCENT  50    // gedimmt: halbe Helligkeit
#define LOG_EVERY    12    // Messwert jede Minute ins Log

static const char *TAG = "thermal";

// überlebt den Tiefschlaf: 1 = Board schläft wegen Hitze
static RTC_DATA_ATTR uint8_t s_hot_sleep;

static qmi8658_dev_t s_qmi;
static bool s_qmi_ok;
static temperature_sensor_handle_t s_tsens;
static thermal_scale_fn s_set_scale;

static bool qmi_init(void)
{
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    if (bus == NULL) {
        return false;
    }
    const uint8_t addrs[] = {QMI8658_ADDRESS_HIGH, QMI8658_ADDRESS_LOW};
    for (size_t i = 0; i < sizeof(addrs); i++) {
        if (i2c_master_probe(bus, addrs[i], 50) != ESP_OK) {
            continue;
        }
        memset(&s_qmi, 0, sizeof(s_qmi));
        if (qmi8658_init(&s_qmi, bus, addrs[i]) != ESP_OK) {
            if (s_qmi.dev_handle) {
                i2c_master_bus_rm_device(s_qmi.dev_handle);
            }
            continue;
        }
        // Der Temperaturwert braucht einen laufenden Sensor: nur Beschleunigung, langsam,
        // Kreisel aus (das Waveshare-Paket schaltet beide mit 1 kHz ein).
        qmi8658_enable_sensors(&s_qmi, 0);
        qmi8658_set_accel_odr(&s_qmi, QMI8658_ACCEL_ODR_31_25HZ);
        qmi8658_enable_sensors(&s_qmi, QMI8658_ENABLE_ACCEL);
        vTaskDelay(pdMS_TO_TICKS(100));  // erster Messwert
        ESP_LOGI(TAG, "QMI8658 an 0x%02X", addrs[i]);
        return true;
    }
    return false;
}

static bool sensor_init(void)
{
    if (s_qmi_ok || s_tsens) {
        return true;
    }
    s_qmi_ok = qmi_init();
    if (s_qmi_ok) {
        return true;
    }
    // Rückfall: Fühler im Chip. Zeigt durch die eigene Abwärme mehr an als die Umgebung,
    // der Wächter schaltet damit eher zu früh ab.
    temperature_sensor_config_t cfg = TEMPERATURE_SENSOR_CONFIG_DEFAULT(20, 100);
    if (temperature_sensor_install(&cfg, &s_tsens) == ESP_OK) {
        if (temperature_sensor_enable(s_tsens) == ESP_OK) {
            ESP_LOGW(TAG, "QMI8658 nicht gefunden, messe mit dem Fühler im ESP32-S3");
            return true;
        }
        temperature_sensor_uninstall(s_tsens);
        s_tsens = NULL;
    }
    ESP_LOGE(TAG, "kein Temperaturfühler: Display wird bei Hitze NICHT abgeschaltet");
    return false;
}

static bool read_temp(float *t)
{
    esp_err_t err = ESP_FAIL;
    if (s_qmi_ok) {
        err = qmi8658_read_temp(&s_qmi, t);
    } else if (s_tsens) {
        err = temperature_sensor_get_celsius(s_tsens, t);
    }
    // Unsinnige Werte (z. B. Bus gestört) nicht auswerten
    return err == ESP_OK && *t > -40.0f && *t < 125.0f;
}

static void __attribute__((noreturn)) hot_sleep(void)
{
    s_hot_sleep = 1;
    esp_wifi_stop();  // vor dem Tiefschlaf Pflicht; Fehler, wenn WLAN nie lief, ist egal
    esp_sleep_enable_timer_wakeup((uint64_t)CONFIG_TD_TEMP_CHECK_S * 1000000ULL);
    vTaskDelay(pdMS_TO_TICKS(50));  // Log ausgeben lassen
    esp_deep_sleep_start();
}

void thermal_boot_check(void)
{
    bool woke = s_hot_sleep && esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
    s_hot_sleep = 0;
    float t;
    if (!sensor_init() || !read_temp(&t)) {
        return;
    }
    // Nach einem Hitzeschlaf erst unter der Einschalt-Schwelle wieder an (Abstand gegen
    // Flackern), beim normalen Start gilt die Abschalt-Schwelle.
    int limit = woke ? CONFIG_TD_TEMP_RESUME_C : CONFIG_TD_TEMP_OFF_C;
    if (t >= limit) {
        ESP_LOGW(TAG, "%.1f °C (Grenze %d °C): Display bleibt aus, nächste Messung in %d s",
                 t, limit, CONFIG_TD_TEMP_CHECK_S);
        hot_sleep();
    }
    ESP_LOGI(TAG, "%.1f °C%s", t, woke ? ", abgekühlt: Display startet" : "");
}

static void thermal_task(void *arg)
{
    (void)arg;
    uint8_t scale = 100;
    int over = 0;
    unsigned n = 0;
    bool warned = false;
    for (;;) {
        float t;
        if (read_temp(&t)) {
            warned = false;
            if (n++ % LOG_EVERY == 0) {
                ESP_LOGI(TAG, "%.1f °C", t);
            }
            if (t >= CONFIG_TD_TEMP_OFF_C) {
                if (++over >= OFF_SAMPLES) {
                    ESP_LOGW(TAG, "%.1f °C: Display aus, Tiefschlaf bis unter %d °C", t,
                             CONFIG_TD_TEMP_RESUME_C);
                    s_set_scale(0);
                    hot_sleep();
                }
            } else {
                over = 0;
            }
            uint8_t want = scale;
            if (t >= CONFIG_TD_TEMP_DIM_C) {
                want = DIM_PERCENT;
            } else if (t < CONFIG_TD_TEMP_DIM_C - DIM_HYST_C) {
                want = 100;
            }
            if (want != scale) {
                scale = want;
                ESP_LOGW(TAG, "%.1f °C: Helligkeit %s", t, scale < 100 ? "halbiert" : "wieder normal");
                s_set_scale(scale);
            }
        } else if (!warned) {
            warned = true;
            ESP_LOGE(TAG, "Temperatur nicht lesbar");
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

void thermal_start(thermal_scale_fn set_scale)
{
    if (!sensor_init()) {
        return;
    }
    s_set_scale = set_scale;
    xTaskCreate(thermal_task, "thermal", 3072, NULL, 2, NULL);
}

#else  // CONFIG_TD_TEMP_GUARD

void thermal_boot_check(void) {}
void thermal_start(thermal_scale_fn set_scale) { (void)set_scale; }

#endif

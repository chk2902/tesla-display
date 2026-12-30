#include "watch.h"

#include <stdio.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "nvs.h"

#include "crash.h"
#include "ota_pull.h"

static const char *TAG = "watch";

#define TIMEOUT_MS 30000
#define MAX_RESTARTS 3
#define NOTE_MAGIC 0x7D0A0001u
#define NVS_NS "td_watch"
#define NVS_KEY "note"

typedef struct {
    uint32_t count;  // ungeplante und geplante Neustarts seit der letzten Meldung
    char why[64];    // Grund des letzten
} note_t;

// übersteht Neustart und Tiefschlaf, nicht das Abschalten
static RTC_NOINIT_ATTR struct {
    uint32_t magic;
    uint32_t restarts;  // geplante Neustarts seit dem Einschalten
    bool planned;       // der letzte Neustart kam von watch_restart()
    char hint[48];      // geplant: Grund, Watchdog: Name der Task
    note_t note;        // noch nicht im Flash
} s_rtc;

static volatile bool s_saved;  // im Flash liegt ein Grund, der noch nicht gemeldet ist

// ---------- Task-Watchdog ----------

// Bekommt nacheinander Überschrift, "\n - ", Name, " (CPU x)", "\n - ", Name ...
static void on_wdt_text(void *opaque, const char *msg)
{
    int *state = (int *)opaque;
    if (strcmp(msg, "\n - ") == 0) {
        *state = 1;
    } else if (*state == 1) {
        if (s_rtc.hint[0]) {
            strlcat(s_rtc.hint, ", ", sizeof s_rtc.hint);
        }
        strlcat(s_rtc.hint, msg, sizeof s_rtc.hint);
        *state = 0;
    }
}

// Überschreibt die schwache Funktion aus ESP-IDF; läuft im Interrupt, direkt vor dem Neustart
void esp_task_wdt_isr_user_handler(void)
{
    int state = 0;
    s_rtc.hint[0] = '\0';
    esp_task_wdt_print_triggered_tasks(on_wdt_text, &state, NULL);
}

// ---------- Grund merken ----------

static void note_add(const char *what, const char *detail)
{
    s_rtc.note.count++;
    snprintf(s_rtc.note.why, sizeof s_rtc.note.why, "%s%s%s", what, detail[0] ? ": " : "", detail);
    ESP_LOGW(TAG, "letzter Neustart: %s", s_rtc.note.why);
}

void watch_start(void)
{
    esp_reset_reason_t r = esp_reset_reason();
    if (s_rtc.magic != NOTE_MAGIC || r == ESP_RST_POWERON) {
        memset(&s_rtc, 0, sizeof s_rtc);
        s_rtc.magic = NOTE_MAGIC;
    }
    s_rtc.hint[sizeof s_rtc.hint - 1] = '\0';
    s_rtc.note.why[sizeof s_rtc.note.why - 1] = '\0';
    switch (r) {
    case ESP_RST_TASK_WDT:
        note_add("Task hing", s_rtc.hint);
        break;
    case ESP_RST_INT_WDT:
    case ESP_RST_WDT:
        note_add("Hänger (Hardware-Watchdog)", "");
        break;
    case ESP_RST_PANIC:
        note_add("Absturz", "");
        break;
    case ESP_RST_BROWNOUT:
        note_add("Unterspannung", "");
        break;
    default:
        if (r == ESP_RST_SW && s_rtc.planned) {
            note_add("Selbsthilfe", s_rtc.hint);
        }
        break;
    }
    s_rtc.planned = false;
    s_rtc.hint[0] = '\0';
    crash_start(r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT);

    // zur Laufzeit statt in sdkconfig.defaults: dort schlüge der alte Wert im Build-Ordner durch
    const esp_task_wdt_config_t cfg = {
        .timeout_ms = TIMEOUT_MS,
        .idle_core_mask = (1 << CONFIG_FREERTOS_NUMBER_OF_CORES) - 1,
        .trigger_panic = true,
    };
    esp_err_t err = esp_task_wdt_reconfigure(&cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Watchdog: %s", esp_err_to_name(err));
    }
}

void watch_flush(void)
{
    crash_flush();
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    note_t n = {0};
    size_t len = sizeof n;
    if (nvs_get_blob(h, NVS_KEY, &n, &len) != ESP_OK || len != sizeof n) {
        memset(&n, 0, sizeof n);
    }
    bool ok = true;
    if (s_rtc.note.count) {
        n.count += s_rtc.note.count;
        memcpy(n.why, s_rtc.note.why, sizeof n.why);
        ok = nvs_set_blob(h, NVS_KEY, &n, sizeof n) == ESP_OK && nvs_commit(h) == ESP_OK;
        if (ok) {
            memset(&s_rtc.note, 0, sizeof s_rtc.note);
        }
    }
    nvs_close(h);
    s_saved = ok && n.count > 0;
}

void watch_restart(const char *why)
{
    if (s_rtc.restarts >= MAX_RESTARTS) {
        return;
    }
    ESP_LOGE(TAG, "Neustart: %s", why);
    s_rtc.restarts++;
    s_rtc.planned = true;
    strlcpy(s_rtc.hint, why, sizeof s_rtc.hint);
    esp_restart();  // hängt auch das, greift der Task-Watchdog
}

void watch_report(const char *name)
{
    crash_report(name);
    if (!s_saved) {
        return;
    }
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    note_t n = {0};
    size_t len = sizeof n;
    if (nvs_get_blob(h, NVS_KEY, &n, &len) == ESP_OK && len == sizeof n) {
        n.why[sizeof n.why - 1] = '\0';
        if (ota_pull_report(name, "WARNUNG %lu x ungeplant neu gestartet, zuletzt: %s",
                            (unsigned long)n.count, n.why)) {
            nvs_erase_key(h, NVS_KEY);
            nvs_commit(h);
            s_saved = false;
        }
    }
    nvs_close(h);
}

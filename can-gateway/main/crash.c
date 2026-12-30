#include "crash.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_private/panic_internal.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "soc/soc.h"
#include "xtensa_context.h"

#include "ota_pull.h"

static const char *TAG = "crash";

#define MAGIC 0x7D0AC4A5u
#define DEPTH 10
#define NVS_NS "td_watch"
#define NVS_KEY "crash"

typedef struct {
    char fw[9];        // Kennung der abgestürzten Firmware, nicht der meldenden
    uint8_t core;
    uint8_t depth;
    char reason[48];
    char task[16];
    uint32_t vaddr;    // Adresse des Fehlzugriffs
    uint32_t bt[DEPTH];
} crash_t;

// übersteht Neustart und Tiefschlaf, nicht das Abschalten
static RTC_NOINIT_ATTR struct {
    uint32_t armed;    // MAGIC: rec.fw gilt für die laufende Firmware
    uint32_t caught;   // MAGIC: rec stammt von einem Absturz
    crash_t rec;
} s_rtc;

static crash_t s_pending;       // vom letzten Neustart, noch nicht im Flash
static bool s_have;
static volatile bool s_saved;   // im Flash liegt ein Absturz, der noch nicht gemeldet ist

// ---------- im Panic-Handler ----------

// ESP-IDF schaltet den Flash-Cache vorher wieder ein. Trotzdem möglichst wenig voraussetzen:
// eigener Code im IRAM, keine Bibliotheksfunktionen aus dem Flash.
static void IRAM_ATTR copy_text(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    if (src) {
        for (; i < n - 1; i++) {
            char c = ((const volatile char *)src)[i];
            if (!c) {
                break;
            }
            ((volatile char *)dst)[i] = c;
        }
    }
    ((volatile char *)dst)[i] = '\0';
}

static inline bool IRAM_ATTR in_ram(uint32_t a)
{
    return a >= SOC_DRAM_LOW && a < SOC_DRAM_HIGH;
}

// Gründe sind Textkonstanten (Flash) oder liegen im RAM (assert, Stapelüberlauf)
static inline bool IRAM_ATTR readable(uint32_t a)
{
    return in_ram(a) || (a >= SOC_DROM_LOW && a < SOC_DROM_HIGH);
}

void __real_esp_panic_handler(panic_info_t *info);

// Gelinkt mit --wrap=esp_panic_handler: erst festhalten, dann wie gewohnt weiter
void IRAM_ATTR __wrap_esp_panic_handler(panic_info_t *info)
{
    if (s_rtc.armed == MAGIC && s_rtc.caught != MAGIC && info->frame) {
        const XtExcFrame *f = (const XtExcFrame *)info->frame;
        crash_t *r = &s_rtc.rec;
        r->core = (uint8_t)info->core;
        r->vaddr = (uint32_t)f->excvaddr;
        r->bt[0] = (uint32_t)f->pc;
        r->depth = 1;
        r->reason[0] = '\0';
        r->task[0] = '\0';
        s_rtc.caught = MAGIC;  // ab hier brauchbar, auch wenn der Rest selbst scheitert

        // Aufrufkette: unter jedem Stapelzeiger liegen Rücksprung und Zeiger des Aufrufers
        uint32_t next = (uint32_t)f->a0, sp = (uint32_t)f->a1;
        while (r->depth < DEPTH && next && in_ram(sp) && !(sp & 15)) {
            r->bt[r->depth] = ((next & 0x3FFFFFFFu) | 0x40000000u) - 3;
            r->depth++;
            next = *(const volatile uint32_t *)(sp - 16);
            sp = *(const volatile uint32_t *)(sp - 12);
        }
        const char *why = g_panic_abort ? g_panic_abort_details : info->reason;
        if (readable((uint32_t)why)) {
            copy_text(r->reason, why, sizeof r->reason);
        }
        TaskHandle_t t = xTaskGetCurrentTaskHandle();
        if (in_ram((uint32_t)t)) {
            copy_text(r->task, pcTaskGetName(t), sizeof r->task);
        }
    }
    __real_esp_panic_handler(info);
}

// ---------- nach dem Neustart ----------

void crash_start(bool crashed)
{
    if (crashed && s_rtc.armed == MAGIC && s_rtc.caught == MAGIC) {
        s_pending = s_rtc.rec;
        s_pending.fw[sizeof s_pending.fw - 1] = '\0';
        s_pending.reason[sizeof s_pending.reason - 1] = '\0';
        s_pending.task[sizeof s_pending.task - 1] = '\0';
        s_have = s_pending.depth >= 1 && s_pending.depth <= DEPTH;
    }
    memset(&s_rtc, 0, sizeof s_rtc);
    esp_app_get_elf_sha256(s_rtc.rec.fw, sizeof s_rtc.rec.fw);
    s_rtc.armed = MAGIC;
}

void crash_flush(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    if (s_have && nvs_set_blob(h, NVS_KEY, &s_pending, sizeof s_pending) == ESP_OK &&
        nvs_commit(h) == ESP_OK) {
        s_have = false;
    }
    size_t len = 0;
    s_saved = nvs_get_blob(h, NVS_KEY, NULL, &len) == ESP_OK && len == sizeof(crash_t);
    nvs_close(h);
}

void crash_report(const char *name)
{
    if (!s_saved) {
        return;
    }
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    crash_t c;
    size_t len = sizeof c;
    if (nvs_get_blob(h, NVS_KEY, &c, &len) == ESP_OK && len == sizeof c && c.depth <= DEPTH) {
        char bt[DEPTH * 9 + 1] = "";
        for (int i = 0; i < c.depth; i++) {
            snprintf(bt + i * 9, sizeof bt - i * 9, " %08lx", (unsigned long)c.bt[i]);
        }
        ESP_LOGW(TAG, "Absturz in %s:%s", c.task, bt);
        if (ota_pull_report(name, "ABSTURZ %s %s/%u %s %08lx:%s", c.fw, c.task[0] ? c.task : "?",
                            c.core, c.reason[0] ? c.reason : "?", (unsigned long)c.vaddr, bt)) {
            nvs_erase_key(h, NVS_KEY);
            nvs_commit(h);
            s_saved = false;
        }
    }
    nvs_close(h);
}

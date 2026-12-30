#include "driver_page.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "fahrer";

#define NVS_NS        "fahrer"
#define NVS_KEY       "seiten"
#define STORE_VERSION 1
#define DRIVERS       8       // der am längsten nicht benutzte fällt heraus
#define SAVE_DELAY_MS 1000    // mehrere Tastendrücke zusammenfassen (Flash schonen)

typedef struct {
    uint16_t id;
    uint8_t page;
    uint8_t reserved;
} entry_t;

typedef struct {
    uint8_t version;
    uint8_t last;             // zuletzt gezeigte Seite
    uint8_t count;
    uint8_t reserved;
    entry_t e[DRIVERS];       // zuletzt benutzter Fahrer zuerst
} store_t;

static store_t s_store = {.version = STORE_VERSION};
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static TaskHandle_t s_task;
static uint16_t s_driver;     // 0: noch keiner erkannt
static bool s_touched;        // Taste gedrückt, bevor der Fahrer bekannt war

// Eigene Task: Das Schreiben ins Flash soll die Oberfläche nicht aufhalten
static void save_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(SAVE_DELAY_MS));
        store_t copy;
        taskENTER_CRITICAL(&s_lock);
        copy = s_store;
        taskEXIT_CRITICAL(&s_lock);
        nvs_handle_t h;
        esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
        if (err == ESP_OK) {
            err = nvs_set_blob(h, NVS_KEY, &copy, sizeof copy);
            if (err == ESP_OK) {
                err = nvs_commit(h);
            }
            nvs_close(h);
        }
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Seite nicht gespeichert: %s", esp_err_to_name(err));
        }
    }
}

static void save(void)
{
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
}

void driver_page_init(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        store_t in;
        size_t len = sizeof in;
        if (nvs_get_blob(h, NVS_KEY, &in, &len) == ESP_OK && len == sizeof in &&
            in.version == STORE_VERSION && in.count <= DRIVERS) {
            s_store = in;
        }
        nvs_close(h);
    }
    ESP_LOGI(TAG, "%u Fahrer gespeichert", s_store.count);
    xTaskCreate(save_task, "fahrer", 3072, NULL, 2, &s_task);
}

int driver_page_last(int page_count)
{
    return s_store.last < page_count ? s_store.last : 0;
}

static int find(uint16_t id)
{
    for (int i = 0; i < s_store.count; i++) {
        if (s_store.e[i].id == id) {
            return i;
        }
    }
    return -1;
}

// Fahrer mit seiner Seite nach vorn stellen (neu, falls unbekannt)
static void put(uint16_t id, int page)
{
    int i = find(id);
    taskENTER_CRITICAL(&s_lock);
    if (i < 0) {
        if (s_store.count < DRIVERS) {
            s_store.count++;
        }
        i = s_store.count - 1;
    }
    memmove(&s_store.e[1], &s_store.e[0], (size_t)i * sizeof(entry_t));
    s_store.e[0] = (entry_t){.id = id, .page = (uint8_t)page};
    s_store.last = (uint8_t)page;
    taskEXIT_CRITICAL(&s_lock);
}

void driver_page_chosen(uint16_t driver_id, int page)
{
    if (driver_id) {
        // Wer drückt, ist der jetzt gemeldete Fahrer, auch wenn er in Fahrt noch nicht übernommen ist
        s_driver = driver_id;
    }
    if (s_driver) {
        put(s_driver, page);
    } else {
        s_touched = true;
        s_store.last = (uint8_t)page;
    }
    save();
}

int driver_page_update(uint16_t driver_id, bool parked, int cur, int page_count)
{
    if (driver_id == 0 || driver_id == s_driver || !parked) {
        return cur;
    }
    bool chosen = !s_driver && s_touched;  // schon gewählt, nur der Fahrer fehlte noch
    s_driver = driver_id;
    int i = find(driver_id);
    int page = chosen ? cur : i >= 0 ? s_store.e[i].page : 0;
    if (page >= page_count) {
        page = 0;
    }
    put(driver_id, page);
    save();
    ESP_LOGI(TAG, "Fahrer erkannt, Seite %d", page + 1);
    return page;
}

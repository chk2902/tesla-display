#include "ota_server.h"

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "sdkconfig.h"

#include "car_state.h"
#include "ota_progress.h"
#include "ota_pull.h"

static const char *TAG = "ota";

#define CHUNK 4096

static volatile bool s_updating;
static bool s_started;
static const char *s_name;
static ota_info_fn s_extra;

// Kennzeichen für tools/ota.py: Eine Firmware ohne Passwort (sdkconfig.local fehlte beim Bauen)
// käme nach einem Update über WLAN nie wieder ins WLAN; das Skript lädt nur "td-ota=1" hoch.
#define OTA_ON (sizeof(CONFIG_TD_OTA_PASSWORD) > 8)
static const char s_marker[] = {'t', 'd', '-', 'o', 't', 'a', '=', OTA_ON ? '1' : '0', '\0'};

bool ota_server_enabled(void)
{
    // über das Kennzeichen gelesen, damit der Linker es nicht verwirft
    return ((volatile const char *)s_marker)[7] == '1';
}

// Fahrt erkannt: Gang R/N/D bei frischen Daten. Ohne Daten (Auto still) ist Update erlaubt.
bool ota_server_driving(void)
{
    car_state_t s;
    car_state_get(&s);
    return s.gear > 1 && s.last_data_us > 0 && esp_timer_get_time() - s.last_data_us < 3000000;
}

static esp_err_t send_text(httpd_req_t *req, const char *status, const char *text)
{
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "text/plain; charset=utf-8");
    return httpd_resp_sendstr(req, text);
}

// GET /: eine Zeile für das Upload-Skript
static esp_err_t get_info(httpd_req_t *req)
{
    const esp_app_desc_t *d = esp_app_get_description();
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_ota_img_states_t st = ESP_OTA_IMG_UNDEFINED;
    esp_ota_get_state_partition(run, &st);
    char sha[9];
    esp_app_get_elf_sha256(sha, sizeof sha);  // eindeutig je Build, anders als Datum/Uhrzeit
    char buf[320];
    int n = snprintf(buf, sizeof buf, "tesla-display %s %s, Kennung %s, Partition %s%s%s",
                     s_name, d->version, sha, run->label,
                     st == ESP_OTA_IMG_PENDING_VERIFY ? ", Probestart" : "",
                     ota_server_driving() ? ", FAHRT (kein Update)" : "");
    if (s_extra && n > 0 && n < (int)sizeof buf - 2) {
        // "GET /?anzeigen": der Laptop sucht die Displays
        char q[16] = "";
        bool displays = httpd_req_get_url_query_str(req, q, sizeof q) == ESP_OK &&
                        strcmp(q, "anzeigen") == 0;
        s_extra(buf + n, sizeof buf - n - 1, displays);
    }
    strlcat(buf, "\n", sizeof buf);
    return send_text(req, "200 OK", buf);
}

static void restart_task(void *arg)
{
    vTaskDelay(pdMS_TO_TICKS(500));  // Antwort noch rausschicken
    esp_restart();
}

// POST /update: Rohdaten der .bin im Body
static esp_err_t post_update(httpd_req_t *req)
{
    if (ota_server_driving()) {
        return send_text(req, "409 Conflict", "Fahrt erkannt (Gang nicht P): kein Update\n");
    }
    if (s_updating || ota_pull_busy()) {
        return send_text(req, "409 Conflict", "Update läuft schon\n");
    }
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part || req->content_len == 0 || req->content_len > part->size) {
        return send_text(req, "400 Bad Request", "keine passende Firmware oder keine OTA-Partition\n");
    }
    s_updating = true;
    ota_progress_set(OTA_PH_LOADING, 0);
    ESP_LOGI(TAG, "Update: %u Byte nach %s", (unsigned)req->content_len, part->label);

    esp_ota_handle_t h;
    esp_err_t err = esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &h);
    if (err != ESP_OK) {
        s_updating = false;
        ota_progress_set(OTA_PH_FAILED, 0);
        return send_text(req, "500 Internal Server Error", "esp_ota_begin fehlgeschlagen\n");
    }
    static char buf[CHUNK];
    size_t left = req->content_len;
    int timeouts = 0;
    while (left > 0) {
        int n = httpd_req_recv(req, buf, left < CHUNK ? left : CHUNK);
        if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeouts < 5) {
            continue;
        }
        if (n <= 0) {
            err = ESP_FAIL;
            break;
        }
        timeouts = 0;
        err = esp_ota_write(h, buf, n);
        if (err != ESP_OK) {
            break;
        }
        left -= n;
        ota_progress_set(OTA_PH_LOADING, (int)((req->content_len - left) * 100 / req->content_len));
    }
    if (err != ESP_OK) {
        esp_ota_abort(h);
        s_updating = false;
        ota_progress_set(OTA_PH_FAILED, 0);
        ESP_LOGE(TAG, "Update abgebrochen: %s", esp_err_to_name(err));
        return send_text(req, "500 Internal Server Error", "Übertragung abgebrochen\n");
    }
    err = esp_ota_end(h);  // prüft Kopf und Prüfsumme
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(part);
    }
    if (err != ESP_OK) {
        s_updating = false;
        ota_progress_set(OTA_PH_FAILED, 0);
        ESP_LOGE(TAG, "Firmware ungültig: %s", esp_err_to_name(err));
        return send_text(req, "400 Bad Request", "Firmware ungültig, nichts geändert\n");
    }
    ota_pull_forget();  // nicht aus dem Internet: bestätigt wird wie bisher
    ota_progress_set(OTA_PH_RESTART, 100);
    ESP_LOGI(TAG, "Update fertig, Neustart");
    send_text(req, "200 OK", "ok, Neustart\n");
    xTaskCreate(restart_task, "ota_restart", 2048, NULL, 5, NULL);
    return ESP_OK;
}

bool ota_server_start(const char *name, ota_info_fn extra)
{
    s_name = name;
    s_extra = extra;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.recv_wait_timeout = 10;
    cfg.stack_size = 6144;
    httpd_handle_t srv = NULL;
    if (httpd_start(&srv, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "HTTP-Server startet nicht");
        return false;
    }
    const httpd_uri_t info = {.uri = "/", .method = HTTP_GET, .handler = get_info};
    const httpd_uri_t upd = {.uri = "/update", .method = HTTP_POST, .handler = post_update};
    httpd_register_uri_handler(srv, &info);
    httpd_register_uri_handler(srv, &upd);
    s_started = true;
    return true;
}

bool ota_server_updating(void)
{
    return s_updating;
}

bool ota_server_pending(void)
{
    esp_ota_img_states_t st;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK &&
           st == ESP_OTA_IMG_PENDING_VERIFY;
}

void ota_server_confirm(void)
{
    const esp_partition_t *run = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        if (!s_started && ota_server_enabled()) {
            return;
        }
        esp_ota_mark_app_valid_cancel_rollback();
        ESP_LOGI(TAG, "neue Firmware bestätigt (%s)", run->label);
    }
}

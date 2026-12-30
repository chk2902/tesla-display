#include "ota_pull.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_attr.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/md.h"
#include "mbedtls/sha256.h"
#include "nvs.h"
#include "sdkconfig.h"

#include "ota_progress.h"
#include "ota_server.h"

static const char *TAG = "ota_pull";

#define MANIFEST_MAX 4096
#define URL_MAX 512
#define VIA_PULL_MAGIC 0x7D0A7D0Au
#define NVS_NS "td_ota"
#define NVS_URL "url"

// übersteht esp_restart() und Tiefschlaf, nicht das Abschalten
static RTC_NOINIT_ATTR uint32_t s_via_pull;
static RTC_NOINIT_ATTR uint32_t s_last_channel;  // 0x5A00 | Kanal

static volatile bool s_busy;

bool ota_pull_configured(void)
{
    return ota_server_enabled() && CONFIG_TD_HOTSPOT_SSID[0] && CONFIG_TD_UPDATE_URL[0];
}

bool ota_pull_busy(void)
{
    return s_busy;
}

uint8_t ota_pull_last_channel(void)
{
    uint8_t ch = s_last_channel & 0xFF;
    return (s_last_channel & 0xFF00) == 0x5A00 && ch >= 1 && ch <= 13 ? ch : 0;
}

void ota_pull_set_last_channel(uint8_t ch)
{
    s_last_channel = 0x5A00 | ch;
}

bool ota_pull_came_via_pull(void)
{
    return s_via_pull == VIA_PULL_MAGIC && ota_server_pending();
}

static void own_id(char out[9])
{
    esp_app_get_elf_sha256(out, 9);  // dieselben 8 Zeichen wie in der Infozeile
}

// ---------- HTTP ----------

typedef struct {
    char *buf;  // Inhaltsliste
    size_t cap;
    size_t len;
    bool to_ota;  // Firmware: in die OTA-Partition statt in buf
    size_t expect;  // erwartete Länge, für die Anzeige
    esp_ota_handle_t ota;
    mbedtls_sha256_context sha;
    esp_err_t err;
} dl_t;

static esp_err_t on_http(esp_http_client_event_t *e)
{
    dl_t *d = e->user_data;
    // Weiterleitungen (Dropbox: 302) haben selbst einen Rumpf: nur 200 zählt
    if (!d || e->event_id != HTTP_EVENT_ON_DATA || d->err != ESP_OK ||
        esp_http_client_get_status_code(e->client) != 200) {
        return ESP_OK;
    }
    if (d->to_ota) {
        mbedtls_sha256_update(&d->sha, e->data, e->data_len);
        d->err = esp_ota_write(d->ota, e->data, e->data_len);
        if (d->expect) {
            ota_progress_set(OTA_PH_LOADING, (int)((d->len + e->data_len) * 100 / d->expect));
        }
    } else if (d->len + e->data_len < d->cap) {
        memcpy(d->buf + d->len, e->data, e->data_len);
        d->buf[d->len + e->data_len] = '\0';
    } else {
        d->err = ESP_ERR_INVALID_SIZE;
    }
    d->len += e->data_len;
    return ESP_OK;
}

static esp_err_t http_get(const char *url, dl_t *d)
{
    esp_http_client_config_t c = {
        .url = url,
        .event_handler = on_http,
        .user_data = d,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 20000,
        .buffer_size = 4096,      // Dropbox schickt lange Kopfzeilen
        .buffer_size_tx = 2048,   // und lange Weiterleitungsadressen
        .max_redirection_count = 5,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t err = esp_http_client_perform(h);
    int status = esp_http_client_get_status_code(h);
    esp_http_client_cleanup(h);
    if (err == ESP_OK && status != 200) {
        ESP_LOGW(TAG, "%s: HTTP %d", url, status);
        err = ESP_ERR_INVALID_RESPONSE;
    }
    return err != ESP_OK ? err : d->err;
}

bool ota_pull_report(const char *name, const char *fmt, ...)
{
    char msg[200];
    int n = snprintf(msg, sizeof msg, "%s: ", name);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg + n, sizeof msg - n, fmt, ap);
    va_end(ap);
    ESP_LOGI(TAG, "%s", msg);
    if (!CONFIG_TD_NTFY_TOPIC[0]) {
        return false;
    }
    esp_http_client_config_t c = {
        .url = "https://ntfy.sh/" CONFIG_TD_NTFY_TOPIC,
        .method = HTTP_METHOD_POST,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 10000,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) {
        return false;
    }
    esp_http_client_set_header(h, "Content-Type", "text/plain; charset=utf-8");
    esp_http_client_set_post_field(h, msg, strlen(msg));
    bool ok = esp_http_client_perform(h) == ESP_OK && esp_http_client_get_status_code(h) == 200;
    if (!ok) {
        ESP_LOGW(TAG, "Rückmeldung an ntfy.sh nicht gesendet");
    }
    esp_http_client_cleanup(h);
    return ok;
}

// ---------- Inhaltsliste ----------

static void manifest_url(char *out, size_t n)
{
    strlcpy(out, CONFIG_TD_UPDATE_URL, n);
    nvs_handle_t nh;
    if (nvs_open(NVS_NS, NVS_READONLY, &nh) == ESP_OK) {
        size_t len = n;
        if (nvs_get_str(nh, NVS_URL, out, &len) != ESP_OK) {
            strlcpy(out, CONFIG_TD_UPDATE_URL, n);
        }
        nvs_close(nh);
    }
}

static void save_url(const char *url)
{
    nvs_handle_t nh;
    if (nvs_open(NVS_NS, NVS_READWRITE, &nh) == ESP_OK) {
        nvs_set_str(nh, NVS_URL, url);
        nvs_commit(nh);
        nvs_close(nh);
    }
}

static int hexval(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static bool parse_hex(const char *s, uint8_t *out, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        int hi = hexval(s[2 * i]), lo = hexval(s[2 * i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        out[i] = (uint8_t)(hi << 4 | lo);
    }
    return true;
}

// Prüft die Unterschrift; gibt das Ende des unterschriebenen Teils zurück, sonst NULL
static const char *verify(const char *buf)
{
    const char *sig = strstr(buf, "\nsig ");
    if (!sig || strncmp(buf, "td-manifest 1\n", 14) != 0) {
        return NULL;
    }
    size_t signed_len = (size_t)(sig - buf) + 1;
    uint8_t want[32], got[32];
    if (!parse_hex(sig + 5, want, sizeof want)) {
        return NULL;
    }
    const char *key = CONFIG_TD_OTA_PASSWORD;
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t *)key,
                        strlen(key), (const uint8_t *)buf, signed_len, got) != 0) {
        return NULL;
    }
    uint8_t diff = 0;
    for (int i = 0; i < 32; i++) {
        diff |= want[i] ^ got[i];
    }
    return diff == 0 ? buf + signed_len : NULL;
}

typedef struct {
    char id[9];
    unsigned size;
    uint8_t sha[32];
    char url[URL_MAX];
} entry_t;

// Sucht "ziel <name> ..." und "umzug ..." im unterschriebenen Teil
static bool find_entry(const char *buf, const char *end, const char *name, entry_t *e,
                       char *move, size_t move_n)
{
    bool found = false;
    move[0] = '\0';
    char line[URL_MAX + 160];
    for (const char *p = buf; p < end;) {
        const char *nl = memchr(p, '\n', end - p);
        size_t len = nl ? (size_t)(nl - p) : (size_t)(end - p);
        if (len < sizeof line) {
            memcpy(line, p, len);
            line[len] = '\0';
            char n[32], id[16], sha[72], url[URL_MAX];
            unsigned size;
            if (sscanf(line, "ziel %31s %15s %u %71s %511s", n, id, &size, sha, url) == 5 &&
                strcmp(n, name) == 0 && strlen(id) == 8 && strlen(sha) == 64 &&
                parse_hex(sha, e->sha, 32)) {
                strlcpy(e->id, id, sizeof e->id);
                e->size = size;
                strlcpy(e->url, url, sizeof e->url);
                found = true;
            } else if (sscanf(line, "umzug %511s", url) == 1 && strncmp(url, "https://", 8) == 0) {
                strlcpy(move, url, move_n);
            }
        }
        p += len + 1;
    }
    return found;
}

// ---------- Firmware ----------

static esp_err_t install(const char *name, const entry_t *e)
{
    const esp_partition_t *part = esp_ota_get_next_update_partition(NULL);
    if (!part || e->size == 0 || e->size > part->size) {
        ota_pull_report(name, "Fehler: Firmware zu groß oder keine OTA-Partition");
        return ESP_ERR_INVALID_SIZE;
    }
    dl_t d = {.to_ota = true, .expect = e->size};
    esp_err_t err = esp_ota_begin(part, OTA_WITH_SEQUENTIAL_WRITES, &d.ota);
    if (err != ESP_OK) {
        ota_pull_report(name, "Fehler: esp_ota_begin %s", esp_err_to_name(err));
        return err;
    }
    ota_pull_report(name, "lade Kennung %s (%u KB)", e->id, e->size / 1024);
    ota_progress_set(OTA_PH_LOADING, 0);
    mbedtls_sha256_init(&d.sha);
    mbedtls_sha256_starts(&d.sha, 0);
    err = http_get(e->url, &d);
    uint8_t sha[32];
    mbedtls_sha256_finish(&d.sha, sha);
    mbedtls_sha256_free(&d.sha);
    if (err == ESP_OK && d.len != e->size) {
        err = ESP_ERR_INVALID_SIZE;
    }
    if (err == ESP_OK && memcmp(sha, e->sha, 32) != 0) {
        err = ESP_ERR_INVALID_CRC;
    }
    if (err != ESP_OK) {
        esp_ota_abort(d.ota);
        ota_progress_set(OTA_PH_FAILED, 0);
        ota_pull_report(name, "Fehler beim Laden (%s, %u von %u Byte), alte Firmware bleibt",
                        esp_err_to_name(err), (unsigned)d.len, e->size);
        return err;
    }
    err = esp_ota_end(d.ota);  // prüft Kopf und Prüfsumme des Abbilds
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(part);
    }
    if (err != ESP_OK) {
        ota_progress_set(OTA_PH_FAILED, 0);
        ota_pull_report(name, "Fehler: Firmware ungültig (%s), alte bleibt", esp_err_to_name(err));
        return err;
    }
    ota_progress_set(OTA_PH_RESTART, 100);
    ota_pull_report(name, "installiert, starte neu (Reserve: Stack %u Byte, Heap min. %u KB)",
                    (unsigned)uxTaskGetStackHighWaterMark(NULL),
                    (unsigned)(esp_get_minimum_free_heap_size() / 1024));
    s_via_pull = VIA_PULL_MAGIC;
    vTaskDelay(pdMS_TO_TICKS(300));
    esp_restart();
    return ESP_OK;
}

esp_err_t ota_pull_check(const char *name, bool announce)
{
    if (!ota_pull_configured() || s_busy || ota_server_updating()) {
        return ESP_ERR_INVALID_STATE;
    }
    s_busy = true;
    char *buf = malloc(MANIFEST_MAX);
    char *url = malloc(URL_MAX);
    entry_t *e = malloc(sizeof *e);
    char *move = malloc(URL_MAX);
    esp_err_t err = ESP_ERR_NO_MEM;
    if (!buf || !url || !e || !move) {
        goto out;
    }
    manifest_url(url, URL_MAX);
    dl_t d = {.buf = buf, .cap = MANIFEST_MAX};
    buf[0] = '\0';
    err = http_get(url, &d);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Inhaltsliste nicht geladen: %s", esp_err_to_name(err));
        goto out;  // ohne Verbindung keine Rückmeldung möglich
    }
    const char *end = verify(buf);
    if (!end) {
        ota_pull_report(name, "Fehler: Inhaltsliste nicht gültig unterschrieben");
        err = ESP_ERR_INVALID_CRC;
        goto out;
    }
    char own[9];
    own_id(own);
    bool found = find_entry(buf, end, name, e, move, URL_MAX);
    if (move[0] && strcmp(move, url) != 0) {
        save_url(move);
        ota_pull_report(name, "Inhaltsliste zieht um, künftig %s", move);
    }
    if (!found) {
        if (announce) {
            ota_pull_report(name, "erreichbar, Kennung %s, nicht in der Liste", own);
        }
        err = ESP_OK;
    } else if (strcmp(e->id, own) == 0) {
        if (announce) {
            ota_pull_report(name, "erreichbar, Kennung %s, aktuell", own);
        }
        err = ESP_OK;
    } else if (ota_server_driving()) {
        if (announce) {
            ota_pull_report(name, "neue Firmware %s wartet, Auto fährt", e->id);
        }
        err = ESP_OK;
    } else {
        err = install(name, e);  // startet bei Erfolg neu
    }
out:
    free(buf);
    free(url);
    free(e);
    free(move);
    s_busy = false;
    return err;
}

void ota_pull_forget(void)
{
    s_via_pull = 0;
}

void ota_pull_confirmed(const char *name)
{
    if (s_via_pull != VIA_PULL_MAGIC) {
        return;
    }
    s_via_pull = 0;
    char own[9];
    own_id(own);
    ota_pull_report(name, "läuft, Kennung %s, bestätigt", own);
}

#include "panda_link.h"

#include <string.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdkconfig.h"

#include "can_decode.h"
#include "car_state.h"
#include "espnow_link.h"
#include "net.h"

static const char *TAG = "panda";

// Zeiten aus der wattline-Implementierung (docs/commander-panda.md)
#define HELLO_EVERY_US      (1000 * 1000)
#define QUIET_RESUB_US      (3000 * 1000)   // 3 s ohne Frames: Filter neu senden
#define LINK_LOST_US        (8000 * 1000)   // 8 s ohne Frames: Socket neu
#define ACK_RESUB_MIN_US    (2000 * 1000)
#define FLOOD_RESUB_MIN_US  (5000 * 1000)
#define FLOOD_FOREIGN_MAX   100             // fremde Frames je Sekunde, ab denen der Filter fehlt

typedef struct {
    int sock;
    struct sockaddr_in dest;
    int64_t started_us;
    int64_t last_can_us;      // letzter gewollter CAN-Frame, 0 = noch keiner
    int64_t last_hello_us;
    int64_t last_sub_us;
    int64_t last_flood_us;
    int64_t sec_start_us;
    uint32_t frames_sec;
    uint32_t foreign_sec;
    uint32_t acks;
} panda_t;

static void send_bytes(panda_t *p, const uint8_t *b, size_t n)
{
    int r = sendto(p->sock, b, n, 0, (struct sockaddr *)&p->dest, sizeof(p->dest));
    if (r < 0) {
        ESP_LOGD(TAG, "sendto: errno %d", errno);
    }
}

static void send_hello(panda_t *p)
{
    static const uint8_t hello[] = {0x65, 0x68, 0x6C, 0x6C, 0x6F};  // "ehllo", wörtlich
    send_bytes(p, hello, sizeof(hello));
    p->last_hello_us = esp_timer_get_time();
}

static void subscribe(panda_t *p)
{
    static const uint8_t clear = 0x18;
    send_bytes(p, &clear, 1);
    uint8_t pkt[1 + 3 * 42];
    size_t n = 0;
    pkt[n++] = 0x0F;
    for (size_t i = 0; i < can_decode_id_count; i++) {
        if (n + 3 > sizeof(pkt)) {
            send_bytes(p, pkt, n);
            n = 0;
            pkt[n++] = 0x0F;
        }
        pkt[n++] = 0xFF;  // jeder Bus
        pkt[n++] = (uint8_t)(can_decode_ids[i] >> 8);
        pkt[n++] = (uint8_t)(can_decode_ids[i] & 0xFF);
    }
    if (n > 1) {
        send_bytes(p, pkt, n);
    }
    p->last_sub_us = esp_timer_get_time();
    ESP_LOGI(TAG, "Filter gesendet (%u IDs)", (unsigned)can_decode_id_count);
}

typedef struct {
    uint16_t id;
    uint8_t bus;
    uint8_t len;
    const uint8_t *data;
    int64_t now;
    bool changed;
} frame_ctx_t;

static void apply_frame(car_state_t *s, void *ctx)
{
    frame_ctx_t *f = (frame_ctx_t *)ctx;
    f->changed = can_decode_frame(f->id, f->bus, f->data, f->len, s, f->now);
    s->last_data_us = f->now;
    s->link = LINK_LIVE;
}

static void set_link(car_state_t *s, void *ctx)
{
    s->link = *(link_state_t *)ctx;
}

static void set_rate(car_state_t *s, void *ctx)
{
    s->frames_per_s = *(uint32_t *)ctx;
}

static void handle_packet(panda_t *p, const uint8_t *buf, int n)
{
    if (n <= 0 || (n % 16) != 0) {
        return;
    }
    int64_t now = esp_timer_get_time();
    bool any_changed = false;
    for (int o = 0; o + 16 <= n; o += 16) {
        uint32_t w0, w1;
        memcpy(&w0, buf + o, 4);       // little-endian, wie der Chip
        memcpy(&w1, buf + o + 4, 4);
        uint16_t id = (uint16_t)(w0 >> 21);
        uint8_t len = (uint8_t)(w1 & 0x0F);
        uint32_t bus = w1 >> 4;
        if (id == 0) {
            continue;
        }
        if (bus == 15 && id == 6) {
            // ACK des Commanders: er will die ID-Liste. Nicht, solange Frames fließen.
            p->acks++;
            bool streaming = p->last_can_us && (now - p->last_can_us) < ACK_RESUB_MIN_US;
            if (!streaming && (now - p->last_sub_us) >= ACK_RESUB_MIN_US) {
                subscribe(p);
            }
            continue;
        }
        if (len < 1 || len > 8) {
            continue;
        }
        if (!can_decode_wanted(id)) {
            p->foreign_sec++;
            continue;
        }
        p->frames_sec++;
        p->last_can_us = now;
        frame_ctx_t f = {.id = id, .bus = (uint8_t)bus, .len = len, .data = buf + o + 8, .now = now};
        car_state_update(apply_frame, &f);
        any_changed |= f.changed;
    }
    if (any_changed) {
        espnow_link_notify();
    }
}

static void once_per_second(panda_t *p, int64_t now)
{
    if (now - p->sec_start_us < 1000000) {
        return;
    }
    uint32_t rate = p->frames_sec;
    car_state_update(set_rate, &rate);
    if (p->foreign_sec > FLOOD_FOREIGN_MAX && (now - p->last_flood_us) >= FLOOD_RESUB_MIN_US) {
        ESP_LOGW(TAG, "%u fremde Frames/s: Filter hat nicht gegriffen, neu senden", (unsigned)p->foreign_sec);
        p->last_flood_us = now;
        subscribe(p);
    }
    ESP_LOGD(TAG, "Frames/s %u, fremd %u, ACKs %u", (unsigned)p->frames_sec, (unsigned)p->foreign_sec,
             (unsigned)p->acks);
    p->frames_sec = 0;
    p->foreign_sec = 0;
    p->sec_start_us = now;
}

static void panda_task(void *arg)
{
    static uint8_t buf[1536];
    panda_t p;

    for (;;) {
        link_state_t ls = LINK_NONE;
        car_state_update(set_link, &ls);
        while (!net_is_connected()) {
            vTaskDelay(pdMS_TO_TICKS(250));
        }
        ls = LINK_IDLE;
        car_state_update(set_link, &ls);

        memset(&p, 0, sizeof(p));
        p.sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (p.sock < 0) {
            ESP_LOGE(TAG, "socket: errno %d", errno);
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        struct timeval tv = {.tv_sec = 0, .tv_usec = 100 * 1000};
        setsockopt(p.sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
        p.dest.sin_family = AF_INET;
        p.dest.sin_port = htons(CONFIG_TD_PANDA_PORT);
        p.dest.sin_addr.s_addr = inet_addr(CONFIG_TD_PANDA_IP);
        p.started_us = p.sec_start_us = esp_timer_get_time();

        ESP_LOGI(TAG, "Hallo an %s:%d", CONFIG_TD_PANDA_IP, CONFIG_TD_PANDA_PORT);
        send_hello(&p);
        subscribe(&p);  // schadet nicht; das ACK löst es sonst aus

        for (;;) {
            int n = recv(p.sock, buf, sizeof(buf), 0);
            int64_t now = esp_timer_get_time();
            if (n > 0) {
                handle_packet(&p, buf, n);
            }
            if (!net_is_connected()) {
                ESP_LOGW(TAG, "WLAN weg");
                break;
            }
            if (now - p.last_hello_us >= HELLO_EVERY_US) {
                send_hello(&p);
                int64_t base = p.last_can_us ? p.last_can_us : p.started_us;
                if (now - base >= LINK_LOST_US) {
                    ESP_LOGW(TAG, "%s", p.last_can_us ? "Datenstrom verloren, neu verbinden"
                                                      : "keine CAN-Daten (Auto schläft?), neu verbinden");
                    break;
                }
                if (p.last_can_us && now - p.last_can_us >= QUIET_RESUB_US) {
                    ESP_LOGW(TAG, "seit 3 s still, Filter neu");
                    subscribe(&p);
                }
                if (!p.last_can_us || now - p.last_can_us >= 2000000) {
                    ls = LINK_IDLE;
                    car_state_update(set_link, &ls);
                }
            }
            once_per_second(&p, now);
        }
        close(p.sock);
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void panda_link_start(void)
{
    net_connect_commander();
    xTaskCreate(panda_task, "panda", 4096, NULL, 6, NULL);
}

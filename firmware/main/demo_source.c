#include "demo_source.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

#include "car_state.h"
#include "demo_model.h"
#include "espnow_link.h"

typedef struct {
    float t;  // Sekunden seit Start
} demo_ctx_t;

static void demo_step(car_state_t *s, void *ctx)
{
    float t = ((demo_ctx_t *)ctx)->t;
    int64_t now = esp_timer_get_time();
    demo_model_step(s, t);
    s->unix_time_rx_us = now;
    s->last_data_us = now;
    s->link = LINK_DEMO;
}

static void demo_task(void *arg)
{
    int64_t start = esp_timer_get_time();
    for (;;) {
        demo_ctx_t ctx = {.t = (float)(esp_timer_get_time() - start) / 1e6f};
        car_state_update(demo_step, &ctx);
        espnow_link_notify();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void demo_source_start(void)
{
    xTaskCreate(demo_task, "demo", 3072, NULL, 4, NULL);
}

#include "car_state.h"

#include <string.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"

static car_state_t s_state;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

void car_state_init(void)
{
    taskENTER_CRITICAL(&s_lock);
    memset(&s_state, 0, sizeof(s_state));
    s_state.speed = -1;
    s_state.speed_kph = true;
    s_state.gear = -1;
    s_state.soc = -1;
    s_state.speed_limit = -1;
    s_state.nav_minutes = -1;
    s_state.energy_dest_10wh = INT16_MIN;
    s_state.power_w = INT32_MIN;
    s_state.drive_max_kw = -1;
    s_state.regen_max_kw = -1;
    s_state.bsd_left = BSD_UNKNOWN;
    s_state.bsd_right = BSD_UNKNOWN;
    s_state.hands_on = 15;
    s_state.das_speed_limit = -1;
    s_state.ap_state = 15;
    s_state.cruise_state = 0xFF;
    s_state.acc_set_kph = -1;
    s_state.ui_brightness = -1;
    s_state.sun_up = -1;
    s_state.motor_temp_c = INT16_MIN;
    s_state.inverter_temp_c = INT16_MIN;
    s_state.batt_tmin_c = INT16_MIN;
    s_state.batt_tmax_c = INT16_MIN;
    s_state.charger_temp_c = INT16_MIN;
    s_state.coolant_bat_c = INT16_MIN;
    s_state.link = LINK_NONE;
    taskEXIT_CRITICAL(&s_lock);
}

void car_state_get(car_state_t *out)
{
    taskENTER_CRITICAL(&s_lock);
    *out = s_state;
    taskEXIT_CRITICAL(&s_lock);
}

void car_state_update(car_state_fn fn, void *ctx)
{
    taskENTER_CRITICAL(&s_lock);
    fn(&s_state, ctx);
    taskEXIT_CRITICAL(&s_lock);
}

uint32_t car_state_now_utc(const car_state_t *s)
{
    if (s->unix_time == 0) {
        return 0;
    }
    int64_t age_us = esp_timer_get_time() - s->unix_time_rx_us;
    if (age_us < 0) {
        age_us = 0;
    }
    return s->unix_time + (uint32_t)(age_us / 1000000);
}

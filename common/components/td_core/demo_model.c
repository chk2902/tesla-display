#include "demo_model.h"

#include <math.h>

// 27.11.2026 08:00 UTC als Startzeit, danach läuft die Uhr mit
#define DEMO_START_UTC 1795766400u

void demo_model_step(car_state_t *s, float t)
{
    // Je Minute: 4 s P, 5 s rückwärts (0..8..0 km/h), dann vorwärts 0..199..0 km/h
    float m = fmodf(t, 60.0f);
    float kmh;  // ungerundet, für die Leistung
    if (m < 4.0f) {
        s->gear = 1;
        kmh = 0.0f;
    } else if (m < 9.0f) {
        s->gear = 2;
        kmh = 8.0f * sinf((m - 4.0f) * (float)M_PI / 5.0f);
    } else {
        s->gear = 4;
        kmh = 99.5f - 99.5f * cosf((m - 9.0f) * 2.0f * (float)M_PI / 51.0f);
    }
    s->speed = (int16_t)(kmh + 0.5f);
    s->speed_kph = true;
    s->soc = 72;

    // Leistung aus der Demo-Geschwindigkeit: Masse, Rollwiderstand, Luft, Wirkungsgrad. Aus der
    // ungerundeten Geschwindigkeit, sonst springt die Beschleunigung mit jedem km/h-Schritt.
    // Grenzen: Antrieb 208 kW, Reku pendelt in 2 min zwischen warm (75 kW) und kalt (5 kW).
    static float v_prev, t_prev;
    float v = kmh / 3.6f;
    float dt = t - t_prev;
    float a = dt > 0.01f ? (v - v_prev) / dt : 0.0f;
    v_prev = v;
    t_prev = t;
    float f = 1850.0f * a + 180.0f + 0.30f * v * v;       // N
    float p_kw = f * v / 1000.0f;
    p_kw = p_kw >= 0 ? p_kw / 0.9f + 0.4f : p_kw * 0.7f;  // Verluste, Bordnetz
    float cold = 0.5f - 0.5f * cosf(t * 2.0f * (float)M_PI / 120.0f);  // 0 warm .. 1 kalt
    s->regen_max_kw = (int16_t)(75.0f - 70.0f * cold);
    s->drive_max_kw = (int16_t)(208.0f - 58.0f * cold);
    if (p_kw > s->drive_max_kw) {
        p_kw = s->drive_max_kw;
    }
    if (p_kw < -s->regen_max_kw) {
        p_kw = -s->regen_max_kw;  // den Rest bremst die Reibbremse
    }
    s->power_w = (int32_t)lroundf(p_kw * 1000.0f);

    // Blinker: alle 20 s für 6 s links bzw. rechts, Takt 0,4 s
    int cycle = (int)t % 40;
    bool blink_left = cycle >= 5 && cycle < 11;
    bool blink_right = cycle >= 25 && cycle < 31;
    uint8_t phase = (((int)(t * 2.5f)) % 2) ? IND_DARK : IND_LIT;
    s->ind_left = blink_left ? phase : IND_OFF;
    s->ind_right = blink_right ? phase : IND_OFF;
    s->hazard = 0;

    // Totwinkel ohne Pause im Wechsel: links 5 s Warnung, 3 s stark, dann rechts genauso
    float b = fmodf(t, 16.0f);
    uint8_t lvl = fmodf(b, 8.0f) < 5.0f ? BSD_WARN : BSD_WARN2;
    s->bsd_left = b < 8.0f ? lvl : BSD_NONE;
    s->bsd_right = b >= 8.0f ? lvl : BSD_NONE;

    // Temperaturen: Motor und Inverter folgen der Leistung träge, Akku langsam im 10-min-Takt
    static float motor = 35.0f, inv = 30.0f;
    float load = fabsf(p_kw) / 100.0f;
    motor += (35.0f + 50.0f * load - motor) * 0.002f;
    inv += (30.0f + 35.0f * load - inv) * 0.004f;
    s->motor_temp_c = (int16_t)lroundf(motor);
    s->inverter_temp_c = (int16_t)lroundf(inv);
    float batt = 19.0f + 3.0f * sinf(t * 2.0f * (float)M_PI / 600.0f);
    s->batt_tmin_c = (int16_t)lroundf(batt);
    s->batt_tmax_c = (int16_t)lroundf(batt + 4.0f);
    s->hands_on = fmodf(t, 45.0f) >= 33.0f && fmodf(t, 45.0f) < 41.0f ? 3 : 0;  // 8 s Hinweis

    // Tempomat: je Minute 40 s an (Wunsch 120 km/h), davon die letzten 20 s mit Autosteer
    float c = fmodf(t, 60.0f);
    s->cruise_state = c >= 10.0f && c < 50.0f ? 2 : 1;
    s->ap_state = c >= 30.0f && c < 50.0f ? 3 : 2;
    s->acc_set_kph = 120;

    // Tempolimit wechselt alle 15 s
    static const int16_t limits[] = {50, 100, 130, 0, -1};
    static const int16_t cam_limits[] = {30, 100, 80, 0, 60};
    s->speed_limit = limits[((int)t / 15) % 5];
    s->das_speed_limit = cam_limits[((int)t / 15) % 5];

    // Navigation: 42 min, zählt pro 10 s eine Minute herunter
    s->nav_active = true;
    s->nav_minutes = (int16_t)(42 - ((int)t / 10) % 42);
    s->energy_dest_10wh = 2850 - (int16_t)(((int)t / 10) % 42) * 5;

    // Nachtmodus: alle 2 min 40 s hell, in 20 s auf 10 % dunkler, 40 s dunkel, 20 s zurück
    float n = fmodf(t, 120.0f);
    float br = n < 40.0f ? 100.0f : n < 60.0f ? 100.0f - 4.5f * (n - 40.0f)
             : n < 100.0f ? 10.0f : 10.0f + 4.5f * (n - 100.0f);
    s->ui_brightness = (int8_t)lroundf(br);
    s->sun_up = br > 50.0f ? 1 : 0;

    s->unix_time = DEMO_START_UTC + (uint32_t)t;
}

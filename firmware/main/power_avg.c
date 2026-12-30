#include "power_avg.h"

#include <stdlib.h>
#include <string.h>

// Je Sekunde ein Fach: Summen über alle Messungen. Leistung getrennt für den Verbrauch, dort
// zählen nur Messungen mit bekannter Geschwindigkeit.
typedef struct {
    int64_t p, cons_p;  // W
    int32_t v;          // km/h
    int32_t n, cons_n;
} bin_t;

static bin_t s_bin[CONS_WIN_S], s_cur;
static int s_idx;  // nächstes Fach
static bool s_watt;

void power_avg_reset(void)
{
    memset(s_bin, 0, sizeof s_bin);
    memset(&s_cur, 0, sizeof s_cur);
    s_idx = 0;
}

void power_avg_add(int32_t watt, int32_t kmh)
{
    s_cur.p += watt;
    s_cur.n++;
    if (kmh >= 0) {
        s_cur.cons_p += watt;
        s_cur.v += kmh;
        s_cur.cons_n++;
    }
}

void power_avg_tick(int32_t *watt, int32_t *cons10)
{
    s_bin[s_idx] = s_cur;
    s_idx = (s_idx + 1) % CONS_WIN_S;
    memset(&s_cur, 0, sizeof s_cur);

    int64_t p = 0, n = 0, cp = 0, cv = 0, cn = 0;
    for (int i = 0; i < CONS_WIN_S; i++) {
        const bin_t *b = &s_bin[(s_idx - 1 - i + 2 * CONS_WIN_S) % CONS_WIN_S];  // i Sekunden alt
        if (i < POWER_WIN_S) {
            p += b->p;
            n += b->n;
        }
        cp += b->cons_p;
        cv += b->v;
        cn += b->cons_n;
    }
    *watt = n > 0 ? (int32_t)(p / n) : 0;

    // Energie / Strecke = Summe Leistung / Summe Geschwindigkeit; W je km/h = 0,1 kWh/100 km
    if (cn == 0 || cv < CONS_MIN_KMH * cn) {
        *cons10 = CONS_NONE;
        return;
    }
    int64_t c10 = cp / cv;
    *cons10 = c10 > 999 ? 999 : c10 < -999 ? -999 : (int32_t)c10;
}

bool power_in_watt(int32_t watt)
{
    int32_t a = abs(watt);
    if (a < WATT_BELOW_W) {
        s_watt = true;
    } else if (a > WATT_ABOVE_W) {
        s_watt = false;
    }
    return s_watt;
}

#include "car_fade.h"

void car_fade_step(car_fade_t *f, bool valid, bool park)
{
    if (valid && !park) {
        *f = (car_fade_t){.car = false, .pct = 100, .level = CAR_FADE_IN_MS};
        return;
    }
    if (!valid) {
        f->shown_ms = 0;  // kommen die Daten wieder, steht das Auto noch einmal so lange
    } else if (f->shown_ms < CAR_SHOW_MS && f->car && f->level == CAR_FADE_IN_MS) {
        f->shown_ms += CAR_FADE_STEP_MS;
    }

    bool want_car = !valid || f->shown_ms < CAR_SHOW_MS;
    if (want_car != f->car) {
        f->level -= CAR_FADE_IN_MS * CAR_FADE_STEP_MS / CAR_FADE_OUT_MS;
        if (f->level <= 0) {
            f->level = 0;
            f->car = want_car;
            f->dark_ms = CAR_FADE_DARK_MS;
        }
    } else if (f->dark_ms > 0) {
        f->dark_ms -= CAR_FADE_STEP_MS;
    } else if (f->level < CAR_FADE_IN_MS) {
        f->level += CAR_FADE_STEP_MS;
        if (f->level > CAR_FADE_IN_MS) {
            f->level = CAR_FADE_IN_MS;
        }
    }
    // quadratisch: Das Auge sieht dunkle Stufen stärker, linear wirkte das Ende ruckartig
    f->pct = 100 * f->level / CAR_FADE_IN_MS * f->level / CAR_FADE_IN_MS;
}

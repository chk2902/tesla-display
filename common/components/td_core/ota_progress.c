#include "ota_progress.h"

#include "esp_timer.h"

#define FAILED_US (10 * 1000000LL)

static volatile ota_phase_t s_phase;
static volatile int s_pct;
static volatile int64_t s_since_us;

void ota_progress_set(ota_phase_t ph, int pct)
{
    s_pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
    s_phase = ph;
    s_since_us = esp_timer_get_time();
}

ota_phase_t ota_progress_get(int *pct)
{
    ota_phase_t ph = s_phase;
    if (ph == OTA_PH_FAILED && esp_timer_get_time() - s_since_us > FAILED_US) {
        ph = OTA_PH_IDLE;
    }
    if (pct) {
        *pct = s_pct;
    }
    return ph;
}

bool ota_progress_active(void)
{
    ota_phase_t ph = s_phase;
    return ph == OTA_PH_LOADING || ph == OTA_PH_RESTART;
}

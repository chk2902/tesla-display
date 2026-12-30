#pragma once
// Panel und LVGL starten (statt bsp_display_start, siehe display.c). Danach läuft die LVGL-Task;
// Zugriffe auf LVGL nur unter esp_lv_adapter_lock().

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_display_t *display_start(void);

#ifdef __cplusplus
}
#endif

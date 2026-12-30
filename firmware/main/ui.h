#pragma once
// Oberfläche (LVGL 9). ui_init unter dem LVGL-Lock aufrufen; danach aktualisiert ein
// LVGL-Timer die Anzeige aus car_state.

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ui_brightness_fn)(uint8_t percent);

void ui_init(ui_brightness_fn set_brightness);

#ifdef __cplusplus
}
#endif

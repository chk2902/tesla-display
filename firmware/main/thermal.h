// Temperaturwächter: dimmt das Display bei Hitze und schickt das Board in den Tiefschlaf,
// bis es wieder abgekühlt ist. Messwert vom QMI8658 (Lagesensor auf der Platine, kaum
// Eigenerwärmung), ersatzweise vom Temperaturfühler im ESP32-S3 (zeigt mehr an: schaltet
// also eher zu früh ab als zu spät).
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Anteil der eingestellten Helligkeit in Prozent (100 = normal, 50 = halb, 0 = dunkel).
typedef void (*thermal_scale_fn)(uint8_t percent);

// Vor dem Display-Start aufrufen. Ist es zu heiß, geht das Board sofort wieder in den
// Tiefschlaf und kehrt nicht zurück.
void thermal_boot_check(void);

// Startet die laufende Überwachung. set_scale wird aus einer eigenen Task aufgerufen
// (nicht im LVGL-Kontext).
void thermal_start(thermal_scale_fn set_scale);

#ifdef __cplusplus
}
#endif

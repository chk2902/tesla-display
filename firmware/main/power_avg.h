#pragma once
// Gleitende Mittel für Leistung und Verbrauch (rechtes Display, Seite 2), in Fächern von je einer
// Sekunde. Ohne ESP-IDF, damit es sich am PC testen lässt. Aufrufe nur aus der LVGL-Task.

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define POWER_WIN_S      3     // Leistung: Mittel der letzten 3 s
#define CONS_WIN_S       30    // Verbrauch: Energie durch Strecke der letzten 30 s
#define CONS_MIN_KMH     10    // im Schnitt darunter kein Verbrauch (Wert wäre sinnlos groß)
#define CONS_NONE        INT32_MIN  // kein Verbrauch: zu langsam oder keine Daten
#define WATT_BELOW_W     1000  // unter 1 kW in Watt ...
#define WATT_ABOVE_W     1500  // ... bis über 1,5 kW, dann wieder in kW

void power_avg_reset(void);

// Eine Messung: Leistung in W (- = Rekuperation), Geschwindigkeit in km/h (-1 unbekannt)
void power_avg_add(int32_t watt, int32_t kmh);

// Einmal je Sekunde: schließt das laufende Fach ab und liefert die Mittel der Zeitfenster.
// cons10: 0,1 kWh/100 km, höchstens ±99,9, oder CONS_NONE
void power_avg_tick(int32_t *watt, int32_t *cons10);

// Leistung in Watt anzeigen (sonst in kW)? Merkt sich den Zustand; gilt für den Betrag
bool power_in_watt(int32_t watt);

#ifdef __cplusplus
}
#endif

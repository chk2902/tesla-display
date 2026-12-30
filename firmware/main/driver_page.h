#pragma once
// Merkt sich je Fahrer die gewählte Seite, auch über das Ausschalten hinweg (NVS). Fahrer ist der
// Schlüssel (Handy, Karte), mit dem das Auto freigegeben wurde: car_state_t.driver_id.
// driver_page_init() einmal nach nvs_flash_init(); die übrigen Aufrufe nur aus der LVGL-Task.

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void driver_page_init(void);

// Seite für den Start, solange der Fahrer unbekannt ist: die zuletzt gezeigte
int driver_page_last(int page_count);

// Per Taste gewählte Seite, gilt für den gerade gemeldeten Fahrer (0 = noch keiner bekannt).
// Vor driver_page_update() aufrufen
void driver_page_chosen(uint16_t driver_id, int page);

// Bei jedem Durchlauf: liefert die Seite, die gelten soll (meist cur). Ein neuer Fahrer,
// auch der erste nach dem Einschalten, zählt nur in P: In Fahrt springt die Anzeige nicht um.
int driver_page_update(uint16_t driver_id, bool parked, int cur, int page_count);

#ifdef __cplusplus
}
#endif

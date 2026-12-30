#pragma once
// Linkes Display: weicher Wechsel zwischen dem Bild des Autos und der Fahrt-Seite. In P steht erst
// CAR_SHOW_MS lang das Auto, dann die Seite. Geblendet wird über die Helligkeit des Displays:
// abdunkeln, im Dunkeln umschalten, aufhellen. Das braucht kein Neuzeichnen je Schritt.
// Ohne ESP-IDF, damit es sich am PC testen lässt.

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CAR_FADE_STEP_MS 20    // Takt von car_fade_step()
#define CAR_SHOW_MS      1000  // so lange steht das Auto in P in voller Helligkeit
#define CAR_FADE_OUT_MS  240
#define CAR_FADE_IN_MS   400
#define CAR_FADE_DARK_MS 80    // dunkel bleiben, bis das neue Bild gezeichnet ist

typedef struct {
    bool car;     // Auto zeigen, sonst die Fahrt-Seite
    int pct;      // Helligkeit in % der eingestellten
    int level;    // intern: 0 dunkel .. CAR_FADE_IN_MS voll
    int dark_ms;  // intern: Rest der dunklen Zeit
    int shown_ms; // intern: so lange steht das Auto in P schon in voller Helligkeit
} car_fade_t;

#define CAR_FADE_INIT {.car = true, .pct = 100, .level = CAR_FADE_IN_MS}

// Alle CAR_FADE_STEP_MS. valid: Daten vom Auto da, park: Gang P. Außerhalb von P wird nie
// geblendet, die Fahrt-Seite steht dann sofort in voller Helligkeit da.
void car_fade_step(car_fade_t *f, bool valid, bool park);

#ifdef __cplusplus
}
#endif

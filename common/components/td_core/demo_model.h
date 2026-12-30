#pragma once
// Testwerte ohne Auto, als wäre man eine Minute lang unterwegs: Gang, Geschwindigkeit,
// Leistung, Blinker, Totwinkel, Hand, Temperaturen, Tempolimits, Navigation, Helligkeit.
// Genutzt von der Demo der Displays und von der Simulation im Gateway (dort als CAN-Frames).

#include "car_state.h"

#ifdef __cplusplus
extern "C" {
#endif

// Setzt die Werte für t Sekunden nach dem Start. Nicht die Felder für Verbindung und
// Empfangszeit (link, last_data_us, unix_time_rx_us). Nur aus einer Task aufrufen.
void demo_model_step(car_state_t *s, float t);

#ifdef __cplusplus
}
#endif

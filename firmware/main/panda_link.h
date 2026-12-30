#pragma once
// Verbindung zum S3XY Commander über dessen Panda-Schnittstelle (UDP 1338).
// Protokoll: docs/commander-panda.md

#ifdef __cplusplus
extern "C" {
#endif

// Startet WLAN-Verbindung und den Empfangs-Task. Dekodierte Werte landen in car_state;
// bei Änderungen wird espnow_link_notify() aufgerufen.
void panda_link_start(void);

#ifdef __cplusplus
}
#endif

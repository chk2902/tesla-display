#pragma once
// WLAN-Grundlage: Station-Modus für Commander-Verbindung und ESP-NOW.

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Startet WLAN im Station-Modus (ohne Verbindung). Einmal beim Start aufrufen.
void net_wifi_start(void);

// Verbindet sich mit dem Commander-WLAN und hält die Verbindung (automatisches Wiederverbinden).
void net_connect_commander(void);

bool net_is_connected(void);

// Aktueller Primärkanal (1..13), 0 wenn unbekannt
uint8_t net_channel(void);

// Kanal fest setzen (nur ohne Verbindung sinnvoll: Empfänger, Demo)
void net_set_channel(uint8_t ch);

#ifdef __cplusplus
}
#endif

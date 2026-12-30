#pragma once

#include <stdbool.h>
#include <stdint.h>
// Weitergabe des Auto-Zustands vom Gateway an das zweite Board per ESP-NOW (Broadcast).

#ifdef __cplusplus
extern "C" {
#endif

// Gateway/Demo: sendet den Zustand 5x je Sekunde und sofort bei Änderungen.
// Muss nach net_wifi_start() aufgerufen werden.
void espnow_link_start_sender(void);

// Empfänger: hört auf allen Kanälen, bis Daten kommen, dann bleibt er auf dem Kanal.
void espnow_link_start_receiver(void);

// Gateway: Bit "Update-WLAN offen" in den Paketen setzen (Laptop will Displays aktualisieren)
void espnow_link_set_ota_window(bool on);

// Empfänger: das Gateway hat das Update-WLAN offen (letztes Paket, höchstens 2 s alt)
bool espnow_link_ota_window(void);

// Gateway: Bit "im Handy-Hotspot" setzen; die Displays wählen sich dann dort ein
void espnow_link_set_hotspot(bool on);

// Empfänger: das Gateway ist im Handy-Hotspot (auch aus Paketen anderer Version)
bool espnow_link_hotspot(void);

// Empfänger: das letzte Paket, höchstens max_age_us alt, meldete "im Hotspot". Überbrückt kurze
// Lücken, in denen das Gateway nichts sendet: sonst verließen die Displays den Hotspot und
// suchten das Gateway auf allen Kanälen.
bool espnow_link_hotspot_recent(int64_t max_age_us);

// Gateway: längste Pause zwischen zwei gesendeten Paketen und Zahl der Pakete, die mangels
// Speicher nicht gesendet wurden, seit dem letzten Aufruf (Diagnose)
void espnow_link_tx_stats(uint32_t *max_gap_ms, uint32_t *no_mem);

// Empfänger: das Gateway lädt neue Firmware oder startet dafür neu (bis 60 s ohne Pakete)
bool espnow_link_gateway_updating(void);

// Gateway: Bit "gehe in den Tiefschlaf" in den letzten Paketen setzen
void espnow_link_set_sleeping(bool on);

// Gateway: Zeit, seit das Funkteil zuletzt ein Paket abgearbeitet hat (oder seit dem Start)
int64_t espnow_link_tx_age_us(void);

// Empfänger: was vom Gateway kommt, für den Hinweis auf den Displays
typedef enum {
    GW_NONE,     // nichts zu hören
    GW_NO_DATA,  // es läuft (oder schläft absichtlich), bekommt aber nichts vom Auto
    GW_FOREIGN,  // Firmware mit anderer Paketversion
    GW_LIVE,
} gw_state_t;
gw_state_t espnow_link_gateway_state(void);

// Empfänger: Zeit seit dem letzten Paket irgendeiner Version (oder seit dem Start)
int64_t espnow_link_rx_age_us(void);

// Empfänger: Kanalsuche anhalten, solange sich das Display selbst in den Hotspot einwählt
void espnow_link_hold_channel(bool on);

// Vom Dekoder aufgerufen, wenn sich etwas geändert hat (sendet zeitnah).
void espnow_link_notify(void);

#ifdef __cplusplus
}
#endif

#pragma once
// Firmware-Update über WLAN (OTA), damit das eingebaute Gateway und die Displays ohne USB
// aktualisiert werden können (Server: td_core/ota_server.c, Laptop-Seite: tools/ota.cmd).
//
// Das Gateway öffnet ein eigenes WLAN (CONFIG_TD_OTA_SSID, WPA2, CONFIG_TD_OTA_PASSWORD) auf dem
// ESP-NOW-Kanal, ESP-NOW läuft daneben weiter. Unter http://192.168.4.1/ liefert es eine
// Infozeile mit den Adressen der Geräte im WLAN. Jede Anfrage dort setzt für 10 Minuten ein Bit
// in den ESP-NOW-Paketen: Solange wählen sich die Displays ins WLAN ein und sind dort selbst
// erreichbar. Danach verlassen sie es wieder, und das Gateway darf schlafen.

#include <stdbool.h>

// Startet WLAN-Zugang und Server; ohne Passwort (Kconfig) bleibt OTA aus. Nach net_wifi_start()
// und espnow_link_start_sender().
void ota_start(void);

// true, solange ein Gerät im WLAN des Gateways ist, das Update-Fenster offen ist oder ein Update
// läuft (dann kein Tiefschlaf)
bool ota_busy(void);

// Erster Start einer neuen Firmware: als gut markieren, sobald sie stabil läuft
void ota_confirm(void);

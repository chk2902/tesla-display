#pragma once
// Firmware-Update über WLAN (OTA), gemeinsam für Gateway und Displays.
//
// HTTP-Server mit zwei Adressen: GET / liefert eine Infozeile ("tesla-display <name> <Version>,
// Kennung <ELF-SHA>, Partition ..."), POST /update nimmt die neue Firmware (.bin) entgegen,
// schreibt sie in die freie OTA-Partition und startet neu. Nur in P oder ohne Fahrdaten.
// Erreichbar ist der Server nur im WLAN des Gateways (CONFIG_TD_OTA_SSID, WPA2): das Gateway
// öffnet es, die Displays wählen sich ein, solange der Laptop ein Update anstößt.
// Laptop-Seite: tools/ota.cmd.
//
// Rückfall: Die neue Firmware startet zur Probe. Bestätigt sie sich nicht (ota_server_confirm),
// weil sie vorher abstürzt oder neu startet, nimmt der Bootloader wieder die alte.

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

// Hängt bei jedem GET / weiteren Text an die Infozeile an (darf NULL sein). displays: Anfrage
// war "GET /?anzeigen", der Laptop sucht die Displays.
typedef void (*ota_info_fn)(char *buf, size_t n, bool displays);

// true, wenn ein Passwort für das Update-WLAN gesetzt ist (sdkconfig.local); sonst kein OTA.
// Die Firmware trägt dann "td-ota=1", tools/ota.py lädt keine andere hoch.
bool ota_server_enabled(void);

// Startet den HTTP-Server. name steht in der Infozeile und dient dem Skript zur Zuordnung.
bool ota_server_start(const char *name, ota_info_fn extra);

// true während der Fahrt (Gang nicht P bei frischen Daten): dann kein Update
bool ota_server_driving(void);

// true, während ein Update geschrieben wird
bool ota_server_updating(void);

// true beim Probestart einer neuen Firmware, bis sie bestätigt ist
bool ota_server_pending(void);

// Erster Start einer neuen Firmware: als gut markieren. Erst aufrufen, wenn sie stabil läuft;
// mit OTA nur, wenn der Server läuft (sonst wäre das Gerät nur noch per USB erreichbar).
void ota_server_confirm(void);

#ifdef __cplusplus
}
#endif

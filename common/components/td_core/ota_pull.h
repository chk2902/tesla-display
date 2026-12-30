#pragma once
// Firmware-Update aus dem Internet, gemeinsam für Gateway und Displays.
//
// Im Handy-Hotspot (CONFIG_TD_HOTSPOT_SSID) holt jedes Board die Inhaltsliste
// (CONFIG_TD_UPDATE_URL, von tools/ota_publish.py geschrieben):
//
//   td-manifest 1
//   stand <Text>
//   ziel <Name> <Kennung> <Byte> <SHA-256 der .bin> <https-Adresse der .bin>
//   umzug <https-Adresse>          (optional: Inhaltsliste liegt künftig dort)
//   sig <HMAC-SHA-256 mit dem OTA-Passwort über alles davor>
//
// Steht für das eigene Board eine andere Kennung darin, lädt es die .bin, prüft Länge und
// SHA-256, schreibt sie in die freie OTA-Partition und startet neu. Rückmeldungen gehen als
// Text an ntfy.sh (CONFIG_TD_NTFY_TOPIC).

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// true, wenn Hotspot, Inhaltsliste und OTA-Passwort gesetzt sind
bool ota_pull_configured(void);

// Liste holen und prüfen, bei neuer Firmware laden und neu starten (kehrt dann nicht zurück).
// announce: einmal je Einwahl melden, dass das Board erreichbar ist.
// ESP_OK: Liste gültig (eigene Firmware aktuell oder nicht darin).
esp_err_t ota_pull_check(const char *name, bool announce);

// true, während eine Firmware geladen wird
bool ota_pull_busy(void);

// true beim ersten Start nach einem Update aus dem Internet, bis ota_pull_confirmed()
bool ota_pull_came_via_pull(void);

// Update kam über das WLAN des Gateways (ota_server): Merker löschen
void ota_pull_forget(void);

// Nach dem Bestätigen der neuen Firmware: melden und Merker löschen
void ota_pull_confirmed(const char *name);

// Text an ntfy.sh ("<name>: <Text>"); ohne Thema nur ins Log. true: bei ntfy.sh angekommen
bool ota_pull_report(const char *name, const char *fmt, ...) __attribute__((format(printf, 2, 3)));

// Kanal des Hotspots beim letzten Einwählen (übersteht Neustart und Tiefschlaf), sonst 0
uint8_t ota_pull_last_channel(void);
void ota_pull_set_last_channel(uint8_t ch);

#ifdef __cplusplus
}
#endif

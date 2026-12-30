#pragma once
// Dekodiert die CAN-Frames, die die Anzeige braucht (Model 3, Vehicle-Bus).
// Signale und Bitpositionen: docs/can-signale.md. Reiner C-Code ohne ESP-IDF-Aufrufe.

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "car_state.h"

// Vorzeichen von BMS_packCurrent beim Fahren (Entladen). Steht in keiner DBC; am Auto
// gemessen (12.12.2026): Entladen ist negativ, im Stand -0,9 A, Beschleunigen negativ.
#define PACK_CURRENT_DISCHARGE_SIGN (-1)

#ifdef __cplusplus
extern "C" {
#endif

// IDs, die beim Commander abonniert werden
extern const uint16_t can_decode_ids[];
extern const size_t can_decode_id_count;

bool can_decode_wanted(uint16_t id);

// Wertet einen Frame aus und schreibt in s. Gibt true zurück, wenn sich etwas
// für die Anzeige Relevantes geändert hat. now_us = esp_timer-Zeit des Empfangs.
bool can_decode_frame(uint16_t id, uint8_t bus, const uint8_t *data, uint8_t len,
                      car_state_t *s, int64_t now_us);

// 0x2B9 zählt erst, wenn so lange keine Wunschgeschwindigkeit aus 0x286 kam
#define ACC_SET_STALE_US 3000000

// Diagnose (Gateway): Kamen die Tempomat-Frames an? Je Frame Anzahl, Prüfsummenfehler und
// Busse (Bit = Busnummer). cruise_was_on: PM_cruiseState war seit dem Start einmal an.
typedef struct {
    uint32_t n[3], bad[3];  // 0x1E5, 0x286, 0x2B9
    uint8_t bus[3];
    bool cruise_was_on;
    int16_t set_kph;        // zuletzt gelesene Wunschgeschwindigkeit
} can_decode_acc_diag_t;
void can_decode_acc_diag(can_decode_acc_diag_t *out);

// Intel-Bitfeld (DBC "@1") aus einem 8-Byte-Frame, für die Anzeige der Rohframes
uint32_t can_decode_bits(const uint8_t d[8], unsigned start, unsigned n);

// Frames älter als das gelten auf der Anzeige als ausgeblieben
#define RAW_FRAME_STALE_US 2000000

// Tempolimit-Stufe aus UI_mapSpeedLimit in km/h bzw. mph; -1 unbekannt, 0 unbegrenzt
int16_t can_decode_speed_limit(uint8_t raw);

#ifdef __cplusplus
}
#endif

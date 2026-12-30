#pragma once
// Stand eines Firmware-Updates für die Anzeige (Laptop-Upload wie Laden aus dem Internet).
// Das Gateway meldet sein eigenes Update den Displays über ein Bit in den ESP-NOW-Paketen.

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    OTA_PH_IDLE,
    OTA_PH_LOADING,  // pct gültig
    OTA_PH_RESTART,
    OTA_PH_FAILED,   // 10 s sichtbar, dann wieder IDLE
} ota_phase_t;

void ota_progress_set(ota_phase_t ph, int pct);

// Aktueller Stand; pct darf NULL sein
ota_phase_t ota_progress_get(int *pct);

// true, solange das Board selbst lädt oder neu startet (Gateway: Bit in den Paketen)
bool ota_progress_active(void);

#ifdef __cplusplus
}
#endif

#pragma once
// Display: Firmware-Update über das WLAN des Gateways (Gegenstück zu can-gateway/main/ota.c).
// Der Update-Server (td_core/ota_server.c) läuft immer, erreichbar ist er aber nur, solange das
// Display im WLAN des Gateways ist. Dorthin wählt es sich nur ein, wenn das Gateway es in den
// ESP-NOW-Paketen verlangt (Laptop hat ein Update angestoßen), und verlässt es danach wieder.

#ifdef __cplusplus
extern "C" {
#endif

// Nach espnow_link_start_receiver(). Ohne OTA-Passwort (sdkconfig.local) tut es nichts.
void ota_join_start(void);

// Display läuft stabil. Neue Firmware nach OTA wird bestätigt, sobald sie sich auch wieder ins
// Update-WLAN eingewählt hat (Rückfall sonst beim nächsten Neustart).
void ota_join_confirm(void);

#ifdef __cplusplus
}
#endif

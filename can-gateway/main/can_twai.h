#pragma once
// CAN B: TWAI-Controller im ESP32-S3, nur Mithören (Listen-only: kein Senden, kein ACK).

#include "esp_err.h"
#include "can_bus.h"

esp_err_t can_twai_start(uint8_t bus, can_rx_fn cb);

// Frames, die der Treiber verwerfen musste (Empfangspuffer voll), seit dem Start
uint32_t can_twai_missed(void);

// Modusregister des Controllers (MOD): Bit 0 Reset, Bit 1 Listen-only, Bit 2 Selbsttest.
// -1, solange der Treiber nicht gestartet ist.
int can_twai_mode_reg(void);

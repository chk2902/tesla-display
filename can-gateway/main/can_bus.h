#pragma once
// Gemeinsame Typen der beiden CAN-Eingänge (TWAI und SPI-Chip).

#include <stdbool.h>
#include <stdint.h>

// Eigene Busnummern (auch im USB-Mitschnitt)
enum { BUS_VEHICLE = 0, BUS_CHASSIS = 1, BUS_COUNT = 2 };

// Wird aus der Empfangs-Task des jeweiligen Busses aufgerufen.
typedef void (*can_rx_fn)(uint8_t bus, uint32_t id, bool ext, uint8_t len, const uint8_t *data);

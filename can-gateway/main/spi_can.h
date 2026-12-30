#pragma once
// CAN A: CAN-Chip an SPI (MCP2518FD auf dem T-2CAN-FD, MCP2515 auf dem T-2CAN).
// Welcher Treiber gebaut wird, entscheidet CONFIG_TD_SPI_CAN_*.

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "can_bus.h"

// Startet den Chip im Listen-only-Modus mit Hardware-Filtern auf die Anzeige-IDs.
// ESP_ERR_NOT_SUPPORTED, wenn kein Treiber für den gewählten Chip existiert.
esp_err_t spi_can_start(uint8_t bus, can_rx_fn cb);

// true: alle IDs annehmen (Mitschnitt), false: nur die Anzeige-IDs (can_decode_ids)
void spi_can_set_accept_all(bool all);

// Vor dem Tiefschlaf: Empfangspuffer leeren, damit der Interrupt-Pin erst beim
// nächsten Frame wieder low wird. Gibt den Pin für das Aufwachen zurück, -1 = keiner.
int spi_can_prepare_sleep(void);

// Verlorene Frames (Empfangspuffer übergelaufen) seit dem Start
uint32_t spi_can_overflows(void);

// Betriebsart laut Chip (MCP2518FD: C1CON.OPMOD, 3 = Listen Only), -1 = kein Chip, nicht
// gestartet oder SPI-Fehler
int spi_can_opmod(void);

const char *spi_can_name(void);

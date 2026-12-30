#pragma once
// LilyGO T-2CAN / T-2CAN-FD: Pins aus dem LilyGO-Repo Xinyuan-LilyGO/T-2Can,
// libraries/private_library/pin_config.h (Stand 29.04.2026). Am Board noch nicht geprüft.

// CAN B: TWAI im ESP32-S3 mit eigenem Transceiver
#define PIN_TWAI_TX 7
#define PIN_TWAI_RX 6

// CAN A: MCP2515 (T-2CAN) bzw. MCP2518FD (T-2CAN-FD) an SPI
#define PIN_SPI_SCLK 12
#define PIN_SPI_MOSI 11
#define PIN_SPI_MISO 13
#define PIN_SPI_CS   10
#define PIN_CAN_INT  8    // nINT des CAN-Chips, aktiv low
// nur T-2CAN: MCP2515-Reset an 9; nur T-2CAN-FD: INT0 an 9, INT1 an 3 (ungenutzt)

#define PIN_BOOT 0

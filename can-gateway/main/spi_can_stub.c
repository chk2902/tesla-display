// Platzhalter, solange für den gewählten SPI-Chip kein Treiber existiert
// (MCP2515 auf dem T-2CAN) oder keiner gewählt ist. Dann läuft nur CAN B.

#include "sdkconfig.h"

#if !CONFIG_TD_SPI_CAN_MCP2518FD

#include "spi_can.h"
#include "esp_log.h"

esp_err_t spi_can_start(uint8_t bus, can_rx_fn cb)
{
    (void)bus;
    (void)cb;
#if CONFIG_TD_SPI_CAN_MCP2515
    ESP_LOGW("spi_can", "MCP2515-Treiber fehlt noch: CAN A bleibt aus");
#endif
    return ESP_ERR_NOT_SUPPORTED;
}

void spi_can_set_accept_all(bool all)
{
    (void)all;
}

int spi_can_prepare_sleep(void)
{
    return -1;
}

int spi_can_opmod(void)
{
    return -1;
}

uint32_t spi_can_overflows(void)
{
    return 0;
}

const char *spi_can_name(void)
{
#if CONFIG_TD_SPI_CAN_MCP2515
    return "MCP2515 (ohne Treiber)";
#else
    return "keiner";
#endif
}

#endif

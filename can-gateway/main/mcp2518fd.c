// CAN A auf dem T-2CAN-FD: MCP2518FD an SPI, nur Mithören (Listen-only-Modus).
// Registerbelegung nach Microchip-Datenblatt MCP2517FD/MCP2518FD (DS20006027) und der
// Bibliothek Longan_CANFD im LilyGO-Repo. Kein Senden: TXQ, TEF und Sende-FIFOs bleiben aus.
//
// Ablauf: Reset -> Konfigurationsmodus -> Bit-Timing 500 kbit/s -> FIFO 1 als
// Empfangs-FIFO (32 Nachrichten zu 8 Byte) -> Filter -> Listen-only.
// Empfang: nINT (aktiv low, solange FIFO 1 nicht leer) weckt die Task, sie liest
// Status + Benutzeradresse, das Nachrichtenobjekt und schaltet mit UINC weiter.

#include "sdkconfig.h"

#if CONFIG_TD_SPI_CAN_MCP2518FD

#include "spi_can.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"

#include "board.h"
#include "can_decode.h"

static const char *TAG = "mcp2518fd";

// SPI-Befehle (4 Bit Befehl + 12 Bit Adresse)
#define INSTR_RESET 0x0
#define INSTR_READ  0x3
#define INSTR_WRITE 0x2

// Register
#define REG_C1CON     0x000
#define REG_C1NBTCFG  0x004
#define REG_C1INT     0x01C
#define REG_C1TREC    0x034
#define REG_C1BDIAG1  0x03C
#define REG_FIFOCON(m) (0x050 + 12 * (m))
#define REG_FIFOSTA(m) (0x054 + 12 * (m))
#define REG_FIFOUA(m)  (0x058 + 12 * (m))
#define REG_FLTCON(n)  (0x1D0 + (n))        // ein Byte je Filter
#define REG_FLTOBJ(n)  (0x1F0 + 8 * (n))
#define REG_MASK(n)    (0x1F4 + 8 * (n))
#define REG_OSC       0xE00
#define REG_DEVID     0xE14
#define RAM_START     0x400

#define RX_FIFO 1
#define FILTERS 32

// C1CON
#define CON_STEF      (1u << 19)
#define CON_TXQEN     (1u << 20)
#define CON_OPMOD(v)  (((v) >> 21) & 7u)
#define MODE_LISTEN   3u
#define MODE_CONFIG   4u

// FIFO-Steuerung/Status
#define FIFOCON_TFNRFNIE (1u << 0)
#define FIFOCON_UINC_B1  0x01               // UINC = Bit 8 = Bit 0 von Byte 1
#define FIFOCON_FRESET_B1 0x04              // FRESET = Bit 10 = Bit 2 von Byte 1
#define FIFOCON_FSIZE(n) ((uint32_t)((n) - 1) << 24)
#define FIFOSTA_TFNRFNIF (1u << 0)
#define FIFOSTA_RXOVIF   (1u << 3)

#define INT_RXIE      (1u << 17)
#define OSC_OSCRDY    (1u << 10)
#define FLT_EN        0x80
#define MASK_MIDE     (1u << 30)

static spi_device_handle_t s_dev;
static TaskHandle_t s_task;
static can_rx_fn s_cb;
static uint8_t s_bus;
static uint32_t s_overflows;
static volatile bool s_running;
static SemaphoreHandle_t s_rx_lock;     // ein Empfangsdurchgang bzw. Vorbereitung auf den Schlaf

// ---------- SPI ----------

// Empfangs-Task und USB-Befehle (Filter umschalten) greifen beide zu: ein Lock
static SemaphoreHandle_t s_lock;

static esp_err_t xfer(const uint8_t *tx, uint8_t *rx, size_t n)
{
    spi_transaction_t t = {
        .length = n * 8,
        .tx_buffer = tx,
        .rx_buffer = rx,
    };
    xSemaphoreTake(s_lock, portMAX_DELAY);
    esp_err_t err = spi_device_polling_transmit(s_dev, &t);
    xSemaphoreGive(s_lock);
    return err;
}

static esp_err_t rd(uint16_t addr, uint8_t *buf, size_t n)
{
    uint8_t tx[2 + 32] = {0};
    uint8_t rx[2 + 32];
    if (n > 32) {
        return ESP_ERR_INVALID_SIZE;
    }
    tx[0] = (uint8_t)((INSTR_READ << 4) | ((addr >> 8) & 0x0F));
    tx[1] = (uint8_t)(addr & 0xFF);
    esp_err_t err = xfer(tx, rx, 2 + n);
    if (err == ESP_OK) {
        memcpy(buf, rx + 2, n);
    }
    return err;
}

static esp_err_t wr(uint16_t addr, const uint8_t *buf, size_t n)
{
    uint8_t tx[2 + 32];
    if (n > 32) {
        return ESP_ERR_INVALID_SIZE;
    }
    tx[0] = (uint8_t)((INSTR_WRITE << 4) | ((addr >> 8) & 0x0F));
    tx[1] = (uint8_t)(addr & 0xFF);
    memcpy(tx + 2, buf, n);
    return xfer(tx, NULL, 2 + n);
}

static uint32_t rd32(uint16_t addr)
{
    uint8_t b[4] = {0};
    rd(addr, b, 4);
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static void wr32(uint16_t addr, uint32_t v)
{
    uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)};
    wr(addr, b, 4);
}

static void wr8(uint16_t addr, uint8_t v)
{
    wr(addr, &v, 1);
}

// ---------- Modus ----------

static bool set_mode(uint32_t mode)
{
    // REQOP = Bits 24..26 = Bits 0..2 von Byte 3 (ABAT und TXBWS dort bleiben 0)
    wr8(REG_C1CON + 3, (uint8_t)mode);
    for (int i = 0; i < 50; i++) {
        if (CON_OPMOD(rd32(REG_C1CON)) == mode) {
            return true;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    return false;
}

// Filter dürfen nur geändert werden, solange sie abgeschaltet sind (geht in jedem Modus).
static void set_filters(bool all)
{
    for (int n = 0; n < FILTERS; n++) {
        wr8(REG_FLTCON(n), 0);
    }
    if (all) {
        wr32(REG_FLTOBJ(0), 0);
        wr32(REG_MASK(0), 0);              // keine Bits vergleichen: alles annehmen
        wr8(REG_FLTCON(0), FLT_EN | RX_FIFO);
        return;
    }
    size_t n = can_decode_id_count < FILTERS ? can_decode_id_count : FILTERS;
    for (size_t i = 0; i < n; i++) {
        wr32(REG_FLTOBJ(i), can_decode_ids[i] & 0x7FFu);   // Standard-ID, EXIDE = 0
        wr32(REG_MASK(i), MASK_MIDE | 0x7FFu);             // alle 11 Bits + nur Standard-IDs
        wr8(REG_FLTCON(i), FLT_EN | RX_FIFO);
    }
}

// ---------- Empfang ----------

static void IRAM_ATTR int_isr(void *arg)
{
    BaseType_t woken = pdFALSE;
    vTaskNotifyGiveFromISR(s_task, &woken);
    if (woken) {
        portYIELD_FROM_ISR();
    }
}

// Liest ein Nachrichtenobjekt aus FIFO 1. false, wenn der FIFO leer ist.
static bool read_one(void)
{
    uint8_t st[8];   // C1FIFOSTA1 + C1FIFOUA1 in einem Zug
    if (rd(REG_FIFOSTA(RX_FIFO), st, sizeof st) != ESP_OK) {
        return false;
    }
    uint32_t sta = (uint32_t)st[0];
    if (sta & FIFOSTA_RXOVIF) {
        s_overflows++;
        wr8(REG_FIFOSTA(RX_FIFO), 0);       // RXOVIF löschen (übrige Bits nur lesbar)
    }
    if (!(sta & FIFOSTA_TFNRFNIF)) {
        return false;
    }
    uint16_t ua = (uint16_t)(st[4] | (st[5] << 8));
    uint8_t obj[16];                         // ID, Steuerwort, 8 Datenbytes (ohne Zeitstempel)
    if (rd((uint16_t)(RAM_START + ua), obj, sizeof obj) != ESP_OK) {
        return false;
    }
    wr8(REG_FIFOCON(RX_FIFO) + 1, FIFOCON_UINC_B1);

    uint32_t w0 = obj[0] | (obj[1] << 8) | (obj[2] << 16) | ((uint32_t)obj[3] << 24);
    uint32_t w1 = obj[4] | (obj[5] << 8) | (obj[6] << 16) | ((uint32_t)obj[7] << 24);
    bool ext = (w1 >> 4) & 1u;
    bool rtr = (w1 >> 5) & 1u;
    uint8_t dlc = (uint8_t)(w1 & 0x0F);
    uint32_t sid = w0 & 0x7FFu;
    uint32_t id = ext ? ((sid << 18) | ((w0 >> 11) & 0x3FFFFu)) : sid;
    if (!rtr) {
        s_cb(s_bus, id, ext, dlc > 8 ? 8 : dlc, obj + 8);
    }
    return true;
}

static void rx_task(void *arg)
{
    int got = 0;
    esp_task_wdt_add(NULL);
    for (;;) {
        esp_task_wdt_reset();
        // nINT bleibt low, solange der FIFO nicht leer ist, und liefert dann keine neue
        // Flanke. Deshalb nur warten, wenn nINT high ist (FIFO leer) oder der letzte Durchgang
        // nichts gelesen hat (nINT hängt low ohne Daten: nicht im Kreis drehen).
        // Der Timeout fängt verpasste Flanken ab.
        bool pending = gpio_get_level(PIN_CAN_INT) == 0;
        ulTaskNotifyTake(pdTRUE, (pending && got > 0) ? 0 : pdMS_TO_TICKS(20));

        // Der Lock hält spi_can_prepare_sleep() fern, solange ein Durchgang läuft
        xSemaphoreTake(s_rx_lock, portMAX_DELAY);
        got = 0;
        if (s_running) {
            while (got < 64 && read_one()) {
                got++;
            }
        }
        xSemaphoreGive(s_rx_lock);
        if (got == 64) {
            taskYIELD();
        }
    }
}

// ---------- öffentlich ----------

esp_err_t spi_can_start(uint8_t bus, can_rx_fn cb)
{
    s_cb = cb;
    s_bus = bus;
    s_lock = xSemaphoreCreateMutex();
    s_rx_lock = xSemaphoreCreateMutex();

    spi_bus_config_t bc = {
        .mosi_io_num = PIN_SPI_MOSI,
        .miso_io_num = PIN_SPI_MISO,
        .sclk_io_num = PIN_SPI_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    esp_err_t err = spi_bus_initialize(SPI2_HOST, &bc, SPI_DMA_DISABLED);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SPI-Bus: %s", esp_err_to_name(err));
        return err;
    }
    // SPI-Takt höchstens 0,85 * SYSCLK / 2 (Datenblatt): bei 20 MHz also 8,5 MHz
    spi_device_interface_config_t dc = {
        .clock_speed_hz = 8 * 1000 * 1000,
        .mode = 0,
        .spics_io_num = PIN_SPI_CS,
        .queue_size = 1,
    };
    err = spi_bus_add_device(SPI2_HOST, &dc, &s_dev);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SPI-Gerät: %s", esp_err_to_name(err));
        return err;
    }

    // Reset: danach Konfigurationsmodus
    uint8_t rst[2] = {INSTR_RESET << 4, 0};
    xfer(rst, NULL, 2);
    vTaskDelay(pdMS_TO_TICKS(3));

    int64_t until = esp_timer_get_time() + 50 * 1000;
    while (!(rd32(REG_OSC) & OSC_OSCRDY)) {
        if (esp_timer_get_time() > until) {
            ESP_LOGE(TAG, "Oszillator nicht bereit (OSC=0x%08lx): kein Chip oder kein Takt",
                     (unsigned long)rd32(REG_OSC));
            return ESP_ERR_NOT_FOUND;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }

    // SPI-Probe über ein Filterregister (im Reset-Zustand frei beschreibbar)
    wr32(REG_FLTOBJ(31), 0x1234567u);
    uint32_t probe = rd32(REG_FLTOBJ(31));
    wr32(REG_FLTOBJ(31), 0);
    if (probe != 0x1234567u) {
        ESP_LOGE(TAG, "SPI-Probe falsch (0x%08lx): MCP2518FD antwortet nicht", (unsigned long)probe);
        return ESP_ERR_NOT_FOUND;
    }
    ESP_LOGI(TAG, "gefunden, DEVID=0x%08lx", (unsigned long)rd32(REG_DEVID));

    if (CON_OPMOD(rd32(REG_C1CON)) != MODE_CONFIG && !set_mode(MODE_CONFIG)) {
        ESP_LOGE(TAG, "Konfigurationsmodus nicht erreicht");
        return ESP_ERR_INVALID_STATE;
    }

    // Kein Senden: Sende-Queue und Sende-Ereignis-FIFO aus (spart auch RAM im Chip)
    uint32_t con = rd32(REG_C1CON);
    con &= ~(CON_TXQEN | CON_STEF);
    wr32(REG_C1CON, con);

    // 500 kbit/s, Abtastpunkt 80 %: 1 + TSEG1 + TSEG2 Zeitquanten
#if CONFIG_TD_MCP_XTAL_MHZ == 40
    // 40 MHz / 80 TQ: TSEG1 63, TSEG2 16, SJW 16
    wr32(REG_C1NBTCFG, (0u << 24) | (62u << 16) | (15u << 8) | 15u);
#elif CONFIG_TD_MCP_XTAL_MHZ == 20
    // 20 MHz / 40 TQ: TSEG1 31, TSEG2 8, SJW 8
    wr32(REG_C1NBTCFG, (0u << 24) | (30u << 16) | (7u << 8) | 7u);
#else
#error "CONFIG_TD_MCP_XTAL_MHZ muss 20 oder 40 sein"
#endif

    // FIFO 1: Empfang, 32 Nachrichten, 8 Byte Nutzdaten, Interrupt solange nicht leer
    wr32(REG_FIFOCON(RX_FIFO), FIFOCON_FSIZE(32) | FIFOCON_TFNRFNIE);
    set_filters(false);
    wr32(REG_C1INT, INT_RXIE);

    xTaskCreate(rx_task, "mcp_rx", 4096, NULL, 10, &s_task);

    gpio_config_t io = {
        .pin_bit_mask = 1ULL << PIN_CAN_INT,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&io);
    err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "ISR-Dienst: %s (nur Abfrage alle 20 ms)", esp_err_to_name(err));
    } else {
        gpio_isr_handler_add(PIN_CAN_INT, int_isr, NULL);
    }

    if (!set_mode(MODE_LISTEN)) {
        ESP_LOGE(TAG, "Listen-only-Modus nicht erreicht (C1CON=0x%08lx)", (unsigned long)rd32(REG_C1CON));
        return ESP_ERR_INVALID_STATE;
    }
    s_running = true;
    ESP_LOGI(TAG, "Bus %u an CAN A: 500 kbit/s (Quarz %d MHz), nur mithören", bus,
             CONFIG_TD_MCP_XTAL_MHZ);
    return ESP_OK;
}

void spi_can_set_accept_all(bool all)
{
    if (!s_running) {
        return;
    }
    set_filters(all);
    ESP_LOGI(TAG, "Filter: %s", all ? "alle IDs" : "Anzeige-IDs");
}

int spi_can_prepare_sleep(void)
{
    if (!s_running) {
        return -1;
    }
    // Erst einen laufenden Empfangsdurchgang abwarten, dann anhalten: sonst könnte die
    // Task nach dem FIFO-Reset noch UINC schreiben und die FIFO-Zeiger verstellen.
    xSemaphoreTake(s_rx_lock, portMAX_DELAY);
    s_running = false;
    // FIFO leeren, damit nINT high geht und erst der nächste Frame weckt.
    // Der Chip bleibt im Listen-only-Modus und empfängt im Tiefschlaf des ESP32 weiter.
    wr8(REG_FIFOCON(RX_FIFO) + 1, FIFOCON_FRESET_B1);
    for (int i = 0; i < 10 && (rd32(REG_FIFOCON(RX_FIFO)) & (1u << 10)); i++) {
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    xSemaphoreGive(s_rx_lock);
    return PIN_CAN_INT;
}

uint32_t spi_can_overflows(void)
{
    return s_overflows;
}

int spi_can_opmod(void)
{
    if (!s_dev) {
        return -1;
    }
    uint8_t b[4];
    if (rd(REG_C1CON, b, sizeof b) != ESP_OK) {
        return -1;  // nicht 0 melden: OPMOD 0 hieße "normal"
    }
    uint32_t v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) |
                 ((uint32_t)b[3] << 24);
    return (int)CON_OPMOD(v);
}

const char *spi_can_name(void)
{
    return "MCP2518FD";
}

#endif

// Display-Start ohne bsp_display_start(): Panel und Helligkeit wie im Board-Paket, aber mit
// eigenem Senden, damit ein geänderter Bereich erst fertig gerechnet und dann am Stück ans Panel
// geht. Touch wird nicht eingerichtet (keine Bedienung über den Bildschirm).
//
// Warum: Das Board-Paket gibt LVGL Puffer von 50 Zeilen. Ein großer Bereich (z. B. das
// Totwinkel-Dreieck) wird dann Streifen für Streifen gerechnet und gesendet, und man sieht ihn
// sich aufbauen. Mit Puffern in voller Bildhöhe rechnet LVGL den ganzen Bereich zuerst. Ihn in
// einem Stück zu senden scheitert aber: esp_lcd setzt SPI_TRANS_DMA_USE_PSRAM nicht, also kopiert
// der SPI-Treiber jede Übertragung aus dem PSRAM in internes RAM, und das reicht für große Bereiche
// nicht (ESP_ERR_NO_MEM, am 08.12.2026 ausprobiert). Deshalb sendet display_draw() in Stücken von
// höchstens CHUNK_BYTES; LVGL erfährt erst nach dem letzten Stück, dass der Puffer frei ist.
// Echtes VSync ginge nur über den TE-Ausgang des Panels, den das Board nicht herausführt.

#include "display.h"

#include "freertos/FreeRTOS.h"
#include "esp_attr.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"

#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "esp_lv_adapter.h"

static const char *TAG = "display";

#define CHUNK_BYTES (12 * 1024)  // je Stück, so viel internes RAM braucht der SPI-Treiber dafür

static lv_display_t *s_disp;
static volatile uint32_t s_chunks_left;

// Das CO5300 braucht Bereiche ab gerader Zeile/Spalte mit gerader Breite und Höhe
// (wie rounder_event_cb im Board-Paket)
static void rounder_cb(lv_event_t *e)
{
    lv_area_t *a = (lv_area_t *)lv_event_get_param(e);
    a->x1 = (a->x1 >> 1) << 1;
    a->y1 = (a->y1 >> 1) << 1;
    a->x2 = ((a->x2 >> 1) << 1) + 1;
    a->y2 = ((a->y2 >> 1) << 1) + 1;
}

static esp_err_t display_draw(lv_display_t *disp, esp_lcd_panel_handle_t panel, int x0, int y0,
                              int x1, int y1, const void *map, void *ctx)
{
    (void)disp;
    (void)ctx;
    int row_bytes = (x1 - x0) * 2;
    int rows = CHUNK_BYTES / row_bytes;
    rows = rows < 2 ? 2 : rows & ~1;  // gerade, damit jedes Stück auf gerader Zeile beginnt
    int n = (y1 - y0 + rows - 1) / rows;
    s_chunks_left = (uint32_t)n;
    const uint8_t *p = (const uint8_t *)map;
    for (int y = y0; y < y1; y += rows) {
        int ye = y + rows < y1 ? y + rows : y1;
        esp_err_t err = esp_lcd_panel_draw_bitmap(panel, x0, y, x1, ye, p);
        if (err != ESP_OK) {
            // Was schon unterwegs ist, meldet sich noch; den Rest meldet der Adapter selbst
            s_chunks_left = 0;
            return err;
        }
        p += (size_t)(ye - y) * row_bytes;
    }
    return ESP_OK;
}

// Ersetzt den Rückruf des Adapters: erst nach dem letzten Stück ist der Puffer frei
static bool IRAM_ATTR on_color_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *ed,
                                    void *ctx)
{
    (void)io;
    (void)ed;
    (void)ctx;
    uint32_t left = s_chunks_left;
    if (left > 1) {
        s_chunks_left = left - 1;
        return false;
    }
    s_chunks_left = 0;
    return esp_lv_adapter_display_notify_color_trans_done_from_isr(s_disp);
}

lv_display_t *display_start(void)
{
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_panel_io_handle_t io = NULL;
    const bsp_display_config_t bsp_cfg = {
        .max_transfer_sz = BSP_LCD_H_RES * BSP_LCD_V_RES * BSP_LCD_BITS_PER_PIXEL / 8,
    };
    const esp_lv_adapter_config_t lv_cfg = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    if (esp_lv_adapter_init(&lv_cfg) != ESP_OK || bsp_display_new(&bsp_cfg, &panel, &io) != ESP_OK) {
        ESP_LOGE(TAG, "Panel-Start fehlgeschlagen");
        return NULL;
    }

    bsp_display_brightness_set(0);  // dunkel, bis das erste Bild steht (ui.c)

    esp_lv_adapter_display_config_t disp_cfg = {
        .panel = panel,
        .panel_io = io,
        .profile = {
            .interface = ESP_LV_ADAPTER_PANEL_IF_OTHER,
            .rotation = ESP_LV_ADAPTER_ROTATE_0,
            .hor_res = BSP_LCD_H_RES,
            .ver_res = BSP_LCD_V_RES,
            .buffer_height = BSP_LCD_V_RES,  // ganzer Bereich wird vor dem Senden gerechnet
            .use_psram = true,
            .enable_ppa_accel = false,
            .require_double_buffer = true,
        },
        .tear_avoid_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_NONE,
    };
    s_disp = esp_lv_adapter_register_display(&disp_cfg);
    if (!s_disp) {
        ESP_LOGE(TAG, "LVGL-Display fehlgeschlagen");
        return NULL;
    }
    lv_display_add_event_cb(s_disp, rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);

    const esp_lv_adapter_draw_bitmap_callbacks_t cbs = {.custom_draw_bitmap = display_draw};
    esp_lv_adapter_set_draw_bitmap_callbacks(s_disp, &cbs, NULL);
    const esp_lcd_panel_io_callbacks_t io_cbs = {.on_color_trans_done = on_color_done};
    esp_lcd_panel_io_register_event_callbacks(io, &io_cbs, NULL);

    // Der leere Bildschirm ist bei LVGL weiß, und die LVGL-Task zeichnet ihn womöglich schon, bevor
    // ui_init() an die Reihe kommt
    lv_obj_t *scr = lv_display_get_screen_active(s_disp);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    if (esp_lv_adapter_start() != ESP_OK) {
        ESP_LOGE(TAG, "LVGL-Task fehlgeschlagen");
        return NULL;
    }
    return s_disp;
}

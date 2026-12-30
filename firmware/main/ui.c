#include "ui.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "lvgl.h"
#include "esp_timer.h"
#include "sdkconfig.h"

#include "buttons.h"
#include "can_decode.h"
#include "car_state.h"
#include "car_fade.h"
#include "driver_page.h"
#include "power_avg.h"
#include "espnow_link.h"
#include "ota_progress.h"

LV_FONT_DECLARE(td_font_speed);   // Plus Jakarta Sans 348 px, 85 % breit, gleich breite Ziffern, A/B = schmale 1/2
LV_FONT_DECLARE(td_font_clock);   // 120 px, Ziffern und ':'
LV_FONT_DECLARE(td_font_num48);   // 56 px, Ziffern ':,.-'
LV_FONT_DECLARE(td_font_text28);  // Text mit Umlauten
LV_FONT_DECLARE(td_font_text20);

#define SCREEN_W 480
#define SCREEN_H 480
#define LIGHT_UP_MS 150  // so lange nach dem Start dunkel
#define STALE_US (3 * 1000 * 1000)  // Daten älter als 3 s: nicht mehr anzeigen

#define COL_TEXT      lv_color_hex(0xF0F0F0)
#define COL_DIM       lv_color_hex(0x707070)
#define COL_ARROW     lv_color_hex(0x00D25A)
#define COL_SIGN_RED  lv_color_hex(0xE02020)

// ---------- Blinkerpfeil (eigenes Zeichnen, braucht keinen Bildpuffer) ----------

typedef struct {
    lv_obj_t *obj;
    bool right;
    uint8_t phase;  // IND_*
} arrow_t;

static void arrow_draw_cb(lv_event_t *e)
{
    arrow_t *a = (arrow_t *)lv_event_get_user_data(e);
    // Nur die helle Phase zeichnen: in der dunklen bleibt der Hintergrund (Schilder) sichtbar
    if (a->phase != IND_LIT) {
        return;
    }
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t c;
    lv_obj_get_coords(a->obj, &c);
    int32_t w = lv_area_get_width(&c);
    int32_t h = lv_area_get_height(&c);
    int32_t ym = c.y1 + h / 2;
    lv_color_t col = COL_ARROW;

    lv_draw_triangle_dsc_t tri;
    lv_draw_triangle_dsc_init(&tri);
    tri.color = col;
    tri.opa = LV_OPA_COVER;
    int32_t head = (w * 55) / 100;
    if (a->right) {
        tri.p[0].x = c.x2;          tri.p[0].y = ym;
        tri.p[1].x = c.x2 - head;   tri.p[1].y = c.y1;
        tri.p[2].x = c.x2 - head;   tri.p[2].y = c.y2;
    } else {
        tri.p[0].x = c.x1;          tri.p[0].y = ym;
        tri.p[1].x = c.x1 + head;   tri.p[1].y = c.y1;
        tri.p[2].x = c.x1 + head;   tri.p[2].y = c.y2;
    }
    lv_draw_triangle(layer, &tri);

    lv_draw_rect_dsc_t r;
    lv_draw_rect_dsc_init(&r);
    r.bg_color = col;
    r.bg_opa = LV_OPA_COVER;
    r.radius = 4;
    lv_area_t shaft;
    shaft.y1 = ym - h / 5;
    shaft.y2 = ym + h / 5;
    if (a->right) {
        shaft.x1 = c.x1;
        shaft.x2 = c.x2 - head + 2;
    } else {
        shaft.x1 = c.x1 + head - 2;
        shaft.x2 = c.x2;
    }
    lv_draw_rect(layer, &r, &shaft);
}

#if CONFIG_TD_LAYOUT_DRIVE
#define ARROW_X 12   // Abstand zum seitlichen Rand
#define ARROW_W 204  // Fahrt: große Pfeile über der Geschwindigkeit
#define ARROW_H 144
#define ARROW_Y 14
#else
#define ARROW_X 16
#define ARROW_W 110
#define ARROW_H 84
#define ARROW_Y 40
#endif

__attribute__((unused))  // im Layout "Leistung" ohne Pfeile
static void arrow_create(arrow_t *a, lv_obj_t *parent, bool right, int32_t x, int32_t y)
{
    a->right = right;
    a->phase = IND_OFF;
    a->obj = lv_obj_create(parent);
    lv_obj_remove_style_all(a->obj);
    lv_obj_set_size(a->obj, ARROW_W, ARROW_H);
    lv_obj_set_pos(a->obj, x, y);
    lv_obj_add_event_cb(a->obj, arrow_draw_cb, LV_EVENT_DRAW_MAIN, a);
}

static void arrow_set(arrow_t *a, uint8_t phase)
{
    if (!a->obj) {
        return;  // Layout ohne Pfeile
    }
    if (a->phase != phase) {
        a->phase = phase;
        lv_obj_invalidate(a->obj);
    }
}

// ---------- gemeinsame Elemente ----------

static lv_obj_t *s_root;      // alles hängt hier
static arrow_t s_arrow_l, s_arrow_r;
static ui_brightness_fn s_set_brightness;
static int s_bright_cur = CONFIG_TD_BRIGHTNESS;  // Nachtmodus: brightness_update()
static int s_fade_pct = 100;                     // Blende beim Seitenwechsel ("Fahrt")

static bool s_lit;                               // erst wenn das erste Bild gezeichnet ist

static void brightness_apply(void)
{
    if (s_lit && s_set_brightness) {
        s_set_brightness((uint8_t)(s_bright_cur * s_fade_pct / 100));
    }
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *font, lv_color_t col)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, col, 0);
    lv_label_set_text(l, "");
    return l;
}

// Text nur setzen, wenn er sich ändert (spart Neuzeichnen)
static void set_text(lv_obj_t *l, const char *txt)
{
    const char *cur = lv_label_get_text(l);
    if (!cur || strcmp(cur, txt) != 0) {
        lv_label_set_text(l, txt);
    }
}

// ---------- Totwinkel ----------
//
// Den linken Totwinkel zeigt das linke Display (Fahrt) am linken Rand, den rechten das rechte
// (Leistung) am rechten: Die Warnung steht auf der Seite, auf der das andere Auto fährt. Zwei Teile:
// ein Leuchtstreifen über die volle Höhe, vom Bildrand zur Bildmitte exponentiell abklingend (fällt im
// Augenwinkel auf), und ein Auto von oben in der unteren Ecke (sagt beim Hinsehen, was los ist).
// Das Auto ist immer orange und blinkt langsam. Warnung: Streifen fest rot. Starke Warnung:
// Streifen orange und im selben Takt pulsierend. Weich statt hart an/aus. Liegt über allem.

LV_IMAGE_DECLARE(td_icon_car_top);

// Totwinkel: nur das Display "Fahrt", für beide Seiten (bis 12/2026 rechts auf "Leistung")
#define BSD_ON         CONFIG_TD_LAYOUT_DRIVE

static bool s_chg_shown;  // Lade-Animation an (chg_update); Seite 3 zeigt dann Lader und Kühlmittel

#define BSD_GLOW_W     (SCREEN_W / 2)  // Leuchtstreifen: vom Rand bis zur Mitte auslaufend
#define BSD_CAR_PX     96      // Symbol (tools/make_icons.py)
#define BSD_CAR_X      40      // Abstand Symbol - seitlicher Rand (Eckenrundung des Panels)
#define BSD_CAR_Y      32      // Abstand Symbol - unterer Rand
#define BSD_FADE_US    300000  // weich einblenden
#define BSD_SLOW_US    1200000 // Blinken/Pulsieren: hell -> dunkel -> hell in 1,2 s
#define BSD_GLOW_MIN   25      // Deckkraft des Streifens im Tief in % (nur starke Warnung)
#define BSD_CAR_MIN    20      // Deckkraft des Autos im Tief in %
#define COL_BSD        lv_color_hex(0xD81414)  // kräftiges Rot
#define BSD_GRAD_N     8       // Stützpunkte des Verlaufs (CONFIG_LV_GRADIENT_MAX_STOPS)
#define BSD_GRAD_K     3.5f    // Deckkraft fällt mit exp(-K * Abstand/Breite): innen noch ~3 %
#define COL_BSD2       lv_color_hex(0xFF7A00)  // orange
#define COL_BSD_CAR    lv_color_hex(0xFFA030)  // Auto, bei beiden Stufen

typedef struct {
    lv_obj_t *glow, *car;
    lv_grad_dsc_t grad;  // der Stil merkt sich nur den Zeiger
    bool right;
    int64_t since, pulse_since;
    uint8_t level;
    lv_opa_t opa_glow, opa_car;
} bsd_t;
__attribute__((unused)) static bsd_t s_bsd[2];  // 0 links, 1 rechts

// Verlauf in Farbe c: am Bildrand deckend, zur Mitte hin exponentiell abfallend
static void bsd_grad_set(bsd_t *b, lv_color_t c)
{
    lv_color_t col[BSD_GRAD_N];
    lv_opa_t opa[BSD_GRAD_N];
    uint8_t frac[BSD_GRAD_N];
    for (int i = 0; i < BSD_GRAD_N; i++) {
        float f = (float)i / (BSD_GRAD_N - 1);  // 0 links .. 1 rechts im Streifen
        float dist = b->right ? 1.0f - f : f;
        col[i] = c;
        opa[i] = (lv_opa_t)lroundf(LV_OPA_COVER * expf(-BSD_GRAD_K * dist));
        frac[i] = (uint8_t)(255 * i / (BSD_GRAD_N - 1));
    }
    lv_grad_init_stops(&b->grad, col, opa, frac, BSD_GRAD_N);
    lv_grad_horizontal_init(&b->grad);
    lv_obj_set_style_bg_grad(b->glow, &b->grad, 0);
}

__attribute__((unused))  // "Leistung" und Reise: ohne Totwinkel
static void bsd_create(bsd_t *b, bool right)
{
    b->right = right;
    b->glow = lv_obj_create(s_root);
    lv_obj_remove_style_all(b->glow);
    lv_obj_set_size(b->glow, BSD_GLOW_W, SCREEN_H);
    lv_obj_set_pos(b->glow, right ? SCREEN_W - BSD_GLOW_W : 0, 0);
    lv_obj_set_style_bg_opa(b->glow, LV_OPA_COVER, 0);
    lv_obj_set_hidden(b->glow, true);

    b->car = lv_image_create(s_root);
    lv_image_set_src(b->car, &td_icon_car_top);
    lv_obj_set_style_image_recolor_opa(b->car, LV_OPA_COVER, 0);
    lv_obj_set_pos(b->car, right ? SCREEN_W - BSD_CAR_X - BSD_CAR_PX : BSD_CAR_X,
                   SCREEN_H - BSD_CAR_Y - BSD_CAR_PX);
    lv_obj_set_hidden(b->car, true);
}

__attribute__((unused))
static void bsd_update(bsd_t *b, uint8_t level, int64_t now)
{
    if (!b->glow) {
        return;
    }
    if (level != BSD_WARN && level != BSD_WARN2) {
        lv_obj_set_hidden(b->glow, true);
        lv_obj_set_hidden(b->car, true);
        return;
    }
    if (lv_obj_is_hidden(b->glow)) {
        b->since = now;
        b->level = BSD_NONE;
        b->opa_glow = b->opa_car = 0;
        b->pulse_since = now;  // Blinken beginnt hell und läuft beim Stufenwechsel ohne Sprung weiter
        lv_obj_set_style_image_recolor(b->car, COL_BSD_CAR, 0);
        lv_obj_set_style_opa(b->glow, 0, 0);
        lv_obj_set_style_opa(b->car, 0, 0);
        lv_obj_set_hidden(b->glow, false);
        lv_obj_set_hidden(b->car, false);
    }
    if (level != b->level) {
        bsd_grad_set(b, level == BSD_WARN2 ? COL_BSD2 : COL_BSD);
        b->level = level;
    }
    bool strong = level == BSD_WARN2;
    int64_t t = now - b->pulse_since;
    float slow = 0.5f + 0.5f * cosf(2.0f * (float)M_PI * (float)(t % BSD_SLOW_US) / BSD_SLOW_US);
    float glow = strong ? BSD_GLOW_MIN + (100 - BSD_GLOW_MIN) * slow : 100.0f;  // in %
    float car = BSD_CAR_MIN + (100 - BSD_CAR_MIN) * slow;
    int64_t age = now - b->since;
    float fade = age < BSD_FADE_US ? (float)age / BSD_FADE_US : 1.0f;
    lv_opa_t og = (lv_opa_t)(fade * glow * LV_OPA_COVER / 100);
    lv_opa_t oc = (lv_opa_t)(fade * car * LV_OPA_COVER / 100);
    if (og != b->opa_glow) {
        b->opa_glow = og;
        lv_obj_set_style_opa(b->glow, og, 0);
    }
    if (oc != b->opa_car) {
        b->opa_car = oc;
        lv_obj_set_style_opa(b->car, oc, 0);
    }
}

// ---------- Rundes Schild: Tempolimit, Wunschgeschwindigkeit (beide Anzeigen) ----------

#define COL_LIM_RED   lv_color_hex(0xD21E1E)
#define COL_LIM_GREY  lv_color_hex(0x8C8C8C)
#define COL_LIM_BLUE  lv_color_hex(0x3D9BFF)  // wie der Tempomat auf "Fahrt"
#define LIM_RING_DIV  10                      // Ring = 1/10 des Durchmessers

// Schild mit Mittelpunkt c und Radius r: Ring in col, Zahl v weiß auf Schwarz; filled: ganz in col,
// Zahl weiß. v == 0: unbegrenzt (dünner grauer Ring mit fünf Schrägstrichen), v < 0: "--".
__attribute__((unused))
static void sign_draw(lv_layer_t *layer, lv_point_t c, int32_t r, int v, lv_color_t col, bool filled,
                      const lv_font_t *f)
{
    int32_t ring = 2 * r / LIM_RING_DIV;
    bool unlimited = v == 0;

    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.center = c;
    d.radius = r;
    d.width = unlimited ? ring / 3 : filled ? r : ring;
    d.start_angle = 0;
    d.end_angle = 360;
    d.color = unlimited ? COL_LIM_GREY : col;
    d.opa = LV_OPA_COVER;
    lv_draw_arc(layer, &d);

    if (unlimited) {
        // fünf Schrägstriche von links unten nach rechts oben, innen im Kreis
        float ri = r - d.width - ring / 3;
        float gap = 2.0f * r / 13.0f, k = (float)M_SQRT1_2;
        lv_draw_line_dsc_t l;
        lv_draw_line_dsc_init(&l);
        l.color = COL_LIM_GREY;
        l.opa = LV_OPA_COVER;
        l.width = LV_MAX(2, r / 16);
        l.round_start = l.round_end = 1;
        for (int s = -2; s <= 2; s++) {
            float off = s * gap, h = sqrtf(ri * ri - off * off);
            float px = c.x + off * k, py = c.y + off * k;  // Lot auf die Linie, Richtung (1, 1)
            l.p1.x = (lv_value_precise_t)(px - h * k);
            l.p1.y = (lv_value_precise_t)(py + h * k);
            l.p2.x = (lv_value_precise_t)(px + h * k);
            l.p2.y = (lv_value_precise_t)(py - h * k);
            lv_draw_line(layer, &l);
        }
        return;
    }

    char buf[8];
    if (v > 0) {
        snprintf(buf, sizeof buf, "%d", v);
    } else {
        strcpy(buf, "--");
    }
    // senkrecht mittig nach der Tinte der Null bzw. des Strichs
    lv_font_glyph_dsc_t g;
    lv_font_get_glyph_dsc(f, &g, v > 0 ? '0' : '-', 0);
    int32_t ink_mid = f->line_height - f->base_line - g.box_h - g.ofs_y + g.box_h / 2;
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.text = buf;
    t.text_local = 1;
    t.font = f;
    t.color = lv_color_white();
    t.opa = LV_OPA_COVER;
    t.align = LV_TEXT_ALIGN_CENTER;
    lv_area_t ta = {c.x - r, c.y - ink_mid, c.x + r, c.y - ink_mid + f->line_height - 1};
    lv_draw_label(layer, &t, &ta);
}

// ---------- Anzeige "Fahrt" ----------

#if CONFIG_TD_LAYOUT_DRIVE

// Nur Geschwindigkeit, so groß wie möglich und rechtsbündig, darüber die Blinkerpfeile. Die
// Schrift (Plus Jakarta Sans, fonts/make_tnum.py) bleibt immer gleich groß. Einer und Zehner
// stehen in festen Zellen (Ziffern gleich breit, die 1 ohne Fuß mittig), damit die Zahl beim
// Zählen nicht zuckt; die Hunderter-Ziffer steht rechtsbündig davor, als schmale 1 bzw. 2 (in
// der Schrift auf 'A' und 'B' gelegt). Passt "1xx" oder "2xx" nicht in die Breite, wird die
// ganze Zahl zum rechten Rand hin verkleinert.

#define SPEED_GAP    4     // Abstand Pfeile - Zahl
#define SPEED_AVAIL  (SCREEN_W - 8)  // breiter: "2xx" käme unten links in die Eckenrundung
#define SPEED_HOLD_US 500000  // Zahl wechselt höchstens alle 0,5 s, sonst flackert die letzte Stelle

LV_IMAGE_DECLARE(car_tesla);  // tools/make_car.py
LV_FONT_DECLARE(td_font_sign);    // 61 px: Zahl in den Schildern über der Geschwindigkeit (Seite 1)
LV_FONT_DECLARE(td_font_dial);    // 123 px: Zahl in der Skala (Seite 2)
LV_FONT_DECLARE(td_font_dial_s);  // 87 px: dito mit Spurlinien daneben
LV_FONT_DECLARE(td_font_scale);   // 34 px: Beschriftung der Skala

// Seite 1: über der Zahl links das Tempolimit der Kamera als Schild, rechts bei Tempomat die
// Wunschgeschwindigkeit (Kreis blau gefüllt, "--" unbekannt), mit Autosteer je ein senkrechter
// blauer Strich links und rechts daneben. Die Blinkerpfeile liegen darüber.
#define COL_ACC        COL_LIM_BLUE
#define LANE_W         9       // Strichbreite der Spurlinien
#define SIGN_D         164     // Durchmesser der Schilder
#define SIGN_CY        (ARROW_Y + ARROW_H / 2)
#define SIGN_CX_L      (ARROW_X + ARROW_W / 2)           // mittig unter den Blinkerpfeilen
#define SIGN_CX_R      (SCREEN_W - ARROW_X - ARROW_W / 2)
#define SIGN_LANE_GAP  14      // Spurstrich: Abstand zum Kreis
#define SIGN_LANE_H    120

// Seite 2: Skala 0..180 km/h von 190° bis 170° (0° oben, im Uhrzeigersinn)
#define DIAL_VMAX      180
#define DIAL_A0        190
#define DIAL_SPAN      340
#define DIAL_R         223     // Mitte der Kreislinie
#define DIAL_W         18      // Breite der Kreislinie und des Zeigers
#define DIAL_NEEDLE_R0 124     // Zeiger beginnt hier (innen bleibt die Zahl frei)
#define DIAL_NEEDLE_R1 (SCREEN_W / 2)  // und endet am Displayrand (oben, unten, links, rechts)
#define DIAL_LABEL_R   156
#define DIAL_TICK_R0   196     // Striche alle 10 km/h beginnen hier,
#define DIAL_TICK_R0_L 184     // die beschrifteten weiter innen
#define COL_DIAL_GREY  lv_color_hex(0x3A3A3A)
#define COL_DIAL_WHITE lv_color_hex(0xE8E8E8)
#define COL_DIAL_TICK  lv_color_hex(0x8A8A8A)
#define COL_LIM_DARK   lv_color_hex(0xD02A2A)  // Tortenstück ab dem Tempolimit
#define COL_LIM_OVER   lv_color_hex(0xFF8080)  // davon der überschrittene Teil
#define COL_NEEDLE     lv_color_hex(0xFFC800)  // sattes Gelb
#define COL_NEEDLE_OVER lv_color_hex(0xFFA040)  // über dem Tempolimit: hellorange

static lv_obj_t *s_signs, *s_dial;
#define DRIVE_PAGES 2
static int s_drive_page;  // 0 Zahl, 1 Skala (Taste, je Fahrer gemerkt)

// Was Seite 1 (Block) und Seite 2 (Skala) zeigen
typedef struct {
    int16_t v;       // gehaltene Geschwindigkeit, -1 keine
    int16_t lim;     // Tempolimit der Kamera, 0 unbegrenzt, -1 unbekannt
    int16_t set;     // Wunschgeschwindigkeit, -1 unbekannt
    bool acc, lanes, over;  // over: schneller als das Tempolimit (Zeiger hellorange statt gelb)
    bool rev;        // Rückwärtsgang: "-" vor der Zahl
} drive_view_t;
static drive_view_t s_view = {.v = -1, .lim = -1, .set = -1};

// Abstand Zeilenoberkante -> Oberkante der Tinte von '8' und deren Höhe
static void ink_8(const lv_font_t *f, int32_t *off, int32_t *h)
{
    lv_font_glyph_dsc_t g;
    lv_font_get_glyph_dsc(f, &g, '8', 0);
    *off = f->line_height - f->base_line - g.box_h - g.ofs_y;
    *h = g.box_h;
}

static void draw_text(lv_layer_t *layer, const lv_font_t *f, lv_color_t col, const char *txt,
                      int32_t x, int32_t y, lv_text_align_t align, int32_t w)
{
    lv_draw_label_dsc_t t;
    lv_draw_label_dsc_init(&t);
    t.font = f;
    t.color = col;
    t.text = txt;
    t.text_local = 1;
    t.align = align;
    lv_area_t a = {x, y, x + w - 1, y + f->line_height - 1};
    lv_draw_label(layer, &t, &a);
}

static void draw_seg(lv_layer_t *layer, lv_color_t col, int32_t w, float x0, float y0, float x1,
                     float y1, bool round)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = col;
    d.width = w;
    d.round_start = d.round_end = round;
    d.p1.x = (lv_value_precise_t)x0;
    d.p1.y = (lv_value_precise_t)y0;
    d.p2.x = (lv_value_precise_t)x1;
    d.p2.y = (lv_value_precise_t)y1;
    lv_draw_line(layer, &d);
}

static void signs_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    int32_t r = SIGN_D / 2;
    if (s_view.lim >= 0) {
        lv_point_t c = {a.x1 + SIGN_CX_L, a.y1 + SIGN_CY};
        sign_draw(layer, c, r, s_view.lim, COL_LIM_RED, false, &td_font_sign);
    }
    if (s_view.acc) {
        lv_point_t c = {a.x1 + SIGN_CX_R, a.y1 + SIGN_CY};
        sign_draw(layer, c, r, s_view.set > 0 ? s_view.set : -1, COL_ACC, true, &td_font_sign);
        if (s_view.lanes) {
            for (int k = -1; k <= 1; k += 2) {
                float x = c.x + k * (r + SIGN_LANE_GAP);
                draw_seg(layer, COL_ACC, LANE_W, x, c.y - SIGN_LANE_H / 2, x, c.y + SIGN_LANE_H / 2,
                         true);
            }
        }
    }
}

static float dial_rad(int32_t v)
{
    if (v < 0) {
        v = 0;
    }
    if (v > DIAL_VMAX) {
        v = DIAL_VMAX;
    }
    return (DIAL_A0 + (float)DIAL_SPAN * v / DIAL_VMAX) * (float)M_PI / 180.0f;
}

static void dial_pt(float a, float r, int32_t cx, int32_t cy, float *x, float *y)
{
    *x = cx + r * sinf(a);
    *y = cy - r * cosf(a);
}

// Bogen bzw. Tortenstück (width = radius) von v0 bis v1; LVGL zählt ab 3 Uhr
static void dial_arc(lv_layer_t *layer, lv_point_t c, int32_t v0, int32_t v1, int32_t radius,
                     int32_t width, lv_color_t col)
{
    if (v1 <= v0) {
        return;
    }
    float d0 = DIAL_A0 + (float)DIAL_SPAN * v0 / DIAL_VMAX - 90.0f;
    float d1 = DIAL_A0 + (float)DIAL_SPAN * v1 / DIAL_VMAX - 90.0f;
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = col;
    d.center = c;
    d.radius = radius;
    d.width = width;
    d.start_angle = fmodf(d0 + 720.0f, 360.0f);
    d.end_angle = fmodf(d1 + 720.0f, 360.0f);
    lv_draw_arc(layer, &d);
}

// Zahl in festen Zellen wie Seite 1: Platz für "1xx" reserviert, dieser Block mittig
typedef struct {
    const lv_font_t *f;
    int32_t pen, cell, adv_a, top, ink_h, ink_l, ink_r;
} dial_num_t;

static dial_num_t dial_num(int32_t cx, int32_t cy, bool lanes)
{
    dial_num_t n;
    n.f = lanes ? &td_font_dial_s : &td_font_dial;
    lv_font_glyph_dsc_t ga, g0;
    lv_font_get_glyph_dsc(n.f, &ga, 'A', 0);
    lv_font_get_glyph_dsc(n.f, &g0, '0', 0);
    n.adv_a = lv_font_get_glyph_width(n.f, 'A', 0);
    n.cell = lv_font_get_glyph_width(n.f, '0', 0);
    int32_t w = n.adv_a - ga.ofs_x + n.cell + g0.ofs_x + g0.box_w;  // Tinte von "1" bis Einer
    n.pen = cx - w / 2 - ga.ofs_x;
    n.ink_l = n.pen + ga.ofs_x;
    n.ink_r = n.ink_l + w;
    int32_t off;
    ink_8(n.f, &off, &n.ink_h);
    n.top = cy - n.ink_h / 2 - off;  // Zeilenoberkante
    return n;
}

static void dial_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    lv_point_t c = {a.x1 + SCREEN_W / 2, a.y1 + SCREEN_H / 2};
    const drive_view_t *w = &s_view;
    int32_t v = w->v < 0 ? 0 : w->v;
    int32_t r_out = DIAL_R + DIAL_W / 2;
    float x0, y0, x1, y1;

    // Tempolimit: Tortenstück von der Mitte bis zum Rand, der überschrittene Teil hellrot
    if (w->lim > 0 && w->lim < DIAL_VMAX) {
        dial_arc(layer, c, w->lim, DIAL_VMAX, r_out, r_out, COL_LIM_DARK);
        if (v > w->lim) {
            dial_arc(layer, c, w->lim, v > DIAL_VMAX ? DIAL_VMAX : v, r_out, r_out, COL_LIM_OVER);
        }
    }
    // Kreislinie: grau, bis zur Geschwindigkeit weiß
    dial_arc(layer, c, 0, DIAL_VMAX, r_out, DIAL_W, COL_DIAL_GREY);
    dial_arc(layer, c, 0, v > DIAL_VMAX ? DIAL_VMAX : v, r_out, DIAL_W, COL_DIAL_WHITE);
    // Striche alle 10 km/h, schwarze Trennfugen in der Kreislinie
    static const int16_t labels[] = {30, 50, 80, 100, 130, 150, 180};
    for (int32_t t = 0; t <= DIAL_VMAX; t += 10) {
        bool big = false;
        for (size_t i = 0; i < sizeof labels / sizeof labels[0]; i++) {
            big |= labels[i] == t;
        }
        float r = dial_rad(t);
        dial_pt(r, DIAL_R - DIAL_W / 2, c.x, c.y, &x0, &y0);
        dial_pt(r, r_out, c.x, c.y, &x1, &y1);
        draw_seg(layer, lv_color_black(), big ? 5 : 3, x0, y0, x1, y1, false);
        dial_pt(r, big ? DIAL_TICK_R0_L : DIAL_TICK_R0, c.x, c.y, &x0, &y0);
        dial_pt(r, DIAL_R - DIAL_W / 2 - 2, c.x, c.y, &x1, &y1);
        draw_seg(layer, big ? COL_TEXT : COL_DIAL_TICK, big ? 6 : 3, x0, y0, x1, y1, false);
    }
    // Zeiger über Kreislinie und Strichen, unter den Zahlen
    if (w->v >= 0) {
        float r = dial_rad(v);
        dial_pt(r, DIAL_NEEDLE_R0, c.x, c.y, &x0, &y0);
        dial_pt(r, DIAL_NEEDLE_R1, c.x, c.y, &x1, &y1);
        draw_seg(layer, w->over ? COL_NEEDLE_OVER : COL_NEEDLE, DIAL_W, x0, y0, x1, y1, true);
    }
    // Beschriftung
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; i++) {
        char buf[8];
        snprintf(buf, sizeof buf, "%d", (int)labels[i]);
        const lv_font_t *f = &td_font_scale;
        int32_t off, h;
        ink_8(f, &off, &h);
        dial_pt(dial_rad(labels[i]), DIAL_LABEL_R, c.x, c.y, &x0, &y0);
        draw_text(layer, f, COL_TEXT, buf, (int32_t)x0 - 40, (int32_t)y0 + 2 - h / 2 - off,
                  LV_TEXT_ALIGN_CENTER, 80);
    }
    // Tempomat: blaues Dreieck innen an der Wunschgeschwindigkeit
    if (w->acc && w->set > 0 && w->set <= DIAL_VMAX) {
        float r = dial_rad(w->set), x2, y2;
        dial_pt(r, DIAL_R - DIAL_W / 2 - 2, c.x, c.y, &x0, &y0);
        dial_pt(r - 0.07f, DIAL_R - DIAL_W / 2 - 26, c.x, c.y, &x1, &y1);
        dial_pt(r + 0.07f, DIAL_R - DIAL_W / 2 - 26, c.x, c.y, &x2, &y2);
        lv_draw_triangle_dsc_t tri;
        lv_draw_triangle_dsc_init(&tri);
        tri.color = COL_ACC;
        tri.opa = LV_OPA_COVER;
        tri.p[0].x = x0; tri.p[0].y = y0;
        tri.p[1].x = x1; tri.p[1].y = y1;
        tri.p[2].x = x2; tri.p[2].y = y2;
        lv_draw_triangle(layer, &tri);
    }
    // Mitte: Geschwindigkeit weiß, im Rückwärtsgang mit Minus; bei Tempomat die
    // Wunschgeschwindigkeit blau ("--" unbekannt), die Geschwindigkeit zeigt dann nur der Zeiger.
    // Mit Autosteer zwei Spurlinien
    if (w->v < 0) {
        return;
    }
    dial_num_t n = dial_num(c.x, c.y, w->lanes);
    lv_color_t col = w->acc ? COL_ACC : COL_TEXT;
    int32_t num = w->acc ? w->set : w->v;
    char d[2] = {0, 0};
    if (num <= 0 && w->acc) {
        draw_text(layer, n.f, col, "--", n.ink_l, n.top, LV_TEXT_ALIGN_CENTER, n.ink_r - n.ink_l);
    } else {
        if (num >= 100) {
            d[0] = num >= 200 ? 'B' : 'A';
            draw_text(layer, n.f, col, d, n.pen, n.top, LV_TEXT_ALIGN_LEFT, n.adv_a + 8);
        }
        if (num >= 10) {
            d[0] = (char)('0' + num / 10 % 10);
            draw_text(layer, n.f, col, d, n.pen + n.adv_a, n.top, LV_TEXT_ALIGN_CENTER, n.cell);
        }
        d[0] = (char)('0' + num % 10);
        draw_text(layer, n.f, col, d, n.pen + n.adv_a + n.cell, n.top, LV_TEXT_ALIGN_CENTER, n.cell);
        // Minus wie auf Seite 1 rechtsbündig in die Zelle vor der ersten Ziffer, auf halbe
        // Ziffernhöhe gehoben (sitzt sonst auf Höhe der Kleinbuchstaben)
        if (w->rev && !w->acc && num < 100) {
            lv_font_glyph_dsc_t g8, gm;
            lv_font_get_glyph_dsc(n.f, &g8, '8', 0);
            lv_font_get_glyph_dsc(n.f, &gm, '-', 0);
            int32_t dy = (gm.ofs_y + gm.box_h / 2) - (g8.ofs_y + g8.box_h / 2);
            int32_t x = num >= 10 ? n.pen : n.pen + n.adv_a, cw = num >= 10 ? n.adv_a : n.cell;
            draw_text(layer, n.f, col, "-", x, n.top + dy, LV_TEXT_ALIGN_RIGHT, cw);
        }
    }
    if (w->lanes) {
        int32_t ink_top = c.y - n.ink_h / 2, base = ink_top + n.ink_h;
        draw_seg(layer, COL_ACC, LANE_W, n.ink_l - 30, base, n.ink_l - 8, ink_top, true);
        draw_seg(layer, COL_ACC, LANE_W, n.ink_r + 30, base, n.ink_r + 8, ink_top, true);
    }
}

// Bereich der Skala neu zeichnen, der sich zwischen v0 und v1 ändert: Tortenstück ab der
// Mitte bis zum Displayrand (Zeiger, Bogen, rotes Stück) und die Zahl in der Mitte
static void dial_invalidate(int32_t v0, int32_t v1)
{
    lv_area_t a;
    lv_obj_get_coords(s_dial, &a);
    int32_t cx = a.x1 + SCREEN_W / 2, cy = a.y1 + SCREEN_H / 2;
    if (v0 > v1) {
        int32_t t = v0;
        v0 = v1;
        v1 = t;
    }
    lv_area_t r = {cx - 140, cy - 80, cx + 140, cy + 80};  // Zahl samt Spurlinien
    int32_t ro = DIAL_NEEDLE_R1;  // Zeiger reicht bis an den Displayrand
    for (int32_t v = v0;; v += 5) {
        float x, y;
        if (v > v1) {
            v = v1;
        }
        dial_pt(dial_rad(v), ro, cx, cy, &x, &y);
        r.x1 = LV_MIN(r.x1, (int32_t)x - DIAL_W);
        r.x2 = LV_MAX(r.x2, (int32_t)x + DIAL_W);
        r.y1 = LV_MIN(r.y1, (int32_t)y - DIAL_W);
        r.y2 = LV_MAX(r.y2, (int32_t)y + DIAL_W);
        if (v >= v1) {
            break;
        }
    }
    lv_obj_invalidate_area(s_dial, &r);
}

static void drive_view_set(const drive_view_t *nv)
{
    drive_view_t o = s_view;
    if (memcmp(&o, nv, sizeof o) == 0) {
        return;
    }
    s_view = *nv;
    if (o.lim != nv->lim || o.set != nv->set || o.lanes != nv->lanes || o.acc != nv->acc) {
        lv_obj_invalidate(s_signs);
    }
    if (o.lim != nv->lim || o.set != nv->set || o.acc != nv->acc || o.lanes != nv->lanes ||
        o.rev != nv->rev || (o.v < 0) != (nv->v < 0)) {
        lv_obj_invalidate(s_dial);
    } else if (o.v != nv->v || o.over != nv->over) {
        int32_t a = o.v < 0 ? 0 : LV_MIN(o.v, DIAL_VMAX), b = nv->v < 0 ? 0 : LV_MIN(nv->v, DIAL_VMAX);
        dial_invalidate(a, b);
    }
}

static lv_obj_t *draw_obj(int32_t h, lv_event_cb_t cb)
{
    lv_obj_t *o = lv_obj_create(s_root);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, SCREEN_W, h);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_add_event_cb(o, cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_set_hidden(o, true);
    return o;
}

static lv_obj_t *s_speed_box, *s_digit[3];  // s_digit: Hunderter, Zehner, Einer
static lv_obj_t *s_car;                     // ohne Daten und kurz nach dem Einlegen von P
static car_fade_t s_fade = CAR_FADE_INIT;
static bool s_drive_valid, s_drive_park;    // Daten da, Gang P (für fade_tick)
static int32_t s_digit_w, s_scale_1xx, s_scale_2xx;
static int32_t s_minus_dy;  // Minus auf halbe Ziffernhöhe heben (sitzt sonst auf Höhe der Kleinbuchstaben)

// Breite der Tinte von "<h>xx": rechtsbündige Hunderter-Ziffer plus zwei Zellen
static int32_t speed_scale(uint32_t hundreds)
{
    lv_font_glyph_dsc_t g;
    lv_font_get_glyph_dsc(&td_font_speed, &g, hundreds, 0);
    int32_t need = lv_font_get_glyph_width(&td_font_speed, hundreds, 0) - g.ofs_x + 2 * s_digit_w;
    return need <= SPEED_AVAIL ? LV_SCALE_NONE : SPEED_AVAIL * LV_SCALE_NONE / need;
}

// Auto oder Fahrt-Seite zeigen, je nach s_fade.car
static void drive_show(void)
{
    lv_obj_set_hidden(s_car, !s_fade.car);
    lv_obj_set_hidden(s_speed_box, s_fade.car || s_drive_page != 0);
    lv_obj_set_hidden(s_signs, s_fade.car || s_drive_page != 0);
    lv_obj_set_hidden(s_dial, s_fade.car || s_drive_page != 1);
}

// Schneller als ui_tick(), sonst wäre die Blende stufig
static void fade_tick(lv_timer_t *t)
{
    bool car = s_fade.car;
    car_fade_step(&s_fade, s_drive_valid, s_drive_park);
    if (s_fade.car != car) {
        drive_show();
    }
    if (s_fade.pct != s_fade_pct) {
        s_fade_pct = s_fade.pct;
        brightness_apply();
    }
}

static void build_layout(void)
{
    s_drive_page = driver_page_last(DRIVE_PAGES);
    const lv_font_t *f = &td_font_speed;
    s_digit_w = 0;
    for (uint32_t c = '0'; c <= '9'; c++) {
        int32_t w = lv_font_get_glyph_width(f, c, 0);
        if (w > s_digit_w) {
            s_digit_w = w;
        }
    }
    s_scale_1xx = speed_scale('A');
    s_scale_2xx = speed_scale('B');

    // Ziffern senkrecht mittig zwischen Pfeilen und unterem Rand. LVGL setzt die Glyphe in der
    // Zeile bei line_height - base_line - box_h - ofs_y.
    lv_font_glyph_dsc_t g8, gm;
    lv_font_get_glyph_dsc(f, &g8, '8', 0);
    lv_font_get_glyph_dsc(f, &gm, '-', 0);
    int32_t ink_off = f->line_height - f->base_line - g8.box_h - g8.ofs_y;
    s_minus_dy = (gm.ofs_y + gm.box_h / 2) - (g8.ofs_y + g8.box_h / 2);  // negativ = nach oben
    int32_t top = ARROW_Y + ARROW_H + SPEED_GAP;
    int32_t ink_top = top + (SCREEN_H - top - g8.box_h) / 2;

    // Behälter für die drei Ziffern; sein rechter Rand ist der rechte Rand der Zahl. Links
    // ragt er über den Bildschirm hinaus, dort ist die rechtsbündige Hunderter-Zelle leer.
    s_speed_box = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_speed_box);
    lv_obj_set_size(s_speed_box, 3 * s_digit_w, f->line_height);
    lv_obj_set_pos(s_speed_box, SCREEN_W - 3 * s_digit_w, ink_top - ink_off);
    lv_obj_set_style_transform_pivot_x(s_speed_box, 3 * s_digit_w, 0);
    lv_obj_set_style_transform_pivot_y(s_speed_box, ink_off + g8.box_h / 2, 0);
    for (int i = 0; i < 3; i++) {
        s_digit[i] = label(s_speed_box, f, COL_TEXT);
        lv_obj_set_size(s_digit[i], s_digit_w, f->line_height);
        lv_obj_set_pos(s_digit[i], i * s_digit_w, 0);
        lv_label_set_long_mode(s_digit[i], LV_LABEL_LONG_MODE_CLIP);
        lv_obj_set_style_text_align(s_digit[i], i == 0 ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_CENTER, 0);
    }

    // Auto: mittig im selben Bereich wie die Zahl
    s_car = lv_image_create(s_root);
    lv_image_set_src(s_car, &car_tesla);
    lv_obj_align(s_car, LV_ALIGN_TOP_MID, 0, top + (SCREEN_H - top - car_tesla.header.h) / 2);
    lv_obj_set_hidden(s_speed_box, true);  // bis Daten kommen

    s_signs = draw_obj(ink_top - 2, signs_draw_cb);  // Seite 1, über der Zahl
    s_dial = draw_obj(SCREEN_H, dial_draw_cb);   // Seite 2
    lv_timer_create(fade_tick, CAR_FADE_STEP_MS, NULL);
}

static void update_layout(const car_state_t *s, bool fresh)
{
    static int s_shown = -2;      // angezeigter Wert, -1 = "--"
    static bool s_shown_rev;      // Rückwärtsgang: "-" vor der Zahl
    static int64_t s_shown_us;
    static lv_text_align_t s_align[3] = {LV_TEXT_ALIGN_RIGHT, LV_TEXT_ALIGN_CENTER, LV_TEXT_ALIGN_CENTER};
    static int32_t s_dy[3];
    char d[3][2] = {"", "-", "-"};  // ohne Wert: "--" in Zehner- und Einer-Zelle
    lv_text_align_t align[3] = {LV_TEXT_ALIGN_RIGHT, LV_TEXT_ALIGN_CENTER, LV_TEXT_ALIGN_CENTER};
    bool park = fresh && car_parked(s);
    bool valid = fresh && (s->speed >= 0 || park);
    bool rev = valid && s->gear == 2;  // R
    int32_t scale = LV_SCALE_NONE;

    // Neue Zahl erst nach der Haltezeit; Wechsel zu und von "--" und in den/aus dem
    // Rückwärtsgang sofort
    int want = valid ? LV_CLAMP(0, s->speed, 999) : -1;
    int64_t now = esp_timer_get_time();
    if (rev != s_shown_rev || (want != s_shown &&
                               (want < 0 || s_shown < 0 || now - s_shown_us >= SPEED_HOLD_US))) {
        s_shown = want;
        s_shown_rev = rev;
        s_shown_us = now;
    }

    if (s_shown >= 0) {
        int v = s_shown;
        if (v >= 100) {
            int h = v / 100;
            d[0][0] = h == 1 ? 'A' : h == 2 ? 'B' : (char)('0' + h);  // schmale 1 bzw. 2
            scale = h == 1 ? s_scale_1xx : s_scale_2xx;
        } else {
            d[0][0] = '\0';
        }
        d[1][0] = v >= 10 ? (char)('0' + v / 10 % 10) : '\0';
        d[2][0] = (char)('0' + v % 10);
        // Minus rechtsbündig in die Zelle vor der ersten Ziffer, also dicht an die Zahl
        if (s_shown_rev && v < 100) {
            int i = v >= 10 ? 0 : 1;
            d[i][0] = '-';
            align[i] = LV_TEXT_ALIGN_RIGHT;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (align[i] != s_align[i]) {
            s_align[i] = align[i];
            lv_obj_set_style_text_align(s_digit[i], align[i], 0);
        }
        int32_t dy = d[i][0] == '-' ? s_minus_dy : 0;
        if (dy != s_dy[i]) {
            s_dy[i] = dy;
            lv_obj_set_style_translate_y(s_digit[i], dy, 0);
        }
        set_text(s_digit[i], d[i]);
    }

    // Taste: Zahl oder Skala
    int b = buttons_take();
    if (b >= 0) {
        s_drive_page ^= 1;
        driver_page_chosen(s->driver_id, s_drive_page);
    }
    s_drive_page = driver_page_update(s->driver_id, park, s_drive_page, DRIVE_PAGES);

    // Ohne Daten und in P zuerst kurz das Auto, dann die Seite des Fahrers (in P ohne Tempolimit
    // und Tempomat): car_fade.h
    s_drive_valid = valid;
    s_drive_park = park;
    drive_show();

    // Tempomat, Autosteer, Tempolimit der Kamera (wie rechts oben auf "Leistung")
    drive_view_t nv = {.v = (int16_t)s_shown, .lim = -1, .set = -1, .rev = s_shown_rev};
    if (valid && !park) {
        nv.acc = car_acc_on(s);
        nv.lanes = car_autosteer_on(s);
        nv.set = nv.acc ? s->acc_set_kph : -1;
        nv.lim = s->das_speed_limit;
        nv.over = nv.lim > 0 && nv.v > nv.lim;
    }
    drive_view_set(&nv);
    if (lv_obj_get_style_transform_scale_x(s_speed_box, 0) != scale) {
        lv_obj_set_style_transform_scale(s_speed_box, scale, 0);
    }
}

#elif CONFIG_TD_LAYOUT_POWER

// ---------- Anzeige "Leistung" ----------
//
// Seite 1 in vier Vierteln: oben links das Tempolimit laut Kamera (DAS_fusedSpeedLimit, Kamera
// und Karte), oben rechts laut Karte, je als Schild (roter Ring, Zahl weiß auf schwarz; unbegrenzt:
// grauer Ring mit Schrägstrichen) mit Kamera- bzw. Kartensymbol in der Ecke. Nur mit Tempomat:
// unten links die Wunschgeschwindigkeit als blaues Schild (Symbol "Limit"), unten rechts ein
// Symbol dafür, worauf der Tempomat regelt (DAS_ACC_report aus 0x389), bei einer Kollisionswarnung
// stattdessen deren Symbol in Rot. In P und ohne Wert bleibt das jeweilige Viertel leer.
// Seite 2: Ring, 0 kW oben (LVGL-Winkel 270°): Antrieb im Uhrzeigersinn (grün bis PWR_NORMAL_KW, darüber
// rot), Rekuperation gegen den Uhrzeigersinn (blau). Der Hintergrund reicht immer bis zu den
// besten Werten (grau Antrieb, blau Reku, dazwischen schwarz), die weißen Linien zeigen die
// aktuellen Grenzen laut BMS (kalter Akku: Reku fast null). Im Ring zwei Zeilen, einmal je
// Sekunde neu: Leistung in kW (Mittel der letzten 3 s, negativ = Rekuperation; unter 10 kW mit
// Nachkommastelle, unter 1 kW in Watt) und Verbrauch in kWh/100 km (Mittel der letzten 30 s),
// Nachkommastellen kleiner, je mit Symbol davor (power_avg.h).
// Seite 3: Motor, Inverter, Akku min. und max. in °C. Die Tasten an der Gehäusekante wählen die
// Seite (links 1, Mitte 2, rechts 3); Antippen tut nichts, damit eine versehentliche Berührung
// nichts umschaltet.
// Auf allen Seiten: die Hand für "Hände ans Lenkrad".

LV_FONT_DECLARE(td_font_value);    // Plus Jakarta Sans 110 px, 85 % breit wie der Tacho: Ziffern , - °
LV_FONT_DECLARE(td_font_value_s);  // 77 px (70 %): Nachkommastelle des Verbrauchs
LV_FONT_DECLARE(td_font_limit);    // 120 px, Ziffern im großen Schild
LV_FONT_DECLARE(td_font_limit_s);  // 75 px, im kleinen
LV_IMAGE_DECLARE(td_icon_power);
LV_IMAGE_DECLARE(td_icon_consumption);
LV_IMAGE_DECLARE(td_icon_motor);
LV_IMAGE_DECLARE(td_icon_inverter);
LV_IMAGE_DECLARE(td_icon_charger);
LV_IMAGE_DECLARE(td_icon_coolant);
LV_IMAGE_DECLARE(td_icon_batt_min);
LV_IMAGE_DECLARE(td_icon_batt_max);
LV_IMAGE_DECLARE(td_icon_hand);
LV_IMAGE_DECLARE(td_icon_cam);
LV_IMAGE_DECLARE(td_icon_map);
LV_IMAGE_DECLARE(td_icon_limit_to);
LV_IMAGE_DECLARE(td_icon_acc_car);
LV_IMAGE_DECLARE(td_icon_acc_car_two);
LV_IMAGE_DECLARE(td_icon_acc_car_left);
LV_IMAGE_DECLARE(td_icon_acc_car_right);
LV_IMAGE_DECLARE(td_icon_acc_cutin);
LV_IMAGE_DECLARE(td_icon_acc_cutout);
LV_IMAGE_DECLARE(td_icon_acc_stop);
LV_IMAGE_DECLARE(td_icon_acc_light);
LV_IMAGE_DECLARE(td_icon_acc_obstacle);
LV_IMAGE_DECLARE(td_icon_acc_curve);
LV_IMAGE_DECLARE(td_icon_acc_lane_change);
LV_IMAGE_DECLARE(td_icon_acc_fleet);
LV_IMAGE_DECLARE(td_icon_acc_pedestrian);

#define PWR_R_OUT        236     // Außenradius: die weißen Linien reichen bis zum Bildrand
#define PWR_RING         30
#define PWR_ZERO_DEG     270     // 0 kW oben (0° = 3 Uhr, im Uhrzeigersinn)
#define PWR_DEG_PER_KW   1.2f    // 208 kW = 250°, auf beiden Seiten gleich
#define PWR_NORMAL_KW    60      // bis hier grün, darüber rot (Platzhalter, nach Probefahrten festlegen)
#define PWR_DRIVE_OPT_KW 208     // Model 3 RWD 2023
#define PWR_REGEN_OPT_KW 75      // Platzhalter: höchstes BMS_maxRegenPower bei warmem Akku messen
#define PWR_TICK_W       4
#define PWR_TICK_OVER    4       // weiße Linie steht innen und außen so weit über
#define PWR_ZERO_W       8       // Null-Linie oben, dicker als die Grenzen
#define VAL_HOLD_US      1000000 // Werte auf Seite 2 einmal je Sekunde
#define ICON_PX          64      // Symbole (tools/make_icons.py)
#define P2_HALF_W        171     // Seite 2: halbe Zeilenbreite, passt in den Ring (innen 206)
#define P2_ROW_DY        59      // Seite 2: Zeilenmitten so weit über bzw. unter der Bildmitte
#define P3_HALF_W        200     // Seite 3: ohne Ring, fast die ganze Breite
#define P3_ROW_H         106     // Seite 3: Zeilenabstand, vier Zeilen
#define PAGE_COUNT       3       // 1 Tempolimits, 2 Leistung, 3 Temperaturen

// Seite 1: Viertel SEG_W x SEG_W. Die Schilder rücken um LIM_SHIFT nach rechts unten, weg vom
// Ecksymbol links oben im Viertel.
#define SEG_W            (SCREEN_W / 2)
#define LIM_D            200     // Durchmesser der Schilder
#define LIM_SHIFT        6
#define LIM_ICON_OFS     12      // Ecksymbol: Abstand zum Rand des Viertels (Eckenrundung)
#define ACC_ICON_PX      144     // Symbol unten rechts (tools/make_icons.py)
#define COL_LIM_ICON     lv_color_hex(0xB4B4B4)
#define COL_ACC_WARN     lv_color_hex(0xE04848)

// Taste -> Seite (BUTTON_* aus buttons.h). Lage am Gehäuse (am Gerät ermittelt, 08.12.2026):
// links BOOT, Mitte PWR, rechts Key3 (GPIO18).
static const uint8_t PAGE_FOR_BUTTON[BUTTON_COUNT] = {
    [BUTTON_BOOT] = 0,
    [BUTTON_PWR] = 1,
    [BUTTON_KEY3] = 2,
};

#define COL_PWR_GREEN    lv_color_hex(0x2ECC40)
#define COL_PWR_RED      lv_color_hex(0xCD2828)
#define COL_PWR_BLUE     lv_color_hex(0x2882FF)
#define COL_TRACK_DRIVE  lv_color_hex(0x282828)
#define COL_TRACK_REGEN  lv_color_hex(0x0E2654)

#define HAND_PERIOD_US   2000000 // Hand: Deckkraft 0 -> HAND_OPA_MAX in 1 s und zurück
#define HAND_OPA_MAX     128

typedef struct {
    int16_t kw;         // Leistung in kW, + Antrieb, - Reku
    int16_t drive_max;  // -1 unbekannt
    int16_t regen_max;
    bool valid;
} ring_val_t;

typedef struct {
    lv_obj_t *icon, *val;
    lv_obj_t *frac;  // Nachkommastelle ",3" in td_font_value_s, rechts neben val (oder NULL)
} vrow_t;

static lv_obj_t *s_page[PAGE_COUNT], *s_ring;
// Seite 1: 0 Kamera, 1 Karte, 2 Wunschgeschwindigkeit; je Schild ein Ecksymbol
static lv_obj_t *s_lim[3], *s_lim_icon[3];
static int16_t s_lim_val[3];                      // 0 unbegrenzt, sonst km/h bzw. mph
static lv_obj_t *s_acc_img, *s_acc_txt;           // unten rechts: Symbol bzw. Text ohne Symbol
static vrow_t s_power, s_cons;                    // Seite 2
static lv_obj_t *s_power_w, *s_power_unit;        // kleine Leistung in Watt, statt s_power.val
static vrow_t s_motor, s_inv, s_tmin, s_tmax;     // Seite 3
static lv_obj_t *s_hand;
static int s_page_idx;
static ring_val_t s_ring_val;

static int32_t kw_to_deg(int32_t kw)
{
    return (int32_t)lroundf(kw * PWR_DEG_PER_KW);
}

// Bogen von a0 nach a1 (Grad, a0 < a1, beliebig über 360 hinaus)
static void ring_arc(lv_layer_t *layer, lv_point_t c, int32_t a0, int32_t a1, lv_color_t col)
{
    if (a1 - a0 < 1) {
        return;
    }
    if (a1 - a0 > 359) {
        a1 = a0 + 359;
    }
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = col;
    d.width = PWR_RING;
    d.center = c;
    d.radius = PWR_R_OUT;
    d.start_angle = ((a0 % 360) + 360) % 360;
    d.end_angle = ((a1 % 360) + 360) % 360;
    lv_draw_arc(layer, &d);
}

static void ring_tick(lv_layer_t *layer, lv_point_t c, int32_t deg, lv_color_t col, int32_t w,
                      int32_t over)
{
    float a = deg * (float)M_PI / 180.0f;
    float r0 = PWR_R_OUT - PWR_RING - over, r1 = PWR_R_OUT + over;
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = col;
    d.width = w;
    d.p1.x = (lv_value_precise_t)(c.x + r0 * cosf(a));
    d.p1.y = (lv_value_precise_t)(c.y + r0 * sinf(a));
    d.p2.x = (lv_value_precise_t)(c.x + r1 * cosf(a));
    d.p2.y = (lv_value_precise_t)(c.y + r1 * sinf(a));
    lv_draw_line(layer, &d);
}

static void ring_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(s_ring, &a);
    lv_point_t c = {a.x1 + lv_area_get_width(&a) / 2, a.y1 + lv_area_get_height(&a) / 2};
    const ring_val_t *v = &s_ring_val;

    // Hintergrund: fest bis zu den besten Werten, dazwischen schwarz
    ring_arc(layer, c, PWR_ZERO_DEG, PWR_ZERO_DEG + kw_to_deg(PWR_DRIVE_OPT_KW), COL_TRACK_DRIVE);
    ring_arc(layer, c, PWR_ZERO_DEG - kw_to_deg(PWR_REGEN_OPT_KW), PWR_ZERO_DEG, COL_TRACK_REGEN);

    if (v->valid) {
        // Wert, auf den freien Bereich der jeweiligen Seite begrenzt
        int32_t max_drive_deg = 358 - kw_to_deg(PWR_REGEN_OPT_KW);
        int32_t max_regen_deg = 358 - kw_to_deg(PWR_DRIVE_OPT_KW);
        if (v->kw > 0) {
            int32_t d = LV_MIN(kw_to_deg(v->kw), max_drive_deg);
            int32_t dn = kw_to_deg(PWR_NORMAL_KW);
            ring_arc(layer, c, PWR_ZERO_DEG, PWR_ZERO_DEG + LV_MIN(d, dn), COL_PWR_GREEN);
            if (d > dn) {
                ring_arc(layer, c, PWR_ZERO_DEG + dn, PWR_ZERO_DEG + d, COL_PWR_RED);
            }
        } else if (v->kw < 0) {
            int32_t d = LV_MIN(kw_to_deg(-v->kw), max_regen_deg);
            ring_arc(layer, c, PWR_ZERO_DEG - d, PWR_ZERO_DEG, COL_PWR_BLUE);
        }
    }
    ring_tick(layer, c, PWR_ZERO_DEG, lv_color_white(), PWR_ZERO_W, PWR_TICK_OVER);  // 0 kW
    if (v->drive_max >= 0) {
        ring_tick(layer, c, PWR_ZERO_DEG + kw_to_deg(v->drive_max), lv_color_white(), PWR_TICK_W,
                  PWR_TICK_OVER);
    }
    if (v->regen_max >= 0) {
        ring_tick(layer, c, PWR_ZERO_DEG - kw_to_deg(v->regen_max), lv_color_white(), PWR_TICK_W,
                  PWR_TICK_OVER);
    }
}

// Ende des Wertbogens in Grad ab 0 kW (+ Antrieb, - Reku), wie in ring_draw_cb begrenzt
static int32_t ring_val_deg(const ring_val_t *v)
{
    if (!v->valid || v->kw == 0) {
        return 0;
    }
    if (v->kw > 0) {
        return LV_MIN(kw_to_deg(v->kw), 358 - kw_to_deg(PWR_REGEN_OPT_KW));
    }
    return -LV_MIN(kw_to_deg(-v->kw), 358 - kw_to_deg(PWR_DRIVE_OPT_KW));
}

// Nur den Ringabschnitt zwischen d0 und d1 (Grad ab 0 kW) neu zeichnen lassen, samt der über-
// stehenden Linien. Ein ganzer Ring bei jeder Änderung kostet Rechenzeit und SPI-Bandbreite.
static void ring_invalidate(int32_t d0, int32_t d1)
{
    if (d0 > d1) {
        int32_t t = d0;
        d0 = d1;
        d1 = t;
    }
    d0 -= 2;  // Kantenglättung und halbe Linienbreite
    d1 += 2;
    lv_area_t a;
    lv_obj_get_coords(s_ring, &a);
    float cx = a.x1 + lv_area_get_width(&a) / 2, cy = a.y1 + lv_area_get_height(&a) / 2;
    const float rr[2] = {PWR_R_OUT - PWR_RING - PWR_TICK_OVER, PWR_R_OUT + PWR_TICK_OVER};
    float x1 = 1e9f, y1 = 1e9f, x2 = -1e9f, y2 = -1e9f;
    for (int32_t d = d0;; d += 5) {  // in 5°-Schritten: Fehler am Bogen < 1 px je 100 px Radius
        if (d > d1) {
            d = d1;
        }
        float ang = (PWR_ZERO_DEG + d) * (float)M_PI / 180.0f;
        for (int i = 0; i < 2; i++) {
            float x = cx + rr[i] * cosf(ang), y = cy + rr[i] * sinf(ang);
            x1 = fminf(x1, x);
            y1 = fminf(y1, y);
            x2 = fmaxf(x2, x);
            y2 = fmaxf(y2, y);
        }
        if (d == d1) {
            break;
        }
    }
    lv_area_t r = {(int32_t)x1 - 3, (int32_t)y1 - 3, (int32_t)x2 + 3, (int32_t)y2 + 3};
    lv_obj_invalidate_area(s_ring, &r);
}

// Zeile: Symbol links, Wert rechtsbündig, beides senkrecht mittig auf cy
static void vrow_create(vrow_t *r, lv_obj_t *parent, const lv_image_dsc_t *icon, int32_t cy,
                        int32_t half_w, bool frac)
{
    const lv_font_t *f = &td_font_value;
    r->icon = lv_image_create(parent);
    lv_image_set_src(r->icon, icon);
    lv_obj_set_style_image_recolor(r->icon, COL_DIM, 0);
    lv_obj_set_style_image_recolor_opa(r->icon, LV_OPA_COVER, 0);
    lv_obj_set_pos(r->icon, SCREEN_W / 2 - half_w, cy - ICON_PX / 2);

    lv_font_glyph_dsc_t g8;
    lv_font_get_glyph_dsc(f, &g8, '8', 0);
    int32_t ink_mid = f->line_height - f->base_line - g8.box_h - g8.ofs_y + g8.box_h / 2;
    int32_t w = 2 * half_w - ICON_PX - 8;
    int32_t y = cy - ink_mid;
    int32_t fw = 0;
    r->frac = NULL;
    if (frac) {
        // Nachkommastelle in fester Zelle am rechten Rand, Grundlinie wie die große Zahl
        const lv_font_t *fs = &td_font_value_s;
        fw = lv_font_get_glyph_width(fs, ',', 0);
        int32_t dw = 0;
        for (uint32_t c = '0'; c <= '9'; c++) {
            dw = LV_MAX(dw, (int32_t)lv_font_get_glyph_width(fs, c, 0));
        }
        fw += dw;
        r->frac = label(parent, fs, COL_TEXT);
        lv_obj_set_size(r->frac, fw, fs->line_height);
        lv_label_set_long_mode(r->frac, LV_LABEL_LONG_MODE_CLIP);
        int32_t base = y + f->line_height - f->base_line;
        lv_obj_set_pos(r->frac, SCREEN_W / 2 + half_w - fw, base - (fs->line_height - fs->base_line));
    }
    w -= fw;
    r->val = label(parent, f, COL_TEXT);
    lv_obj_set_size(r->val, w, f->line_height);
    lv_label_set_long_mode(r->val, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_align(r->val, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(r->val, SCREEN_W / 2 + half_w - fw - w, y);
}

// Zweite Darstellung der Leistung: kleine Leistungen in Watt, Zahl so groß wie sonst die
// Nachkommastelle ("-1499" passt in groß nicht neben das Symbol), am Platz der Nachkommastelle "W"
static void power_watt_create(void)
{
    const lv_font_t *fs = &td_font_value_s, *fu = &td_font_text28;
    int32_t x = lv_obj_get_style_x(s_power.frac, 0), y = lv_obj_get_style_y(s_power.frac, 0);
    int32_t w = lv_obj_get_style_width(s_power.val, 0);
    s_power_w = label(s_page[1], fs, COL_TEXT);
    lv_obj_set_size(s_power_w, w, fs->line_height);
    lv_label_set_long_mode(s_power_w, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_align(s_power_w, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(s_power_w, x - w, y);
    s_power_unit = label(s_page[1], fu, COL_TEXT);
    lv_label_set_text(s_power_unit, "W");
    int32_t base = y + fs->line_height - fs->base_line;
    lv_obj_set_pos(s_power_unit, x + 8, base - (fu->line_height - fu->base_line));
}

// Leistung in W: kleine in Watt (power_in_watt), sonst in kW, unter 10 kW mit Nachkommastelle.
// Die Zahl bleibt an ihrem Platz, ab 10 kW fehlen nur Komma und Nachkommastelle.
static void power_show(int32_t watt)
{
    char buf[16];
    bool in_watt = power_in_watt(watt);
    int32_t a = ((watt < 0 ? -watt : watt) + 50) / 100;  // 0,1 kW
    bool frac = !in_watt && a < 100;
    lv_obj_set_hidden(s_power_w, !in_watt);
    lv_obj_set_hidden(s_power_unit, !in_watt);
    lv_obj_set_hidden(s_power.val, in_watt);
    lv_obj_set_hidden(s_power.frac, !frac);
    if (in_watt) {
        snprintf(buf, sizeof buf, "%d", (int)watt);
        set_text(s_power_w, buf);
    } else if (frac) {
        snprintf(buf, sizeof buf, "%s%d", watt < 0 ? "-" : "", (int)(a / 10));
        set_text(s_power.val, buf);
        snprintf(buf, sizeof buf, ",%d", (int)(a % 10));
        set_text(s_power.frac, buf);
    } else {
        int32_t kw = (watt + (watt >= 0 ? 500 : -500)) / 1000;
        snprintf(buf, sizeof buf, "%d", (int)LV_CLAMP(-999, kw, 999));
        set_text(s_power.val, buf);
    }
}

// Verbrauch in 0,1 kWh/100 km auf große Zahl und kleine Nachkommastelle verteilen; CONS_NONE: "-"
static void cons_show(int32_t c10)
{
    char buf[16];
    lv_obj_set_hidden(s_cons.frac, c10 == CONS_NONE);
    if (c10 == CONS_NONE) {
        set_text(s_cons.val, "-");
        return;
    }
    int32_t a = c10 < 0 ? -c10 : c10;
    snprintf(buf, sizeof buf, "%s%d", c10 < 0 ? "-" : "", (int)(a / 10));
    set_text(s_cons.val, buf);
    snprintf(buf, sizeof buf, ",%d", (int)(a % 10));
    set_text(s_cons.frac, buf);
}

static lv_obj_t *page_create(void)
{
    lv_obj_t *pg = lv_obj_create(s_root);
    lv_obj_remove_style_all(pg);
    lv_obj_set_size(pg, SCREEN_W, SCREEN_H);
    lv_obj_set_pos(pg, 0, 0);
    return pg;
}

static void page_show(int idx)
{
    s_page_idx = idx;
    for (int i = 0; i < PAGE_COUNT; i++) {
        lv_obj_set_hidden(s_page[i], i != idx);
    }
}



// Schild i (0 Kamera, 1 Karte: roter Ring; 2 Wunschgeschwindigkeit: blau gefüllt) mit dem Wert
// s_lim_val[i]
static void lim_draw_cb(lv_event_t *e)
{
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    int32_t r = lv_area_get_width(&a) / 2;
    lv_point_t c = {a.x1 + r, a.y1 + r};
    const lv_font_t *f = 2 * r >= 300 ? &td_font_limit : &td_font_limit_s;
    sign_draw(lv_event_get_layer(e), c, r, s_lim_val[i], i == 2 ? COL_LIM_BLUE : COL_LIM_RED, i == 2, f);
}

// Schild i im Viertel mit der linken oberen Ecke (sx, sy), Ecksymbol icon in der Farbe col
static void lim_create(int i, int32_t sx, int32_t sy, const lv_image_dsc_t *icon, lv_color_t col)
{
    lv_obj_t *o = lv_obj_create(s_page[0]);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, LIM_D, LIM_D);
    lv_obj_set_pos(o, sx + SEG_W / 2 + LIM_SHIFT - LIM_D / 2, sy + SEG_W / 2 + LIM_SHIFT - LIM_D / 2);
    lv_obj_add_event_cb(o, lim_draw_cb, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)i);
    lv_obj_set_hidden(o, true);
    s_lim[i] = o;
    s_lim_val[i] = -1;

    lv_obj_t *ic = lv_image_create(s_page[0]);
    lv_image_set_src(ic, icon);
    lv_obj_set_style_image_recolor(ic, col, 0);
    lv_obj_set_style_image_recolor_opa(ic, LV_OPA_COVER, 0);
    lv_obj_set_pos(ic, sx + LIM_ICON_OFS, sy + LIM_ICON_OFS);
    lv_obj_set_hidden(ic, true);
    s_lim_icon[i] = ic;
}

// Schild zeigen (Wert >= 0) oder verbergen (-1)
static void lim_set(int i, int16_t v)
{
    if (v < 0) {
        lv_obj_set_hidden(s_lim[i], true);
    } else {
        if (v != s_lim_val[i]) {
            lv_obj_invalidate(s_lim[i]);
        }
        lv_obj_set_hidden(s_lim[i], false);
    }
    lv_obj_set_hidden(s_lim_icon[i], v < 0);
    s_lim_val[i] = v;
}

// ---------- Unten rechts: worauf der Tempomat regelt (0x389 DAS_status2) ----------

// DAS_ACC_report -> Symbol; NULL: kein Symbol (0 kein Ziel, sonst Text)
static const lv_image_dsc_t *acc_report_icon(uint32_t v)
{
    switch (v) {
    case 1:   // Fahrzeug vorn (CIPV)
    case 15:  // Radarobjekte
    case 16:
    case 17:  // Ziel MCP
    case 19:  // MCVLR
    case 20:
    case 22:
    case 23:  // nur Kamera
        return &td_icon_acc_car;
    case 2:  return &td_icon_acc_car_two;     // vor dem Vordermann
    case 3:  return &td_icon_acc_car_left;
    case 4:  return &td_icon_acc_car_right;
    case 5:  return &td_icon_acc_cutin;
    case 6:  return &td_icon_acc_stop;
    case 7:  return &td_icon_acc_light;
    case 8:  return &td_icon_acc_obstacle;    // IPSO: stehendes Objekt im Weg
    case 10: return &td_icon_acc_curve;       // Kurventempo (CSA)
    case 11: return &td_icon_hand;            // Lenkautomatik gesperrt: zu oft ohne Hände
    case 12:                                  // Spurwechsel bricht ab, abgebrochen, begrenzt
    case 13:
    case 14: return &td_icon_acc_lane_change;
    case 18: return &td_icon_acc_fleet;       // Flottentempo
    case 21: return &td_icon_acc_cutout;      // Vordermann schert aus
    default: return NULL;
    }
}

// DAS_longCollisionWarning (1..14) -> Symbol
static const lv_image_dsc_t *coll_warn_icon(uint32_t v)
{
    switch (v) {
    case 2:  return &td_icon_acc_pedestrian;
    case 3:  return &td_icon_acc_obstacle;
    case 4:  return &td_icon_acc_stop;
    case 5:  return &td_icon_acc_light;
    case 7:  return &td_icon_acc_cutin;
    case 8:
    case 9:  return &td_icon_acc_car_left;
    case 10:
    case 11: return &td_icon_acc_car_right;
    default: return &td_icon_acc_car;  // Fahrzeug, Vordermann
    }
}

// Viertel unten rechts: nur mit Tempomat und frischem 0x389
static void acc_reason_update(const car_state_t *s, int64_t now, bool acc)
{
    static const lv_image_dsc_t *s_src;
    static bool s_warn;
    const lv_image_dsc_t *src = NULL;
    bool warn_on = false;
    char txt[16] = "";
    if (acc && s->das2_rx_us && now - s->das2_rx_us <= RAW_FRAME_STALE_US) {
        uint32_t rep = can_decode_bits(s->das2_raw, 26, 5), warn = can_decode_bits(s->das2_raw, 48, 4);
        if (warn != 0 && warn != 15) {
            src = coll_warn_icon(warn);
            warn_on = true;
        } else {
            src = acc_report_icon(rep);
            // 24 BEHAVIOR_REPORT: kein bestimmtes Ziel, wie 0 nichts anzeigen
            if (!src && rep == 9) {
                snprintf(txt, sizeof txt, "Zielfehler");
            } else if (!src && rep != 0 && rep != 24) {
                snprintf(txt, sizeof txt, "Grund %d", (int)rep);
            }
        }
    }
    if (src && (src != s_src || warn_on != s_warn)) {
        lv_image_set_src(s_acc_img, src);
        // die Hand gibt es nur groß (320 px)
        lv_image_set_scale(s_acc_img, src == &td_icon_hand ? 256 * ACC_ICON_PX / 320 : 256);
        lv_obj_set_style_image_recolor(s_acc_img, warn_on ? COL_ACC_WARN : lv_color_white(), 0);
    }
    s_src = src;
    s_warn = warn_on;
    lv_obj_set_hidden(s_acc_img, !src);
    set_text(s_acc_txt, txt);
}

static void build_layout(void)
{
    for (int i = 0; i < PAGE_COUNT; i++) {
        s_page[i] = page_create();
    }

    lim_create(0, 0, 0, &td_icon_cam, COL_LIM_ICON);
    lim_create(1, SEG_W, 0, &td_icon_map, COL_LIM_ICON);
    lim_create(2, 0, SEG_W, &td_icon_limit_to, COL_LIM_BLUE);
    s_acc_img = lv_image_create(s_page[0]);
    lv_image_set_src(s_acc_img, &td_icon_acc_car);
    lv_obj_set_style_image_recolor(s_acc_img, lv_color_white(), 0);
    lv_obj_set_style_image_recolor_opa(s_acc_img, LV_OPA_COVER, 0);
    lv_obj_align(s_acc_img, LV_ALIGN_CENTER, SEG_W / 2, SEG_W / 2);
    lv_obj_set_hidden(s_acc_img, true);
    s_acc_txt = label(s_page[0], &td_font_text28, COL_TEXT);
    lv_obj_align(s_acc_txt, LV_ALIGN_CENTER, SEG_W / 2, SEG_W / 2);

    s_ring = lv_obj_create(s_page[1]);
    lv_obj_remove_style_all(s_ring);
    lv_obj_set_size(s_ring, SCREEN_W, SCREEN_H);
    lv_obj_set_pos(s_ring, 0, 0);
    lv_obj_add_event_cb(s_ring, ring_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    vrow_create(&s_power, s_page[1], &td_icon_power, SCREEN_H / 2 - P2_ROW_DY, P2_HALF_W, true);
    power_watt_create();
    vrow_create(&s_cons, s_page[1], &td_icon_consumption, SCREEN_H / 2 + P2_ROW_DY, P2_HALF_W, true);

    int32_t y0 = SCREEN_H / 2 - 3 * P3_ROW_H / 2;
    vrow_create(&s_motor, s_page[2], &td_icon_motor, y0, P3_HALF_W, false);
    vrow_create(&s_inv, s_page[2], &td_icon_inverter, y0 + P3_ROW_H, P3_HALF_W, false);
    vrow_create(&s_tmin, s_page[2], &td_icon_batt_min, y0 + 2 * P3_ROW_H, P3_HALF_W, false);
    vrow_create(&s_tmax, s_page[2], &td_icon_batt_max, y0 + 3 * P3_ROW_H, P3_HALF_W, false);

    s_hand = lv_image_create(s_root);
    lv_image_set_src(s_hand, &td_icon_hand);
    lv_obj_set_style_image_recolor(s_hand, lv_color_white(), 0);
    lv_obj_set_style_image_recolor_opa(s_hand, LV_OPA_COVER, 0);
    lv_obj_align(s_hand, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_hidden(s_hand, true);

    page_show(driver_page_last(PAGE_COUNT));
}

// "Hände ans Lenkrad": nur wenn das Auto dazu auffordert (Hinweis, Warnton, verstärkter Warnton),
// nicht beim Abbremsen, Sperren oder Aussetzen des Autopiloten
static bool hands_warning(uint8_t st)
{
    return st == 3 || st == 4 || st == 5 || st == 9 || st == 10;
}

static void hand_set(bool on, int64_t now)
{
    static int64_t s_since;
    if (!on) {
        lv_obj_set_hidden(s_hand, true);
        return;
    }
    if (lv_obj_is_hidden(s_hand)) {
        s_since = now;  // jedes Mal unsichtbar beginnen
        lv_obj_set_hidden(s_hand, false);
    }
    int64_t ph = (now - s_since) % HAND_PERIOD_US;
    int64_t half = HAND_PERIOD_US / 2;
    lv_opa_t opa = (lv_opa_t)((ph < half ? ph : HAND_PERIOD_US - ph) * HAND_OPA_MAX / half);
    if (lv_obj_get_style_image_opa(s_hand, LV_PART_MAIN) != opa) {
        lv_obj_set_style_image_opa(s_hand, opa, 0);
    }
}

static void fmt_temp(char *buf, size_t n, int16_t c)
{
    if (c == INT16_MIN) {
        buf[0] = 0;
    } else {
        snprintf(buf, n, "%d°", c);
    }
}

static void update_layout(const car_state_t *s, bool fresh)
{
    static int64_t s_shown_us;
    static bool s_shown_valid;
    bool valid = fresh && s->power_w != INT32_MIN;

    // Ring: in ganzen kW, neu zeichnen nur die geänderten Abschnitte
    ring_val_t v = {
        .kw = valid ? (int16_t)((s->power_w + (s->power_w >= 0 ? 500 : -500)) / 1000) : 0,
        .drive_max = fresh ? s->drive_max_kw : -1,
        .regen_max = fresh ? s->regen_max_kw : -1,
        .valid = valid,
    };
    const ring_val_t *o = &s_ring_val;
    if (v.valid != o->valid) {
        lv_obj_invalidate(s_ring);
    } else {
        int32_t d_old = ring_val_deg(o), d_new = ring_val_deg(&v);
        if (d_old != d_new) {
            ring_invalidate(d_old, d_new);
        }
        if (v.drive_max != o->drive_max) {
            if (o->drive_max >= 0) {
                ring_invalidate(kw_to_deg(o->drive_max), kw_to_deg(o->drive_max));
            }
            if (v.drive_max >= 0) {
                ring_invalidate(kw_to_deg(v.drive_max), kw_to_deg(v.drive_max));
            }
        }
        if (v.regen_max != o->regen_max) {
            if (o->regen_max >= 0) {
                ring_invalidate(-kw_to_deg(o->regen_max), -kw_to_deg(o->regen_max));
            }
            if (v.regen_max >= 0) {
                ring_invalidate(-kw_to_deg(v.regen_max), -kw_to_deg(v.regen_max));
            }
        }
    }
    s_ring_val = v;

    int64_t t_now = esp_timer_get_time();
    int b = buttons_take();
    if (b >= 0 && b < BUTTON_COUNT) {
        page_show(PAGE_FOR_BUTTON[b]);
        driver_page_chosen(s->driver_id, s_page_idx);
    }
    int pg = driver_page_update(s->driver_id, car_parked(s), s_page_idx, PAGE_COUNT);
    if (pg != s_page_idx) {
        page_show(pg);
    }

    hand_set(fresh && hands_warning(s->hands_on), t_now);

    // Seite 1: Tempolimits oben, in P keine; unten nur mit Tempomat
    bool lim_on = fresh && !car_parked(s);
    bool acc = lim_on && car_acc_on(s);
    lim_set(0, lim_on ? s->das_speed_limit : -1);
    lim_set(1, lim_on ? s->speed_limit : -1);
    lim_set(2, acc && s->acc_set_kph > 0 ? s->acc_set_kph : -1);
    acc_reason_update(s, t_now, acc);

    // Seite 3: Temperaturen ändern sich langsam, kein Halten nötig. Beim Laden kommen Motor und
    // Inverter nicht (0x315 nur fahrbereit), dafür Bordlader und Kühlmittel am Akku
    static bool p3_chg;
    if (p3_chg != s_chg_shown) {
        p3_chg = s_chg_shown;
        lv_image_set_src(s_motor.icon, p3_chg ? &td_icon_charger : &td_icon_motor);
        lv_image_set_src(s_inv.icon, p3_chg ? &td_icon_coolant : &td_icon_inverter);
    }
    char buf[16];
    fmt_temp(buf, sizeof buf, !fresh ? INT16_MIN : p3_chg ? s->charger_temp_c : s->motor_temp_c);
    set_text(s_motor.val, buf);
    fmt_temp(buf, sizeof buf, !fresh ? INT16_MIN : p3_chg ? s->coolant_bat_c : s->inverter_temp_c);
    set_text(s_inv.val, buf);
    fmt_temp(buf, sizeof buf, fresh ? s->batt_tmin_c : INT16_MIN);
    set_text(s_tmin.val, buf);
    fmt_temp(buf, sizeof buf, fresh ? s->batt_tmax_c : INT16_MIN);
    set_text(s_tmax.val, buf);

    // Seite 2: jede Messung sammeln, einmal je Sekunde anzeigen; "keine Daten" sofort
    if (valid) {
        power_avg_add(s->power_w, s->speed < 0 ? -1 : s->speed_kph ? s->speed : s->speed * 1609 / 1000);
    }
    if (valid == s_shown_valid && valid && t_now - s_shown_us < VAL_HOLD_US) {
        return;
    }
    s_shown_valid = valid;
    s_shown_us = t_now;
    int32_t watt = 0, cons10 = CONS_NONE;
    if (valid) {
        power_avg_tick(&watt, &cons10);
    } else {
        power_avg_reset();
    }
    power_show(watt);
    cons_show(cons10);
}

#else  // CONFIG_TD_LAYOUT_TRIP

static lv_obj_t *s_clock, *s_eta_title, *s_eta, *s_eta_min, *s_energy;

static void build_layout(void)
{
    s_clock = label(s_root, &td_font_clock, COL_TEXT);
    lv_obj_align(s_clock, LV_ALIGN_TOP_MID, 0, 110);

    s_eta_title = label(s_root, &td_font_text20, COL_DIM);
    lv_obj_align(s_eta_title, LV_ALIGN_TOP_MID, 0, 260);
    s_eta = label(s_root, &td_font_num48, COL_TEXT);
    lv_obj_align(s_eta, LV_ALIGN_TOP_MID, 0, 286);
    s_eta_min = label(s_root, &td_font_text28, COL_DIM);
    lv_obj_align(s_eta_min, LV_ALIGN_TOP_MID, 0, 352);
    s_energy = label(s_root, &td_font_text28, COL_TEXT);
    lv_obj_align(s_energy, LV_ALIGN_TOP_MID, 0, 404);
}

static void format_hhmm(uint32_t utc, char *buf, size_t n)
{
    time_t t = (time_t)utc;
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(buf, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

static void update_layout(const car_state_t *s, bool fresh)
{
    char buf[40];
    uint32_t now = car_state_now_utc(s);

    if (now) {
        format_hhmm(now, buf, sizeof(buf));
    } else {
        strcpy(buf, "--:--");
    }
    set_text(s_clock, buf);
    lv_obj_align(s_clock, LV_ALIGN_TOP_MID, 0, 110);

    bool route = fresh && s->nav_active && s->nav_minutes >= 0 && now;
    if (route) {
        set_text(s_eta_title, "Ankunft");
        format_hhmm(now + (uint32_t)s->nav_minutes * 60u, buf, sizeof(buf));
        set_text(s_eta, buf);
        if (s->nav_minutes >= 60) {
            snprintf(buf, sizeof(buf), "in %d\xE2\x80\x89h %02d\xE2\x80\x89min", s->nav_minutes / 60,
                     s->nav_minutes % 60);
        } else {
            snprintf(buf, sizeof(buf), "in %d\xE2\x80\x89min", s->nav_minutes);
        }
        set_text(s_eta_min, buf);
    } else {
        set_text(s_eta_title, fresh ? "keine Route" : "");
        set_text(s_eta, "");
        set_text(s_eta_min, "");
    }
    lv_obj_align(s_eta_title, LV_ALIGN_TOP_MID, 0, 260);
    lv_obj_align(s_eta, LV_ALIGN_TOP_MID, 0, 286);
    lv_obj_align(s_eta_min, LV_ALIGN_TOP_MID, 0, 352);

    if (route && s->energy_dest_10wh != INT16_MIN) {
        int e = s->energy_dest_10wh;  // 0,01 kWh
        int whole = e / 100;
        int tenth = (e < 0 ? -e : e) % 100 / 10;
        snprintf(buf, sizeof(buf), "%s%d,%d\xE2\x80\x89kWh am Ziel", (e < 0 && whole == 0) ? "-" : "", whole,
                 tenth);
        set_text(s_energy, buf);
    } else {
        set_text(s_energy, "");
    }
    lv_obj_align(s_energy, LV_ALIGN_TOP_MID, 0, 404);
}

#endif

// ---------- Takt ----------

// Nachtmodus: Die Helligkeit folgt dem Bildschirm im Auto (UI_displayBrightnessLevel, regelt bei
// "Auto" nach dem Umgebungslicht), CONFIG_TD_BRIGHTNESS entspricht dort 100 %. Fehlt der Wert,
// nach dem Sonnenstand: nachts NIGHT_PCT. Ohne frische Daten bleibt die letzte Helligkeit stehen.
// Wechsel weich, 1 % je Takt (50 ms).
#define DIM_MIN_PCT      30      // nie dunkler als so viel Prozent von CONFIG_TD_BRIGHTNESS
#define NIGHT_PCT        40

static void brightness_update(const car_state_t *s, bool fresh)
{
    static int s_target = CONFIG_TD_BRIGHTNESS;
    if (fresh) {
        int rel = 100;
        if (s->ui_brightness >= 0) {
            rel = LV_MAX(s->ui_brightness, DIM_MIN_PCT);
        } else if (s->sun_up == 0) {
            rel = NIGHT_PCT;
        }
        s_target = LV_MAX(1, CONFIG_TD_BRIGHTNESS * rel / 100);
    }
    if (s_bright_cur != s_target) {
        s_bright_cur += s_bright_cur < s_target ? 1 : -1;
        brightness_apply();
    }
}

// ---------- Laden: Ladesäule rechts, Auto links, Elektronen fließen hinüber ----------
// Rechtes Display: Säule, Kabel hängt nach links aus dem Bild. Linkes Display: Auto von der Seite
// (Front links), die Elektronen kommen von rechts zur Ladeklappe und laufen in den Akku.
// Beide Kabel enden auf derselben Höhe am Rand, so sieht es aus wie ein Strom über beide Displays.

LV_FONT_DECLARE(td_font_value);  // SoC bzw. kW, in allen Layouts

#define CHG_Y 330                       // Höhe des Kabels am Bildrand (beide Displays): tiefster
                                        // Punkt des Durchhangs, dort läuft es waagrecht hinaus
#define CHG_ON_US (3 * 1000000LL)       // so lange laden, bis die Animation erscheint
#define CHG_OFF_US (10 * 1000000LL)     // so lange nicht mehr laden, bis sie verschwindet
#define CHG_STALE_US (60 * 1000000LL)   // so lange ohne Daten stehen bleiben
#define CHG_PTS 48
#define CHG_SPACING 34.0f               // Abstand der Elektronen auf dem Weg
#if CONFIG_TD_LAYOUT_POWER
#define CHG_FADE 60.0f                  // Elektronen blenden zum Bildrand hin aus
#else
#define CHG_FADE 14.0f                  // erst am Akku
#endif
#define COL_CHG_LINE lv_color_hex(0xB8BEC6)
#define COL_CHG_DIM  lv_color_hex(0x4A4F57)
#define COL_ELECTRON lv_color_hex(0x5CFF8F)  // grün, weil sie gut sind (chk)
#define COL_CHG_GREEN lv_color_hex(0x00D25A)
#define COL_CHG_UNIT COL_TEXT  // Einheit % bzw. kW voll wie die Zahl (chk)

static lv_obj_t *s_chg_root;    // deckt das Layout ab, solange geladen wird
static lv_obj_t *s_chg_pic;     // Säule bzw. Auto (selten neu gezeichnet)
static lv_obj_t *s_chg_flow;    // Elektronen (jedes Bild neu)
static lv_obj_t *s_chg_value;   // SoC bzw. kW
static lv_obj_t *s_chg_unit;
static float s_chg_x[CHG_PTS], s_chg_y[CHG_PTS], s_chg_len[CHG_PTS];
static int s_chg_n;
static float s_chg_speed = 80.0f;  // Pixel je Sekunde, wächst mit der Ladeleistung
static float s_chg_phase;
static int64_t s_chg_last_us;
static int s_chg_soc __attribute__((unused)) = -1;  // nur Layout "Fahrt" (Akku im Auto)
static int64_t s_chg_yes_since, s_chg_no_since;

static void chg_path_add(float x, float y)
{
    if (s_chg_n >= CHG_PTS) {
        return;
    }
    float l = 0;
    if (s_chg_n > 0) {
        float dx = x - s_chg_x[s_chg_n - 1], dy = y - s_chg_y[s_chg_n - 1];
        l = s_chg_len[s_chg_n - 1] + sqrtf(dx * dx + dy * dy);
    }
    s_chg_x[s_chg_n] = x;
    s_chg_y[s_chg_n] = y;
    s_chg_len[s_chg_n] = l;
    s_chg_n++;
}

// Punkt auf dem Weg nach Strecke d
static void chg_path_at(float d, float *x, float *y)
{
    int i = 1;
    while (i < s_chg_n - 1 && s_chg_len[i] < d) {
        i++;
    }
    float l0 = s_chg_len[i - 1], l1 = s_chg_len[i];
    float t = l1 > l0 ? (d - l0) / (l1 - l0) : 0;
    *x = s_chg_x[i - 1] + (s_chg_x[i] - s_chg_x[i - 1]) * t;
    *y = s_chg_y[i - 1] + (s_chg_y[i] - s_chg_y[i - 1]) * t;
}

static void chg_line(lv_layer_t *layer, const lv_area_t *o, lv_color_t col, int32_t w,
                     float x1, float y1, float x2, float y2)
{
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = col;
    d.width = w;
    d.round_start = 1;
    d.round_end = 1;
    d.p1.x = (lv_value_precise_t)(o->x1 + x1);
    d.p1.y = (lv_value_precise_t)(o->y1 + y1);
    d.p2.x = (lv_value_precise_t)(o->x1 + x2);
    d.p2.y = (lv_value_precise_t)(o->y1 + y2);
    lv_draw_line(layer, &d);
}

static void chg_circle(lv_layer_t *layer, const lv_area_t *o, lv_color_t col, lv_opa_t opa,
                       float cx, float cy, int32_t r, bool filled, int32_t w)
{
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = LV_RADIUS_CIRCLE;
    if (filled) {
        d.bg_color = col;
        d.bg_opa = opa;
    } else {
        d.bg_opa = LV_OPA_TRANSP;
        d.border_color = col;
        d.border_opa = opa;
        d.border_width = w;
    }
    lv_area_t a = {(int32_t)(o->x1 + cx - r), (int32_t)(o->y1 + cy - r),
                   (int32_t)(o->x1 + cx + r), (int32_t)(o->y1 + cy + r)};
    lv_draw_rect(layer, &d, &a);
}

#if CONFIG_TD_LAYOUT_POWER
// Ladesäule als Bild (tools/car/supercharger.png, tools/make_car.py), links unten im Kreis; das
// Kabel kommt links hinter ihr hervor, hängt durch und läuft waagrecht auf CHG_Y aus dem Bild
LV_IMAGE_DECLARE(img_supercharger);

#define POST_X 60  // weit links: das Kabel fällt kurz vor dem runden Rand auf CHG_Y (chk)
#define POST_Y 150
#define PLUG_X (POST_X + 8)
#define PLUG_Y (POST_Y + 122)

static void chg_pic_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t o;
    lv_obj_get_coords(s_chg_pic, &o);
    for (int i = 1; i < s_chg_n; i++) {
        chg_line(layer, &o, COL_CHG_DIM, 12, s_chg_x[i - 1], s_chg_y[i - 1], s_chg_x[i], s_chg_y[i]);
    }
    lv_draw_image_dsc_t img;
    lv_draw_image_dsc_init(&img);
    img.src = &img_supercharger;
    lv_area_t a = {o.x1 + POST_X, o.y1 + POST_Y, o.x1 + POST_X + img_supercharger.header.w - 1,
                   o.y1 + POST_Y + img_supercharger.header.h - 1};
    lv_draw_image(layer, &img, &a);
}

static void chg_path_build(void)
{
    float x0 = PLUG_X, y0 = PLUG_Y, cx = PLUG_X - 30, cy = CHG_Y, x1 = -20, y1 = CHG_Y;
    for (int i = 0; i <= 40; i++) {
        float t = i / 40.0f, u = 1 - t;
        chg_path_add(u * u * x0 + 2 * u * t * cx + t * t * x1, u * u * y0 + 2 * u * t * cy + t * t * y1);
    }
}
#else
// Eingebautes Autobild (Front links, tools/make_car.py), verkleinert, damit rechts Platz für das
// Kabel bleibt. Ladeklappe hinten links an der Rückleuchte wie beim Model 3. Der Akku liegt halb
// durchsichtig tief auf den Türen (der Lack scheint durch), gefüllt nach SoC.
LV_IMAGE_DECLARE(car_tesla_charge);

#define CAR_X 30
#define CAR_Y 210  // etwa auf Bodenhöhe der Ladesäule rechts
#define CAR_SX(x) (CAR_X + (x) * 360.0f / 460.0f)  // Koordinaten im großen Bild (460 px breit)
#define CAR_SY(y) (CAR_Y + (y) * 360.0f / 460.0f)
#define CHG_PORT_X CAR_SX(447)
#define CHG_PORT_Y CAR_SY(64)
#define BAT_AX CAR_SX(228)  // linkes und rechtes Ende der Akku-Mittellinie
#define BAT_AY CAR_SY(136)
#define BAT_BX CAR_SX(386)
#define BAT_BY CAR_SY(116)
#define BAT_H 22
#define COL_BAT_EDGE lv_color_hex(0x00AA4B)

static void chg_pic_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t o;
    lv_obj_get_coords(s_chg_pic, &o);
    // Kabel von rechts zur Ladeklappe, unter dem Auto gezeichnet
    for (int i = 1; i < s_chg_n && s_chg_x[i - 1] > CHG_PORT_X; i++) {
        chg_line(layer, &o, COL_CHG_DIM, 12, s_chg_x[i - 1], s_chg_y[i - 1], s_chg_x[i], s_chg_y[i]);
    }
    lv_draw_image_dsc_t img;
    lv_draw_image_dsc_init(&img);
    img.src = &car_tesla_charge;
    lv_area_t a = {o.x1 + CAR_X, o.y1 + CAR_Y, o.x1 + CAR_X + car_tesla_charge.header.w - 1,
                   o.y1 + CAR_Y + car_tesla_charge.header.h - 1};
    lv_draw_image(layer, &img, &a);

    float len = sqrtf((BAT_BX - BAT_AX) * (BAT_BX - BAT_AX) + (BAT_BY - BAT_AY) * (BAT_BY - BAT_AY));
    float ux = (BAT_BX - BAT_AX) / len, uy = (BAT_BY - BAT_AY) / len;
    float nx = -uy * BAT_H / 2, ny = ux * BAT_H / 2;
    // Füllung: eine breite Linie mit geraden Enden, so überlappt nichts doppelt durchsichtig
    if (s_chg_soc > 0) {
        float f = 3 + (len - 6) * LV_MIN(s_chg_soc, 100) / 100.0f;
        lv_draw_line_dsc_t d;
        lv_draw_line_dsc_init(&d);
        d.color = COL_CHG_GREEN;
        d.opa = LV_OPA_70;
        d.width = BAT_H - 6;
        d.p1.x = (lv_value_precise_t)(o.x1 + BAT_AX + ux * 3);
        d.p1.y = (lv_value_precise_t)(o.y1 + BAT_AY + uy * 3);
        d.p2.x = (lv_value_precise_t)(o.x1 + BAT_AX + ux * f);
        d.p2.y = (lv_value_precise_t)(o.y1 + BAT_AY + uy * f);
        lv_draw_line(layer, &d);
    }
    // Rahmen und Pol
    chg_line(layer, &o, COL_BAT_EDGE, 3, BAT_AX + nx, BAT_AY + ny, BAT_BX + nx, BAT_BY + ny);
    chg_line(layer, &o, COL_BAT_EDGE, 3, BAT_BX + nx, BAT_BY + ny, BAT_BX - nx, BAT_BY - ny);
    chg_line(layer, &o, COL_BAT_EDGE, 3, BAT_BX - nx, BAT_BY - ny, BAT_AX - nx, BAT_AY - ny);
    chg_line(layer, &o, COL_BAT_EDGE, 3, BAT_AX - nx, BAT_AY - ny, BAT_AX + nx, BAT_AY + ny);
    chg_line(layer, &o, COL_BAT_EDGE, BAT_H * 45 / 100, BAT_BX + ux * 4, BAT_BY + uy * 4, BAT_BX + ux * 7,
             BAT_BY + uy * 7);
    chg_circle(layer, &o, COL_CHG_GREEN, LV_OPA_COVER, CHG_PORT_X, CHG_PORT_Y, 6, true, 0);
}

static void chg_path_build(void)
{
    // Kabel hängt vom rechten Rand zur Ladeklappe durch, dann durchs Auto zum Akku
    float x0 = 500, y0 = CHG_Y, x1 = CHG_PORT_X + 6, y1 = CHG_PORT_Y;
    float cx = x1 + 40, cy = CHG_Y;  // waagrecht vom Rand herein, wie rechts hinaus
    for (int i = 0; i <= 20; i++) {
        float t = i / 20.0f, u = 1 - t;
        chg_path_add(u * u * x0 + 2 * u * t * cx + t * t * x1, u * u * y0 + 2 * u * t * cy + t * t * y1);
    }
    // über dem hinteren Radlauf nach vorn, dann vor ihm hinunter zum Pol (nicht über den Reifen)
    chg_path_add(CHG_PORT_X, CHG_PORT_Y);
    chg_path_add(CAR_SX(398), CAR_SY(74));
    chg_path_add(CAR_SX(389), CAR_SY(96));
    chg_path_add(BAT_BX + 6, BAT_BY);
}
#endif

static void chg_flow_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t o;
    lv_obj_get_coords(s_chg_pic, &o);  // gleiche Lage wie das Bild
    float total = s_chg_len[s_chg_n - 1];
    for (float d = fmodf(s_chg_phase, CHG_SPACING); d < total; d += CHG_SPACING) {
        float x, y;
        chg_path_at(d, &x, &y);
        // zum Ende hin ausblenden (im Akku bzw. am Bildrand)
        float rest = total - d;
        lv_opa_t opa = rest < CHG_FADE ? (lv_opa_t)(LV_OPA_COVER * rest / CHG_FADE) : LV_OPA_COVER;
        chg_circle(layer, &o, COL_ELECTRON, opa / 4, x, y, 11, true, 0);
        chg_circle(layer, &o, COL_ELECTRON, opa, x, y, 5, true, 0);
    }
}

static void chg_create(void)
{
    s_chg_root = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_chg_root);
    lv_obj_set_size(s_chg_root, SCREEN_W, SCREEN_H);
    lv_obj_set_pos(s_chg_root, 0, 0);
    lv_obj_set_style_bg_color(s_chg_root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_chg_root, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(s_chg_root, false);

    chg_path_build();
    s_chg_pic = lv_obj_create(s_chg_root);
    lv_obj_remove_style_all(s_chg_pic);
    lv_obj_set_size(s_chg_pic, SCREEN_W, SCREEN_H);
    lv_obj_add_event_cb(s_chg_pic, chg_pic_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    // Elektronen: eigenes Objekt über dem Bild, nur sein Rechteck wird je Bild neu gezeichnet
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < s_chg_n; i++) {
        x0 = fminf(x0, s_chg_x[i]);
        y0 = fminf(y0, s_chg_y[i]);
        x1 = fmaxf(x1, s_chg_x[i]);
        y1 = fmaxf(y1, s_chg_y[i]);
    }
    s_chg_flow = lv_obj_create(s_chg_root);
    lv_obj_remove_style_all(s_chg_flow);
    lv_obj_set_pos(s_chg_flow, LV_MAX(0, (int32_t)x0 - 14), LV_MAX(0, (int32_t)y0 - 14));
    lv_obj_set_size(s_chg_flow, LV_MIN(SCREEN_W, (int32_t)x1 + 14) - LV_MAX(0, (int32_t)x0 - 14),
                    (int32_t)(y1 - y0) + 28);
    lv_obj_add_event_cb(s_chg_flow, chg_flow_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    s_chg_value = label(s_chg_root, &td_font_value, COL_TEXT);
    s_chg_unit = label(s_chg_root, &td_font_text28, COL_CHG_UNIT);
#if CONFIG_TD_LAYOUT_POWER
    lv_obj_align(s_chg_value, LV_ALIGN_TOP_MID, -20, 8);  // wirkte bei 18 tiefer als der SoC links (chk)
    lv_label_set_text(s_chg_unit, "kW");
    lv_obj_update_layout(s_chg_value);  // neue Breite, sonst sitzt die Einheit am alten Rand
    lv_obj_align_to(s_chg_unit, s_chg_value, LV_ALIGN_OUT_RIGHT_BOTTOM, 8, -14);
#else
    lv_obj_align(s_chg_value, LV_ALIGN_TOP_MID, -16, 18);  // so hoch es der runde Rand zulässt
    lv_label_set_text(s_chg_unit, "%");
#endif
    lv_obj_set_hidden(s_chg_root, true);
}

static void chg_update(const car_state_t *s, bool fresh, int64_t now)
{
    // Laden: Akku nimmt mindestens 0,5 kW auf, Auto steht. Gang und Geschwindigkeit sendet das
    // Auto nur fahrbereit (0x118, 0x257), beim Laden sind sie meist unbekannt (-1). Rekuperation
    // gibt es nur in Fahrt, sie fällt durch die Geschwindigkeit heraus.
    bool parked = (s->gear == 1 || s->gear < 0) && s->speed <= 0;
    bool yes = fresh && parked && s->power_w != INT32_MIN && s->power_w <= -500;
    // Fehlen nur die Daten (Funklücke), bleibt die Animation stehen: aus erst, wenn frische Daten
    // "lädt nicht" sagen, oder nach CHG_STALE_US ohne Daten
    static int64_t s_fresh_us;
    if (fresh) {
        s_fresh_us = now;
    } else if (s_chg_shown && now - s_fresh_us < CHG_STALE_US) {
        yes = true;
    }
    if (yes) {
        s_chg_no_since = 0;
        if (!s_chg_yes_since) {
            s_chg_yes_since = now;
        }
    } else {
        s_chg_yes_since = 0;
        if (!s_chg_no_since) {
            s_chg_no_since = now;
        }
    }
    bool show = s_chg_shown ? !(s_chg_no_since && now - s_chg_no_since > CHG_OFF_US)
                            : (s_chg_yes_since && now - s_chg_yes_since > CHG_ON_US);
    if (show != s_chg_shown) {
        s_chg_shown = show;
        s_chg_last_us = now;
    }
#if CONFIG_TD_LAYOUT_POWER
    // Seite 3 (Temperaturen) bleibt auch beim Laden wählbar; Seiten 1 und 2 deckt die Animation ab
    bool visible = show && s_page_idx != 2;
#else
    bool visible = show;
#endif
    static bool s_visible;
    if (visible != s_visible) {
        s_visible = visible;
        lv_obj_set_hidden(s_chg_root, !visible);
        s_chg_last_us = now;
    }
    if (!visible) {
        return;
    }
    char buf[16];
    int kw10 = s->power_w != INT32_MIN ? -s->power_w / 100 : 0;
    if (kw10 < 0) {
        kw10 = 0;
    }
#if CONFIG_TD_LAYOUT_POWER
    snprintf(buf, sizeof buf, "%d,%d", kw10 / 10, kw10 % 10);
    if (strcmp(lv_label_get_text(s_chg_value), buf) != 0) {
        lv_label_set_text(s_chg_value, buf);
        lv_obj_update_layout(s_chg_value);  // neue Breite, sonst sitzt die Einheit am alten Rand
        // Dreistellig (Supercharger, "250,0" rund 250 px) passt ganz oben nicht in den Kreis: dann
        // mittig und etwas tiefer, sonst schnitte der runde Rand die erste Ziffer oben links an
        bool wide = lv_obj_get_width(s_chg_value) > 220;
        lv_obj_align(s_chg_value, LV_ALIGN_TOP_MID, wide ? 0 : -20, wide ? 18 : 8);
        lv_obj_update_layout(s_chg_value);
        lv_obj_align_to(s_chg_unit, s_chg_value, LV_ALIGN_OUT_RIGHT_BOTTOM, 8, -14);
    }
#else
    if (s->soc >= 0 && s->soc != s_chg_soc) {
        s_chg_soc = s->soc;
        snprintf(buf, sizeof buf, "%d", s->soc);
        lv_label_set_text(s_chg_value, buf);
        lv_obj_update_layout(s_chg_value);  // neue Breite, sonst sitzt die Einheit am alten Rand
        lv_obj_align_to(s_chg_unit, s_chg_value, LV_ALIGN_OUT_RIGHT_BOTTOM, 6, -14);
        lv_obj_invalidate(s_chg_pic);  // Akku-Füllung
    }
#endif
    // schneller bei mehr Leistung: 11 kW etwa 150 Pixel je Sekunde
    s_chg_speed = LV_CLAMP(40, 40 + kw10, 420);
    s_chg_phase += s_chg_speed * (float)(now - s_chg_last_us) / 1e6f;
    if (s_chg_phase > 1e6f) {
        s_chg_phase = fmodf(s_chg_phase, CHG_SPACING);
    }
    s_chg_last_us = now;
    lv_obj_invalidate(s_chg_flow);
}

// ---------- Firmware-Update: Hinweis über allem ----------

static lv_obj_t *s_ota_box;
static lv_obj_t *s_ota_label;

static void ota_overlay_create(void)
{
    s_ota_box = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_ota_box);
    lv_obj_set_size(s_ota_box, 380, 96);
    lv_obj_align(s_ota_box, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(s_ota_box, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_ota_box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s_ota_box, COL_DIM, 0);
    lv_obj_set_style_border_width(s_ota_box, 2, 0);
    lv_obj_set_style_radius(s_ota_box, 20, 0);
    lv_obj_set_scrollable(s_ota_box, false);
    s_ota_label = label(s_ota_box, &td_font_text28, COL_TEXT);
    lv_obj_center(s_ota_label);
    lv_obj_set_hidden(s_ota_box, true);
}

// Eigenes Update (Laptop oder Internet) oder das des Gateways, das dabei eine Weile schweigt
static void ota_overlay_update(void)
{
    char buf[40];
    const char *txt = NULL;
    int pct;
    switch (ota_progress_get(&pct)) {
    case OTA_PH_LOADING:
        snprintf(buf, sizeof buf, "Firmware-Update %d %%", pct);
        txt = buf;
        break;
    case OTA_PH_RESTART:
        txt = "Neustart ...";
        break;
    case OTA_PH_FAILED:
        txt = "Update fehlgeschlagen";
        break;
    default:
        if (espnow_link_gateway_updating()) {
            txt = "Gateway-Update ...";
        }
        break;
    }
    if (!txt) {
        lv_obj_set_hidden(s_ota_box, true);
        return;
    }
    if (strcmp(lv_label_get_text(s_ota_label), txt) != 0) {
        lv_label_set_text(s_ota_label, txt);
        lv_obj_center(s_ota_label);
    }
    lv_obj_set_hidden(s_ota_box, false);
}

// ---------- Hinweis, warum keine Daten kommen ----------

#if CONFIG_TD_ROLE_RECEIVER && !CONFIG_TD_DEMO
#define HINT_US (10 * 1000000LL)  // so lange ohne Daten; die Kanalsuche nach dem Start dauert ~5 s

static lv_obj_t *s_hint_box;
static lv_obj_t *s_hint_label;

static void hint_create(void)
{
    s_hint_box = lv_obj_create(s_root);  // wandert mit dem Pixel-Shift
    lv_obj_remove_style_all(s_hint_box);
    lv_obj_set_size(s_hint_box, 400, 104);
    lv_obj_align(s_hint_box, LV_ALIGN_TOP_MID, 0, 34);  // links über dem Auto
    lv_obj_set_style_bg_color(s_hint_box, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_hint_box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(s_hint_box, COL_DIM, 0);
    lv_obj_set_style_border_width(s_hint_box, 2, 0);
    lv_obj_set_style_radius(s_hint_box, 20, 0);
    lv_obj_set_scrollable(s_hint_box, false);
    s_hint_label = label(s_hint_box, &td_font_text28, COL_TEXT);
    lv_obj_align(s_hint_label, LV_ALIGN_TOP_MID, 0, 16);
    lv_obj_t *ap = label(s_hint_box, &td_font_text20, COL_TEXT);
    lv_label_set_text(ap, "Bitte AP am Pixel einschalten");
    lv_obj_align(ap, LV_ALIGN_BOTTOM_MID, 0, -16);
    lv_obj_set_hidden(s_hint_box, true);
}

static void hint_update(bool fresh, int64_t now)
{
    static int64_t s_fresh_us;
    if (fresh) {
        s_fresh_us = now;
    }
    const char *txt = NULL;
    if (now - s_fresh_us > HINT_US && lv_obj_is_hidden(s_ota_box)) {
        switch (espnow_link_gateway_state()) {
        case GW_NONE:    txt = "Kein Gateway"; break;
        case GW_NO_DATA: txt = "Keine Daten vom Auto"; break;
        case GW_FOREIGN: txt = "Gateway: andere Version"; break;
        case GW_LIVE:    break;
        }
    }
    if (txt) {
        set_text(s_hint_label, txt);
    }
    lv_obj_set_hidden(s_hint_box, !txt);
}
#define HINT_ON 1
#else
#define HINT_ON 0
#endif

static void ui_tick(lv_timer_t *t)
{
    car_state_t s;
    car_state_get(&s);
    int64_t now = esp_timer_get_time();
    bool fresh = s.link == LINK_DEMO ||
                 (s.link == LINK_LIVE && s.last_data_us && (now - s.last_data_us) < STALE_US);

    arrow_set(&s_arrow_l, fresh ? s.ind_left : IND_OFF);
    arrow_set(&s_arrow_r, fresh ? s.ind_right : IND_OFF);
    update_layout(&s, fresh);
#if BSD_ON
    bsd_update(&s_bsd[0], fresh ? s.bsd_left : BSD_UNKNOWN, now);
    bsd_update(&s_bsd[1], fresh ? s.bsd_right : BSD_UNKNOWN, now);
#endif
    brightness_update(&s, fresh);
    chg_update(&s, fresh, now);
    ota_overlay_update();
#if HINT_ON
    hint_update(fresh, now);
#endif
}

// Einmal kurz nach dem Start. LVGL zeichnet in derselben Task, das erste Bild ist dann fertig.
static void light_up(lv_timer_t *t)
{
    s_lit = true;
    brightness_apply();
}

void ui_init(ui_brightness_fn set_brightness)
{
    s_set_brightness = set_brightness;

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(scr, false);

    s_root = lv_obj_create(scr);
    lv_obj_remove_style_all(s_root);
    lv_obj_set_size(s_root, SCREEN_W, SCREEN_H);
    lv_obj_set_pos(s_root, 0, 0);
    lv_obj_set_scrollable(s_root, false);

#if !CONFIG_TD_LAYOUT_POWER
    arrow_create(&s_arrow_l, s_root, false, ARROW_X, ARROW_Y);
    arrow_create(&s_arrow_r, s_root, true, SCREEN_W - ARROW_X - ARROW_W, ARROW_Y);
#endif

    build_layout();
#if BSD_ON
    bsd_create(&s_bsd[0], false);
    bsd_create(&s_bsd[1], true);
#endif
#if CONFIG_TD_LAYOUT_DRIVE
    // Blinker über Tempomat-Block und Totwinkel
    lv_obj_move_foreground(s_arrow_l.obj);
    lv_obj_move_foreground(s_arrow_r.obj);
#endif

    chg_create();  // zuletzt: liegt über Layout, Pfeilen und Totwinkel
#if HINT_ON
    hint_create();  // darüber: auch die stehen gebliebene Animation sagt dann, dass Daten fehlen
#endif
    ota_overlay_create();
    lv_timer_create(ui_tick, 50, NULL);
    lv_timer_set_repeat_count(lv_timer_create(light_up, LIGHT_UP_MS, NULL), 1);
}

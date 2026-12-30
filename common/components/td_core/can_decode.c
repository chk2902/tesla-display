#include "can_decode.h"

#include <string.h>

// Bitpositionen aus talas9/tesla-can-signal-db, Model 3 Firmware 2026.26.6.5
// (siehe docs/can-signale.md). Alles Intel/little-endian außer 0x528.

#define ID_DI_SYSTEM_STATUS   0x118
#define ID_BMS_HV_BUS_STATUS  0x132
#define ID_BMS_POWER_AVAIL    0x252
#define ID_DIR_TEMPERATURE    0x315
#define ID_PCS_THERMAL        0x2A4
#define ID_VCFRONT_SENSORS    0x321
#define ID_BMS_BMB_MIN_MAX    0x332
#define ID_DAS_STATUS         0x399
#define ID_UI_MAP_DATA        0x238
#define ID_UI_VEHICLE_CONTROL 0x273
#define ID_UI_SOLAR_DATA      0x2D3
#define ID_DI_SPEED           0x257
#define ID_UI_RANGE           0x33A
#define ID_UI_TRIP_PLANNING   0x347
#define ID_VCFRONT_LIGHTING   0x3F5
#define ID_UI_AP_CONTROL      0x3FD
#define ID_UNIX_TIME          0x528
#define ID_PM_LOC_STATE       0x1E5
#define ID_DI_LOC_STATUS      0x286
#define ID_DAS_CONTROL        0x2B9
#define ID_DAS_STATUS2        0x389
#define ID_DAS_LANES          0x239
#define ID_VCSEC_AUTH_INFO    0x2F9

const uint16_t can_decode_ids[] = {
    ID_DI_SPEED,          // ~50 Hz
    ID_VCFRONT_LIGHTING,  // 10 Hz
    ID_DI_SYSTEM_STATUS,
    ID_UI_MAP_DATA,       // 2 Hz
    ID_UI_AP_CONTROL,     // 2 Hz, Seite 2 = Minuten bis Ankunft
    ID_UI_TRIP_PLANNING,  // 1 Hz
    ID_UI_RANGE,
    ID_UNIX_TIME,         // 1 Hz
    ID_BMS_HV_BUS_STATUS, // Spannung, Strom
    ID_BMS_POWER_AVAIL,   // Leistungsgrenzen
    ID_DAS_STATUS,        // Totwinkel, Hände ans Lenkrad (Chassis-Bus), 2 Hz
    ID_DIR_TEMPERATURE,   // Motor, Inverter, 1 Hz
    ID_BMS_BMB_MIN_MAX,   // Akku min./max., 1 Hz
    ID_PCS_THERMAL,       // Bordlader, auch beim Laden
    ID_VCFRONT_SENSORS,   // Kühlmittel am Akku
    ID_UI_VEHICLE_CONTROL,// Bildschirmhelligkeit, 2 Hz
    ID_UI_SOLAR_DATA,     // Sonne auf/unter, 1 Hz
    ID_PM_LOC_STATE,      // Tempomat an/aus (Vehicle-Bus)
    ID_DI_LOC_STATUS,     // Wunschgeschwindigkeit des Tempomaten (laut DBC Party-Bus)
    ID_DAS_CONTROL,       // dito, Ersatz falls 0x286 fehlt
    ID_DAS_STATUS2,       // Erprobung: Ziel des Tempomaten, Kollisionswarnung (Chassis-Bus)
    ID_DAS_LANES,         // Erprobung: Spurlinien, Spurbreite, Krümmung (Chassis-Bus)
    ID_VCSEC_AUTH_INFO,   // aktiver Schlüssel = Fahrer, Seite 0 alle 0,6 s
};
const size_t can_decode_id_count = sizeof(can_decode_ids) / sizeof(can_decode_ids[0]);

bool can_decode_wanted(uint16_t id)
{
    for (size_t i = 0; i < can_decode_id_count; i++) {
        if (can_decode_ids[i] == id) {
            return true;
        }
    }
    return false;
}


static can_decode_acc_diag_t s_acc_diag;
static int64_t s_di_set_us;  // letzte Wunschgeschwindigkeit aus 0x286 (hat Vorrang vor 0x2B9)

void can_decode_acc_diag(can_decode_acc_diag_t *out)
{
    *out = s_acc_diag;
}

// Prüfsumme der Tesla-Frames: Summe aller übrigen Bytes plus beide Bytes der ID
static bool tesla_checksum_ok(uint16_t id, const uint8_t *d, unsigned cs_byte)
{
    unsigned sum = (id & 0xFF) + (id >> 8);
    for (unsigned i = 0; i < 8; i++) {
        if (i != cs_byte) {
            sum += d[i];
        }
    }
    return (uint8_t)sum == d[cs_byte];
}

static void acc_diag_count(int i, uint8_t bus, bool ok)
{
    s_acc_diag.n[i]++;
    s_acc_diag.bus[i] |= (uint8_t)(1u << (bus & 7));
    if (!ok) {
        s_acc_diag.bad[i]++;
    }
}

// Rohwert x0,5 -40 °C, auf ganze Grad gerundet (halbe Grad weg von null)
static int16_t half_deg_to_c(uint32_t raw)
{
    int32_t h = (int32_t)raw - 80;  // halbe Grad
    return (int16_t)(h >= 0 ? (h + 1) / 2 : -((-h + 1) / 2));
}

// Intel-Bitfeld (DBC "@1"): start = niedrigstes Bit, Zählung ab Byte 0 Bit 0
static uint32_t bits_le(const uint8_t *d, uint8_t len, unsigned start, unsigned n)
{
    uint8_t buf[8] = {0};
    memcpy(buf, d, len > 8 ? 8 : len);
    uint64_t v = 0;
    for (int i = 7; i >= 0; i--) {
        v = (v << 8) | buf[i];
    }
    return (uint32_t)((v >> start) & ((n >= 32) ? 0xFFFFFFFFull : ((1ull << n) - 1)));
}

uint32_t can_decode_bits(const uint8_t d[8], unsigned start, unsigned n)
{
    return bits_le(d, 8, start, n);
}

static int32_t sign_extend(uint32_t v, unsigned n)
{
    uint32_t m = 1u << (n - 1);
    return (int32_t)((v ^ m) - m);
}

static bool has_bits(uint8_t len, unsigned start, unsigned n)
{
    return start + n <= (unsigned)len * 8;
}

int16_t can_decode_speed_limit(uint8_t raw)
{
    static const int16_t table[] = {
        -1,                                   // 0 UNKNOWN
        5, 7, 10, 15, 20, 25, 30, 35, 40,     // 1..9
        45, 50, 55, 60, 65, 70, 75, 80, 85,   // 10..18
        90, 95, 100, 105, 110, 115, 120,      // 19..25
        130, 140, 150, 160,                   // 26..29
        0,                                    // 30 UNLIMITED
        -1,                                   // 31 SNA
    };
    return raw < sizeof(table) / sizeof(table[0]) ? table[raw] : -1;
}

bool can_decode_frame(uint16_t id, uint8_t bus, const uint8_t *d, uint8_t len,
                      car_state_t *s, int64_t now_us)
{
    bool changed = false;

#define SET(field, value)                     \
    do {                                      \
        __typeof__(s->field) v_ = (value);    \
        if (s->field != v_) {                 \
            s->field = v_;                    \
            changed = true;                   \
        }                                     \
    } while (0)

    switch (id) {
    case ID_DI_SPEED:
        if (has_bits(len, 24, 10)) {
            uint32_t raw = bits_le(d, len, 24, 9);
            SET(speed, raw == 511 ? -1 : (int16_t)raw);
            SET(speed_kph, bits_le(d, len, 33, 1) != 0);
        }
        break;

    case ID_VCFRONT_LIGHTING:
        if (has_bits(len, 0, 8)) {
            SET(ind_left, (uint8_t)bits_le(d, len, 0, 2));
            SET(ind_right, (uint8_t)bits_le(d, len, 2, 2));
            SET(hazard, (uint8_t)bits_le(d, len, 4, 4));
        }
        break;

    case ID_DI_SYSTEM_STATUS:
        if (has_bits(len, 21, 3)) {
            uint32_t g = bits_le(d, len, 21, 3);
            SET(gear, (g >= 1 && g <= 4) ? (int8_t)g : (int8_t)-1);
        }
        break;

    case ID_UI_MAP_DATA:
        if (has_bits(len, 29, 1)) {
            SET(nav_active, bits_le(d, len, 29, 1) != 0);
            SET(speed_limit, can_decode_speed_limit((uint8_t)bits_le(d, len, 8, 5)));
        }
        break;

    case ID_UI_AP_CONTROL:
        // Gemultiplext: Index 0|3, Seite 2 trägt UI_navMinutesToArrival 17|10
        if (has_bits(len, 17, 10) && bits_le(d, len, 0, 3) == 2) {
            uint32_t m = bits_le(d, len, 17, 10);
            SET(nav_minutes, m >= 1023 ? (int16_t)-1 : (int16_t)m);
        }
        break;

    case ID_UI_TRIP_PLANNING:
        if (has_bits(len, 48, 16)) {
            int32_t e = sign_extend(bits_le(d, len, 48, 16), 16);
            // -32768 SNA, -32767 Strecke zu lang: beides unbekannt
            SET(energy_dest_10wh, (e <= -32767) ? INT16_MIN : (int16_t)e);
        }
        break;

    case ID_UI_RANGE:
        if (has_bits(len, 27, 7)) {
            uint32_t soc = bits_le(d, len, 27, 7);
            SET(soc, soc > 100 ? (int8_t)-1 : (int8_t)soc);
        }
        break;

    case ID_BMS_HV_BUS_STATUS:
        // BMS_dcLinkVoltage 0|16 x0,01 V, BMS_packCurrent 16|16 signed x0,1 A.
        // Ändert sich laufend: nicht als Änderung melden, sonst sendet ESP-NOW bei jedem Frame;
        // der Sender schickt den Wert mit seinem 200-ms-Takt.
        if (has_bits(len, 16, 16)) {
            int32_t mv10 = (int32_t)bits_le(d, len, 0, 16);       // 0,01 V
            int32_t ma100 = sign_extend(bits_le(d, len, 16, 16), 16);  // 0,1 A
            // P[W] = U[0,01 V] * I[0,1 A] / 1000; ein Schritt des Stroms sind rund 35 W
            s->power_w = (int32_t)((int64_t)mv10 * ma100 * PACK_CURRENT_DISCHARGE_SIGN / 1000);
        }
        break;

    case ID_BMS_POWER_AVAIL:
        // BMS_maxRegenPower 0|16 x0,01 kW, BMS_maxDischargePower 16|16 x0,013 kW
        if (has_bits(len, 16, 16)) {
            SET(regen_max_kw, (int16_t)(bits_le(d, len, 0, 16) / 100));
            SET(drive_max_kw, (int16_t)(bits_le(d, len, 16, 16) * 13 / 1000));
        }
        break;

    case ID_DAS_STATUS:
        // Nur der echte DAS_status (Chassis-Bus, 8 Byte). Auf dem Vehicle-Bus läuft unter
        // derselben ID ein anderer 3-Byte-Frame mit Nullen (am Auto 12.12.2026); den mit
        // auszuwerten ließ Tempolimit und Totwinkel im Sekundentakt verschwinden.
        if (len < 8) {
            break;
        }
        SET(ap_state, (uint8_t)bits_le(d, len, 0, 4));  // DAS_autopilotState
        // DAS_blindSpotRearLeft 4|2, DAS_blindSpotRearRight 6|2: 0 frei, 1/2 Warnstufe, 3 SNA
        if (has_bits(len, 6, 2)) {
            SET(bsd_left, (uint8_t)bits_le(d, len, 4, 2));
            SET(bsd_right, (uint8_t)bits_le(d, len, 6, 2));
        }
        if (has_bits(len, 42, 4)) {
            SET(hands_on, (uint8_t)bits_le(d, len, 42, 4));  // DAS_autopilotHandsOnState
        }
        if (has_bits(len, 8, 5)) {
            // DAS_fusedSpeedLimit 8|5 x5 km/h: 0 SNA, 31 keine Begrenzung
            uint32_t raw = bits_le(d, len, 8, 5);
            SET(das_speed_limit, raw == 0 ? -1 : raw == 31 ? 0 : (int16_t)(raw * 5));
        }
        break;

    case ID_PM_LOC_STATE:
        // PM_cruiseState 4|3: 0 nicht verfügbar, 1 bereit, 2 an, 3 an im Stand, 4 übersteuert
        if (len != 8) {
            break;
        }
        acc_diag_count(0, bus, true);
        {
            uint8_t cs = (uint8_t)bits_le(d, len, 4, 3);
            if (cs >= 2 && cs <= 4) {
                s_acc_diag.cruise_was_on = true;
            }
            SET(cruise_state, cs);
        }
        break;

    case ID_DI_LOC_STATUS:
        // Prüfsumme Byte 0; DI_cruiseSetSpeed 15|9 x0,5, Einheit 24|1 (1 km/h, 0 mph)
        if (len != 8) {
            break;
        }
        {
            bool ok = tesla_checksum_ok(id, d, 0);
            acc_diag_count(1, bus, ok);
            if (!ok) {
                break;
            }
            uint32_t raw = bits_le(d, len, 15, 9);
            int32_t v = (int32_t)(raw + 1) / 2;
            if (!bits_le(d, len, 24, 1)) {
                v = (int32_t)(raw * 1609 + 1000) / 2000;  // mph -> km/h
            }
            s_di_set_us = now_us;
            s_acc_diag.set_kph = (int16_t)v;
            SET(acc_set_kph, (int16_t)(raw ? v : -1));
        }
        break;

    case ID_DAS_CONTROL:
        // Prüfsumme Byte 7; DAS_setSpeed 0|12 x0,1 km/h, 4095 SNA. Nur ohne 0x286.
        if (len != 8) {
            break;
        }
        {
            bool ok = tesla_checksum_ok(id, d, 7);
            acc_diag_count(2, bus, ok);
            if (!ok || (s_di_set_us && now_us - s_di_set_us < ACC_SET_STALE_US)) {
                break;
            }
            uint32_t raw = bits_le(d, len, 0, 12);
            int16_t v = raw >= 4095 || raw == 0 ? -1 : (int16_t)((raw + 5) / 10);
            if (v > 0) {
                s_acc_diag.set_kph = v;
            }
            SET(acc_set_kph, v);
        }
        break;

    case ID_DAS_STATUS2:
        // Roh weitergeben, die Anzeige dekodiert. Prüfsumme Byte 7. Zähler und Prüfsumme ändern
        // sich in jedem Frame: nicht als Änderung melden, der Sender schickt im 200-ms-Takt.
        if (len == 8 && tesla_checksum_ok(id, d, 7)) {
            memcpy(s->das2_raw, d, 8);
            s->das2_rx_us = now_us;
        }
        break;

    case ID_DAS_LANES:
        // ohne Prüfsumme, nur Zähler 60|4
        if (len == 8) {
            memcpy(s->lanes_raw, d, 8);
            s->lanes_rx_us = now_us;
        }
        break;

    case ID_VCSEC_AUTH_INFO:
        // Mux 27|3 = 0: VCSEC_activeKeySHA1 32|32, 0xFFFFFFFF = kein Schlüssel aktiv. Dann den
        // letzten behalten. Auf 16 Bit gefaltet: reicht zum Unterscheiden der Fahrer, und die
        // volle Kennung geht nicht über Funk.
        if (len == 8 && bits_le(d, len, 27, 3) == 0) {
            uint32_t key = bits_le(d, len, 32, 32);
            if (key != 0 && key != 0xFFFFFFFFu) {
                uint16_t id = (uint16_t)(key ^ (key >> 16));
                SET(driver_id, id ? id : 1);
            }
        }
        break;

    case ID_UI_VEHICLE_CONTROL:
        // UI_displayBrightnessLevel 32|8 x0,5 %, 255 = SNA
        if (has_bits(len, 32, 8)) {
            uint32_t raw = bits_le(d, len, 32, 8);
            SET(ui_brightness, raw == 255 ? (int8_t)-1 : (int8_t)(raw >= 200 ? 100 : raw / 2));
        }
        break;

    case ID_UI_SOLAR_DATA:
        // UI_isSunUp 25|2: 0 unter, 1 auf, 3 SNA
        if (has_bits(len, 25, 2)) {
            uint32_t raw = bits_le(d, len, 25, 2);
            SET(sun_up, raw <= 1 ? (int8_t)raw : (int8_t)-1);
        }
        break;

    case ID_DIR_TEMPERATURE:
        // Mux DIR_tempIndex 0|3 = 0: DIR_inverterT 16|8, DIR_statorT 24|8, je +-40 °C, 0 = SNA
        if (has_bits(len, 24, 8) && bits_le(d, len, 0, 3) == 0) {
            uint32_t inv = bits_le(d, len, 16, 8), sta = bits_le(d, len, 24, 8);
            SET(inverter_temp_c, inv ? (int16_t)((int32_t)inv - 40) : INT16_MIN);
            SET(motor_temp_c, sta ? (int16_t)((int32_t)sta - 40) : INT16_MIN);
        }
        break;

    case ID_PCS_THERMAL:
        // PCS_chgPhATemp 0|11, B 11|11, C 22|11, je vorzeichenbehaftet x0,1 +40 °C; SNA laut DBC
        // Rohwert 1025 (vorzeichenbehaftet -1023), -1024 liegt außerhalb des Bereichs
        if (has_bits(len, 22, 11)) {
            int32_t best = INT32_MIN;
            for (unsigned i = 0; i < 3; i++) {
                int32_t raw = sign_extend(bits_le(d, len, i * 11, 11), 11);
                if (raw > -1023) {
                    int32_t c = raw >= 0 ? (raw + 5) / 10 : -((-raw + 5) / 10);
                    if (c + 40 > best) {
                        best = c + 40;
                    }
                }
            }
            SET(charger_temp_c, best == INT32_MIN ? INT16_MIN : (int16_t)best);
        }
        break;

    case ID_VCFRONT_SENSORS:
        // VCFRONT_tempCoolantBatInlet 0|10, x0,125 -40 °C, gültig bis 85 °C (Rohwert 1000)
        if (has_bits(len, 0, 10)) {
            uint32_t raw = bits_le(d, len, 0, 10);
            SET(coolant_bat_c, raw > 1000 ? INT16_MIN : (int16_t)((int32_t)(raw + 4) / 8 - 40));
        }
        break;

    case ID_BMS_BMB_MIN_MAX:
        // Mux 0|2 = 0: BMS_thermistorTMax 16|8, TMin 24|8, je x0,5 -40 °C
        if (has_bits(len, 24, 8) && bits_le(d, len, 0, 2) == 0) {
            SET(batt_tmax_c, half_deg_to_c(bits_le(d, len, 16, 8)));
            SET(batt_tmin_c, half_deg_to_c(bits_le(d, len, 24, 8)));
        }
        break;

    case ID_UNIX_TIME:
        // UnixTimeSeconds 7|32@0+: Motorola, d. h. Byte 0..3 big-endian
        if (len >= 4) {
            uint32_t t = ((uint32_t)d[0] << 24) | ((uint32_t)d[1] << 16) |
                         ((uint32_t)d[2] << 8) | d[3];
            if (t > 1700000000u) {  // plausibel (nach 11/2023)
                if (t != s->unix_time) {
                    changed = true;
                }
                s->unix_time = t;
                s->unix_time_rx_us = now_us;
            }
        }
        break;

    default:
        break;
    }
#undef SET
    return changed;
}

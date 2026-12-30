#pragma once
// Zustand des Autos, wie ihn die Anzeige braucht. Eine Instanz, geschützt durch
// einen Spinlock. Schreiber: CAN-Dekoder (Gateway), ESP-NOW-Empfang oder Demo.
// Leser: die Oberfläche (car_state_get liefert eine Kopie).

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Blinkerphase wie VCFRONT_indicator*Request: 0 aus, 1 dunkle Phase, 2 Lampe an
enum { IND_OFF = 0, IND_DARK = 1, IND_LIT = 2 };

// Totwinkel wie DAS_blindSpotRear*: 0 frei, 1 Warnung, 2 starke Warnung, 3 unbekannt
enum { BSD_NONE = 0, BSD_WARN = 1, BSD_WARN2 = 2, BSD_UNKNOWN = 3 };

// Zustand der Datenquelle (für den Punkt in der Ecke)
typedef enum {
    LINK_NONE = 0,     // nichts verbunden
    LINK_IDLE,         // Quelle erreichbar (Commander-WLAN bzw. Gateway per ESP-NOW),
                       // aber keine CAN-Frames: Auto schläft (gelber Punkt)
    LINK_LIVE,         // CAN-Frames kommen (Gateway) bzw. ESP-NOW kommt (Empfänger)
    LINK_DEMO,         // Demo-Daten
} link_state_t;

typedef struct {
    // 0x257 DI_speed
    int16_t speed;            // DI_uiSpeed in Anzeigeeinheit, -1 = unbekannt
    bool speed_kph;           // DI_uiSpeedUnits
    // 0x3F5 VCFRONT_lighting
    uint8_t ind_left;         // IND_*
    uint8_t ind_right;
    uint8_t hazard;           // VCFRONT_hazardLightRequest, 0 = keiner
    // 0x118 DI_systemStatus
    int8_t gear;              // 1 P, 2 R, 3 N, 4 D, -1 unbekannt
    // 0x33A UI_range
    int8_t soc;               // UI_uSoe in %, -1 unbekannt
    // 0x238 UI_driverAssistMapData
    bool nav_active;          // UI_navRouteActive
    int16_t speed_limit;      // km/h bzw. mph laut Karte, -1 unbekannt, 0 = unbegrenzt
    // 0x3FD UI_autopilotControl Seite 2
    int16_t nav_minutes;      // UI_navMinutesToArrival, -1 unbekannt
    // 0x347 UI_tripPlanning
    int16_t energy_dest_10wh; // UI_energyAtDestination in 0,01 kWh, INT16_MIN = unbekannt
    // 0x132 BMS_hvBusStatus: Spannung x Strom
    int32_t power_w;          // Akkuleistung in W, + Antrieb, - Rekuperation; INT32_MIN unbekannt
    // 0x252 BMS_powerAvailable
    int16_t drive_max_kw;     // BMS_maxDischargePower, -1 unbekannt
    int16_t regen_max_kw;     // BMS_maxRegenPower, -1 unbekannt
    // 0x399 DAS_status (Chassis-Bus)
    uint8_t bsd_left;         // BSD_*
    uint8_t bsd_right;
    uint8_t hands_on;         // DAS_autopilotHandsOnState: 0 nicht nötig, >= 3 Warnung, 15 unbekannt
    int16_t das_speed_limit;  // DAS_fusedSpeedLimit (Karte + Kamera), wie speed_limit: -1 unbekannt,
                              // 0 unbegrenzt
    uint8_t ap_state;         // DAS_autopilotState: 3..6 Autosteer aktiv, 15 unbekannt
    // Tempomat: 0x1E5 PM_locState (Vehicle-Bus), Wunschgeschwindigkeit aus 0x286 DI_locStatus
    // bzw. 0x2B9 DAS_control (laut DBC nur Party-Bus, am Auto noch zu prüfen)
    uint8_t cruise_state;     // PM_cruiseState: 2 an, 3 an im Stand, 4 übersteuert; 0xFF unbekannt
    int16_t acc_set_kph;      // Wunschgeschwindigkeit in km/h, -1 unbekannt
    // Erprobung (Chassis-Bus, laut DBC): Frames roh, die Anzeige dekodiert selbst
    uint8_t das2_raw[8];      // 0x389 DAS_status2 (Prüfsumme geprüft)
    int64_t das2_rx_us;       // esp_timer-Zeit des letzten Frames, 0 = nie
    uint8_t lanes_raw[8];     // 0x239 DAS_lanes
    int64_t lanes_rx_us;
    // 0x315 DIR_temperature (Heckantrieb), 0x332 BMS_bmbMinMax; °C, INT16_MIN unbekannt
    int16_t motor_temp_c;     // DIR_statorT
    int16_t inverter_temp_c;  // DIR_inverterT
    int16_t batt_tmin_c;      // BMS_thermistorTMin, gerundet
    int16_t batt_tmax_c;      // BMS_thermistorTMax
    // Laden: 0x2A4 PCS_thermalStatus, 0x321 VCFRONT_sensors; °C, INT16_MIN unbekannt
    int16_t charger_temp_c;   // Bordlader, wärmste der Phasen A/B/C
    int16_t coolant_bat_c;    // VCFRONT_tempCoolantBatInlet: Kühlmittel am Akku-Einlass
    // Nachtmodus: 0x273 UI_vehicleControl, 0x2D3 UI_solarData
    int8_t ui_brightness;     // UI_displayBrightnessLevel: Helligkeit des Bildschirms im Auto in %,
                              // -1 unbekannt
    int8_t sun_up;            // UI_isSunUp: 1 Tag, 0 Nacht, -1 unbekannt
    // 0x528 UnixTimeSeconds
    uint32_t unix_time;       // UTC-Sekunden laut Auto, 0 = unbekannt
    int64_t unix_time_rx_us;  // esp_timer-Zeitpunkt, zu dem unix_time galt
    // 0x2F9 VCSEC_additionalAuthInfo
    uint16_t driver_id;       // Kurzkennung des Schlüssels (Handy, Karte), mit dem das Auto
                              // freigegeben ist; 0 = noch keiner. Bleibt nach dem Abmelden stehen

    link_state_t link;
    int64_t last_data_us;     // letzter echter Datensatz (CAN-Frame oder ESP-NOW)
    uint32_t frames_per_s;    // nur Gateway: CAN-Frames je Sekunde (Diagnose)
} car_state_t;

// Auto steht in P. Gang und Geschwindigkeit sendet es erst, wenn es fahrbereit ist: Kam seit dem
// Start des Gateways noch kein Gang, steht es ebenfalls (die 0 der Geschwindigkeit kann kurz vor
// dem Gang da sein).
static inline bool car_parked(const car_state_t *s)
{
    return s->gear == 1 || (s->gear < 0 && s->speed <= 0);
}

// Tempomat bzw. Autosteer an (Autosteer schließt den Tempomaten ein)
static inline bool car_acc_on(const car_state_t *s)
{
    return (s->cruise_state >= 2 && s->cruise_state <= 4) || (s->ap_state >= 3 && s->ap_state <= 6);
}

static inline bool car_autosteer_on(const car_state_t *s)
{
    return s->ap_state >= 3 && s->ap_state <= 6;
}

void car_state_init(void);
void car_state_get(car_state_t *out);

// Ändert den Zustand unter dem Lock. fn bekommt einen Zeiger auf den Zustand.
typedef void (*car_state_fn)(car_state_t *s, void *ctx);
void car_state_update(car_state_fn fn, void *ctx);

// Aktuelle UTC-Zeit aus der letzten Auto-Zeit plus vergangene Zeit, 0 = unbekannt
uint32_t car_state_now_utc(const car_state_t *s);

#ifdef __cplusplus
}
#endif

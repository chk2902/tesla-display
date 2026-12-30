#include "sim.h"

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

#include "can_bus.h"
#include "can_decode.h"
#include "car_state.h"
#include "demo_model.h"

// Bitpositionen wie in td_core/can_decode.c (docs/can-signale.md). Das Gegenstück zum Dekoder:
// Was hier hineingeht, muss dort unverändert herauskommen.

#define PERIOD_MS     100    // alle Frames alle 100 ms (im Auto teils schneller, teils langsamer)
#define PACK_MV10     35000  // 350,00 V Akkuspannung

static sim_frame_fn s_on_frame;

// Intel-Bitfeld (DBC "@1") setzen
static void put(uint8_t *d, unsigned start, unsigned n, uint32_t v)
{
    for (unsigned i = 0; i < n; i++) {
        unsigned b = start + i;
        if (v & (1u << i)) {
            d[b / 8] |= (uint8_t)(1u << (b % 8));
        } else {
            d[b / 8] &= (uint8_t)~(1u << (b % 8));
        }
    }
}

static void send(uint8_t bus, uint32_t id, const uint8_t *d)
{
    s_on_frame(bus, id, false, 8, d);
}

// UI_mapSpeedLimit-Stufe zu km/h (Umkehrung von can_decode_speed_limit)
static uint32_t map_limit_raw(int16_t kmh)
{
    if (kmh < 0) {
        return 0;   // UNKNOWN
    }
    for (uint32_t r = 1; r < 31; r++) {
        if (can_decode_speed_limit((uint8_t)r) == kmh) {
            return r;
        }
    }
    return 0;
}

static uint32_t temp40(int16_t c)
{
    return c == INT16_MIN ? 0 : (uint32_t)(c + 40);
}

static void send_all(const car_state_t *m)
{
    uint8_t d[8];

    memset(d, 0, 8);  // DI_speed: DI_uiSpeed 24|9, Einheit 33|1
    put(d, 24, 9, m->speed < 0 ? 511 : (uint32_t)m->speed);
    put(d, 33, 1, m->speed_kph);
    send(BUS_VEHICLE, 0x257, d);

    memset(d, 0, 8);  // VCFRONT_lighting: Blinker 0|2, 2|2, Warnblinker 4|4
    put(d, 0, 2, m->ind_left);
    put(d, 2, 2, m->ind_right);
    put(d, 4, 4, m->hazard);
    send(BUS_VEHICLE, 0x3F5, d);

    memset(d, 0, 8);  // DI_systemStatus: Gang 21|3
    put(d, 21, 3, m->gear < 0 ? 0 : (uint32_t)m->gear);
    send(BUS_VEHICLE, 0x118, d);

    memset(d, 0, 8);  // UI_driverAssistMapData: Tempolimit 8|5, Route aktiv 29|1
    put(d, 8, 5, m->speed_limit == 0 ? 30 : map_limit_raw(m->speed_limit));
    put(d, 29, 1, m->nav_active);
    send(BUS_VEHICLE, 0x238, d);

    memset(d, 0, 8);  // UI_autopilotControl Seite 2: Minuten bis Ankunft 17|10
    put(d, 0, 3, 2);
    put(d, 17, 10, m->nav_minutes < 0 ? 1023 : (uint32_t)m->nav_minutes);
    send(BUS_VEHICLE, 0x3FD, d);

    memset(d, 0, 8);  // UI_tripPlanning: Energie am Ziel 48|16 signed x0,01 kWh
    put(d, 48, 16, (uint16_t)(m->energy_dest_10wh == INT16_MIN ? -32768 : m->energy_dest_10wh));
    send(BUS_VEHICLE, 0x347, d);

    memset(d, 0, 8);  // UI_range: uSoe 27|7
    put(d, 27, 7, m->soc < 0 ? 127 : (uint32_t)m->soc);
    send(BUS_VEHICLE, 0x33A, d);

    memset(d, 0, 8);  // UnixTimeSeconds: Byte 0..3 big-endian
    d[0] = (uint8_t)(m->unix_time >> 24);
    d[1] = (uint8_t)(m->unix_time >> 16);
    d[2] = (uint8_t)(m->unix_time >> 8);
    d[3] = (uint8_t)m->unix_time;
    send(BUS_VEHICLE, 0x528, d);

    memset(d, 0, 8);  // BMS_hvBusStatus: Spannung 0|16 x0,01 V, Strom 16|16 signed x0,1 A
    int32_t ma100 = m->power_w == INT32_MIN ? 0 : m->power_w * 1000 / PACK_MV10
                    * PACK_CURRENT_DISCHARGE_SIGN;
    put(d, 0, 16, PACK_MV10);
    put(d, 16, 16, (uint16_t)(int16_t)ma100);
    send(BUS_VEHICLE, 0x132, d);

    memset(d, 0, 8);  // BMS_powerAvailable: Reku 0|16 x0,01 kW, Antrieb 16|16 x0,013 kW
    put(d, 0, 16, m->regen_max_kw < 0 ? 0 : (uint32_t)m->regen_max_kw * 100);
    put(d, 16, 16, m->drive_max_kw < 0 ? 0 : ((uint32_t)m->drive_max_kw * 1000 + 12) / 13);
    send(BUS_VEHICLE, 0x252, d);

    memset(d, 0, 8);  // DAS_status (Chassis): Autopilot 0|4, Totwinkel 4|2, 6|2, Tempolimit 8|5,
                      // Hand 42|4
    put(d, 0, 4, m->ap_state);
    put(d, 4, 2, m->bsd_left);
    put(d, 6, 2, m->bsd_right);
    put(d, 8, 5, m->das_speed_limit < 0 ? 0 : m->das_speed_limit == 0 ? 31
                 : (uint32_t)m->das_speed_limit / 5);
    put(d, 42, 4, m->hands_on);
    send(BUS_CHASSIS, 0x399, d);

    memset(d, 0, 8);  // PM_locState: Tempomat 4|3
    put(d, 4, 3, m->cruise_state == 0xFF ? 0 : m->cruise_state);
    send(BUS_VEHICLE, 0x1E5, d);

    memset(d, 0, 8);  // DI_locStatus: Wunschgeschwindigkeit 15|9 x0,5, km/h 24|1, Prüfsumme Byte 0
    put(d, 15, 9, m->acc_set_kph < 0 ? 0 : (uint32_t)m->acc_set_kph * 2);
    put(d, 24, 1, 1);
    {
        unsigned sum = 0x86 + 0x02;
        for (int i = 1; i < 8; i++) {
            sum += d[i];
        }
        d[0] = (uint8_t)sum;
    }
    send(BUS_VEHICLE, 0x286, d);

    memset(d, 0, 8);  // DIR_temperature Mux 0: Inverter 16|8, Stator 24|8, je +40
    put(d, 16, 8, temp40(m->inverter_temp_c));
    put(d, 24, 8, temp40(m->motor_temp_c));
    send(BUS_VEHICLE, 0x315, d);

    memset(d, 0, 8);  // BMS_bmbMinMax Mux 0: TMax 16|8, TMin 24|8, je x0,5 -40 °C
    put(d, 16, 8, (uint32_t)((m->batt_tmax_c + 40) * 2));
    put(d, 24, 8, (uint32_t)((m->batt_tmin_c + 40) * 2));
    send(BUS_VEHICLE, 0x332, d);

    memset(d, 0, 8);  // UI_vehicleControl: Bildschirmhelligkeit 32|8 x0,5 %
    put(d, 32, 8, m->ui_brightness < 0 ? 255 : (uint32_t)m->ui_brightness * 2);
    send(BUS_VEHICLE, 0x273, d);

    memset(d, 0, 8);  // UI_solarData: Sonne auf 25|2
    put(d, 25, 2, m->sun_up < 0 ? 3 : (uint32_t)m->sun_up);
    send(BUS_VEHICLE, 0x2D3, d);
}

static void sim_task(void *arg)
{
    static car_state_t m;  // eigene Werte, nicht der Zustand, den der Dekoder füllt
    int64_t start = esp_timer_get_time();
    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        demo_model_step(&m, (float)(esp_timer_get_time() - start) / 1e6f);
        send_all(&m);
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(PERIOD_MS));
    }
}

void sim_start(sim_frame_fn on_frame)
{
    s_on_frame = on_frame;
    xTaskCreate(sim_task, "sim", 4096, NULL, 5, NULL);
}

# CAN-Signale: Übersicht nach Bus und Gruppe

Kurzliste mit Name und Bedeutung. Bitpositionen, Skalierung und was am Auto
geprüft ist, stehen in [can-signale.md](can-signale.md).

Busse am Auto: **Vehicle** = OBD 6/14 (TWAI, Bus 0), **Chassis** = OBD 3/11 (MCP2518FD, Bus 1).
Den Party-Bus erreicht das Gateway nicht.

## A. Was das Gateway liest (22 IDs, `can_decode_ids` in `can_decode.c`)

### Vehicle-Bus

| Gruppe | ID | Name | Beschreibung |
|---|---|---|---|
| Fahren | 0x257 | DI_speed | Tacho wie im Auto (km/h), Einheit, feine Geschwindigkeit; liegt auf **beiden** Bussen |
| Fahren | 0x118 | DI_systemStatus | Gang P/R/N/D; liegt auf **beiden** Bussen |
| Fahren | 0x1E5 | PM_locState | Tempomat: bereit / an / an im Stand / übersteuert |
| Licht | 0x3F5 | VCFRONT_lighting | Blinker links/rechts, Warnblinker samt Grund |
| Navigation | 0x238 | UI_driverAssistMapData | Route aktiv, Tempolimit aus der Karte, nächste Abzweigung (≤ 300 m); auch Chassis |
| Navigation | 0x3FD | UI_autopilotControl (Mux 2) | Minuten bis zur Ankunft; auch Chassis |
| Navigation | 0x347 | UI_tripPlanning | Energie am Ziel (kWh), Außentemperatur am Ziel, Routenplanung aktiv |
| Akku | 0x33A | UI_range | Akku-% wie im Display, Reichweite |
| Akku | 0x132 | BMS_hvBusStatus | Akkuspannung und -strom, daraus die Leistung |
| Akku | 0x252 | BMS_powerAvailable | höchste Reku- und Antriebsleistung |
| Temperaturen | 0x315 | DIR_temperature | Motor (Stator) und Inverter |
| Temperaturen | 0x332 | BMS_bmbMinMax | Akkutemperatur min./max. |
| Temperaturen | 0x2A4 | PCS_thermalStatus | Bordlader beim Laden (wärmste Phase) |
| Temperaturen | 0x321 | VCFRONT_sensors | Kühlmittel am Akkueingang (beim Laden) |
| Anzeige/Zeit | 0x528 | UnixTimeSeconds | Uhrzeit (UTC), dazu Ankunftszeit |
| Anzeige/Zeit | 0x273 | UI_vehicleControl | Helligkeit des Auto-Bildschirms, für den Nachtmodus |
| Anzeige/Zeit | 0x2D3 | UI_solarData | Sonne auf/unter, Ersatz für den Nachtmodus; auch Chassis |
| Fahrer | 0x2F9 | VCSEC_additionalAuthInfo (Mux 0) | Kennung des aktiven Schlüssels (Handy, Karte); danach merken sich die Displays die Seite je Fahrer |

### Chassis-Bus

| Gruppe | ID | Name | Beschreibung |
|---|---|---|---|
| Assistenz | 0x399 | DAS_status | Totwinkel links/rechts, Tempolimit aus Kamera und Karte, Autosteer-Zustand, „Hände ans Lenkrad“ |
| Erprobung | 0x389 | DAS_status2 | worauf der Tempomat reagiert, Kollisionswarnung, ACC-Limit, Kurventempo; als Symbol auf „Leistung“ Seite 1 unten rechts, wenn der Tempomat an ist |
| Erprobung | 0x239 | DAS_lanes | Spurlinien links/rechts, Spurbreite, Sichtweite, Krümmung C0–C3, Gabelungen; wird übertragen, aber nicht angezeigt |

### Wunschgeschwindigkeit, wird auf beiden Bussen gesucht

| Gruppe | ID | Name | Beschreibung |
|---|---|---|---|
| Tempomat | 0x286 | DI_locStatus | Wunschgeschwindigkeit ×0,5, mit Prüfsumme; liegt auf dem Party-Bus und kommt am eigenen Auto nicht an |
| Tempomat | 0x2B9 | DAS_control | Wunschgeschwindigkeit ×0,1 km/h, kommt am eigenen Auto auf dem **Chassis-Bus** |

## B. Was es zusätzlich gäbe (Kandidaten)

Nur aus den DBCs, **nicht am eigenen Auto geprüft**. Ausnahme: Kilometerstand 0x5F3 hat talas9
am Auto mitgeschnitten.

### Vehicle-Bus

| Gruppe | ID | Name | Beschreibung |
|---|---|---|---|
| Fahren | 0x118 | DI_accelPedalPos, DI_brakePedalState | Fahrpedal in %, Bremse getreten; dieselbe Nachricht wie der Gang |
| Fahren | 0x129 | SCCM_steeringAngleSensor | Lenkwinkel und Lenkgeschwindigkeit |
| Fahren | 0x5F3 / 0x3B6 | UI_odo / DI_odometer | Kilometerstand (0x5F3 laut talas9 am Auto geprüft) |
| Fahren | 0x3FE | DI_estimatedBrakeTemp | geschätzte Bremstemperatur je Rad |
| Leistung | 0x266 / 0x2E5 | DIR_power / DIF_power | Motorleistung hinten/vorn. **In 2026.38 verschoben**, neue Lage nicht veröffentlicht |
| Leistung | 0x268 | DI_systemPower | höchste Antriebs- und Rekuleistung (zeigt, wenn die Reku begrenzt ist) |
| Akku | 0x292 | BMS_socStatus | SoC min./max./Mittel, wie viel Ladeleistung der Akku gerade annehmen könnte |
| Akku | 0x352 | BMS_energyStatus | Akku-kWh voll, kWh übrig, kWh bis voll |
| Akku | 0x3D2 | BMS_kwhCounter | kWh insgesamt geladen und entladen |
| Akku | 0x492 | BMS_stateOfHealth | Akkugesundheit (SoH) in % |
| Laden | 0x33B | UI_powerEstimates | Verbrauch im Stand, Restladezeit bis zum Ziel-% |
| Laden | 0x13D / 0x472 | CP_chargeStatus / BMS_chargeInfo | Ladeart AC/DC, Stromgrenze der Ladestation |
| Reifen | 0x25A | VCSEC_TPMSDisplay | Reifendruck aller vier Räder (×0,025 bar) und Warnlampe |
| Reifen | 0x219 | VCSEC_TPMSData | je Rad Druck und Temperatur (gemultiplext) |
| Licht | 0x3F6 | VCFRONT_lightStatus | Abblend-, Fern- und Nebellicht |
| Licht | 0x3E2 | VCLEFT_lightStatus | Bremslicht |
| Licht | 0x3E9 | DAS_bodyControls | Fernlichtassistent, Scheibenwischer-Stufe |
| Karosserie | 0x102 / 0x103 | VCLEFT/VCRIGHT_doorStatus | Türen und Schlösser |
| Karosserie | 0x3A1 | VCFRONT_vehicleStatus | Fahrer angeschnallt, Fahrertür, Fahrer anwesend |
| Klima | 0x243 | VCRIGHT_hvacStatus | geschätzte Innenraumtemperatur, Klima an |
| 12 V | 0x261 | VCFRONT_12VBatteryStatus | Spannung, Strom und Temperatur der 12-V-Batterie |
| Navigation | 0x3D8 | UI_elevationStatus | Höhe über dem Meer, Höhe am Ziel |

### Chassis-Bus

| Gruppe | ID | Name | Beschreibung |
|---|---|---|---|
| Assistenz | 0x3F8 | UI_driverAssistControl | Abstandsstufe des Tempomaten (1–7) |
| Assistenz | 0x218 | UI_driverAssistRoadSign | Entfernung zur Haltelinie bzw. Ampel |
| GPS | 0x2F8 | UI_gpsVehicleSpeed | GPS-Geschwindigkeit, Fahrtrichtung (Kompass), eigene Tempo-Toleranz |
| Bewegung | 0x101 | RCM_inertial1 | Gier-, Nick- und Wankrate |
| Reifen | 0x31F | TPMS_data | Reifendruck und -temperatur |
| Fahren | 0x3F3 | UI_odo | Kilometerstand |

## Was es auf keinem Bus gibt

- Abbiegehinweise (nächstes Manöver, Straßenname, Entfernung) und den Namen des Ziels
- Entfernung zum Vordermann als Zahl
- Ankunfts-Akku in % (nur kWh, `UI_energyAtDestination`)

## Hinweise

**Motorleistung:** Laut Changelog von Scan My Tesla hat Tesla sie mit 2026.38.6 verschoben; die neuen
IDs sind nicht veröffentlicht. Die Anzeige rechnet die Leistung deshalb aus Akkuspannung und
-strom (0x132).

**Im Auto nachsehen:** Der „Signal Viewer“ im Service-Modus (unter Werkzeuge) zeigt Signalnamen am
eigenen Auto.

## Quellen

Zusätzlich zu den Quellen in [can-signale.md](can-signale.md):

- commaai/opendbc (MIT, gepflegt), https://github.com/commaai/opendbc:
  `tesla_model3_party.dbc`, `tesla_model3_vehicle.dbc`, `car/tesla/carstate.py`.
  Von openpilot auf der Straße genutzt, aber fast nur Party-Bus.
- onyx-m2/onyx-m2-dbc, https://github.com/onyx-m2/onyx-m2-dbc: je Nachricht VEH oder CH
  vermerkt, Stand 2024, keine Lizenzdatei.
- outlandnish/tm3diag (GPL-3.0), https://github.com/outlandnish/tm3diag: erzeugt aus einem
  Firmware-Abbild eine DBC (IDs der Ethernet-Seite, müssen noch auf CAN abgebildet werden).
- Scan My Tesla Changelog, https://sites.google.com/view/scanmytesla/changelog-3-0
- Teslalogger, Signalliste von Scan My Tesla (ohne CAN-IDs),
  https://teslalogger.de/docs/extras/signalIds

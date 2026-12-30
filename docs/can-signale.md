# CAN-Signale Model 3 (2023, pre-Highland)

Grundlage sind öffentliche DBCs (Quellen unten) und die Open-Source-App wattline. Was davon am
eigenen Auto geprüft ist, steht unter [„Geprüft am eigenen Auto“](#geprüft-am-eigenen-auto). Neue
Signale vor der Nutzung mit `tools/usb_capture.py` gegenprüfen und dort eintragen.

Kurzübersicht nach Bus und Gruppe, mit weiteren Kandidaten: [can-signalliste.md](can-signalliste.md).

## Welcher Bus was liefert

- Das Gateway hängt am Diagnoseanschluss der **rechten A-Säule** (`can-zugang.md`). Dort liegen
  **Vehicle-Bus** (OBD 6/14, Bus 0) und **Chassis-Bus** (OBD 3/11, Bus 1).
- Nur auf dem Chassis-Bus gibt es z. B. `DAS_status` 0x399: Tempolimit aus Kamera und Karte,
  Totwinkel, Autopilot-Status.
- Viele UI-Nachrichten schickt das Gateway des Autos auf **beide** Busse (Sender `GTW` in der DBC):
  0x238, 0x334, 0x347, 0x3FD, 0x33A.
- Den Party-Bus erreicht das Gateway nicht.

## Signale für die zwei Displays

Bitnummern im DBC-Format `start|länge@1` = Intel/little-endian (Ausnahme 0x528, siehe dort).
Bus laut DBC 2026.26 (VEH = Vehicle, PTY = Party, CH = Chassis).

| Zweck | ID | Nachricht / Signal | Bits | Skalierung / Werte | Bus (DBC) | Rate |
|---|---|---|---|---|---|---|
| Tacho (Anzeigewert) | 0x257 | DI_speed / `DI_uiSpeed` | 24\|9 | 1:1 in Anzeigeeinheit, 511 = SNA | PTY (2021: VEH) | ~50 Hz |
| Einheit dazu | 0x257 | `DI_uiSpeedUnits` | 33\|1 | 1 = km/h, 0 = mph | | |
| Geschwindigkeit fein | 0x257 | `DI_vehicleSpeed` | **43\|13** | ×0,08 −40 km/h, 8191 = SNA | | |
| Blinker links | 0x3F5 | VCFRONT_lighting / `VCFRONT_indicatorLeftRequest` | 0\|2 | 0 aus, 1 dunkle Phase, 2 Lampe an | VEH | 10 Hz |
| Blinker rechts | 0x3F5 | `VCFRONT_indicatorRightRequest` | 2\|2 | wie links | VEH | |
| Warnblinker | 0x3F5 | `VCFRONT_hazardLightRequest` | 4\|4 | 0 keiner, 1 Taste, 2 Verriegeln, 3 Entriegeln, 5 Crash, 6 Alarm, 7 DAS | VEH | |
| Uhrzeit (UTC) | 0x528 | UnixTimeSeconds | 7\|32**@0** | **Motorola/big-endian**, Sekunden seit 1970 | VEH | 1 Hz |
| Uhrzeit (UTC, Felder) | 0x318 | SystemTimeUTC | Jahr 0\|8 (+2000), Monat 8\|8, Sek 16\|8, Std 24\|8, Tag 32\|8, Min 40\|8 | | VEH | |
| Navigation aktiv | 0x238 | UI_driverAssistMapData / `UI_navRouteActive` | 29\|1 | 1 = Route aktiv | VEH+CH | 2 Hz |
| Tempolimit (Karte) | 0x238 | `UI_mapSpeedLimit` | 8\|5 | Stufe, Tabelle unten; 0 unbekannt, 30 unbegrenzt, 31 SNA | VEH+CH | |
| Einheit Tempolimit | 0x238 | `UI_mapSpeedUnits` | 7\|1 | 1 = km/h | | |
| Nächste Abzweigung | 0x238 | `UI_nextBranchDist` | 32\|5 | ×10 m, nur bis 300 m, 31 = SNA (für Autopilot, kein Abbiegehinweis) | | |
| **Minuten bis Ankunft** | 0x3FD | UI_autopilotControl, Mux `UI_autopilotControlIndex` 0\|3 = **2**, `UI_navMinutesToArrival` | 17\|10 | Minuten | VEH+CH | 2 Hz (Seite 2 seltener) |
| Energie am Ziel | 0x347 | UI_tripPlanning / `UI_energyAtDestination` | 48\|16 signed | ×0,01 kWh; −32768 SNA, −32767 Strecke zu lang. Ohne Route = aktuelle Restenergie | VEH | 1 Hz |
| Routenplanung aktiv | 0x347 | `UI_tripPlanningActive` | 0\|1 | | VEH | |
| Außentemperatur am Ziel | 0x347 | `UI_ambientTempAtDestination` | 24\|8 signed | ×0,5 °C, −128 = SNA | VEH | |
| Gang | 0x118 | DI_systemStatus / `DI_gear` | 21\|3 | 1 P, 2 R, 3 N, 4 D, 7 SNA | VEH | |
| Akku % wie im Display | 0x33A | UI_range / `UI_uSoe` | 27\|7 | % | VEH | |
| Reichweite | 0x33A | `UI_ratedRange` | 0\|10 | Meilen | VEH | |
| Akkuspannung | 0x132 | BMS_hvBusStatus / `BMS_dcLinkVoltage` | 0\|16 | ×0,01 V | VEH | |
| Akkustrom | 0x132 | `BMS_packCurrent` | 16\|16 signed | ×0,1 A; **Entladen negativ** (am Auto geprüft, `PACK_CURRENT_DISCHARGE_SIGN` in can_decode.h) | VEH | |
| Max. Reku | 0x252 | BMS_powerAvailable / `BMS_maxRegenPower` | 0\|16 | ×0,01 kW | VEH | |
| Max. Antrieb | 0x252 | `BMS_maxDischargePower` | 16\|16 | ×0,013 kW | VEH | |
| Totwinkel links | 0x399 | DAS_status / `DAS_blindSpotRearLeft` | 4\|2 | 0 frei, 1 Warnung, 2 starke Warnung, 3 SNA | **CH** | 2 Hz |
| Totwinkel rechts | 0x399 | `DAS_blindSpotRearRight` | 6\|2 | wie links | **CH** | |
| Tempolimit (Karte + Kamera) | 0x399 | DAS_status / `DAS_fusedSpeedLimit` | 8\|5 | ×5 km/h; 0 SNA, 31 keine Begrenzung | **CH** | 2 Hz |
| Autosteer aktiv | 0x399 | `DAS_autopilotState` | 0\|4 | 3 aktiv, 4 eingeschränkt, 5 Navigieren, 6 FSD (= Spurlinien), 2 verfügbar, 15 SNA | **CH** | |
| Tempomat an | 0x1E5 | PM_locState / `PM_cruiseState` | 4\|3 | 0 nicht verfügbar, 1 bereit, 2 an, 3 an im Stand, 4 übersteuert | VEH | |
| Wunschgeschwindigkeit | 0x286 | DI_locStatus / `DI_cruiseSetSpeed`, Einheit `DI_cruiseSetSpeedUnits` 24\|1 | 15\|9 | ×0,5, 1 = km/h; Prüfsumme Byte 0 | Party-Bus, kommt am eigenen Auto auf keinem der beiden Busse an | |
| dito, Ersatz | 0x2B9 | DAS_control / `DAS_setSpeed` | 0\|12 | ×0,1 km/h, 4095 SNA; Prüfsumme Byte 7; zählt nur ohne 0x286 | **CH**, liefert hier die Wunschgeschwindigkeit | |
| Hände ans Lenkrad | 0x399 | `DAS_autopilotHandsOnState` | 42\|4 | 0 nicht nötig, 1 erkannt, 2 nicht erkannt, 3 Hinweis, 4/5 Ton, 6 bremst ab, 7 gesperrt, 8 ausgesetzt, 9/10 Ton verstärkt, 15 SNA | **CH** | |
| Erprobung: Ziel des Tempomaten u. a. | 0x389 | DAS_status2, roh übertragen: `DAS_ACC_report` 26\|5, `DAS_longCollisionWarning` 48\|4, `DAS_accSpeedLimit` 0\|9 (×0,4 mph laut DBC, 0 keins, 511 SNA), `DAS_csaState` 32\|2 | Prüfsumme Byte 7 | **CH** | |
| Erprobung: Spurlinien | 0x239 | DAS_lanes, roh übertragen: Spur L/R 0\|1 / 1\|1, Breite 4\|4 (×0,3125 +2 m), Sicht 8\|8 m, C0–C3 16/24/32/40\|8, Nutzung L/R 48\|2 / 50\|2, Gabel L/R 52\|2 / 54\|2 | ohne Prüfsumme | **CH** | |
| Motortemperatur | 0x315 | DIR_temperature, Mux `DIR_tempIndex` 0\|3 = 0, `DIR_statorT` | 24\|8 | −40 °C, 0 = SNA | VEH | 1 Hz |
| Invertertemperatur | 0x315 | Mux 0, `DIR_inverterT` | 16\|8 | −40 °C | VEH | |
| Akku min./max. | 0x332 | BMS_bmbMinMax, Mux 0\|2 = 0, `BMS_thermistorTMin` / `TMax` | 24\|8 / 16\|8 | ×0,5 −40 °C | VEH | 1 Hz |
| Bordlader (Laden) | 0x2A4 | PCS_thermalStatus, `PCS_chgPhATemp` / `B` / `C`, wärmste zählt | 0\|11 / 11\|11 / 22\|11, vorzeichenbehaftet | ×0,1 +40 °C, Rohwert 1025 (−1023) = SNA | VEH | |
| Kühlmittel Akku (Laden) | 0x321 | VCFRONT_sensors, `VCFRONT_tempCoolantBatInlet` | 0\|10 | ×0,125 −40 °C, > 85 °C = SNA | VEH | |
| Nachtmodus: Bildschirmhelligkeit im Auto | 0x273 | UI_vehicleControl / `UI_displayBrightnessLevel` | 32\|8 | ×0,5 %, 255 = SNA | VEH | 2 Hz |
| Nachtmodus, Ersatz | 0x2D3 | UI_solarData / `UI_isSunUp` | 25\|2 | 0 unter, 1 auf, 3 SNA | VEH, CH | 1 Hz |
| Fahrer (aktiver Schlüssel) | 0x2F9 | VCSEC_additionalAuthInfo, Mux `VCSEC_AdditionalAuthInfoIndex` 27\|3 = 0, `VCSEC_activeKeySHA1` | 32\|32 | Kennung des Handys bzw. der Karte, 0xFFFFFFFF = keiner aktiv; wird auf 16 Bit gefaltet | VEH | alle 0,6 s |

Ankunftszeit = Uhrzeit (0x528) + `UI_navMinutesToArrival`. Nur anzeigen, wenn
`UI_navRouteActive` = 1, sonst stehen dort alte Werte.

Achtung bei Firmware-Updates: Tesla verschiebt Signale. Bekannte Beispiele: 0x082 →
0x347 (UI_tripPlanning, 2026), `DI_vehicleSpeed` 12\|12 → 43\|13, 0x33A neu gepackt,
Motorleistung 0x2E5/0x266 in 2026.38 verschoben. Deshalb `DI_uiSpeed` statt
`DI_vehicleSpeed` nehmen und alles live gegenprüfen.

### Tempolimit-Stufen (`UI_mapSpeedLimit`)

| Wert | Limit | Wert | Limit | Wert | Limit |
|---|---|---|---|---|---|
| 0 | unbekannt | 11 | ≤ 50 | 22 | ≤ 105 |
| 1 | ≤ 5 | 12 | ≤ 55 | 23 | ≤ 110 |
| 2 | ≤ 7 | 13 | ≤ 60 | 24 | ≤ 115 |
| 3 | ≤ 10 | 14 | ≤ 65 | 25 | ≤ 120 |
| 4 | ≤ 15 | 15 | ≤ 70 | 26 | ≤ 130 |
| 5 | ≤ 20 | 16 | ≤ 75 | 27 | ≤ 140 |
| 6 | ≤ 25 | 17 | ≤ 80 | 28 | ≤ 150 |
| 7 | ≤ 30 | 18 | ≤ 85 | 29 | ≤ 160 |
| 8 | ≤ 35 | 19 | ≤ 90 | 30 | unbegrenzt |
| 9 | ≤ 40 | 20 | ≤ 95 | 31 | SNA |
| 10 | ≤ 45 | 21 | ≤ 100 | | |

## Was es nicht gibt (auf keinem Bus)

- Abbiegehinweise (Pfeil, Straßenname, Entfernung bis zum Abbiegen)
- Ankunfts-Akku in % (nur kWh, `UI_energyAtDestination`)
- Name des Ziels

## Weitere Signale (Auswahl, Vehicle-Bus)

Akku: 0x132 Spannung/Strom (~68 Hz), 0x292 SoC BMS, 0x352 Energie (gemultiplext),
0x332 Zellspannung min/max. Antrieb: 0x118 Pedal/Gang, 0x2E5/0x266 Motorleistung.
Karosserie: 0x102/0x103 Türen, 0x3A1 Gurte, 0x3E2 Innenlicht. Klima/Umgebung: 0x321
Außentemperatur, 0x2B3 Innenraum. Reifendruck 0x219 (VCSEC, Seite 5). Details und
Bitpositionen: wattline `lib/signals.dart` und die DBCs.

## Quellen

- talas9/tesla-can-signal-db, DBCs je Bus für Model 3 Firmware 2026.26.6.5 (MIT).
  Lokal: `C:\dev\ESP32\referenz\dbc\talas9-Model3-2026.26.6.5\` (VEH, CH, PARTY).
- joshwardell/model3dbc (Stand 2021, MIT) – ältere Layouts, Busse als VehicleBus/ChassisBus.
- cchvuth/wattline (Apache-2.0), `lib/signals.dart` und `lib/panda.dart`: an einem
  Model Y Juniper mit Commander live geprüfte Bitpositionen, Firmware bis 2026.38.
- Enhance: https://www.enhauto.com/blogs/all/scanmytesla-and-other-apps

## Geprüft am eigenen Auto

| Datum | Firmware | Signal | Ergebnis |
|---|---|---|---|
| 12.12.2026 | Gateway `can`, Auto 2026.44.3.2 | Zugang A-Säule | OBD 6/14 (TWAI, Bus 0) = Vehicle, 3/11 (MCP2518FD, Bus 1) = Chassis, beide empfangen |
| 12.12.2026 | | 0x118 `DI_gear` 21\|3 | auf **beiden** Bussen, 100 Hz; P → D → R → P passte zum Schalten |
| 12.12.2026 | | 0x257 `DI_uiSpeed` 24\|9, Einheit 33\|1, `DI_vehicleSpeed` 43\|13 | auf **beiden** Bussen, 50 Hz; beim Rollen 0 → 2 km/h bzw. 0 → 1,8 km/h, Einheit km/h |
| 12.12.2026 | | 0x33A, 0x238, 0x528, 0x132, 0x273, 0x2D3 | plausibel: 43 %, Kartenlimit 30, Uhrzeit richtig, 354 V, Helligkeit 100 %, Sonne auf |
| 12.12.2026 | | 0x399 | auf dem Chassis-Bus (2 Hz), auf dem Vehicle-Bus nur ein anderer 3-Byte-Frame (Dekoder nimmt nur 8 Byte, sonst blinkte das Tempolimit) |
| 12.12.2026 | | 0x2F9 `VCSEC_activeKeySHA1` | auf dem Vehicle-Bus, in zwei Mitschnitten gleichbleibend dieselbe Kennung; im dritten 0xFFFFFFFF (kein Schlüssel aktiv). Ein zweiter Schlüssel ist noch nicht geprüft |
| 12.12.2026 | | 0x28B `UI_driverProfileIndex` | kommt auf keinem der beiden Busse: Das im Auto gewählte Fahrerprofil ist nicht lesbar |
| 15.12.2026 | | 0x37D `CP_dcPinTemperature` / `CP_acPinTemperature` (Ladebuchse) | beim AC-Laden unbrauchbar: springt zwischen 15, 48 und 82 °C (Lage im DBC nur erschlossen); genutzt wird 0x321 Kühlmittel am Akku |
| 30.12.2026 | Auto 2026.44.25.1 | 0x2B9 `DAS_setSpeed`, 0x1E5 `PM_cruiseState` | Wunschgeschwindigkeit kommt über 0x2B9 auf dem Chassis-Bus (rund 32 000 Frames in einer Fahrt, alle mit gültiger Prüfsumme); 0x286 kommt nicht an |

Bei anderen Autos kann das anders sein. Das Gateway meldet deshalb bei der Einwahl in den
Handy-Hotspot einmal „Tempomat war an: 0x1E5 n (… falsch, V/C) …“ an ntfy, sofern der Tempomat seit
dem Start einmal an war (V = Vehicle, C = Chassis). Kommen 0x286 und 0x2B9 beide nicht, zeigt „Fahrt“
den Tempomaten ohne Zahl („--“).

Nach jedem Start meldet das Gateway bei der ersten Einwahl in den Hotspot einmal per ntfy, in
welcher Betriebsart beide CAN-Controller laufen, direkt aus den Registern gelesen:
„CAN-Modus: Chassis MCP2518FD OPMOD 3 Listen Only, Vehicle TWAI MOD 0x2 Listen-only“. Steht
etwas anderes da (OPMOD ≠ 3, beim TWAI Reset, Selbsttest oder „SENDEFÄHIG“), beginnt die
Meldung mit „WARNUNG“. Das Gateway darf nie auf den Bus senden.

Antriebs-Frames (0x118, 0x257, 0x266, 0x315 …) kommen erst, wenn das Auto fahrbereit ist
(Bremse); vorher läuft auf den Bussen nur ein Bruchteil (~160 statt ~5 200 Frames/s).
`usb_capture --all` verliert bei vollem Verkehr rund ein Drittel der Frames (USB-Last im
Gateway); im normalen Betrieb und beim Mitschnitt der Anzeige-IDs: 0 verloren.

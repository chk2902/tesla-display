# CAN-Zugang: Diagnoseanschluss und Gateway-Board

Das Gateway hört Vehicle- und Chassis-CAN am Diagnoseanschluss der rechten A-Säule mit. Es braucht
kein weiteres Zubehör im Auto; ein vorhandener S3XY Commander an der Mittelkonsole bleibt unberührt.

## Wo abgreifen

Model 3 und Y, gebaut zwischen Ende 2020 und Anfang 2024, haben **zwei** Diagnoseanschlüsse
(Enhance, „Front vs Console installation“, 06.06.2025):

| Anschluss | Ort | Busse | bei uns |
|---|---|---|---|
| Mittelkonsole | hinten, unter der hinteren Lüftungsdüse | Vehicle-Bus | nicht benutzt |
| vorne | **rechte A-Säule unten**, hinter der Verkleidung | Vehicle-Bus **und** Chassis-Bus | **Gateway** |

Wir nehmen den Anschluss an der A-Säule, weil nur dort der Chassis-Bus liegt. Er liefert das
Tempolimit der Schilderkennung, den Totwinkel und den Autopilot-Status. Das Display-Kabel läuft
ohnehin über die rechte A-Säule.

Der OBD-II-Anschluss im Fahrerfußraum (X181, Tesla-Bulletin CD-20-17-001, Europa) ist eine
gefilterte Drittanbieter-Schnittstelle mit unbekanntem Inhalt und kommt deshalb für die Daten
nicht infrage.

## Aufbau

```
A-Säule rechts ── Diagnosekabel ── OBD-II-Buchse ── OBD-II-Stecker mit offenen Adern
                                                        │ Vehicle-CAN (Pin 6/14)
                                                        │ Chassis-CAN (Pin 3/11)
                                                        │ GND (Pin 4), Pin 16 bleibt frei
                                                   CAN-Board (ESP32-S3, nur lesen) ── Strom: USB-C
                                                        │ ESP-NOW
                                   Display links (Fahrt)  ┴  Display rechts (Leistung)
```

Beide Displays sind **Empfänger** (Profile `receiver-drive` und `receiver-power`). Das Gateway ist
das CAN-Board ohne Display, Firmware in `can-gateway/` (Bauen, Flashen, Mitschnitt:
`docs/entwicklung.md`). Der Dekoder liegt gemeinsam in `common/components/td_core`.

Belegung des **SL-Elements-Kabels** (ScanMyTesla-Kabel, zwei Steckerpaare als T-Stück) laut
Hersteller, dieselbe nennt EVOffer für sein Kabel:

| OBD-Pin | Signal |
|---|---|
| 6 / 14 | Vehicle-CAN High / Low |
| 3 / 11 | Chassis-CAN High / Low |
| 4 | Masse |
| 16 | +12 V, **vom Fahrzeug geschaltet** (nur bei wachem Auto); **nicht benutzen**, siehe unten |

**Die zwei Steckerpaare des Kabels** (nachgemessen und mit dem Tesla-Schaltplan für 2022–2023 verglichen):

- **Breit = CAN-Port X179.** Beide Busse und Masse. OBD 4 hat Durchgang zu Pin 20; der geht laut
  Plan mit eigener 0,5-mm²-Leitung an die Karosserie (G032). Plus gibt es an X179 nicht.
- **Klein, weiß = sehr wahrscheinlich X962**, der Zwischenstecker zum Feuchte- und
  Scheibentemperatursensor und zum abblendenden Innenspiegel. OBD 16 hat Durchgang zur roten
  Ader dieses Steckers, hängt also wohl an der Sensorversorgung (rechtes Steuergerät, X051 Pin 7).
  Ein zulässiger Strom ist dafür nirgends angegeben.

**Nur das breite Steckerpaar einbauen, OBD-Pin 16 bleibt frei.** Für die Daten wird das kleine Paar
nicht gebraucht, und ein Fehler am Gateway kann dann nicht die Versorgung eines Sensors der
Klimaanlage treffen.

**OBD-Verlängerung nur mit allen 16 Adern.** 12-adrigen Verlängerungen können Pin 3 und 11 fehlen;
dann kommt kein Chassis-CAN an, und es fehlen das Tempolimit der Kamera und der Totwinkel. Prüfen
bei wachem Auto an den Klemmen: Mit Verkehr liegen etwa 2,7 V an High und 2,1 V an Low. Liegt an
beiden dasselbe (z. B. je 2,2 V), ist kein Verkehr auf der Leitung.

Hintergrund: OBD-II (SAE J1962) normiert nur einen CAN-Bus auf 6/14; weitere Busse liegen auf
herstellerfreien Pins. Den zweiten Bus auf 3/11 nennen auch EVOffer und (laut Tesla Motors
Club) die Kabel für den CANserver. ScanMyTesla-Dongles (ELM327/STN, vLinker) lesen nur 6/14.

Beim Einbau kurz gegenprüfen (Multimeter gegen Pin 4): Auto wach → CAN-Leitungen um
2,5 V (CAN-H etwas darüber, CAN-L etwas darunter), Pin 16 0 V, weil der kleine
Stecker nicht angeschlossen ist. Welches Paar welcher Bus ist, bestätigt der erste Mitschnitt
(`tools\usb_capture.cmd --all`: Der Vehicle-Bus hat z. B. 0x3F5 und 0x528).

## Einkaufsliste

| # | Was | Wozu | ca. Preis |
|---|---|---|---|
| 1 | **Diagnosekabel Model 3/Y für die A-Säule** auf OBD-II-Buchse, mit Vehicle- und Chassis-CAN: SL Elements „CAN-Bus OBD II Adapterkabel für Scan My Tesla“ (Amazon B0FJFH63T8, Model 3/Y ab 2020). Ein ähnliches Kabel: EVOffer „Model 3/Y CAN Diagnostic Cable“, Variante A (39–59 $) | Abgriff an der A-Säule | 25 € |
| 2 | **OBD2-Stecker 16-polig mit offenen Litzen** (Farbcode und Belegung in `nachbau.md`, Abschnitt 4); Amazon B0HJ1TQGX2 | Kabel → Schraubklemmen am Board | – |
| 3 | **LilyGO T-2CAN-FD** (ESP32-S3, 12–24 V über Schraubklemme, mit Antenne), Chip **MCP2518FD**, Quarz **40 MHz** (Voreinstellung der Firmware). FD wird nicht gebraucht (Tesla-Busse sind klassisches CAN) | liest beide Busse | ca. 30 € + Versand |
| 4 | Multimeter | Belegung gegenprüfen | – |
| 5 | Kabelbinder, Schrumpfschlauch, kleines Gehäuse | Einbau hinter der Verkleidung | – |
| 6 | Entlötlitze oder Lötkolben mit feiner Spitze | 120-Ω-Widerstände RZ1/RZ2 auf dem Board entfernen (siehe unten) | – |

### T-2CAN: Pins (LilyGO-Repo, `libraries/private_library/pin_config.h`, Stand 29.04.2026)

Die zwei Busse sind **verschieden angebunden**:

| Bus im LilyGO-Code | Controller | Pins | Klemme (Schaltplan) |
|---|---|---|---|
| CAN A | T-2CAN: MCP2515 (Quarz 16 MHz), T-2CAN-FD: MCP2518FD (Quarz **40 MHz**), beide über SPI | SCLK 12, MOSI 11, MISO 13, CS 10, INT 8; nur T-2CAN: RST 9; nur FD: INT0 9, INT1 3 | P2 |
| CAN B | TWAI im ESP32-S3 (in ESP-IDF eingebaut) | TX 7, RX 6 | P1 |

BOOT-Taste an GPIO 0. Die Werks-Firmware (`examples/original_test`) **sendet** auf beiden
Bussen (`twai_transmit`, Normalmodus): das Board erst mit eigener Firmware ans Auto.

### T-2CAN: Strom, Transceiver, Abschluss (Schaltplan `project/T-2Can-Fd_V1.0.pdf`)

Aus dem Schaltplan im LilyGO-Repo gelesen (T-2Can und T-2Can-Fd sind bis auf den CAN-Chip gleich).

**Am Board geprüft:** Chip MCP2518FD, Quarz 40 MHz; ESP32-S3 (QFN56, rev. 0.2, 8 MB PSRAM,
16 MB Flash) meldet sich per USB-C als COM-Port. TWAI (CAN B) und MCP2518FD (CAN A) laufen mit
500 kbit/s im Listen-only-Modus. Der MCP2518FD liest `DEVID=0x00000000`; erkannt wird er über das
OSC-Register und den Moduswechsel. Die übrigen Angaben stammen aus dem Schaltplan.

- **Versorgung, zwei Wege:**
  - 2-polige Schraubklemme (5,08 mm, beschriftet „+24V“) → Verpolschutz-Diode SS24 → Abwärtswandler
    **SY8303** → 5 V → Festspannungsregler RT9080 → 3,3 V. Laut LilyGO (GitHub-Issue #5)
    arbeitet der SY8303 von 4,5 bis 40 V, empfohlen 12–24 V. Hier bleibt die Klemme frei.
  - **USB-C**: 5 V über eine Schottky-Diode (IN5819) auf dieselbe 5-V-Schiene. Das Board läuft
    also auch nur über USB, ohne die Schraubklemme. **So ist es im Auto angeschlossen.**
- **Abschalten kann sich das Board nicht selbst.** Der Wandler (SY8303) hat seinen Enable fest
  über einen Spannungsteiler am Eingang, der 3,3-V-Regler über einen Widerstand an 5 V. Kein Pin
  des ESP32 schaltet die Versorgung. Möglich ist nur der Tiefschlaf des ESP32 (in der Firmware).
- **CAN-Transceiver**: je Bus ein **isoliertes Modul Mornsun TD501MCAN** (eigener DC/DC-Wandler,
  2500 V Isolation), gespeist mit 5 V, angebunden über Pegelwandler MS4553S. Die Module haben
  **keinen Standby-Pin** und laufen immer: laut Datenblatt-Angaben im Netz je 24–35 mA
  Ruhestrom bei 5 V.
- **Verbrauch im Tiefschlaf** grob geschätzt: zwei Module ≈ 0,25–0,35 W plus Wandler, also etwa
  0,3–0,4 W bzw. 7–10 Wh am Tag. An der 12-V-Steckdose entfällt das: Schläft das Auto, ist sie
  stromlos und das Board ganz aus.
- **Abschlusswiderstand fest eingelötet**: je Bus **RZ1 bzw. RZ2 = 120 Ω** direkt zwischen
  CAN-H und CAN-L, ohne Schalter oder Jumper im Schaltplan. Der Tesla-Bus ist schon an beiden
  Enden abgeschlossen (zusammen 60 Ω); ein dritter Abschluss senkt ihn auf 40 Ω und kann
  Fehler auf dem Bus verursachen. **Vor dem Anschließen RZ1 und RZ2 auslöten.** Lage laut
  LilyGO-Pinbelegung (https://wiki.lilygo.cc/products/industrial-series/t-2can-fd/, Bild
  „pinout diagram“: „The 120 Ω resistor has no switch. It can be removed.“): je Bus ein kleiner
  SMD-Widerstand mit Aufdruck **„121“**, direkt neben dem isolierten Transceiver-Modul (MORNSUN),
  zwischen dem kleinen schwarzen Bauteil am Modul und den beiden kleinen Bauteilen davor; von der
  Klemme aus gesehen hinter Sicherungen, Drosseln und Schutzdioden. Prüfen: Board stromlos, an
  der Klemme CAN-H gegen CAN-L ~120 Ω mit Widerstand, nach dem Auslöten kΩ oder kein Durchgang.
  Der DIP-Schalter neben der Klemme „12–24V“ (RX/IO3) hat mit dem Abschluss nichts zu tun.
- **Klemme je Bus** (4-polig, 3,81 mm): CAN-L, CAN-H, **DGND** (Masse der isolierten Busseite)
  und SGND (Schirm, über 1 MΩ/1 nF). Wegen der Isolation **DGND mit der Fahrzeugmasse verbinden**
  (OBD-Pin 4 bzw. 5), sonst schwebt die Busseite.
- Der Pegelwandler zum TXD des Transceivers hat einen 100-kΩ-Pull-up auf 5 V: ein offener
  ESP32-Pin ergibt rezessiv. Die Firmware hält TX im Tiefschlaf zusätzlich auf high.

Vor dem Bestellen des Kabels prüfen:
- **Baudatum** des Autos: Variante A gilt laut EVOffer für Fremont 17.01.2022–31.12.2023
  und Shanghai 12.11.2021–31.08.2023. EU-Autos aus Shanghai haben eine VIN, die mit `LRW` beginnt.
- Ob das Kabel ein zweites Steckerpaar hat. Das gehört nicht ins Auto (siehe oben).

## Regeln

- **Nur lesen:** CAN im Listen-only-Modus, kein Senden, kein ACK. Der Bus hat seine
  Abschlusswiderstände schon. **Die 120-Ω-Widerstände RZ1/RZ2 auf dem Board entfernen.**
- **Masse:** DGND beider CAN-Klemmen an die Fahrzeugmasse (OBD-Pin 4/5).
- **Gateway-Strom per USB-C** aus der 12-V-Steckdose, vom selben Kabel wie die Displays
  (`nachbau.md`). Die Schraubklemme „+24V“/GND bleibt ganz frei: Masse kommt über USB, OBD-Pin 4
  geht nur an DGND. Sonst wären zwei Massepunkte des Autos über das Board verbunden.
  5-V-Schiene im Betrieb messen, Soll ≥ 4,75 V (Diode vor USB, langes Kabel, drei Geräte).
  Zum Mitschnitt steckt der Laptop statt der Steckdose am USB-C des Boards.
  Nicht aus OBD-Pin 16 (siehe oben) und nicht aus der USB-Buchse im Handschuhfach (Dashcam,
  Datenbuchse).
- T-2Can hat das Modul ESP32-S3-WROOM-1**U**: externe Antenne nötig, an ESP-NOW denken.

## Quellen

- Enhance: https://www.enhauto.com/blogs/all/front-vs-console-installation-of-the-commander
- EVOffer: https://evoffer.com/product/model-3-y-can-diagnostic-cable/
- LilyGO T-2Can: https://github.com/Xinyuan-LilyGO/T-2Can (Schaltpläne in `project/`)
- TD501MCAN Ruhestrom: https://www.compel.ru/infosheet/MORNSUN/TD501MCAN (24 mA),
  https://www.ineltro.ch/media/wysiwyg/Bilder/PDFs/TD5_3_01MCAN.pdf (35 mA typ.)
- ScanMyTesla-Adapter (keine Pinbelegung): https://sites.google.com/view/scanmytesla/adapters

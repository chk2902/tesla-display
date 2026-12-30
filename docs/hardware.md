# Hardware: Displays

## Board: Waveshare ESP32-S3-Touch-AMOLED-2.16 (2 Stück, ohne Akku)

Die S3-Variante; das gleich große Board mit ESP32-C6 läuft mit dieser Firmware nicht.

- ESP32-S3, 2 Kerne, 240 MHz, 512 KB SRAM, **8 MB Octal-PSRAM**, 16 MB Flash
- AMOLED 2,16", 480 × 480, Treiber **CO5300**, QSPI; Touch **CST9217** über I2C
- Lagesensor **QMI8658** (I2C): genutzt nur als Temperaturfühler für den Temperaturwächter
- Zwei Mikrofone, Audio-Codec, PMIC AXP2101, microSD – hier ungenutzt
- USB-C: Strom + Programmierung (USB-Serial/JTAG im Chip)
- Wird im Gehäuse geliefert; der Halter fürs Armaturenbrett kommt aus dem 3D-Drucker (`../mechanik/`)
- Board-Paket von Waveshare: Komponente `waveshare/esp32_s3_touch_amoled_2_16` (2.0.1, aus
  der ESP-Komponenten-Registry, `firmware/main/idf_component.yml`). Es erledigt Display,
  Touch, LVGL-Anbindung und Helligkeit (`bsp_display_start()`, `bsp_display_brightness_set()`).
- Hersteller-Beispiele: https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16
  (ESP-IDF-Beispiele `01_AXP2101`, `02_lvgl_demo_v9`)
- Schaltplan, Datenblätter, Komponenten: [referenzen.md](referenzen.md)

### Pins (aus dem Board-Paket 2.0.1, `include/bsp/esp32_s3_touch_amoled_2_16.h`)

| Funktion | GPIO |
|---|---|
| I2C SCL / SDA (Touch, PMIC, Sensoren) | 14 / 15 |
| LCD QSPI CS, CLK | 12, 38 |
| LCD D0–D3 | 4, 5, 6, 7 |
| LCD Reset | 39 |
| Touch Reset / INT | 40 / 11 |
| microSD D0 / CMD / CLK | 3 / 1 / 2 |

Helligkeit: Befehl 0x51 an das Panel (0–255), kein Backlight-Pin.

### Stromverbrauch (geschätzt, nicht gemessen)

Je Board bei 5 V etwa 140–230 mA im Betrieb (ESP32-S3 mit dauerhaft aktivem Funkempfang,
schwarzer Hintergrund mit wenigen hellen Ziffern), Spitzen bis ~300 mA. Beide zusammen etwa
0,3–0,45 A.

## Einbau im Model 3 (2023, Linkslenker)

- Platz: Mitte des Armaturenbretts, über den Lüftungsschlitzen.
- Strom: **12 V→USB-Adapter** in der 12-V-Steckdose im vorderen Fach der Mittelkonsole (nicht
  der Handschuhfach-Port: dort hängt die Dashcam, Tesla rät von Hubs ab, und es sind
  Datenleitungen). Ein 3-m-Kabel bis hinter das Armaturenbrett, dort Y-Kabel zu beiden
  Displays. Dasselbe Kabel versorgt auch das Gateway (zweiter Splitter an der A-Säule).
  **Stromadern 24 AWG oder dicker** (bei 28 AWG fallen bei 0,5 A ~0,65 V ab).
  Teile (Kabel, Splitter, 5-cm-Flachkabel): `nachbau.md`.
- Kabelweg: Konsole → Beifahrerfußraum hinter der Seitenverkleidung → rechte A-Säule
  hoch bis zum Armaturenbrett (an vorhandene Stränge binden) → Fuge Armaturenbrett/
  Scheibe zur Mitte. Vorbild: Enhance-Anleitung zum S3XY Dash.

## Regeln für den Betrieb im Auto

- **Keinen LiPo-Akku anschließen** (Hitze hinter der Scheibe). Die Uhrzeit kommt vom Auto (0x528).
- **Einbrennen**: schwarzer Hintergrund, statische Elemente gedimmt. Einen Pixel-Shift gibt es nicht:
  Die Anzeigen laufen hier weniger als eine Stunde am Tag, dafür wird die ganze Fläche genutzt.
- Steckdose und USB können auch im geparkten Auto Strom haben (Wächtermodus), die Displays bleiben
  dann an.
- Die Helligkeit folgt dem Bildschirm im Auto (0x273), Ersatz ist der Sonnenstand (0x2D3).
- Lesbarkeit in direkter Sonne vor dem festen Einbau ausprobieren.
- Halter: kein Druck auf das Glas, Kabel zugentlastet. Gedruckt aus **ASA** (UV-fest, formstabil
  bis etwa 90–95 °C). Nicht PLA (weich ab etwa 55–60 °C) und nicht PETG (ab etwa 70–75 °C, das
  Armaturenbrett wird im Sommer heißer). Farbe **schwarz oder dunkelgrau, matt**: Helles spiegelt
  sich in der Windschutzscheibe. Wände und Füllung kräftig (z. B. 4 Wände, 40 % Füllung), ein
  paar Millimeter Luft zwischen Gehäuserückseite und Armaturenbrett.

## Temperaturwächter

Die Sonne trifft Ober- und Rückseite des Gehäuses, nicht das Panel. Die Wärme kommt von hinten
über die Platine ans Panel. Gemessen wird deshalb auf der Platine: mit dem Temperaturfühler im
**QMI8658** (I2C 0x6B, sonst 0x6A; Komponente `waveshare/qmi8658`). Er wärmt sich kaum selbst
und wird eher früher warm als das Panel. Fehlt er, misst die Firmware mit dem Fühler im ESP32-S3.
Der zeigt durch die eigene Abwärme mehr an, die Firmware schaltet dann also eher zu früh ab.

| Temperatur | Folge |
|---|---|
| ab 55 °C | halbe Helligkeit (zurück unter 50 °C) |
| ab 65 °C, 15 s lang | Panel dunkel, WLAN aus, Tiefschlaf; jede Minute aufwachen und messen |
| nach dem Abschalten unter 50 °C | Neustart, Display wieder an |

Auch beim Einschalten misst die Firmware zuerst und startet das Display erst danach. Ein Board,
das auf einem heißen Armaturenbrett aufwacht, bleibt also dunkel. Die Schwellen sind vorsichtig
geschätzt und **im Sommer noch nicht erprobt**; AMOLEDs vertragen meist bis etwa 70 °C.
Einstellbar unter `idf.py menuconfig` → „Tesla Display“ → „Temperaturwaechter“. Im Monitor
steht jede Minute eine Zeile `thermal: … °C`. Damit an einem sonnigen Tag den Messwert mit der
Temperatur der Gehäuserückseite (IR-Thermometer) vergleichen.

Gegen das geparkte Auto in der Sonne hilft der Wächter nicht: Dann ist die Steckdose aus und
das Board stromlos. Er wirkt beim Fahren, im Wächtermodus und beim Aufwachen.

## Datenquelle

Das CAN-Gateway (`can-zugang.md`) schickt den Zustand des Autos per ESP-NOW, beide Displays laufen
im Empfänger-Profil (`receiver-drive` „Fahrt“, `receiver-power` „Leistung“). Was sie zeigen:
`anzeigen.md`.

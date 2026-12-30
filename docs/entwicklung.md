# Entwicklung: Bauen, Flashen, Testen

## Umgebung

Die Pfade sind die des Autors.

| Was | Wo |
|---|---|
| ESP-IDF v5.5.3 (Version der Waveshare-Beispiele) | `C:\dev\ESP32\esp-idf-v5.5.3` |
| Toolchain, Python-venv (Python 3.14) | `C:\dev\ESP32\.espressif` |
| Umgebung aktivieren | `. C:\dev\ESP32\idf-env.ps1` (PowerShell, mit Punkt) |
| Waveshare-Beispiele ESP32-S3-Touch-AMOLED-2.16 (ESP-IDF-Teil) | `C:\dev\ESP32\waveshare-demos-s3` |
| Tesla-DBCs | `C:\dev\ESP32\referenz\dbc\` |

`export.ps1` von ESP-IDF nicht benutzen: es nimmt `python` aus dem PATH, und das ist auf
diesem Rechner ein defekter Store-Alias (Python 3.13). `idf-env.ps1` nimmt das venv direkt.

## Bauen

```powershell
. C:\dev\ESP32\idf-env.ps1
cd C:\dev\ESP32\tesla-display\firmware
idf.py build
```

Rolle und Anzeige wählen: `idf.py menuconfig` → „Tesla Display“ (Gateway/Empfänger,
Fahrt/Leistung/Reise, Demo-Modus, WLAN-Daten, Zeitzone, Helligkeit, Temperaturwächter).

Für die Displays gibt es fertige Profile (überschreiben `sdkconfig.defaults`). Im Auto laufen
**beide Displays als Empfänger**: `receiver-drive` (Anzeige „Fahrt“, Ordner `build-receiver-drive`)
und `receiver-power` (Anzeige „Leistung“, Ordner `build-receiver-power`). Dazu das CAN-Gateway (`can`,
Ordner `can-gateway\build`):

```powershell
& C:\dev\ESP32\tesla-display\firmware\build-all.ps1 -Profiles receiver-drive,receiver-power,can
```

Ohne `-Profiles` baut das Skript alle Profile:

```powershell
powershell -ExecutionPolicy Bypass -File C:\dev\ESP32\tesla-display\firmware\build-all.ps1
```

Weitere Profile von Hand (im Ordner `firmware`):

```powershell
# Display als Gateway zum S3XY Commander (docs/commander-panda.md), Anzeige "Fahrt"
idf.py -B build-gateway -D SDKCONFIG=build-gateway/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/gateway-drive.defaults" build
# Empfänger, Anzeige "Reise" (Ankunftszeit, Energie am Ziel)
idf.py -B build-receiver -D SDKCONFIG=build-receiver/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/receiver-trip.defaults" build
# Demo ohne Auto (sendet die Demo-Daten auch per ESP-NOW an ein zweites Display)
idf.py -B build-demo -D SDKCONFIG=build-demo/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/gateway-drive.defaults;profiles/demo.defaults" build
```

## Speicher (ESP32-S3)

Das Display-Board hat 8 MB PSRAM. LVGL holt seinen Speicher über `malloc`
(`CONFIG_LV_USE_CLIB_MALLOC`), große Blöcke landen damit im PSRAM; die Zeichenpuffer legt das
Board-Paket an (doppelt, je 50 Zeilen). Knapp werden kann nur das interne RAM (WLAN, DMA).
`LV_ATTRIBUTE_FAST_MEM_USE_IRAM` (im Waveshare-Beispiel an) bleibt aus, es kostet ~120 KB
internes RAM. Beim Start schreibt die Firmware nach 3 s „intern frei … PSRAM frei …“ in den
Monitor.

## Flashen

Board per USB-C anschließen. Es meldet sich als „USB Serial/JTAG“ an einem COM-Port.

```powershell
idf.py -B build-receiver-drive -p COM8 flash monitor
```

`monitor` beenden mit `Strg+]`. Startet das Board nicht in den Download-Modus: **BOOT**
gedrückt halten, kurz Reset/Strom, BOOT loslassen.

## CAN-Gateway (LilyGO T-2CAN)

Projekt `can-gateway/`, Ziel ESP32-S3. Einstellungen: `idf.py menuconfig` → „Tesla CAN-Gateway“
(CAN-Chip MCP2518FD/MCP2515, Quarz 20/40 MHz, welcher Bus an CAN B hängt, ESP-NOW-Kanal,
Tiefschlaf).

```powershell
. C:\dev\ESP32\idf-env.ps1
cd C:\dev\ESP32\tesla-display\can-gateway
idf.py -p COM7 flash monitor
```

**Simulation am Schreibtisch** (Profil `can-sim`, Ordner `can-gateway\build-sim`): Das Gateway
startet keine CAN-Treiber, sondern erzeugt die Frames einer Testfahrt selbst
(`common/components/td_core/demo_model.c`, dieselben Werte wie die Demo der Displays) und schickt
sie durch Dekoder, Funkpaket und ESP-NOW wie im Auto. Die Displays laufen dazu im
Empfänger-Profil und loggen „Gateway gefunden, Kanal n“ bzw. eine falsche Paketversion.
Nie ins Auto; dort `can` flashen.

```powershell
& C:\dev\ESP32\tesla-display\firmware\build-all.ps1 -Profiles can-sim
cd C:\dev\ESP32\tesla-display\can-gateway\build-sim
python -m esptool --chip esp32s3 -p COM7 -b 921600 write_flash "@flash_args"
```

Das T-2CAN hat ein ESP32-S3-WROOM-1U ohne Antenne auf der Platine: ohne angeschraubte
2,4-GHz-Antenne kommt kaum etwas bei den Displays an.

**Erst flashen, dann ans Auto**: Die Werks-Firmware von LilyGO sendet auf beiden Bussen.
Unsere Firmware hört nur mit (TWAI und MCP2518FD im Listen-only-Modus, kein Senden, kein ACK).

Belegung (Voreinstellung): **CAN B** (TWAI im ESP32-S3) = **Vehicle-CAN** (OBD-Pin 6/14), **CAN A**
(SPI-Chip) = **Chassis-CAN** (OBD-Pin 3/11). So kommen die Anzeige-Daten auch dann, wenn der
SPI-Chip nicht läuft. Für den MCP2515 (T-2CAN ohne FD) gibt es noch keinen Treiber, dann läuft
nur CAN B.

Mitschnitt über USB (Gateway am Auto und am Laptop):

```powershell
C:\dev\ESP32\tesla-display\tools\usb_capture.cmd                 # Anzeige-IDs live dekodiert
C:\dev\ESP32\tesla-display\tools\usb_capture.cmd --all -t 60     # alle IDs beider Busse
C:\dev\ESP32\tesla-display\tools\usb_capture.cmd --all --csv C:\dev\ESP32\alles.csv
```

Solange mitgeschnitten wird oder ein PC am USB hängt, schläft das Gateway nicht (der COM-Port
bleibt da, Flashen geht jederzeit). Sonst geht es nach 2 Minuten ohne CAN-Frames in den
Tiefschlaf und wacht beim ersten Bit auf dem Bus wieder auf.

### Update mit dem Laptop über das Gateway-WLAN

Der bequemere Weg geht ohne Laptop über den Handy-Hotspot: `docs/update-unterwegs.md`.

Das Gateway öffnet ein eigenes WLAN `td-gateway` (WPA2,
Kanal wie ESP-NOW) und nimmt dort neue Firmware an. Die Displays sind nicht ständig in diesem
WLAN: Sucht der Laptop sie (`GET /?anzeigen` am Gateway), setzt das Gateway für 10 Minuten ein
Bit in den ESP-NOW-Paketen, solange wählen sie sich ein (nur auf dem Kanal des Gateways, ESP-NOW läuft weiter) und sind dort
selbst erreichbar. Danach verlassen sie es, und das Gateway darf wieder schlafen. Auto wach
(Gateway-Strom per USB aus der 12-V-Steckdose) und in P, Laptop in Reichweite:

```powershell
& C:\dev\ESP32\tesla-display\firmware\build-all.ps1 -Profiles receiver-drive,receiver-power,can
C:\dev\ESP32\tesla-display\tools\ota.cmd              # Gateway: hochladen, Neustart, prüfen
C:\dev\ESP32\tesla-display\tools\ota.cmd links        # linkes Display (receiver-drive)
C:\dev\ESP32\tesla-display\tools\ota.cmd rechts       # rechtes Display (receiver-power)
C:\dev\ESP32\tesla-display\tools\ota.cmd alle         # beide Displays, dann das Gateway
C:\dev\ESP32\tesla-display\tools\ota.cmd --info       # nur anzeigen, was wo läuft
```

Das Skript wechselt per `netsh` ins Gateway-WLAN und danach zurück ins vorige (ohne Internet
in der Zwischenzeit). Die Adressen der Displays nennt das Gateway in seiner Infozeile, welches
welches ist, sagt deren eigene Infozeile (`anzeige-links`, `anzeige-rechts`); dieselbe Kennung
muss in der .bin stehen, sonst lädt das Skript sie nicht hoch. Das Passwort steht in
`can-gateway/sdkconfig.local` (nicht im Repo, `CONFIG_TD_OTA_PASSWORD="..."`), `build-all.ps1`
nimmt es für alle Profile; fehlt die Datei, baut die Firmware ohne OTA. Zwei App-Partitionen
(`ota_0`/`ota_1`): Die neue Firmware startet zur Probe und bestätigt sich nach 5 s; startet sie
vorher neu oder stürzt ab, nimmt der Bootloader wieder die alte. Während der Fahrt (Gang nicht P)
lehnen alle Boards Updates ab. Partitionstabelle oder Bootloader ändern geht nur per USB.

Displays bestätigen eine neue Firmware erst, wenn sie sich danach wieder ins Update-WLAN
eingewählt haben: Eine Firmware, die das nicht kann, fällt beim nächsten Neustart auf die alte
zurück. Das Skript lädt nur Firmware hoch, die mit Passwort gebaut ist (Kennzeichen `td-ota=1`).
Ändert sich das ESP-NOW-Paket (`PKT_VERSION`), Gateway und Displays zusammen aktualisieren
(`ota.cmd alle`): Bis alle gleich weit sind, zeigen die Displays nichts an, das Bit für das
Update-WLAN lesen sie aber aus Paketen jeder Version.

## Erste Tests mit neuen Boards

1. Waveshare-Beispiel `02_lvgl_demo_v9` auf ein Display flashen: Läuft es, ist das Board in Ordnung.
2. Display-Firmware im **Demo-Profil** auf ein Display, `receiver-power` auf das andere: Anzeigen,
   Pfeile und ESP-NOW-Weitergabe ohne Auto prüfen. Im Monitor die Zeile
   `thermal: QMI8658 an 0x..` suchen (sonst misst der Rückfall im ESP32-S3). Den Temperaturwächter
   testen, ohne auf echte Hitze zu warten: Schwellen in menuconfig vorübergehend knapp über
   die Zimmertemperatur setzen (z. B. Dimmen 35, Abschalten 40, Einschalten 25), Board mit der
   Hand oder einem Föhn auf Abstand anwärmen und wieder abkühlen lassen.
3. T-2CAN: Chip-Aufdruck (MCP2518FD/MCP2515) und Quarz (40 MHz beim MCP2518FD, 16 MHz beim MCP2515)
   mit den Einstellungen vergleichen, die 120-Ω-Widerstände RZ1/RZ2 **auslöten**
   (`docs/can-zugang.md`), **Gateway flashen**.
4. Anschließen wie in `docs/nachbau.md`, Abschnitte 4 und 7.
5. Im Auto mit dem Laptop: `tools\usb_capture.cmd` – kommen alle IDs, auf welchem Bus, mit
   welchen Werten? Dann `--all -t 60` für die Übersicht. Mit der Tabelle in `docs/can-signale.md`
   vergleichen.
6. Beide Displays im Empfänger-Profil, Gateway fest an der A-Säule.

## Mitschnitt vom Laptop (ohne ESP32)

```powershell
py -I C:\dev\ESP32\tesla-display\tools\panda_capture.py            # Anzeige-IDs live
py -I C:\dev\ESP32\tesla-display\tools\panda_capture.py --all -t 60 --csv alles.csv
```

## Schriften neu erzeugen

Montserrat und Plus Jakarta Sans (OFL) liegen in `firmware/fonts/src`, die LVGL-Schriften in
`firmware/main/fonts`. Zeichen oder Größen ändern in `firmware/fonts/generate.ps1`, dann:

```powershell
powershell -ExecutionPolicy Bypass -File firmware\fonts\generate.ps1
```

Die Tacho-Schrift braucht gleich breite Ziffern. lv_font_conv kennt keine OpenType-Features,
deshalb legt `firmware/fonts/make_tnum.py` die Tabellenziffern von Plus Jakarta Sans fest auf
0–9 (die 1 ohne Fuß, schmale 1 und 2 zusätzlich auf A und B). Das Ergebnis
`PlusJakartaSans-SemiBold-tnum.ttf` liegt im Repo; neu erzeugen nur bei einer neuen
Ausgangsschrift (braucht fontTools):

```powershell
py firmware\fonts\make_tnum.py
```

Das Autobild der Anzeige „Fahrt“ (in P und ohne Daten statt der Geschwindigkeit) erzeugt
`tools/make_car.py` aus `tools/car/tesla.jpg` als `firmware/main/car_image.c` (stellt den
schwarzen Hintergrund frei, braucht Edge). Die Vorlagen
in `tools/car/` liegen nicht im Repo. Zum Bauen braucht man sie nicht, nur für neue Bilder; dann eigene
mit denselben Dateinamen dort ablegen (`tesla.jpg`, `supercharger.png`, `heck.png`):

```powershell
py -I tools\make_car.py
```

Die Symbole (`firmware/main/icons.c`) zeichnet `tools/make_icons.py` (braucht Pillow). Das Auto
von hinten in den Tempomat-Symbolen der Anzeige „Leistung“ ist kein gezeichnetes Symbol, sondern
die Vorlage `tools/car/heck.png` (schwarz/weiß, Helligkeit wird Deckkraft):

```powershell
py -I tools\make_icons.py
```

Braucht Node.js (`npx lv_font_conv@1.5.3`).

# Tesla-Display – Anleitung für KI-Werkzeuge

Diese Datei ist für Claude Code, Codex, Cursor und andere KI-Assistenten, die in diesem Repo arbeiten. Menschen beginnen besser mit der [README.md](README.md).

Antworte in der Sprache des Nutzers, auch wenn Doku und Code deutsch sind.

Zwei Zusatzanzeigen für das Tesla Model 3 (2023, vor dem Facelift „Highland“) und ein CAN-Gateway, das nur mithört:

```
Auto (Vehicle-CAN + Chassis-CAN) ──> CAN-Gateway ──ESP-NOW──> Display links „Fahrt“ + Display rechts „Leistung“
```

| Board | Firmware | Profil | Build-Ordner |
|---|---|---|---|
| LilyGO T-2CAN-FD (Gateway, „CAN-Sniffer“) | `can-gateway/` | `can` | `can-gateway/build` |
| Waveshare ESP32-S3-Touch-AMOLED-2.16, links | `firmware/` | `receiver-drive` | `firmware/build-receiver-drive` |
| Waveshare ESP32-S3-Touch-AMOLED-2.16, rechts | `firmware/` | `receiver-power` | `firmware/build-receiver-power` |

## Sicherheit: gilt immer

1. **Das Gateway sendet nie auf den CAN-Bus.** TWAI und MCP2518FD laufen nur im Listen-only-Modus: keine Sende-FIFOs, kein ACK, keine Testframes, keine Diagnoseanfragen (UDS). Nichts einbauen und nichts vorschlagen, was senden muss, auch nicht „nur zum Test“.
2. **Das T-2CAN erst mit dieser Firmware ans Auto.** Die Werks-Firmware von LilyGO sendet auf beiden Bussen.
3. **`can-sim` und `demo` nie ins Auto.** Sie erfinden Fahrdaten und sind nur für den Schreibtisch.
4. Vor dem Anschluss ans Auto die 120-Ω-Widerstände RZ1/RZ2 auf dem T-2CAN auslöten, OBD-Pin 16 und das kleine Steckerpaar des Diagnosekabels nie anschließen, Strom nur per USB-C ([docs/can-zugang.md](docs/can-zugang.md)).
5. Vor jedem Flashen dem Nutzer sagen, welche Firmware auf welchen Port kommt, und seine Zustimmung abwarten. Welches Board an welchem Port hängt, nicht raten (unten).
6. Geheimnisse (OTA-Passwort, Hotspot-Zugang, ntfy-Thema, Freigabelinks) stehen nur in den `*.local`-Dateien, die Git ignoriert. Nie in den Chat, in andere Dateien oder in Commits schreiben. Fertige `.bin`- und `.elf`-Dateien enthalten sie im Klartext: nicht veröffentlichen.

## Umgebung (Windows, PowerShell)

Gebraucht wird **ESP-IDF v5.5.3** mit den Werkzeugen für den ESP32-S3. Andere Versionen sind nicht getestet. Prüfen, ob es schon da ist (das Skript sucht an den üblichen Stellen):

```powershell
. .\tools\umgebung.ps1
idf.py --version
```

Fehlt es, neben dem Repo einrichten. Der Pfad darf keine Leerzeichen und keine Umlaute enthalten; Git und Python 3 müssen installiert sein (`python --version` muss eine Version nennen, sonst antwortet nur der Platzhalter des Windows-Stores), der Download ist mehrere GB groß (vorher den Nutzer fragen):

```powershell
git clone -b v5.5.3 --depth 1 --recursive --shallow-submodules https://github.com/espressif/esp-idf.git ..\esp-idf-v5.5.3
$env:IDF_TOOLS_PATH = Join-Path (Resolve-Path ..).Path '.espressif'
& ..\esp-idf-v5.5.3\install.ps1 esp32s3
```

Jede neue PowerShell-Sitzung beginnt mit `. .\tools\umgebung.ps1`. Unter Linux und macOS wie üblich `. export.sh` von ESP-IDF und die `idf.py`-Befehle aus [docs/software.md](docs/software.md), Abschnitt „Von Hand“; die `.ps1`- und `.cmd`-Skripte sind für Windows.

## Bauen

```powershell
& .\firmware\build-all.ps1 -Profiles receiver-drive,receiver-power,can
```

Das erste Mal dauert es einige Minuten und braucht Internet (die ESP-Komponenten-Registry liefert Board-Paket und LVGL). Je Profil steht am Ende `OK` oder `FEHLER`. Ohne `can-gateway/sdkconfig.local` entsteht eine Firmware ohne Updates über Funk; Anzeige und Gateway laufen trotzdem.

Weitere Profile: `demo` (Display spielt eine Testfahrt), `demo-power` (rechte Anzeige mit Testdaten), `can-sim` (Gateway erzeugt eine Testfahrt).

## Boards finden und flashen

Alle drei Boards haben denselben Chip und melden sich gleich: „USB Serial/JTAG“, USB-Kennung `303A:1001`. Am Port erkennt man nicht, welches Board es ist. Deshalb **einzeln anstecken**, eines nach dem anderen, und jedes Mal vorher und nachher auflisten:

```powershell
python -m serial.tools.list_ports -v
```

Dann mit dem neuen Port (`COMx`) nur die passende Firmware flashen. Das T-2CAN hat Schraubklemmen, die Displays haben einen Bildschirm; links und rechts unterscheidet nur die Firmware.

```powershell
idf.py -C can-gateway -B can-gateway\build -p COMx flash                       # Gateway
idf.py -C firmware -B firmware\build-receiver-drive -p COMx flash              # Display links
idf.py -C firmware -B firmware\build-receiver-power -p COMx flash              # Display rechts
```

Startet der Download nicht: BOOT gedrückt halten, kurz Reset oder Strom weg, BOOT loslassen. Ausgaben ansehen mit `idf.py … monitor` (braucht ein echtes Terminal, beenden mit `Strg+]`).

**Prüfen ohne Auto:** `can-sim` aufs Gateway, die beiden normalen Profile auf die Displays: Beide müssen dieselbe Testfahrt zeigen. Danach das Gateway unbedingt wieder mit `can` flashen.

**Prüfen am Auto:** Gateway angeschlossen und per USB am Laptop, Auto wach: `tools\usb_capture.cmd` zeigt die Werte live, `tools\usb_capture.cmd --all -t 60` alle IDs beider Busse.

## Wissen, bevor du etwas änderst

- [docs/referenzen.md](docs/referenzen.md) – Datenblätter, Schaltpläne, Treiber- und Signalquellen im Netz.
- [docs/anzeigen.md](docs/anzeigen.md) – was die Displays zeigen, Seite je Fahrer, Meldungen.
- [docs/software.md](docs/software.md) – Bauen und Ändern, Tabelle „Wo was steht“.
- [docs/entwicklung.md](docs/entwicklung.md) – Profile, Speicher, Mitschnitt, Schriften, erste Tests.
- [docs/can-signale.md](docs/can-signale.md) – welche Signale, Bitpositionen, Busse; was es nicht gibt.
- [docs/can-zugang.md](docs/can-zugang.md) – Abgriff an der A-Säule, Kabel, Gateway-Board (Pins, Varianten), Regeln.
- [docs/hardware.md](docs/hardware.md) – Display-Board, Pins, Einbau, Regeln (kein Akku, Einbrennen).
- [docs/update-unterwegs.md](docs/update-unterwegs.md) – Updates über Funk: Ablauf, Einrichtung, Fehlersuche.
- [docs/nachbau.md](docs/nachbau.md) – Teileliste mit Links und Vorgehen vom Schreibtisch bis zum Einbau.
- [docs/commander-panda.md](docs/commander-panda.md) – Alternative ohne eigenes Gateway und warum sie nicht für den Dauerbetrieb taugt.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `common/components/td_core` | gemeinsam: Auto-Zustand, CAN-Dekoder, ESP-NOW, WLAN-Grundlage, Update |
| `firmware/` | Display-Firmware (ESP32-S3, LVGL 9, Board-Paket von Waveshare) |
| `can-gateway/` | Gateway-Firmware (ESP32-S3): TWAI + MCP2518FD, nur Mithören |
| `tools/` | `umgebung.ps1` (ESP-IDF finden), `usb_capture.py` (Mitschnitt vom Gateway), `ota.py` und `ota_publish.py` (Updates), `absturz.py` (Absturzmeldung auflösen), `panda_capture.py` (Commander per WLAN) |
| `mechanik/` | Halter für den 3D-Drucker (OpenSCAD) |

## Regeln beim Ändern

- ESP-IDF bleibt auf v5.5.3 (Version der Waveshare-Beispiele), solange nichts dagegen spricht.
- Bitpositionen nie aus dem Gedächtnis: aus den DBC-Dateien (Links in `docs/referenzen.md`) oder aus einem Mitschnitt. Tesla verschiebt Signale mit Updates.
- Neue Signale an drei Stellen gleich: erst `docs/can-signale.md` mit Quelle, dann `common/components/td_core/can_decode.c` und `tools/panda_capture.py` (`usb_capture.py` nutzt dessen Dekoder).
- Ändert sich das ESP-NOW-Paket (`espnow_link.c`): `PKT_VERSION` erhöhen, alle drei Boards zusammen bauen und aktualisieren. Sonst zeigen die Displays nichts an.
- Display-Hardware nur über das Board-Paket `waveshare/esp32_s3_touch_amoled_2_16` ansprechen (`bsp_display_start()`, `bsp_display_lock()`, `bsp_display_brightness_set()`), kein eigener Treibercode.
- Das Panel ist quadratisch mit runden Ecken, 480 × 480, nicht rund.
- 8 MB PSRAM: Große Puffer dürfen dorthin. Knapp ist nur das interne RAM (WLAN, DMA).
- Doku beschreibt den heutigen Stand, keine Änderungsgeschichte („seit …“, „früher …“). Ändert sich eine Anzeige, `docs/anzeigen.md` samt Bild in `docs/bilder/anzeigen/` nachziehen.
- Textdateien sind UTF-8 ohne BOM mit LF, nur `*.cmd` hat CRLF.

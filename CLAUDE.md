# Tesla-Display – Hinweise für Claude

Privates Projekt von chk: zwei Zusatzanzeigen (Waveshare ESP32-S3-Touch-AMOLED-2.16) über
den Lüftungsschlitzen eines **Tesla Model 3 (2023, pre-Highland, Linkslenker, Shanghai)**.

**Datenweg:** Ein **CAN-Gateway** (LilyGO T-2CAN, ESP32-S3, `can-gateway/`)
hängt am freien Diagnoseanschluss der **rechten A-Säule**. Es hört Vehicle- und Chassis-CAN nur mit
und schickt den Zustand per ESP-NOW an **beide Displays** (beide im Empfänger-Profil).
Als Alternative kann ein Display die Daten über das WLAN des S3XY Commanders holen (Panda, UDP 1338,
Profil `gateway`). Das taugt nicht für den Dauerbetrieb: **Solange das Commander-WLAN an
ist, funktionieren die S3XY-Buttons nicht** (`docs/commander-panda.md`).

## Wissen, bevor du etwas änderst

- `docs/anzeigen.md` – was die Displays zeigen, Seite je Fahrer, Meldungen.
- `docs/nachbau.md` – Teileliste mit Links und Vorgehen vom Schreibtisch bis zum Einbau.
- `docs/update-unterwegs.md` – Updates über Funk: Ablauf, Einrichtung, Fehlersuche.
- `docs/can-zugang.md` – Abgriff an der A-Säule, Kabel, Gateway-Board (Pins, Varianten), Regeln.
- `docs/can-signale.md` – welche Signale, Bitpositionen, Busse; was es nicht gibt.
- `docs/commander-panda.md` – Commander-Protokoll und warum er als Dauerquelle nicht taugt.
- `docs/hardware.md` – Display-Board, Pins, PMIC, Einbau, Regeln (kein Akku, Einbrennen).
- `docs/entwicklung.md` – Umgebung, Bauen, Profile, Flashen, Mitschnitt, erste Tests.

## Aufbau

| Ordner | Inhalt |
|---|---|
| `common/components/td_core` | gemeinsam: Auto-Zustand, CAN-Dekoder, ESP-NOW, WLAN-Grundlage |
| `firmware/` | Display-Firmware (ESP32-S3, LVGL 9, Board-Paket von Waveshare), Profile receiver-drive/receiver-power, dazu demo/gateway/receiver |
| `can-gateway/` | Gateway-Firmware (ESP32-S3): TWAI + MCP2518FD, nur Mithören |
| `tools/` | `usb_capture.py` (Gateway per USB), `ota.py` (Update von Gateway und Displays über WLAN), `ota_publish.py` (Update aus dem Internet über den Handy-Hotspot, Anleitung `docs/update-unterwegs.md`), `panda_capture.py` (Commander per WLAN) |

## Arbeitsregeln

- Umgebung immer mit `. C:\dev\ESP32\idf-env.ps1` aktivieren (nicht `export.ps1`).
- Doku beschreibt den heutigen Stand, keine Änderungsgeschichte („seit …“, „früher …“). Ändert sich
  eine Anzeige, `docs/anzeigen.md` samt Bild in `docs/bilder/anzeigen/` nachziehen.
- ESP-IDF bleibt auf **v5.5.3** (Version der Waveshare-Beispiele), solange nichts dagegen spricht.
- **Das Gateway sendet nie auf den CAN-Bus**: TWAI und MCP2518FD nur im Listen-only-Modus,
  keine Sende-FIFOs. Daran nichts ändern.
- OBD-Pin 16 und das kleine Steckerpaar des Diagnosekabels nie anschließen, Gateway-Strom nur per USB
  (`docs/can-zugang.md`).
- Neue Signale: erst in `docs/can-signale.md` mit Quelle eintragen, dann in
  `common/components/td_core/can_decode.c` und `tools/panda_capture.py` (beide Tabellen gleich
  halten; `usb_capture.py` nutzt den Dekoder aus `panda_capture.py`).
- Bitpositionen nie aus dem Gedächtnis: aus den DBCs unter `C:\dev\ESP32\referenz\dbc\`
  oder aus einem Mitschnitt. Tesla verschiebt Signale mit Firmware-Updates.
- Was am eigenen Auto geprüft wurde, in der Tabelle „Geprüft am eigenen Auto“ nachtragen
  (Datum, Tesla-Firmware).
- Display: 8 MB PSRAM, große Puffer dürfen dorthin; knapp ist nur das interne RAM (WLAN, DMA).
- Display-Hardware nur über das Board-Paket `waveshare/esp32_s3_touch_amoled_2_16`
  (`bsp_display_start()`, `bsp_display_lock()`, `bsp_display_brightness_set()`), kein eigener
  Treibercode.
- Änderungen am ESP-NOW-Paket (`espnow_link.c`): `PKT_VERSION` erhöhen, Gateway und Displays
  zusammen flashen.
- Commits: auf Deutsch, vorher fragen. **Öffentliches** Repo, keine Geheimnisse committen:
  https://github.com/chk2902/tesla-display (Branch `main`, lineare History).

## Offen

- Ursache der Gateway-Abstürze beim Laden eines Updates (Meldung „ABSTURZ …“ mit `tools/absturz.py`
  auflösen).
- Seite je Fahrer mit einem zweiten Schlüssel prüfen.
- 5-V-Schiene am Gateway messen, wenn alles läuft.
- Temperaturwächter der Displays im Sommer erproben, Schwellen gegen das Panel-Datenblatt prüfen.

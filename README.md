# Tesla-Display

Zwei kleine Zusatzanzeigen für ein Tesla Model 3, über den Lüftungsschlitzen hinter dem Lenkrad.
Sie zeigen Geschwindigkeit, Tempomat, Tempolimit, Totwinkel, Leistung und Temperaturen
dort, wo der Blick beim Fahren ohnehin ist, statt nur auf dem großen Bildschirm in der Mitte.

![Beide Displays im Halter über der Lüftung, Blick vom Fahrersitz](docs/bilder/eingebaut.jpg)

Die Daten kommen direkt aus dem Auto: Ein kleines CAN-Gateway am Diagnoseanschluss der rechten
A-Säule hört Vehicle- und Chassis-CAN mit und funkt den Zustand per ESP-NOW an beide Displays.
**Das Gateway sendet nie auf den CAN-Bus**, es hört nur zu. Kein Handy, keine App, keine Cloud;
die Displays sind an, solange das Auto wach ist.

## Was die Displays zeigen

![Links Seite 2 mit der Skala, rechts Seite 2 mit dem Leistungsring, Auto in P](docs/bilder/skala-leistung.jpg)

<!-- Bild: docs/bilder/links-tacho.jpg -->

**Links „Fahrt“** (zwei Seiten, jede Taste wechselt):

- Seite 1: Geschwindigkeit so groß wie möglich, im Rückwärtsgang mit Minus. Darüber links das
  Tempolimit der Kamera als Schild, rechts bei Tempomat die Wunschgeschwindigkeit (weiß im blau
  gefüllten Kreis), bei Autosteer mit je einem blauen Strich daneben.
- Seite 2: Skala 0–180 km/h mit gelbem Zeiger und der Geschwindigkeit in der Mitte (im
  Rückwärtsgang mit Minus), bei Tempomat stattdessen blau die Wunschgeschwindigkeit (bei Autosteer
  mit Spurlinien). Ab dem Tempolimit der Kamera ein rotes Tortenstück, der überschrittene Teil
  hellrot, der Zeiger dann hellorange.
- Totwinkelwarnung an der Seite des anderen Autos, Blinkerpfeile (über den Schildern; in der
  dunklen Blinkphase bleibt das Schild sichtbar).
- In P erst eine Sekunde ein Bild des Autos, dann weich übergeblendet die gewählte Seite. Ohne
  Daten bleibt das Auto stehen, beim Laden mit Ladesäule.

**Rechts „Leistung“** (drei Seiten, Tasten links, Mitte, rechts):

- Seite 1: oben die Tempolimits laut Kamera (links) und Karte (rechts) als Schild. Mit Tempomat
  unten links die Wunschgeschwindigkeit (weiß im blau gefüllten Kreis), unten rechts ein Symbol,
  worauf der Tempomat gerade regelt (Fahrzeug vorn, Kurve, Ampel …), bei einer Kollisionswarnung in Rot.
- Seite 2: Ring mit Antrieb (grün/rot) und Rekuperation (blau), aktuelle Grenzen als weiße
  Linien, in der Mitte Leistung (Mittel über 3 s, in kW, kleine Werte in W) und Verbrauch
  (Mittel über 30 s, in kWh/100 km).
- Seite 3: Motor-, Inverter- und Akkutemperatur, beim Laden Bordlader und Kühlmittel.
- Auf allen Seiten „Hände ans Lenkrad“ als pulsierende Hand.

| Links Seite 1 | Links Seite 2 | Rechts Seite 1 | Rechts Seite 2 | Rechts Seite 3 |
|:---:|:---:|:---:|:---:|:---:|
| <img src="docs/bilder/anzeigen/links-1-tempomat.png" width="150" alt="Links Seite 1"> | <img src="docs/bilder/anzeigen/links-2.png" width="150" alt="Links Seite 2"> | <img src="docs/bilder/anzeigen/rechts-1-tempomat.png" width="150" alt="Rechts Seite 1"> | <img src="docs/bilder/anzeigen/rechts-2-antrieb.png" width="150" alt="Rechts Seite 2"> | <img src="docs/bilder/anzeigen/rechts-3.png" width="150" alt="Rechts Seite 3"> |

**Alle Seiten, Symbole und Meldungen im Einzelnen: [docs/anzeigen.md](docs/anzeigen.md).**

**Beide:** Nachtmodus, die Helligkeit folgt dem Bildschirm im Auto. Fehlen 10 s lang Daten, steht
oben, woran es liegt.

### Jeder Fahrer hat seine eigene Seite

Beide Displays speichern die gewählte Seite **getrennt für jeden Fahrer**, auch über das Ausschalten
hinweg: Seite einmal per Taste wählen, beim nächsten Einsteigen ist sie wieder da. Den Fahrer erkennen
sie am Handy oder an der Schlüsselkarte, mit der das Auto freigegeben ist, nicht am im Auto gewählten
Profil. Umgeschaltet wird nur in P. [Einzelheiten](docs/anzeigen.md#jeder-fahrer-hat-seine-eigene-seite)

## Updates über Funk (OTA)

Nach dem ersten Flashen per USB holen sich Gateway und Displays neue Firmware **selbst aus dem
Internet, über den Hotspot des Handys**:

1. Am PC bauen und mit `tools\ota_publish.cmd` bereitstellen (Google Drive oder ein anderer Server).
2. Auto in P stellen, Hotspot einschalten. Die Boards finden ihn, prüfen die Unterschrift, laden die
   Firmware und starten neu.
3. Das Ergebnis kommt als Nachricht in die ntfy-App. Startet eine neue Firmware nicht richtig, läuft
   danach wieder die alte.

Einrichten muss man das einmal: Hotspot, ein eigenes Passwort, vier Freigabelinks und ein ntfy-Thema.
**Schritt für Schritt: [docs/update-unterwegs.md](docs/update-unterwegs.md).**

## Hardware

| Teil | |
|---|---|
| 2× Waveshare ESP32-S3-Touch-AMOLED-2.16 | AMOLED 480 × 480, quadratisch mit runden Ecken, ESP32-S3 |
| LilyGO T-2CAN (FD) | ESP32-S3 mit zwei CAN-Anschlüssen, Gateway |
| Diagnosekabel A-Säule → OBD-II | Vehicle-CAN und Chassis-CAN (nur das breite Steckerpaar, Strom fürs Gateway per USB) |
| Halter aus dem 3D-Drucker (ASA) | zwei Halbschalen, in `mechanik/` |

Vollständige Teileliste mit Bezugsquellen: [docs/nachbau.md](docs/nachbau.md).

Gebaut und geprüft an einem Model 3 von 2023 (Shanghai, vor dem Facelift „Highland“),
mit Tesla-Software 2026.44.25.1. Andere Baujahre und Model Y haben ähnliche Anschlüsse, geprüft ist
das nicht.

## Dokumentation

| Datei | Inhalt |
|---|---|
| [docs/nachbau.md](docs/nachbau.md) | **Anleitung zum Nachbauen:** Teile, Kabelfarben, Druck, Einbau, Fehlersuche |
| [docs/anzeigen.md](docs/anzeigen.md) | **Was die Displays zeigen:** alle Seiten mit Bild, Seite je Fahrer, Meldungen |
| [docs/update-unterwegs.md](docs/update-unterwegs.md) | **Updates über Funk (OTA):** wie es funktioniert, einrichten, Fehlersuche |
| [docs/software.md](docs/software.md) | Firmware bauen und ändern, mit Claude Code oder von Hand |
| [AGENTS.md](AGENTS.md) | **Für KI-Werkzeuge** (Claude Code, Codex, Cursor …): Regeln, Umgebung, Bauen, Flashen |
| [docs/prompts/](docs/prompts/) | Prompts zum Einfügen: [alles einrichten und alle Boards flashen](docs/prompts/alles-einrichten.md), Update über einen anderen Server |
| [docs/referenzen.md](docs/referenzen.md) | Datenblätter, Schaltpläne, Treiber und CAN-Signalquellen im Netz |
| [mechanik/README.md](mechanik/README.md) | Halter im Detail (OpenSCAD, Druck, Slicer) |
| [mechanik/haken/README.md](mechanik/haken/README.md) | Haken für das Gummiband |
| [docs/can-signale.md](docs/can-signale.md) | genutzte CAN-Signale mit Bitpositionen, was am Auto geprüft ist |
| [docs/can-zugang.md](docs/can-zugang.md) | Diagnoseanschluss, Gateway-Board, Abschlusswiderstände |
| [docs/hardware.md](docs/hardware.md) | Display-Board, Pins, Stromverbrauch, Temperaturwächter |
| [docs/entwicklung.md](docs/entwicklung.md) | Entwicklung im Detail: Profile, Update mit dem Laptop, Mitschnitt, Schriften |
| [docs/commander-panda.md](docs/commander-panda.md) | Alternative ohne eigenes Gateway: Daten über den S3XY Commander, mit Nachteilen |

## Ordner

| Ordner | Inhalt |
|---|---|
| `firmware/` | Display-Firmware, ESP-IDF v5.5.3, LVGL 9 |
| `can-gateway/` | Gateway-Firmware, ESP-IDF v5.5.3 |
| `common/components/td_core` | gemeinsamer Kern: Auto-Zustand, CAN-Dekoder, ESP-NOW, Update |
| `tools/` | Update (`ota.py`, `ota_publish.py`), Mitschnitt (`usb_capture.py`), Bilder und Symbole |
| `mechanik/` | Halter und Haken: OpenSCAD, STL, Slicer-Projekte |
| `docs/` | Dokumentation |

## Haftung

Nachbau auf eigenes Risiko. Wer an der Elektrik seines Autos arbeitet, ist selbst
verantwortlich für Schäden, Garantie und Zulassung. Das Projekt hat nichts mit Tesla, Inc. zu
tun; „Tesla“ und „Model 3“ sind deren Marken.

## Lizenz

[MIT](LICENSE) für Software, Halter und Dokumentation dieses Projekts. Ausgenommen ist das
Drittmaterial im nächsten Abschnitt; dafür gelten die Rechte und Lizenzen der jeweiligen Urheber.

## Drittmaterial

Board-Paket `waveshare/esp32_s3_touch_amoled_2_16` (ESP-Komponenten-Registry), Schriften
Montserrat (SIL OFL, `firmware/fonts/src/OFL.txt`) und Plus Jakarta Sans (SIL OFL,
`firmware/fonts/src/OFL-PlusJakartaSans.txt`), Signal-Layouts aus talas9/tesla-can-signal-db
(MIT), joshwardell/model3dbc (MIT) und cchvuth/wattline (Apache-2.0), Pinbelegung des T-2CAN
aus Xinyuan-LilyGO/T-2Can. Gateway-Gehäuse: fremdes Modell auf MakerWorld, nur verlinkt.

Nicht unter MIT stehen außerdem die Bilder von Auto und Ladesäule für die Displays
(`firmware/main/car_image.c`, `car_image_charge.c`, `charger_image.c`, das Auto von hinten in
`icons.c`), auch dort, wo sie in `docs/bilder/anzeigen/` zu sehen sind. Ihre Vorlagen sind nicht im Repo.

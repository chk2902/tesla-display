# Software selbst bauen und ändern

> **All diese Skripte – Bauen, Flashen, automatische Suche nach den Geräten am USB-Bus,
> Mitschnitt, Update – kann man die KI machen lassen! Alles geht per Dialog.**

Die Firmware ist mit ESP-IDF (C, LVGL 9) geschrieben und mit
[Claude Code](https://claude.com/claude-code) entstanden. Am einfachsten baust und änderst du sie genauso:
Eine KI liest das Repo, richtet die Umgebung ein, baut, flasht und hält sich dabei an die
Regeln in `AGENTS.md`. Wer lieber selbst arbeitet: Abschnitt „Von Hand“ weiter unten.

Drei Firmwares werden gebraucht:

| Profil | Board | Ordner nach dem Bauen |
|---|---|---|
| `receiver-drive` | linkes Display „Fahrt“ | `firmware/build-receiver-drive` |
| `receiver-power` | rechtes Display „Leistung“ | `firmware/build-receiver-power` |
| `can` | CAN-Gateway (T-2CAN) | `can-gateway/build` |

Weitere Profile für den Schreibtisch: `demo` (Display spielt eine Testfahrt ab und funkt sie an
ein zweites), `demo-power` (rechte Anzeige mit Demo-Daten), `can-sim` (Gateway erzeugt
CAN-Frames einer Testfahrt, **nie ins Auto**). Zusätzlich gibt es `gateway` (Daten über das WLAN
des S3XY Commanders statt über das CAN-Gateway, `commander-panda.md`) und `receiver` (Anzeige
„Reise“ mit Ankunftszeit und Energie am Ziel).

## Mit einer KI

### Einrichten

Am schnellsten geht es mit einem Prompt für alles: **[prompts/alles-einrichten.md](prompts/alles-einrichten.md)**.
Die KI klont das Repo, richtet ESP-IDF ein, baut die Firmware, flasht die drei Boards nacheinander und
macht mit dir einen Test am Schreibtisch.

Das geht mit [Claude Code](https://claude.com/claude-code) (damit ist das Projekt entstanden) und mit
anderen KI-Werkzeugen, die auf deinem PC Befehle ausführen dürfen, etwa Codex oder Cursor. Die Regeln des
Projekts stehen in [AGENTS.md](../AGENTS.md) (nie auf den CAN-Bus senden, Bitpositionen nur aus den
DBC-Dateien, Paketversion erhöhen und so weiter). Claude Code liest sie über `CLAUDE.md` von selbst, bei
anderen Werkzeugen im Zweifel dazusagen: „Lies zuerst AGENTS.md.“

Datenblätter, Schaltpläne und Signalquellen, falls die KI etwas nachschlagen muss:
[referenzen.md](referenzen.md).

### Bauen und flashen

> Lege `can-gateway/sdkconfig.local` aus der Vorlage an. Mein Hotspot heißt „…“. Erzeuge ein
> zufälliges OTA-Passwort und ein zufälliges ntfy-Thema, zeig sie mir aber nicht im Chat.

> Baue die drei Firmwares für Gateway, linkes und rechtes Display.

> Flashe das Gateway an COM7, das linke Display an COM8, das rechte an COM9.

Die COM-Ports musst du nicht kennen, die KI findet sie. Alle drei Boards melden sich am USB aber gleich;
steck sie deshalb nacheinander an und sag dazu, welches es ist.
Danach geht jedes Update über Funk, ohne USB. Einrichtung und Ablauf:
[update-unterwegs.md](update-unterwegs.md).

### Ändern

Einfach beschreiben, was anders sein soll. Beispiele:

> Auf der Seite 3 des rechten Displays soll zusätzlich der Reifendruck aller vier Räder stehen.
> Such das Signal in der DBC-Datei und trag es zuerst in `docs/can-signale.md` ein.

> Die Zahl auf der Skala-Seite links soll 10 % größer sein.

> Die Skala soll bis 200 statt 180 km/h gehen.

Die KI baut danach und sagt, welche Boards neu geflasht werden müssen. Ändert sich das
Funkpaket zwischen Gateway und Displays, erhöht es `PKT_VERSION`; dann **immer alle drei Boards
zusammen** aktualisieren, sonst zeigen die Displays nichts an.

Neue CAN-Signale: Die Bitpositionen ändern sich mit Tesla-Updates. Die aktuelle Signal-Datenbank
ist [talas9/tesla-can-signal-db](https://github.com/talas9/tesla-can-signal-db) (DBC-Dateien je
Software-Version). Die KI sie herunterladen lassen und gegen einen Mitschnitt aus dem
eigenen Auto prüfen:

> Mach einen Mitschnitt vom Gateway (`tools\usb_capture.cmd --all -t 60`) und prüf, ob das
> Signal … auf dem Vehicle- oder dem Chassis-CAN kommt und plausible Werte liefert.

Dafür hängt das Gateway im Auto zusätzlich per USB am Laptop.

### Gute Gewohnheiten

- Vor dem Flashen ins Auto im Demo-Modus am Schreibtisch ansehen.
- Geheimnisse (OTA-Passwort, Hotspot-Passwort, ntfy-Thema, Freigabelinks) stehen nur in den
  `*.local`-Dateien, die Git ignoriert. Die KI darauf hinweisen, sie nie in Dateien des
  Repos oder in den Chat zu schreiben.
- Das Gateway sendet nie auf den CAN-Bus. Das steht in `AGENTS.md` und gilt auch für eigene
  Änderungen.

## Von Hand

### Umgebung

- Windows mit PowerShell (die Skripte unter `firmware/` und `tools/` sind für Windows; unter
  Linux und macOS gehen die `idf.py`-Befehle genauso, nur die `.ps1`/`.cmd` nicht).
- **ESP-IDF v5.5.3** ([Installationsanleitung von Espressif](https://docs.espressif.com/projects/esp-idf/en/v5.5.3/esp32s3/get-started/index.html)).
  Andere Versionen sind nicht getestet.
- Python 3 für die Werkzeuge in `tools/` (`py -I tools\…`).
- Node.js nur zum Neuerzeugen der Schriften (`firmware/fonts/generate.ps1`).

Die Befehle zum Einrichten stehen in [AGENTS.md](../AGENTS.md), Abschnitt „Umgebung“. Danach findet
`tools\umgebung.ps1` ESP-IDF von selbst, `build-all.ps1` ruft es auf. Für eigene `idf.py`-Befehle in jeder
neuen PowerShell einmal:

```powershell
. .\tools\umgebung.ps1
```

### Bauen

```powershell
& .\firmware\build-all.ps1 -Profiles receiver-drive,receiver-power,can
```

Oder einzeln, im Ordner `firmware` bzw. `can-gateway`, in der ESP-IDF-PowerShell:

```powershell
cd firmware
idf.py -B build-receiver-drive -D SDKCONFIG=build-receiver-drive/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/receiver-drive.defaults;../can-gateway/sdkconfig.local" build
idf.py -B build-receiver-power -D SDKCONFIG=build-receiver-power/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/receiver-power.defaults;../can-gateway/sdkconfig.local" build
cd ..\can-gateway
idf.py -B build -D SDKCONFIG=build/sdkconfig -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.local" build
```

Ohne `sdkconfig.local` den letzten Eintrag in `SDKCONFIG_DEFAULTS` weglassen; dann gibt es kein
Update über WLAN.

### Flashen

```powershell
idf.py -B build-receiver-drive -p COM8 flash monitor
```

`monitor` beenden mit `Strg+]`. Startet das Board nicht in den Download-Modus: BOOT gedrückt
halten, Reset oder kurz Strom weg, BOOT loslassen.

### Wo was steht

| Was | Datei |
|---|---|
| Anzeigen (alle Seiten, Farben, Layout), beschrieben in `docs/anzeigen.md` | `firmware/main/ui.c` |
| Tasten, Helligkeit, Temperaturwächter | `firmware/main/buttons.c`, `display.c`, `thermal.c` |
| Seite je Fahrer merken | `firmware/main/driver_page.c` |
| Bilder (Auto, Ladesäule), Symbole | `tools/make_car.py`, `tools/make_icons.py` → `firmware/main/*_image.c`, `icons.c` |
| Schriften | `firmware/fonts/generate.ps1` → `firmware/main/fonts/` |
| CAN-Signale dekodieren | `common/components/td_core/can_decode.c`, dokumentiert in `docs/can-signale.md` |
| Zustand des Autos | `common/components/td_core/car_state.h` |
| Funk zwischen Gateway und Displays | `common/components/td_core/espnow_link.c` (`PKT_VERSION`) |
| Demo-Fahrt | `common/components/td_core/demo_model.c` |
| CAN-Treiber (nur Mithören) | `can-gateway/main/can_twai.c`, `mcp2518fd.c` |
| Update über WLAN und Internet | `common/components/td_core/ota_server.c`, `ota_pull.c`, `can-gateway/main/ota.c`, `firmware/main/ota_join.c` |
| Einstellungen (menuconfig) | `firmware/main/Kconfig.projbuild`, `can-gateway/main/Kconfig.projbuild` |

Neue Signale immer an drei Stellen gleich: `docs/can-signale.md` (mit Quelle),
`can_decode.c` und `tools/panda_capture.py`.

Mehr Einzelheiten (Speicher, OTA über das Gateway-WLAN, Mitschnitt, Schriften):
`entwicklung.md`.

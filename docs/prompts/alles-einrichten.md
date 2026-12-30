# Prompt: alles einrichten und alle drei Boards flashen

Für Claude Code, Codex, Cursor oder eine andere KI, die auf deinem PC Befehle ausführen darf. Ein Chat im Browser genügt nicht, er kommt nicht an den USB-Anschluss.

Vorher: Windows-PC mit [Git](https://git-scm.com/) und [Python 3](https://www.python.org/), etwa 10 GB freier Platz, die drei Boards und ein USB-C-Kabel, das auch Daten überträgt. Das Auto braucht es dafür nicht.

Leg einen leeren Ordner an, dessen Pfad **keine Leerzeichen und Umlaute** enthält, zum Beispiel `C:\tesla`. ESP-IDF verträgt beides nicht. Die KI dort starten und diesen Text einfügen:

```text
Richte mir das Projekt https://github.com/chk2902/tesla-display ein und flashe meine drei Boards:
ein LilyGO T-2CAN-FD als CAN-Gateway und zwei Waveshare ESP32-S3-Touch-AMOLED-2.16 als Displays.

1. Klone das Repo in diesen Ordner und lies zuerst AGENTS.md vollständig. Die Sicherheitsregeln
   dort gelten für alles, was du hier tust. Vor allem: Das Gateway sendet nie auf den CAN-Bus.
2. Prüfe mit tools\umgebung.ps1, ob ESP-IDF v5.5.3 da ist. Wenn nicht, sag mir, wie groß der
   Download ist, und richte es nach AGENTS.md ein, sobald ich zustimme.
3. Baue die drei Firmwares receiver-drive, receiver-power und can. Updates über Funk richten wir
   später ein, can-gateway/sdkconfig.local lässt du vorerst weg.
4. Flashe die Boards einzeln. Sag mir jedes Mal, welches Board ich anstecken soll, finde den neuen
   Port und frag mich, bevor du schreibst. Reihenfolge: Gateway, Display links, Display rechts.
5. Test am Schreibtisch: Baue und flashe can-sim auf das Gateway. Alle drei Boards brauchen dafür
   Strom, am Gateway muss die Antenne angeschraubt sein. Beide Displays sollen dieselbe Testfahrt
   zeigen. Frag mich, was ich sehe.
6. Flashe danach unbedingt wieder die Firmware can auf das Gateway. Die Testfirmware darf nicht
   ins Auto.
7. Sag mir zum Schluss, was vor dem Einbau noch zu tun ist (docs/nachbau.md, docs/can-zugang.md).

Wenn etwas nicht klappt, zeig mir die Fehlermeldung und erklär sie mir, statt zu raten.
```

## Danach

**Updates über Funk einrichten:**

```text
Richte mit mir die Updates über Funk ein (docs/update-unterwegs.md). Leg can-gateway/sdkconfig.local
aus der Vorlage an und erzeuge ein zufälliges OTA-Passwort und ein zufälliges ntfy-Thema. Schreib
beides nur in diese Datei, nicht in den Chat. Den Hotspot trage ich selbst ein.
```

**Gateway im Auto prüfen** (Gateway angeschlossen, per USB am Laptop, Auto wach):

```text
Prüfe mit tools\usb_capture.cmd, ob mein Auto die Signale aus docs/can-signale.md liefert. Mach
dazu einen Mitschnitt aller IDs über 60 Sekunden und sag mir, was fehlt oder unplausibel ist und
welche Anzeige davon betroffen ist. Nur mithören, nichts senden.
```

**Eine Anzeige ändern:**

```text
Lies AGENTS.md und docs/anzeigen.md. Ich möchte Folgendes ändern: [Wunsch]. Beschreib mir zuerst,
wie es aussehen wird, und bau die Firmware erst, wenn ich zustimme.
```

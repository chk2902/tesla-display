# Firmware-Updates über Funk (OTA)

Gateway und Displays holen sich neue Firmware selbst aus dem Internet, ohne Laptop im Auto und ohne USB-Kabel. Der PC legt die Firmware in Google Drive ab, die Boards laden sie über den Hotspot des Handys und melden das Ergebnis an die ntfy-App. Das geht überall, wo das Handy Netz hat.

Per USB geflasht wird jedes Board nur beim ersten Mal ([software.md](software.md)).

Inhalt: [So funktioniert es](#so-funktioniert-es) · [Was du brauchst](#was-du-brauchst) · [Einmal einrichten](#einmal-einrichten) · [Jedes Update](#jedes-update) · [Mit dem Laptop im Auto](#zweiter-weg-mit-dem-laptop-im-auto) · [Fehlersuche](#wenn-etwas-schiefgeht) · [Anderer Server](#anderer-server-statt-google-drive) · [Technik](#technik)

## So funktioniert es

```
PC: Firmware bauen ── ota_publish.cmd ──► Google Drive
                                           inhalt.txt (unterschriebene Liste)
                                           3 × .bin (links, rechts, Gateway)
                                               │ HTTPS
                                               ▼
                                          Handy-Hotspot
                                               │ WLAN, nur in P
                            ┌──────────────────┼──────────────────┐
                            ▼                  ▼                  ▼
                         Gateway         Display links      Display rechts
                            └──────────────────┼──────────────────┘
                                               ▼
                                 ntfy.sh ──► ntfy-App auf dem Handy, PC
```

1. **Hotspot finden:** Steht das Auto in P, sucht das Gateway alle 3 Sekunden auf einem WLAN-Kanal nach dem Hotspot. Hat es sich eingewählt, sagt es das den Displays per Funk, und die wählen sich auch ein.
2. **Nachsehen:** Jedes Board liest jede Minute die Inhaltsliste. Darin steht, welche Firmware für welches Board gilt.
3. **Laden:** Ist die Firmware neu, lädt das Board seine .bin in eine freie zweite Partition, während die alte weiterläuft. Unterschrift, Länge und Prüfsumme müssen stimmen, sonst wird nichts installiert.
4. **Probelauf:** Das Board startet mit der neuen Firmware neu. Behalten wird sie erst, wenn sie wieder in den Hotspot kommt und die Inhaltsliste lesen kann. Klappt das nicht, läuft nach dem nächsten Neustart automatisch wieder die alte.
5. **Rückmeldung:** Jeden Schritt meldet das Board über ntfy.sh.

Während der Fahrt wird nichts geladen oder installiert.

## Was du brauchst

- **PC** mit Windows und [Google Drive für Desktop](https://www.google.com/drive/download/). Statt Google Drive geht auch ein anderer Server ([siehe unten](#anderer-server-statt-google-drive)).
- **Handy** mit Hotspot auf **2,4 GHz**, WPA2 oder WPA2/WPA3 (nicht nur WPA3). Die ESP32 können kein 5 GHz. Beim Pixel heißt die Einstellung „Kompatibilität erweitern“. **Das WLAN am Handy ausschalten:** Ist das Handy selbst in einem WLAN, sendet der Hotspot auf dessen Kanal, oft 5 GHz.
- **[ntfy-App](https://ntfy.sh)** auf dem Handy für die Rückmeldungen (kostenlos, ohne Konto).

## Einmal einrichten

Alle Einstellungen stehen in zwei Dateien, die Git ignoriert. **Sie gehören nie ins Repo.**

| Datei | Vorlage | Inhalt |
|---|---|---|
| `can-gateway\sdkconfig.local` | `can-gateway\sdkconfig.local.example` | Passwörter, Hotspot, Adresse der Inhaltsliste, ntfy-Thema; steckt nach dem Bauen in der Firmware |
| `tools\ota_publish.local` | `tools\ota_publish.local.example` | Freigabelinks der drei Firmware-Dateien, nur für das Skript auf dem PC |

**1. Vorlagen kopieren** und die Kopien wie oben benennen.

**2. `sdkconfig.local` ausfüllen:**

| Einstellung | Was hinein gehört |
|---|---|
| `CONFIG_TD_OTA_PASSWORD` | selbst ausgedacht, lang und zufällig, mindestens 8 Zeichen. Damit ist die Inhaltsliste unterschrieben, und es ist das Passwort des Gateway-WLANs `td-gateway`. Leer: kein Update über Funk |
| `CONFIG_TD_HOTSPOT_SSID` | Name des Handy-Hotspots, genau wie im Handy |
| `CONFIG_TD_HOTSPOT_PASSWORD` | Passwort des Hotspots |
| `CONFIG_TD_UPDATE_URL` | Freigabelink von `inhalt.txt`, kommt in Schritt 4 |
| `CONFIG_TD_NTFY_TOPIC` | selbst ausgedachtes, zufälliges Thema für die Rückmeldungen. Wer es kennt, liest mit |

**3. Dateien in Google Drive anlegen:**

```powershell
tools\ota_publish.cmd --init
```

Das legt den Ordner `Meine Ablage\public\tesla-display` mit vier Platzhaltern an: `inhalt.txt`, `anzeige-links.bin`, `anzeige-rechts.bin`, `gateway.bin`. Findet das Skript Google Drive nicht, `ordner=<Pfad>` in `tools\ota_publish.local` eintragen.

**4. Freigabelinks eintragen:** In Google Drive für jede der vier Dateien „Freigeben“ → „Jeder mit dem Link“ (Betrachter) und den Link kopieren. Der Link von `inhalt.txt` kommt als `CONFIG_TD_UPDATE_URL` in `sdkconfig.local`, die anderen drei in `tools\ota_publish.local`:

```
anzeige-links=https://drive.google.com/file/d/.../view?usp=sharing
anzeige-rechts=https://drive.google.com/file/d/.../view?usp=sharing
gateway=https://drive.google.com/file/d/.../view?usp=sharing
```

Die Links bleiben gültig, solange die Dateien nicht gelöscht werden; das Skript überschreibt sie an Ort und Stelle.

**5. ntfy-App einrichten:** In der App „+“ antippen und das Thema aus `sdkconfig.local` eintragen, Server ntfy.sh. `tools\ota_publish.cmd --ntfy` zeigt es an.

**6. Bauen und einmal per USB flashen:** Alle drei Boards brauchen einmal die Firmware mit diesen Einstellungen, siehe [software.md](software.md).

**7. Ausprobieren:** `tools\ota_publish.cmd` starten, Auto in P, Hotspot an. Nach etwa einer Minute meldet jedes Board „erreichbar, Kennung …, aktuell“.

> **Die Freigabelinks nicht weitergeben.** In jeder .bin stehen OTA-Passwort, Hotspot-Zugang und ntfy-Thema im Klartext. Fremde Firmware installieren kann über den Link niemand, denn die Inhaltsliste ist unterschrieben. Wer aber eine .bin hat, kann das Passwort auslesen und käme in der Nähe des Autos ins WLAN des Gateways.

Wer Claude Code benutzt, kann sich die Schritte abnehmen lassen: „Richte mir die Updates über Funk nach `docs/update-unterwegs.md` ein. Erzeuge Passwort und ntfy-Thema zufällig und zeig sie mir nicht im Chat.“ Die Links in Google Drive gibst du selbst frei.

## Jedes Update

1. Bauen:

   ```powershell
   & .\firmware\build-all.ps1 -Profiles receiver-drive,receiver-power,can
   ```

2. Bereitstellen:

   ```powershell
   tools\ota_publish.cmd
   ```

   Das Skript prüft die drei Dateien, legt sie mit der unterschriebenen Inhaltsliste in Google Drive ab, wartet, bis Google Drive sie ausliefert, und zeigt dann die Rückmeldungen. **Immer alle drei zusammen**, denn Gateway und Displays müssen dieselbe Paketversion haben.
3. Im Auto: Auto wach und in **P**, Hotspot an. Das Gateway braucht bis zu 40 Sekunden, um ihn zu finden.
4. Die Displays zeigen „Firmware-Update 42 %“ und „Neustart ...“, während sich das Gateway aktualisiert „Gateway-Update ...“.
5. Fertig, wenn alle drei „läuft, Kennung …, bestätigt“ oder „aktuell“ melden. Das Gateway bestätigt erst 45 Sekunden nach dem Neustart, so lange den Hotspot anlassen. Danach Hotspot aus.

`tools\ota_publish.cmd --watch` zeigt nur die Rückmeldungen der letzten Stunde.

### Was die Boards melden

| Meldung | Bedeutung |
|---|---|
| „erreichbar, Kennung …, aktuell“ | im Hotspot, nichts zu tun |
| „lade Kennung …“ | neue Firmware wird geladen |
| „installiert, starte neu …“ | Neustart in den Probelauf |
| „läuft, Kennung …, bestätigt“ | neue Firmware läuft und wird behalten |
| „neue Firmware … wartet, Auto fährt“ | wird in P installiert |
| „Fehler …, alte Firmware bleibt“ | nichts geändert, nach einer Minute neuer Versuch |
| „WARNUNG …“, „ABSTURZ …“ | das Gateway war ausgefallen, siehe [Selbstüberwachung](#selbstüberwachung-des-gateways) |

Die Kennung ist der Anfang der Prüfsumme der Firmware; das Skript nennt dieselbe beim Bereitstellen.

## Zweiter Weg: mit dem Laptop im Auto

Ohne Handy und Internet: Das Gateway öffnet ein eigenes WLAN `td-gateway` (Passwort `CONFIG_TD_OTA_PASSWORD`). `tools\ota.cmd alle` wählt den Laptop dort ein, lädt die Firmware auf beide Displays und das Gateway und wechselt zurück ins vorige WLAN. Einzelheiten: [entwicklung.md](entwicklung.md#update-mit-dem-laptop-über-das-gateway-wlan). Solange ein Laptop in diesem WLAN ist, sucht das Gateway keinen Hotspot.

## Wenn etwas schiefgeht

- **Niemand meldet sich:** Hotspot auf 2,4 GHz (am PC: `netsh wlan show networks mode=bssid`, Kanal 1–13)? Nach einem Neustart steht er manchmal auf 5 GHz; dann „Kompatibilität erweitern“ einmal aus- und wieder einschalten. Auto in P und wach? Hängt noch ein Laptop im WLAN `td-gateway`? Ohne Rückmeldung keine Verbindung ins Internet.
- **„Inhaltsliste nicht gültig unterschrieben“:** Die Boards sind mit einem anderen OTA-Passwort gebaut als dem in `sdkconfig.local`.
- **„Fehler beim Laden“:** Link nicht für jeden freigegeben oder Google Drive noch nicht fertig. Die alte Firmware läuft weiter, nach einer Minute versucht es das Board erneut.
- **Neue Firmware kommt nicht wieder ins Netz:** Sie wird nicht bestätigt, und beim nächsten Neustart (Auto schläft, Display aus) läuft wieder die alte.
- **Neuer Hotspot-Name, neues Passwort oder neues ntfy-Thema:** steckt in der Firmware. `sdkconfig.local` ändern, bauen und das Update noch über den alten Hotspot einspielen.
- **Neuer Link der Inhaltsliste:** `tools\ota_publish.cmd --umzug <neuer Link>`, solange der alte noch gilt. Die Boards merken sich den neuen.
- **Letzte Auswege:** Laptop im Auto (siehe oben), zuletzt USB.

### Hinweise auf den Displays

Kommen 10 Sekunden lang keine Daten, sagen die Displays, woran es liegt, und bitten um den Hotspot:

- **„Kein Gateway“:** nichts zu hören, das Gateway hat keinen Strom oder hängt. Nach 30 Sekunden sucht jedes Display den Hotspot jede Minute selbst, meldet „kein Gateway zu hören seit … s“, holt ein wartendes Update und verlässt den Hotspot wieder (nächster Besuch nach 10 Minuten).
- **„Keine Daten vom Auto“:** Das Gateway läuft, aber beide Busse schweigen, oder es hat sich deshalb nach 2 Minuten schlafen gelegt. Schaltet sich ein Display erst ein, wenn das Gateway schon schläft, steht dort bis zu dessen nächstem Aufwachen (höchstens 10 Minuten) „Kein Gateway“.
- **„Gateway: andere Version“:** Die Paketversion passt nicht, alle drei Boards aktualisieren.

### Selbstüberwachung des Gateways

Hängt im Gateway eine Task 30 Sekunden lang, startet es neu (`can-gateway/main/watch.c`). Ebenso, wenn 30 Sekunden lang kein Paket hinausgeht, ein CAN-Treiber nicht startet oder in Fahrt einer der Busse 30 Sekunden schweigt, das aber höchstens dreimal, bis es stromlos war. Der Grund bleibt im Flash und kommt beim nächsten Hotspot als „WARNUNG 1 x ungeplant neu gestartet, zuletzt: …“ (auch Absturz und Unterspannung).

Bei einem Absturz folgt dazu eine Zeile „ABSTURZ <Kennung> <Task>/<Kern> <Grund> <Adresse>: …“ mit der Aufrufkette (`can-gateway/main/crash.c`). `tools/absturz.py "<Meldung>"` macht daraus Funktionen und Zeilen; die nötigen `.elf` hebt `ota_publish.py` in `build-elf/` auf.

## Anderer Server statt Google Drive

Jeder Server, der Dateien über einen festen HTTPS-Link ausliefert, geht genauso: eigener Webspace, Nextcloud, Dropbox, GitHub-Releases. Angepasst wird nur das Skript auf dem PC, nicht die Firmware.

Die Boards brauchen zwei Dinge: einen festen Link auf die Inhaltsliste (`CONFIG_TD_UPDATE_URL`) und in der Inhaltsliste je Board einen festen Link auf seine .bin. Die Links müssen die Datei direkt liefern (HTTP 200, höchstens fünf Weiterleitungen, Zertifikat einer üblichen Zertifizierungsstelle).

An Google Drive gebunden ist nur `tools/ota_publish.py`: Es kopiert die Dateien in den gespiegelten Drive-Ordner, wandelt die Freigabelinks in Download-Links um und wartet, bis Google Drive die neuen Dateien ausliefert. Für einen anderen Server muss nur dieser Teil anders hochladen. Die Rückmeldungen laufen weiter über ntfy.sh (eigener ntfy-Server: Firmware und Skript ändern).

Ein Beispiel-Prompt für Claude Code, der das Skript umbaut: [prompts/update-anderer-server.md](prompts/update-anderer-server.md). Boards, in denen schon ein anderer Link steckt, ziehen mit `--umzug` um, ohne neu zu flashen.

## Technik

- **Inhaltsliste** `inhalt.txt`: je Board Name, Kennung, Länge, SHA-256 und Link der .bin, unterschrieben mit HMAC-SHA-256 und dem OTA-Passwort.
- **Zwei App-Partitionen** (`ota_0`, `ota_1`): Die neue Firmware kommt immer in die gerade nicht benutzte. Bestätigt sie sich nicht, startet der Bootloader wieder die andere.
- **ESP-NOW-Paket:** Bit 4 „Gateway im Hotspot“ (die Displays wählen sich auf demselben Kanal ein), Bit 5 „Gateway aktualisiert sich“, Bit 6 „Gateway geht schlafen“. Bit 4 und 5 lesen die Displays auch aus Paketen einer anderen Version, damit sie trotz unterschiedlicher Stände ein Update bekommen.
- **Code:** `common/components/td_core/ota_pull.c`, `can-gateway/main/ota.c` (Hotspot-Suche), `firmware/main/ota_join.c`, `tools/ota_publish.py`.

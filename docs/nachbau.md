# Nachbau: Teile, Kabel, Druck, Einbau

So ist es im eigenen Auto eingebaut: Tesla Model 3, Baujahr 2023 (Shanghai, vor dem Facelift „Highland“, Linkslenker), Hinterradantrieb, Tesla-Software 2026.44.25.1.

![Beide Displays im Halter über der Lüftung, Blick vom Fahrersitz](bilder/eingebaut.jpg)

Was die Displays zeigen: [anzeigen.md](anzeigen.md). Hintergründe: `can-zugang.md` (CAN-Abgriff, Gateway-Board), `hardware.md` (Displays), `software.md` (Bauen, Flashen, Ändern), `update-unterwegs.md` (Updates über Funk einrichten), `../mechanik/README.md` (Halter im Detail).

## Bevor du anfängst

- **Eigenes Risiko.** Du arbeitest an der Elektrik deines Autos. Wer das nachbaut, ist selbst verantwortlich für Schäden am Auto, Garantie- und Gewährleistungsfragen und die Zulassung (Displays im Sichtfeld, Ablenkung beim Fahren).
- **Das Gateway sendet nie.** Unsere Firmware hört beide CAN-Busse nur mit (Listen-only, kein Senden, keine Bestätigung). **Die Werks-Firmware von LilyGO sendet dagegen auf beiden Bussen:** Das Board erst mit unserer Firmware flashen, dann ans Auto!
- **Passt es zu deinem Auto?** Der Diagnoseanschluss an der rechten A-Säule mit Vehicle- und Chassis-CAN gibt es laut Händlern beim Model 3 und Y etwa ab Ende 2020. Geprüft ist nur das oben genannte Auto. Tesla verschiebt Signale mit Software-Updates; was am eigenen Auto geprüft ist, steht in `can-signale.md` unter „Geprüft am eigenen Auto“.
- Vor einem Werkstattbesuch vorsichtshalber wieder abnehmen. Oder nicht wundern, wenn der Eingriff erwähnt wird im Bericht (bei mir beim Enhance Commander steht das immer drin, aber ohne Konsequenzen bisher)
- Mit Tesla hat das Projekt nichts zu tun. „Tesla“ und „Model 3“ sind Marken der Tesla, Inc.

## Gesamtbild

```
A-Säule rechts ── Diagnosekabel ── OBD-Buchse ── OBD-Stecker mit Litzen ── CAN-Gateway T-2CAN ── ESP-NOW (Funk) ── Displays
                  (nur der breite                (Vehicle-CAN, Chassis-CAN,  (nur Mithören)
                   Stecker)                       Masse)

12-V-Steckdose ── 12V→USB-Adapter ── USB-A→C 3 m ── Splitter 1 ─┬─ CAN-Gateway T-2CAN (USB-C)
  (Mittelkonsole)                                   (A-Säule)   └─ Splitter 2 ── 2× Flachkabel 5 cm ─┬─ Display links „Fahrt“
                                                                                                     └─ Display rechts „Leistung“
```

- Das Gateway hört Vehicle- und Chassis-CAN mit und funkt den Zustand per ESP-NOW an beide Displays. Zwischen Gateway und Displays gibt es kein Kabel.
- Strom für Gateway und Displays: die 12-V-Steckdose in der Mittelkonsole, aus, wenn das Auto schläft.

## Teileliste

Preise und Links vom Dezember 2026. Andere Händler gehen genauso, solange die Daten passen.

### Elektronik

| # | Teil | Bezugsquelle | ca. Preis |
| --- | --- | --- | --- |
| 1 | 2× **Waveshare ESP32-S3-Touch-AMOLED-2.16** (480 × 480, quadratisch mit runden Ecken), **ohne Akku**, kommen im eigenen Gehäuse | [AliExpress 1005012559713266](https://de.aliexpress.com/item/1005012559713266.html), Hersteller: [Waveshare](https://www.waveshare.com/) | je ~35 US$ |
| 2 | **LilyGO T-2CAN**, am besten die FD-Variante (MCP2518FD), **mit Antenne** | [Amazon B0GX1DBXKP](https://www.amazon.de/dp/B0GX1DBXKP), [AliExpress 1005010150699603](https://de.aliexpress.com/item/1005010150699603.html), Hersteller: [LilyGO](https://lilygo.cc/) | ~30 € |
| 3 | **Diagnosekabel A-Säule → OBD-II-Buchse** für Model 3/Y (SL Elements „CAN-Bus OBD II Adapterkabel für Scan My Tesla“): Vehicle-CAN auf 6/14, Chassis-CAN auf 3/11, Masse 4. Nur das breite Steckerpaar wird eingebaut, Pin 16 (+12 V) bleibt frei | [Amazon B0FJFH63T8](https://www.amazon.de/dp/B0FJFH63T8) | 25 € |
| 4 | **OBD-II-Stecker 16-polig mit offenen Litzen** (OBD-Verlängerung, eine Farbe je Pin, Farbcode unten). **Alle 16 Pins müssen belegt sein**, das gilt auch für jede weitere Verlängerung: 12-adrigen Kabeln können Pin 3 und 11 fehlen, dann kommt kein Chassis-CAN | [Amazon B0HJ1TQGX2](https://www.amazon.de/dp/B0HJ1TQGX2) |  |

Nur die T-2CAN-FD-Variante (MCP2518FD) läuft mit beiden Bussen. Für das T-2CAN mit MCP2515 fehlt der Treiber, dann kommt nur der Vehicle-CAN (siehe `can-zugang.md`).

### Strom und Kabel zu den Displays

| # | Teil | Bezugsquelle | ca. Preis |
| --- | --- | --- | --- |
| 5 | **12V→USB-Adapter** für die Steckdose, 1× USB-A, mindestens 2,4 A, möglichst flach | Kfz-Zubehör |  |
| 6 | **USB-A auf USB-C, 3 m**, Stromadern 24 AWG oder dicker (z. B. UGREEN, 3,1 A, Nylon) | [Amazon B07PSGGFM1](https://www.amazon.de/dp/B07PSGGFM1), Größe „3M“ | ~10 € |
| 7 | 2× **USB-C-Ladeverteiler 1→2, nur Laden** (KiwiBird, Buchse → 2× Stecker), einer fürs Gateway, einer für die Displays. Nicht den „Datenverteiler“ B0DSZCVCPT nehmen | [Amazon B0FPFL9RCP](https://www.amazon.de/dp/B0FPFL9RCP) | je 9 € |
| 8 | 2× **Flachkabel USB-C, Variante „CMUP-CF“, 5 cm** (gewinkelter Stecker ins Display, Buchse am anderen Ende) | [AliExpress 1005005371248824](https://de.aliexpress.com/item/1005005371248824.html) | je ~2 US$ |

### Halter und Kleinteile

| # | Teil | Bezugsquelle |
| --- | --- | --- |
| 9 | **Halter**, zwei Halbschalen, gedruckt aus **ASA**, schwarz matt (~100 g) | selbst drucken, `mechanik/` |
| 10 | 2× **Spange**, gedruckt aus ASA: hält die beiden Hälften unten zusätzlich zusammen (über angeformte Zapfen) | selbst drucken, `mechanik/` |
| 11 | 8× **Filzgleiter, rund, 10 mm**, selbstklebend (vier je Hälfte, unter dem Fuß) | Baumarkt |
| 12 | **Filz**, selbstklebend, etwa 2 mm dick: unter das Dach über den Displays | Baumarkt |
| 13 | **Gehäuse für das T-2CAN** (fremdes Modell, 3D-Druck) | [MakerWorld 3325116](https://makerworld.com/de/models/3325116-lilygo-t-2can) |
| 14 | Gewebeband (Fleece) für Kfz-Kabelbäume, Kabelbinder, Schrumpfschlauch, Aderendhülsen | Kfz-Zubehör, Baumarkt |

### Werkzeug

- Lötkolben mit feiner Spitze und Entlötlitze (zwei SMD-Widerstände auslöten)
- Multimeter
- Crimpzange für Aderendhülsen, kleiner Schlitzschraubendreher für die Schraubklemmen
- Verkleidungskeile aus Kunststoff
- 3D-Drucker mit geschlossenem Bauraum für ASA (gedruckt auf einem Elegoo Centauri Carbon 2)
- PC mit Windows und ein USB-C-Datenkabel zum ersten Flashen

## 1. Halter drucken

Der Halter besteht aus zwei Halbschalen, in der Mitte zwischen den Displays geteilt. Beide passen zusammen auf eine Platte von 256 × 256 mm.

| Datei | Wofür |
| --- | --- |
| `mechanik/stl/halter_beide_matt.3mf` | **Slicer-Projekt für den Elegoo Centauri Carbon 2** (ElegooSlicer, ASA, 0,2 mm Schichten, matte Oberseiten): öffnen, slicen, drucken. Beide Hälften, ca. 5 h, 98 g |
| `mechanik/stl/halter_rechts_matt.3mf`, `halter_links_matt.3mf` | dasselbe je Hälfte einzeln (je ca. 2 h 50 min) |
| `mechanik/stl/halter_rechts.stl`, `halter_links.stl` | für andere Drucker und Slicer |
| `mechanik/stl/spange_varianten.stl` | drei Spangen mit verschiedener Vorspannung (1, 2, 3 Kerben), flach, ohne Stützen, ein paar Minuten; die passende zweimal nehmen bzw. nachdrucken |
| `mechanik/halter.scad` | das OpenSCAD-Modell, zum Anpassen |
| `mechanik/stl/kontur_probe.stl` | nur der seitliche Umriss als flacher Rahmen: erst damit die Passung im Auto prüfen |
| `mechanik/seitenansicht_1zu1.pdf` | Seitenansicht 1:1 auf A4 zum Ausdrucken und Anhalten im Auto (mit 100 % drucken) |

Einstellungen für andere Drucker:

- **ASA**, schwarz oder dunkelgrau, matt. Nicht PLA (wird ab etwa 55 °C weich) und nicht PETG: Das Armaturenbrett wird im Sommer heißer. Helles Material spiegelt sich in der Scheibe.
- **Schichthöhe 0,2 mm.** Die Fuge ist darauf abgestimmt (`fuge_x` in `halter.scad`); bei anderer Schichthöhe anpassen, sonst passen die Hälften nicht.
- Jede Hälfte liegt auf ihrer Außenseite, die Fuge oben. Stützen braucht es kaum (kleine Bäume außen unter den Tasterlöchern, etwa 2 %).
- Rand (Brim) „Nur außen“, 8–10 mm. Bauteillüfter höchstens 25 %, Bauraum vorheizen.
- Matte Oberseiten: im Slicer „Fuzzy Skin“ nur auf Dach, Sonnenblende, Abdeckung und Front (in den `*_matt.3mf` schon markiert, siehe `mechanik/README.md`).

**Gateway-Gehäuse:** das Modell von MakerWorld (Teil 13), ebenfalls aus ASA oder PETG (es liegt hinter der Verkleidung, nicht in der Sonne).

## 2. Firmware bauen

Wie das geht, mit oder ohne Claude Code, steht in `software.md`. Kurz:

1. `can-gateway/sdkconfig.local.example` nach `can-gateway/sdkconfig.local` kopieren und eigene Werte eintragen (Passwort für das Update-WLAN, Hotspot, siehe `update-unterwegs.md`). Ohne diese Datei läuft alles, nur ohne Update über WLAN.
2. Bauen: `& .\firmware\build-all.ps1 -Profiles receiver-drive,receiver-power,can`
3. Ergebnis: `firmware/build-receiver-drive` (linkes Display), `firmware/build-receiver-power` (rechtes Display), `can-gateway/build` (Gateway).

## 3. Gateway vorbereiten

1. **Zuerst flashen, noch nicht ans Auto** (die Werks-Firmware sendet). T-2CAN per USB-C an den PC:

```
cd can-gateway
idf.py -B build -p COM7 flash monitor
```

`COM7` durch den Port ersetzen, den Windows dem Board gibt (Geräte-Manager). Im Monitor müssen TWAI und MCP2518FD „ok“ melden. Beenden mit `Strg+]`.

2. **Die beiden 120-Ω-Widerstände RZ1 und RZ2 auslöten.** Das Board schließt jeden Bus fest mit 120 Ω ab, ohne Schalter. Der Tesla-Bus ist schon an beiden Enden abgeschlossen; ein dritter Abschluss kann Fehler im Auto verursachen. Sie sitzen je neben dem silbernen Transceiver-Modul (MORNSUN), Aufdruck „121“ (Bild „pinout diagram“ im [LilyGO-Wiki](https://wiki.lilygo.cc/products/industrial-series/t-2can-fd/)). Prüfen: Board stromlos, an der Klemme CAN-H gegen CAN-L. Vorher ~120 Ω, danach kΩ oder kein Durchgang.
3. **Antenne anschrauben.** Das Funkmodul (ESP32-S3-WROOM-1U) hat keine Antenne auf der Platine. Ohne Antenne kommt bei den Displays kaum etwas an.
4. Board ins Gehäuse (Teil 13).

## 4. Kabel zum Gateway

Am OBD-Stecker (Teil 4) werden 5 der 16 Litzen gebraucht. Farbcode der Litzen laut Händler:

| Pin | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Farbe | Schwarz | Braun | Rot | Orange | Gelb | Grün | Blau | Lila | Grau | Weiß | Rosa | Hellgrün | Schwarz-Weiß | Braun-Weiß | Rot-Weiß | Grün-Weiß |

Anschluss an das T-2CAN:

| OBD-Pin | Signal | Litze | Klemme am T-2CAN |
| --- | --- | --- | --- |
| 6 | Vehicle-CAN High | **Grün** | CAN B: CAN-H |
| 14 | Vehicle-CAN Low | **Braun-Weiß** | CAN B: CAN-L |
| 3 | Chassis-CAN High | **Rot** | CAN A: CAN-H |
| 11 | Chassis-CAN Low | **Rosa** | CAN A: CAN-L |
| 4 | Masse | **Orange** | DGND von CAN A **und** CAN B, sonst nirgends |
| 16 | +12 V | **Grün-Weiß** | **nicht anschließen**, einzeln isolieren |

- **Rot ist hier Chassis-CAN-H, nicht Plus.**
- CAN B ist der im ESP32-S3 eingebaute CAN-Controller, CAN A der Zusatzchip (MCP2518FD). Die Firmware erwartet den Vehicle-CAN an CAN B; umstellbar in `idf.py menuconfig` → „Tesla CAN-Gateway“.
- Die Masse (DGND) an **beiden** CAN-Klemmen anschließen: Die Busseite ist galvanisch getrennt und schwebt sonst.
- **SGND** (vierter Anschluss jeder CAN-Klemme, für einen Kabelschirm) bleibt frei.
- **Die Stromklemme („+24V“ und GND) bleibt ganz frei.** Das Board bekommt Strom und Masse über USB-C. Die Masse des Diagnosekabels nicht zusätzlich an GND legen: Sonst sind zwei Massepunkte des Autos über das Board verbunden, und bei schlechtem Kontakt an der Steckdose fließt der Rückstrom von Gateway und Displays über die dünne Masseader am CAN-Stecker.
- Billige/alternative Kabel weichen manchmal vom Farbcode ab: **jede Litze vorher mit dem Multimeter (Durchgang) gegen den Pin am Stecker prüfen.**
- Die übrigen 11 Litzen kürzen und einzeln mit Schrumpfschlauch isolieren. Die beiden Adern eines Busses leicht miteinander verdrillen. Litzenenden mit Aderendhülsen in die Klemmen.
- **Vor dem Einstecken ins Auto auf Kurzschluss prüfen:** Gateway abgeklemmt, Multimeter auf Durchgang, jede der 5 Litzen gegen jede andere und gegen Pin 16. Nirgends darf es piepsen, auch nicht beim Bewegen des Kabels. Eine einzelne abstehende Litze genügt für einen Kurzschluss.

## 5. Am Schreibtisch testen (optional)

Ohne Auto zeigen die Displays Demo-Daten:

- Profil `demo` auf ein Display: Es spielt eine Testfahrt ab und funkt sie zusätzlich an ein zweites Display im Profil `receiver-power`.
- Oder das Gateway mit Profil `can-sim`: Es erzeugt die CAN-Frames einer Testfahrt selbst und schickt sie wie im Auto an beide Displays. **Nie so ins Auto**, dort Profil `can`.

## 6. Displays flashen

Jedes Display per USB-C an den PC (im Ordner `firmware`):

```
idf.py -B build-receiver-drive -p COM8 flash     # linkes Display "Fahrt"
idf.py -B build-receiver-power -p COM9 flash     # rechtes Display "Leistung"
```

Startet ein Board nicht in den Download-Modus: **BOOT** gedrückt halten, kurz Strom weg oder Reset, BOOT loslassen. Alle weiteren Updates gehen über Funk ohne USB, wenn `sdkconfig.local` beim Bauen ausgefüllt war ([update-unterwegs.md](update-unterwegs.md)).

## 7. Einbau im Auto

### Diagnosekabel und Gateway

1. Untere Verkleidung der **rechten A-Säule** (Beifahrerseite) lösen. **Nur den breiten Stecker (CAN) des Diagnosekabels anschließen.** Den kleinen weißen Stecker des Autos nicht trennen, das kleine Steckerpaar des Diagnosekabels bleibt frei und wird isoliert. Das Prozedere dazu findet man auf Youtube zu "Einbau des Enhance Commanders" (dort werden eventuell beide Stecker benutzt, hier nicht).
2. **Messen**, Auto wach, an der OBD-Buchse jeden Pin gegen Pin 4:

    - Pin 6, 14, 3, 11: um 2,5 V (CAN-H etwas darüber, CAN-L etwas darunter)
    - Pin 16: 0 V, weil der kleine Stecker nicht angeschlossen ist
3. Gateway mit dem OBD-Stecker an die Buchse. Es startet, sobald es über USB Strom hat (nächster Abschnitt).
4. Gateway hinter der Verkleidung festbinden, Antenne möglichst frei, nicht direkt an Metall.

### Strom zu Gateway und Displays

1. 12V→USB-Adapter in die Steckdose im vorderen Fach der Mittelkonsole.
2. USB-Kabel (3 m): Konsole → Beifahrerfußraum hinter der Seitenverkleidung → rechte A-Säule hoch bis zum Armaturenbrett (an vorhandene Kabel binden) → Fuge zwischen Armaturenbrett und Scheibe zur Mitte.
3. Splitter 1 an der A-Säule: ein Arm ans Gateway (USB-C), der andere an Splitter 2. Reicht er nicht bis dorthin, mit einer USB-C-Verlängerung. Splitter 2 hinter der Verkleidung, die zwei Arme bis in die Lüftung unter dem Halter.
4. Spannung prüfen, wenn alles läuft: am Gateway mindestens 4,75 V auf der 5-V-Schiene, sonst kürzeres oder dickeres Kabel.
5. An Kanten und Luftkanälen mit Gewebeband umwickeln, nicht in den Luftstrom der Düsen legen.

### Displays in den Halter

1. **Filz** unter das Dach über den Displays kleben (hält sie ohne Klappern), Luftweg für die Kühlung freilassen
2. **Filzgleiter** auf die runden Auflagen innen an den Blenden des Fußes (vier je Hälfte).
3. Jede Hälfte auf ihre Außenseite legen, Fuge oben. Den Winkelstecker des Flachkabels ins Display stecken, Display samt Kabel von der Fuge her in sein Fach schieben: Flachband in die Rinne, das starre Stück (Buchse und Splitter-Stecker) auf seinen Sattel.
4. Beide Hälften zusammendrücken, bis die Rastnasen einschnappen; vorn in der Blende greift ein Stift in sein Loch. Dann den Halter auf den Kopf legen und unten die zwei Spangen über die Zapfen-Paare schieben, mit dem geschlossenen Ende voraus: unter der Wiege hinter der Front von hinten nach vorn, hinten unter der Abdeckung von vorn nach hinten, bis das Ende am Zapfen anliegt.
5. Halter aufsetzen: die Lasche in den schmalen Schlitz vor der Lüftung, das Ende der Abdeckung in die Lüftung. Links „Fahrt“, rechts „Leistung“.

Zum Herausnehmen die Spangen abziehen und die Hälften auseinanderziehen.

## 8. Prüfen

- Auto wecken: Gateway und Displays starten, nach wenigen Sekunden kommen Daten.
- Losfahren: Geschwindigkeit, Blinker, Leistung.
- Auto einschlafen lassen: Displays und Gateway gehen aus (Steckdose stromlos).
- Lesbarkeit in der Sonne, Helligkeit nachts (folgt dem Bildschirm im Auto).
- Auf beiden Displays per Taste die Lieblingsseite wählen. Jedes Display merkt sie sich für jeden Fahrer ([anzeigen.md](anzeigen.md#jeder-fahrer-hat-seine-eigene-seite)).

## Fehlersuche

| Was | Woran es liegt |
| --- | --- |
| Displays zeigen nur das Auto, auch beim Fahren | Kein Funk vom Gateway: Antenne dran? Gateway hat Strom (USB)? Gateway und Displays mit derselben Firmware-Version gebaut (`PKT_VERSION`)? |
| Tempo da, aber kein Tempolimit der Kamera, kein Totwinkel | Chassis-CAN fehlt: OBD-Verlängerung mit nur 12 Adern dazwischen (Pin 3/11 nicht belegt)? An CAN A bei wachem Auto beide Litzen gleich (z. B. je 2,2 V) heißt kein Verkehr, in Ordnung ist etwa 2,7 V an High und 2,1 V an Low. Litzen an CAN A prüfen, T-2CAN ohne FD (MCP2515) hat keinen Treiber |
| Nichts kommt an | Vehicle- und Chassis-CAN vertauscht? Mitschnitt per USB: `tools\usb_capture.cmd --all -t 60` (Vehicle-CAN hat z. B. 0x3F5 und 0x528) |
| Fehlermeldungen im Auto | Sofort abstecken. Abschlusswiderstände RZ1/RZ2 noch drin? |
| Klimastörung, Lüfter oder Automatik spinnen | Kleines weißes Steckerpaar des Diagnosekabels eingebaut? Ausbauen und den Stecker des Autos wieder direkt zusammenstecken. Anderes Zubehör am CAN-Bus (z. B. S3XY Commander) ab- und wieder anstecken, auch das kann die Ursache sein |

Mehr zu Mitschnitt und Signalen: `software.md`, `can-signale.md`.

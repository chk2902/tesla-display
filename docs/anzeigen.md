# Was die Displays zeigen

Zwei Displays nebeneinander: **links „Fahrt“** (Geschwindigkeit, Tempolimit, Tempomat, Blinker, Totwinkel), **rechts „Leistung“** (Tempolimits, Tempomat, Leistung, Verbrauch, Temperaturen). Jedes hat mehrere Seiten, umgeschaltet wird mit den Tasten an der Gehäusekante. Antippen tut nichts, damit eine versehentliche Berührung nichts verstellt.

Welche Seite zu sehen ist, merkt sich jedes Display **für jeden Fahrer** ([siehe unten](#jeder-fahrer-hat-seine-eigene-seite)).

Die Bilder hier sind mit dem Anzeigecode der Firmware am PC gezeichnet, mit Beispielwerten.

## Links: „Fahrt“

Zwei Seiten, jede Taste wechselt.

### Seite 1: große Zahl

| Ohne Tempomat | Mit Tempomat | Mit Autosteer | Rückwärtsgang |
|:---:|:---:|:---:|:---:|
| <img src="bilder/anzeigen/links-1.png" width="190" alt="Links Seite 1: Tempolimit 100, Geschwindigkeit 96"> | <img src="bilder/anzeigen/links-1-tempomat.png" width="190" alt="Links Seite 1 mit Tempomat: Wunschgeschwindigkeit im blauen Kreis"> | <img src="bilder/anzeigen/links-1-autosteer.png" width="190" alt="Links Seite 1 mit Autosteer: blaue Striche neben dem Kreis"> | <img src="bilder/anzeigen/links-1-rueckwaerts.png" width="190" alt="Links Seite 1 im Rückwärtsgang: minus 6"> |

- **Geschwindigkeit** wie im Auto angezeigt, so groß wie möglich, im Rückwärtsgang mit Minus.
- **Oben links:** Tempolimit, wie es das Auto aus Kamera und Karte ermittelt. Unbegrenzt: grauer Ring mit Schrägstrichen.
- **Oben rechts:** Wunschgeschwindigkeit, solange der Tempomat an ist (weiß im blauen Kreis). Mit Autosteer steht links und rechts davon je ein blauer Strich.

### Seite 2: Skala

| Unter dem Tempolimit | Zu schnell | Mit Tempomat |
|:---:|:---:|:---:|
| <img src="bilder/anzeigen/links-2.png" width="230" alt="Links Seite 2: Skala mit gelbem Zeiger, rotes Tortenstück ab 100"> | <img src="bilder/anzeigen/links-2-zu-schnell.png" width="230" alt="Links Seite 2: 122 bei Limit 100, überschrittener Teil hellrot"> | <img src="bilder/anzeigen/links-2-tempomat.png" width="230" alt="Links Seite 2 mit Tempomat: Wunschgeschwindigkeit blau in der Mitte"> |

- Skala von 0 bis 180 km/h, gelber Zeiger, in der Mitte die Geschwindigkeit (im Rückwärtsgang mit Minus).
- **Rotes Tortenstück:** alles ab dem Tempolimit. Wer schneller fährt, sieht den überschrittenen Teil hellrot, der Zeiger wird hellorange.
- **Mit Tempomat** steht in der Mitte blau die Wunschgeschwindigkeit, ein kleines blaues Dreieck markiert sie auf der Skala. Die eigene Geschwindigkeit zeigt dann der Zeiger. Mit Autosteer stehen zwei Spurlinien neben der Zahl.

### Auf beiden Seiten

| Blinker und Totwinkel | Laden | Keine Daten |
|:---:|:---:|:---:|
| <img src="bilder/anzeigen/links-totwinkel.png" width="230" alt="Links: roter Leuchtstreifen, oranges Auto und Blinkerpfeil"> | <img src="bilder/anzeigen/links-laden.png" width="230" alt="Links beim Laden: Auto mit Akkustand 62 Prozent"> | <img src="bilder/anzeigen/links-keine-daten.png" width="230" alt="Links ohne Daten: Auto und Hinweis Kein Gateway"> |

- **Blinker:** grüner Pfeil im Takt der Lampe. Er liegt über den Schildern; in der dunklen Phase ist das Schild zu sehen.
- **Totwinkel**, für beide Fahrzeugseiten: roter Leuchtstreifen an der Seite, auf der das andere Auto fährt, dazu unten ein blinkendes oranges Auto. Bei der starken Warnung des Autos ist der Streifen orange und pulsiert.
- **In P** steht eine Sekunde lang das Bild des Autos, dann blendet die gewählte Seite ein, ohne Tempolimit und Tempomat.
- **Beim Laden:** Auto mit Akkustand in Prozent. Grüne Punkte laufen über beide Displays von der Ladesäule in den Akku, mit mehr Ladeleistung schneller.

## Rechts: „Leistung“

Drei Seiten: linke Taste = Seite 1, mittlere = Seite 2, rechte = Seite 3.

### Seite 1: Tempolimits und Tempomat

<img src="bilder/anzeigen/rechts-1-tempomat.png" width="230" alt="Rechts Seite 1: Tempolimit Kamera 100, Karte 120, Wunschgeschwindigkeit 100, Fahrzeug vorn">

- **Oben links:** Tempolimit aus Kamera und Karte, wie auf dem linken Display. **Oben rechts:** Tempolimit laut Karte.
- **Unten nur mit Tempomat:** links die Wunschgeschwindigkeit, rechts ein Symbol dafür, **worauf der Tempomat gerade regelt**: Fahrzeug vorn, Fahrzeug links oder rechts, einscherendes oder ausscherendes Fahrzeug, Kurve, Ampel, Stoppschild, Hindernis, Spurwechsel und andere. Warnt das Auto vor einer Kollision, steht dort das passende Symbol in Rot.
- In P ist die Seite leer.

### Seite 2: Leistung und Verbrauch

| Fahren | Starkes Beschleunigen | Rekuperation |
|:---:|:---:|:---:|
| <img src="bilder/anzeigen/rechts-2-antrieb.png" width="230" alt="Rechts Seite 2: 18 kW, 17,6 kWh pro 100 km"> | <img src="bilder/anzeigen/rechts-2-viel.png" width="230" alt="Rechts Seite 2: 96 kW, Ring ab 60 kW rot"> | <img src="bilder/anzeigen/rechts-2-reku.png" width="230" alt="Rechts Seite 2: minus 33 kW, Ring blau nach links"> |

- **Ring:** null ist oben. Antrieb läuft nach rechts, bis 60 kW grün, darüber rot. Rekuperation läuft nach links, blau.
- **Weiße Linien:** wie viel der Akku im Moment hergibt und aufnimmt. Bei kaltem Akku rückt die Linie für die Rekuperation nah an die Null.
- **Obere Zahl (Blitz):** Leistung des Akkus, Mittel über 3 Sekunden, in kW. Unter 10 kW mit Nachkommastelle, unter 1 kW in Watt. Minus heißt, der Akku lädt.
- **Untere Zahl (Straße):** Verbrauch in kWh/100 km, Mittel über 30 Sekunden. Unter 10 km/h steht dort „-“.

### Seite 3: Temperaturen

<img src="bilder/anzeigen/rechts-3.png" width="230" alt="Rechts Seite 3: Motor 62, Inverter 45, Akku minimal 21 und maximal 24 Grad">

Von oben: Motor, Inverter, kälteste und wärmste Stelle im Akku, in °C. Beim Laden stehen statt Motor und Inverter der Bordlader und das Kühlmittel am Akku.

### Auf allen Seiten

| Hände ans Lenkrad | Laden |
|:---:|:---:|
| <img src="bilder/anzeigen/rechts-haende.png" width="230" alt="Rechts: durchscheinende Hand über der Leistungsseite"> | <img src="bilder/anzeigen/rechts-laden.png" width="230" alt="Rechts beim Laden: Ladesäule mit 10,8 kW"> |

- **Hände ans Lenkrad:** Fordert das Auto dazu auf, pulsiert eine große Hand.
- **Beim Laden:** Ladesäule mit der Ladeleistung in kW, sobald der Akku mindestens 0,5 kW aufnimmt. Seite 3 mit den Temperaturen bleibt per Taste erreichbar.

## Jeder Fahrer hat seine eigene Seite

Beide Displays speichern die gewählte Seite **getrennt für jeden Fahrer**, auch über das Ausschalten hinweg. Wer einsteigt, sieht links und rechts wieder die Seiten, die er zuletzt gewählt hat. Einzurichten gibt es nichts.

- **Wer ist der Fahrer?** Der Schlüssel, mit dem das Auto freigegeben ist: das Handy oder die Schlüsselkarte. Das im Auto gewählte **Fahrerprofil** zählt nicht, das Auto sendet es nicht auf diesen Bussen. Zwei Personen mit demselben Handy oder derselben Karte sind also ein Fahrer, eine Person mit Handy und Karte sind zwei.
- **Speichern:** einfach die Taste drücken. Die Seite gilt ab dann für den gerade erkannten Schlüssel.
- **Umschalten** auf die Seite eines anderen Fahrers geschieht nur in **P**, während der Fahrt springt nichts um.
- **Neuer Schlüssel:** beginnt mit Seite 1. Bis nach dem Einsteigen ein Schlüssel erkannt ist, steht die zuletzt gezeigte Seite da.
- Gespeichert werden je Display bis zu **8 Schlüssel**; kommt ein neunter dazu, fällt der am längsten nicht benutzte heraus.
- **Datenschutz:** Vom Schlüssel bleibt nur eine Kurzkennung aus 16 Bit, kein Name und keine Telefonnummer. Sie bleibt im Display und geht nicht ins Internet.

Technik: `firmware/main/driver_page.c` (Speicher im Flash des Displays), CAN-Nachricht 0x2F9 in [can-signale.md](can-signale.md).

## Helligkeit

Die Helligkeit folgt dem Bildschirm im Auto und wird nachts mit ihm dunkler. Fehlt der Wert, richtet sie sich nach dem Sonnenstand, den das Auto sendet. Wird das Display zu heiß, dimmt es zuerst und schaltet sich dann ab ([hardware.md](hardware.md#temperaturwächter)).

## Hinweise und Meldungen

| Anzeige | Bedeutung |
|---|---|
| „Kein Gateway“ | Seit 10 Sekunden ist vom Gateway nichts zu hören: Es hat keinen Strom, hängt oder schläft schon |
| „Keine Daten vom Auto“ | Das Gateway läuft, aber auf beiden Bussen kommt nichts |
| „Gateway: andere Version“ | Gateway und Displays haben verschiedene Firmware-Stände, alle drei Boards aktualisieren |
| „Bitte AP am Pixel einschalten“ | steht unter den drei Hinweisen: Handy-Hotspot einschalten, dann melden die Boards den Grund an die ntfy-App. Der Text ist fest auf das Handy des Autors gemünzt (`hint_create()` in `firmware/main/ui.c`) |
| „Firmware-Update 42 %“, „Neustart ...“ | Dieses Display lädt gerade neue Firmware |
| „Gateway-Update ...“ | Das Gateway aktualisiert sich, so lange kommen keine Daten |
| „Update fehlgeschlagen“ | Die bisherige Firmware läuft weiter, es wird erneut versucht |

Wie Updates funktionieren: [update-unterwegs.md](update-unterwegs.md).

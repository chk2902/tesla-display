# Halter für die beiden Displays

`halter.scad` (OpenSCAD) beschreibt den Halter als zwei Halbschalen, in der Mitte zwischen den
Displays geteilt. `stl/halter_rechts.stl` und `stl/halter_links.stl` enthalten sie druckfertig,
jede auf ihrer Außenseite liegend. Alle Außenkanten sind gerundet (`rund`, `rund_d`), Löcher und
Öffnungen angefast (`fase`).

- **Wiege:** nimmt beide Displays nebeneinander auf; Dach mit flach gesenkten Fingerlöchern über
  den Tasten, Blende gegen Sonne und Spiegelung (ab der Display-Front um `blende_w` = 15° nach
  oben geknickt), darunter eine Luftführung mit zwei Lüftungsschlitzen in der Blende.
- **Fuß:** liegt auf der Ablage hinter dem Lenkrad, hakt mit einer Lasche in den schmalen
  Schlitz, trägt die Wiege, deckt die Kabel bis in die Lüftung ab. Vorn eine durchgehende
  senkrechte Front von der Unterkante der Wiege bis auf die Ablage.

`seitenansicht_1zu1.svg` (und als PDF `seitenansicht_1zu1.pdf`) zeigt Halter und Auto von rechts im Maßstab 1:1 (A4 quer) zum
Ausdrucken und Anhalten im Auto. Drucken mit „Tatsächliche Größe“ bzw. 100 %, die
Kontrollstrecke muss 100 mm messen.

## Einbaulage

Seitenansicht von rechts, links der Fahrer, rechts die Lüftung (Maße im
Millimeterraster abgenommen, Nullpunkt an der Fahrerseite des schmalen Schlitzes):

- Die Ablage (Holzleiste) fällt zum Fahrer hin gekrümmt ab, mit nicht gleichbleibendem Radius
  und ohne Knick: am Schlitz fast gerade, zum Fahrer hin immer stärker gekrümmt (`abl_s`,
  `abl_c`; 25 mm vor dem Schlitz 3,1 mm, vorn 16,1 mm tiefer). Die
  Bodenplatte bleibt gerade und liegt am Schlitz auf; die Blenden links und rechts folgen der
  Krümmung bis auf die Ablage.
- Das obere Ende der Schräge hinter dem Schlitz liegt 25 mm hinter dem Nullpunkt.
- Schmaler Schlitz: eine Lasche über die ganze Breite, `lasche_u` = 5 mm hinter dem Nullpunkt,
  `lasche_t` = 8 mm tief, schräg nach unten zur Lüftung hin, ohne Haken (dafür ist der Schlitz zu
  eng). Der Schlitz liegt nicht ganz quer
  zur Fahrzeugachse: rechts (vom Fahrer aus) sitzt die Lasche `lasche_schief` = 2 mm weiter
  hinten als links, das Ende der Bodenplatte folgt ihr; der übrige Fuß bleibt gerade.
- Dahinter eben, eine Stufe 8 mm hinauf, die obere Fläche (ca. 30 mm) bis zur Lüftung. Über der
  oberen Fläche steht die Kante des Armaturenbretts bei ca. 14 mm.
- Die Wiege steht `abstand` = 48 mm vor dem Schlitz, so weit zum Fahrer hin wie möglich, um
  `neigung` = 20° nach hinten geneigt. Unter ihr liegt die Bodenplatte eine Stufe tiefer
  (`wiege_tief` = 5 mm), so sitzt die Wiege niedriger. Die Platte reicht bis unter ihre
  Vorderkante; vorn schließt eine Blende quer über die ganze Breite bis auf die Ablage ab.

## Filzauflagen

Der Fuß soll nirgends direkt auf der Konsole liegen. Innen an den Blenden sitzen runde Auflagen
(`filz_d` = 10 mm, `filz_h` = 2 mm) für Filzgleiter, je Seite vier: zwei im gekrümmten Teil vor
dem Schlitz (`filz_abst` = 12 mm hinter der vorderen Blende und in der Mitte), eine auf der
Schräge zur Lüftung und eine ganz hinten im Lüftungsschlitz. Ihre Unterseite liegt wie die Blenden 0,3 mm über dem Auto. Darüber sind sie
massiv unterfüttert: ein Keil von der Scheibe bis an die Blende und dort hinauf bis an die
Bodenplatte bzw. die Decke der Abdeckung. Mit Filz hebt sich der ganze Fuß um die Filzdicke minus 0,3 mm; die Maße unten
berücksichtigen das nicht.

## Halbschalen, Displays einsetzen und herausnehmen

Der Halter ist bei `xc` geteilt, genau zwischen den beiden Displays. Zum Einsetzen liegt jede
Hälfte auf ihrer Außenseite, die Fuge oben. Den Winkelstecker ins Display stecken, das Display
samt Kabel von der Fuge her in sein Fach schieben, dabei das Flachband in Rinne und Kammer und das
starre Stück auf seinen Sattel legen, die runden Kabel hinten unter die Abdeckung. Dann die zweite
Hälfte genauso bestücken und beide zusammendrücken, bis die Rastnasen einschnappen; vorn greift
der Stift in der Luftführung in sein Loch. Zuletzt unten die zwei Spangen über die Zapfen
schieben. Zum Herausnehmen die Spangen abziehen und die Hälften wieder auseinanderziehen.

Damit das seitlich geht, sind Steckeraussparung (hintere Auflage, Unterkante der Rückwand) und
Kabelrinne von der Mitte des einen Steckers bis zur Mitte des anderen durchgehend offen (`st_x`),
die beiden Kabelkammern sind ein Raum, und die innere Leiste der Sättel ist
nur `spur_innen` = 1 mm hoch: das starre Stück vorn etwas anheben (rund 2° schräg), über die
Leiste schieben und absenken. Geprüft am Modell: Display, Stecker, Flachband und starres Stück
kommen beim seitlichen Einschieben nirgends an.

Unten vor der Display-Front sitzt je Display eine Nase (`rast`, 1 mm) vor dem Gehäuserand, von
vorn nicht zu sehen; sie hält das Display nach vorn. Über den Displays bleiben 2 mm Luft (`filz`):
dort unter das Dach Filz kleben, er hält die Displays ohne Klappern.

**Verbindung der Hälften:** drei Rastarme an der rechten Hälfte (`rast_*`), A oben im
Kabelgehäuse über dem Kabelweg, B unter der Wiege vorn hinter der Front, C hinten auf der
Bodenplatte über der Lasche (zwischen den Sätteln, unter dem Weg der starren Stücke). A und B
sitzen auf einem Steg, der von der Außenwand bis an die Fuge reicht, C auf einem Block an der
Fuge. Jeder Arm greift `rast_l` = 12 mm in eine Tasche
der linken Hälfte; die Nase (0,6 mm, Flanken 45°) schnappt in eine Mulde. Die Flanke der Mulde
liegt genau auf der Flanke der Nase, die Rastung hat also kein Spiel in Fugenrichtung und zieht
die Hälften zusammen. Die Arme stehen beim
Druck senkrecht und federn nur 0,45 mm, damit sie nicht an den Schichten brechen; an der Wurzel
laufen sie ringsum unter 45° auf die Fugenfläche aus (`rast_fuss` = 0,5 mm, liegt in der
Einführfase der Tasche). Die
45°-Flanken machen die Rastung lösbar. Auf der Decke der Abdeckung und auf dem Dach
der Wiege überlappen sich die Hälften (`lap_b` = 6 mm Stufenfalz, je zur Hälfte dick, rechts
unten, links oben), damit man oben nicht in einen Spalt sieht. An der Abdeckung endet er
`lap_ende` = 15 mm vor dem Ende, am Dach am Knick der Sonnenblende. Im Falz sitzen kurze
Rastrippen (`lap_rippe_h` = 0,25 mm, Flanken 45°): eine Rippe auf der unteren Lage, eine Rille in
der oberen; beim Zusammenschieben federn die Lagen kurz auf. Drei an der Abdeckung, zwei am Dach.
Die Zungen haben innen an der Spitze eine Einführschräge (`lap_fase` = 0,3 mm) und enden
`lap_spalt` = 0,2 mm vor der Stufe der anderen Hälfte, damit die Fuge schließt, bevor eine Zunge
anstößt.

Die Fuge liegt `fuge_x` = 0,1 mm neben der Mitte. Damit sind Fugenflächen, Falzstufen und
Zungenspitzen beim Druck mit 0,2 mm Schichten volle Schichthöhen (48,8 mm rechts, 48,6 mm links).
Genau in der Mitte (48,7 mm) rundet der Slicer die rechte Hälfte auf und die linke ab, und die
obere Zunge hat keine Luft. Bei anderer Schichthöhe `fuge_x` anpassen.

Ganz oben in der Rückwand, auf Höhe des Filzspalts über den Displays, sitzt je Display ein
waagerechter Lüftungsschlitz (36 × 2 mm, runde Enden, `schlitz_*`), um `schlitz_x` = 2 mm zur
Außenseite versetzt, damit sein Trichter neben dem Falz in der Fuge bleibt. Außen weitet er sich
trichterförmig mit einer Rundung (`schlitz_r` = 3 mm, nach oben zum Dach nur 1 mm), damit die
Luft weniger Widerstand hat.
Darüber kann die Wärme abziehen, die die Sonne unter das Dach bringt; tiefer liegen die ESPs
hinten an der Rückwand an.

**Luftführung vorn** (`lf_*`, seit 30.12.2026): Durch die Tasterlöcher fällt Licht auf die Tasten,
und die hellen Tasten waren im Spalt über den Displays zu sehen. Unter der Blende steht deshalb eine
2 mm dicke Wand über die ganze Breite, von Seitenwange zu Seitenwange, `lf_abst` = 12,2 mm vor der
Display-Front; ihre Unterkante liegt auf Höhe der Display-Oberkante (`lf_unten` = 0). Der Blick
vom Fahrer trifft auf sie statt in den Spalt. Davor sitzt in der Blende je Display ein Schlitz wie
hinten (36 × 2 mm, Mitte `lf_schlitz` = 10 mm vor der Display-Front, oben angefast): Die warme
Luft aus dem Filzspalt zieht unter der Blende nach vorn und dort nach oben ab. Beim Druck steht die
Wand senkrecht, Stützen braucht sie nicht.

**Stift an der Fuge:** Der Falz am Dach endet am Knick der Blende und hält nur in eine Richtung;
beim ersten Druck saß die rechte Hälfte vorn an der Blende etwa 1 mm tiefer. An der Fuge ist die
Luftführung deshalb auf 8 × 5,2 mm verdickt (`stift_block`), dort steckt ein Stift Ø 2,5 × 3 mm
der rechten Hälfte in einem Loch Ø 2,8 mm der linken (`stift_*`, Spitze und Lochrand angefast).
Er hält die Blenden nach oben und unten fluchtend.

**Zapfen und Spange** (`haken_*`, `spange.scad`): an zwei Stellen unten je zwei Zapfen links und
rechts der Fuge, unter der abgesenkten Platte der Wiege hinter der Front (`haken_u` = 3,5) und
hinten unter der Decke der Abdeckung (115). Die Zapfen sind 3 mm breit, 4 mm tief und 4 mm lang,
die Außenseiten liegen `haken_abst` = 24 mm auseinander. Außen läuft ein Keil unter 45° von der
Platte bis 2,8 mm tief, am Ende sitzt ein Querriegel 8 × 1,2 mm (zur Außenseite hin unter 45°
angeschrägt); so drucken sie ohne Stützen, denn beim Druck zeigt die Außenseite nach unten.

Über jedes Zapfen-Paar kommt eine gedruckte Spange (`spange.scad`, `stl/spange_varianten.stl`),
2,2 mm dick, 33 × 7 mm. Sie liegt zwischen Platte und Querriegel (0,6 mm Luft zur Platte, hinten
fällt die Decke ab) und umfasst beide Zapfen mit je einem Schlitz. Dessen Außenwand ist unter 45°
angeschrägt und liegt flächig am Keil; ziehen die Hälften auseinander, drückt der Keil die Spange
auf die Flügel des Querriegels. Das geschlossene Ende (3 mm) liegt in der Endlage 2,5 mm auf den
Flügeln. Die Mitte ist eine Feder, zwei Bügel um ein Langloch: die Spange ist um `vorspannung`
kürzer als der Abstand der Keile, wird beim Aufschieben gedehnt (Einführschrägen an der
Schlitzöffnung) und zieht die Hälften zusammen; das gleicht Druckmaße aus und klappert nicht.
Der Probesatz enthält drei Spangen mit 0,2 / 0,4 / 0,6 mm (1, 2, 3 Kerben an der Außenkante); die
nehmen, die sich mit Druck aufschieben lässt und fest sitzt.

Einsetzen mit dem Halter auf dem Kopf: die Spange mit dem geschlossenen Ende voraus neben das
Zapfen-Paar an die Platte legen und 4 mm über die Zapfen schieben, bis das Ende am Zapfen
anliegt; hinten von vorn nach hinten, vorn von hinten nach vorn. Bei den ersten Drucken mit
drei Zapfen-Paaren (zusätzlich u = 100) bleibt das mittlere frei; die Spange wird zwischen den
Paaren 100 und 115 angesetzt (7 mm Lücke zwischen den Riegeln). Erst waren O-Ringe über die
Zapfen gedacht; sie halten dort nicht.

## Wiege und Fuß

Die Wiege sitzt fest auf dem Fuß: außen auf zwei Keilen, hinten am Kabelgehäuse (`pad_h` =
36 mm hoch an der Rückwand), vorn auf der Front. Die Teile
überlappen sich um 0,5 mm und verschmelzen beim Slicen.

Die Front (`front2d()`) ist eine einzige senkrechte Fläche über die ganze Breite: Sie beginnt an
der Unterkante der Wiegenfront (dort der Knick zur geneigten Wiege) und reicht bis auf die
Ablage. Bodenplatte, Keile und seitliche Blenden enden bündig dahinter; die Vorderkante des Fußes
folgt damit der Wiege (`neigung`, `abstand`).

## Kabel

Die USB-Winkelstecker stehen unten aus den Displays und liegen in der `schiene_h` = 7 mm hohen
Auflage der Wiege; die
Front verdeckt sie. Die Flachkabel laufen durch die Aussparung
in der Rückwand in das Gehäuse hinter der Wiege. Von dort führt die Abdeckung über den Schlitz und die Stufe bis in die Lüftung:
oben geschlossen, an den Seiten Blenden bis aufs Auto, bis hinten so breit wie die Wiege
(gerade, nicht zulaufend: schräge Blenden werden beim Drucken auf der Seite fasrig), unten und
am Ende offen. Über dem Schlitz ist darunter Platz für die Verbindung
zwischen Flachkabel und USB-Kabel, über der oberen Fläche `ab_kanal` = 8,5 mm.
Vorn schließt die Decke bei `ab_vorn_h` = 19 mm an das Kabelgehäuse an. Sie ist eine Kurve
(Parabel) ohne Knick; `ab_runter` = 1 mm senkt sie zum Ende hin ab. Das Ende steckt
`ab_einsteck` = 6 mm in den Lüftungsschlitz.

Hinter der Steckeraussparung der Wiege läuft eine Rinne (`kk_fenster`, `kk_rampe`) auf der
tiefen Ebene durch die Stufe und steigt mit einer Rampe auf die Bodenplatte. Darin liegt das
5 cm lange Flachbandkabel vom Display; es endet in der Kabelkammer knapp 20 mm vor dem
Schlitz. Dort sitzt ein starres Stück (Buchse am Flachband und Stecker des Splitters,
60 × 12 × 6 mm). Es liegt gerade hinter seinem Display waagerecht in einer Spur: vorn auf
einem Sattel am hinteren Ende der Bodenplatte (Boden auf Höhe der Stufe, `spur_b` = 13,5 mm
breit, Leisten außen `spur_h` = 2 mm, innen `spur_innen` = 1 mm hoch, alle Flanken 45°), hinten auf der Kante der Stufe. Es endet
etwa 40 mm hinter dem Schlitz, gut 10 mm vor der Lüftung; darüber bleiben dort 0,5 bis 1 mm bis
zur Decke. Schräg (vorn auf der Platte, hinten auf der Stufe) stieße es an die Decke, daher der
Sattel. Dahinter laufen die beiden runden Kabel geradeaus unter der offenen Abdeckung in die
Lüftung, die tief genug dafür ist.

Reihenfolge: Displays samt Kabel in die Hälften (siehe oben), Hälften zusammenklipsen, Halter
aufsetzen: Lasche in den schmalen Schlitz, Ende der Abdeckung in die Lüftung.

## Drucken

Jede Hälfte liegt auf ihrer Außenseite, die Fuge oben; beide passen nebeneinander auf eine
Platte (`teil="beide"`). Display-Fach, Kabelkammer und Abdeckung sind nach oben offen, Stützen
im Inneren entfallen. Mit ElegooSlicer, eigenem ASA-Profil und matten Flächen: je Hälfte rund 2 h 48 min einschließlich 10 min Vorheizen und 20 min Nachlauf
und 50 g, Stützen nur 2 % (kleine Bäume außen unter dem oberen Rand der Tasterlöcher). Die Flachsenkung um die Tasterlöcher hat dafür einen
45°-Rand. Die Rastarme der rechten Hälfte stehen oben senkrecht, die Taschen der
linken sind von oben offen. An den Außenseiten (Bettseite) sind die Kanten unten über die ganze
Länge, hinten und oben bis zur Wiege nicht gerundet (`bett_kante()`): sonst ist die erste Schicht
kleiner als das Teil, und die Rundung biegt sich als dünne Lippe hoch. ASA mit Rand (Brim) „Nur außen“, 8 bis 10 mm, Bauteillüfter
höchstens 25 %, Überhang-Lüfter 35 %, Kammer vorheizen.

**Matte Flächen:** Die Oberseiten (Dach, Sonnenblende, Kabelgehäuse, Abdeckung) und die Front
bekommen im Slicer „Fuzzy Skin“; sie stehen beim Druck senkrecht, die Struktur entsteht also in
den Außenwänden. `tools/matt3mf.py` baut dafür je Hälfte ein Slicer-Projekt, in dem genau diese
Flächen markiert sind (wie mit dem Malwerkzeug „Fuzzy Skin“); Fugenflächen, Falz, Rastarme,
Fingermulden und alle Innenflächen bleiben glatt:

    py -I tools/matt3mf.py <vorlage.3mf> stl/halter_rechts.stl stl/halter_rechts_matt.3mf rechts --filament <profil.json>
    py -I tools/matt3mf.py <vorlage.3mf> stl/halter_links.stl stl/halter_links_matt.3mf links --filament <profil.json>

Die Vorlage ist ein beliebiges im ElegooSlicer gespeichertes Projekt mit einem Objekt; von ihr
kommen Drucker und Druckeinstellungen (Rand, Stützen, Schichthöhe). `--filament` trägt ein eigenes
Filamentprofil samt den Profilen, von denen es erbt, in den ersten Filamentplatz ein, hier
`%APPDATA%\ElegooSlicer\user\default\filament\Elegoo ASA @ECC2 - ASA.json` (Bett 110 °C in der
ersten Schicht, danach 105 °C, Lüfter höchstens 35 %). Ohne
`--filament` bleibt das Filament der Vorlage. Das Skript setzt den Fuzzy-Skin-Modus auf
„none“: Das ist der Modus, in dem nur gemalte Flächen wirken (mit „disabled_fuzzy“ wirkt auch
Gemaltes nicht). Stärke und Punktabstand stehen im Projekt (`fuzzy_skin_thickness` 0,2 mm,
`fuzzy_skin_point_distance` 0,3 mm). Die `*_matt.3mf` in `stl/` enthalten die
Druckereinstellungen der Vorlage. Nach Änderungen an Neigung, Abstand oder Abdeckung die Maße
oben im Skript nachziehen.

Start- und End-G-Code kommen aus dem Druckerprofil der Vorlage. Die Fassung in `slicer/cc2_start.gcode`
und `slicer/cc2_end.gcode` ergänzt das Profil des Centauri Carbon 2 nur bei ASA und ABS: 10 min
Vorheizen nach dem Aufheizen des Betts und vor dem Vermessen, am Ende 10 min Abkühlen bei
geschlossener Haube und 10 min Gehäuselüfter (`M106 P3`) durch den Aktivkohlefilter. Das Vorheizen
gehört deshalb nicht zusätzlich ins Filamentprofil.

Beide Hälften passen zusammen auf die Platte (256 × 256 mm). `tools/platte3mf.py` legt die beiden
`*_matt.3mf` nebeneinander in ein Projekt und übernimmt die Einstellungen der rechten Datei. Die
Teile stehen 25 mm auseinander, der Rand ist 10 mm breit und „Nur außen“:

    py -I tools/platte3mf.py stl/halter_rechts_matt.3mf stl/halter_links_matt.3mf stl/halter_beide_matt.3mf

Das dauert 5 h 1 min statt zweimal 2 h 48 min und braucht 98 g, weil
Vorheizen und Aufheizen der Platte nur einmal anfallen. Löst sich aber ein Teil, ist meist auch
das andere verloren.

## Ausprobieren

Die Werte unter „Einbau“ und „Abdeckung bis zur Lüftung“ oben in `halter.scad` ändern und beide
Hälften neu drucken: `neigung`, `abstand`, `lasche_u`, `lasche_t`, `lasche_w`, `lasche_schief`, `ab_kanal`, `ab_einsteck`.
Das Profil des Autos steht in `auto`, `kante` und `ablage_v()`.

Probestück `stl/kontur_probe.stl` (`teil="kontur"`): nur der seitliche Umriss des Fußes als
flacher Rahmen (`kontur_b` = 5 mm breit, `kontur_d` = 2,4 mm dick), ohne die Schräge der
Abdeckung nach innen. Damit lässt sich die Passung auf der Ablage, im Schlitz, an der Stufe und
in der Lüftung mit wenig Material prüfen. Die Filzgleiter fehlen darin; sie heben den Fuß um
ihre Dicke an.

Rasten: `rast` (Höhe der Nase unten) und `filz` (Luft oben) für die Displays; `rast_h`,
`rast_luft` für die Verbindung der Hälften (halten sie zu locker, `rast_h` erhöhen).

Die Maße der Displays stammen aus der Waveshare-Maßzeichnung (46 × 46 × 22,5 mm, Ecken R5,8).
Die echten Displays sind aber etwas breiter: Mit genau 46 mm blieb an der Trennfuge ein
Spalt offen. Deshalb ist jede Hälfte innen um `breiter` = 0,25 mm breiter, der ganze Halter
also um 0,5 mm. Die Luft ringsum steht in `clr`. Fremde Modelle,
an denen Maße abgenommen wurden, liegen nur lokal in `vorlagen/` (nicht im Repo).

Ausgabe von Hand:

```
openscad -D 'teil="rechts"' -o stl/halter_rechts.stl halter.scad
openscad -D 'teil="links"' -o stl/halter_links.stl halter.scad
openscad -D 'teil="kontur"' -o stl/kontur_probe.stl halter.scad
openscad -D 'teil="varianten"' -o stl/spange_varianten.stl spange.scad
```

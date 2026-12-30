# Haken für das Gummiband

Kleine Haken, die außen auf die beiden Halbschalen des Halters geklebt werden. Ein Gummiband
über je einen Haken links und rechts zieht die Hälften zusätzlich zu den Rastnasen zusammen.

![Skizze](skizze.png)

| Datei | Inhalt |
|---|---|
| `haken.scad` | OpenSCAD-Modell, alle Maße oben als Variablen |
| `haken_4x.stl` | vier Haken auf der Seite liegend, stützfrei druckbar |
| `haken_1x.stl` | ein Haken |

Maße: Auflage 20 × 5 × 1,5 mm, Gesamthöhe 4 mm, Spalt für den Gummi 1 mm, an der Armspitze
eine Nase von 0,5 mm, die den Gummi hält.

## Drucken

Material wie der Halter (ASA, schwarz matt). Die Haken liegen auf der Seite, so laufen die
Schichten quer zur Zugrichtung und der Arm bricht nicht ab. Keine Stützen nötig.

## Ankleben

- Je Seite zwei Haken: einer **ganz hinten** am Kabelgehäuse, einer **an der Schräge ganz
  vorne**. Auf beiden Hälften an derselben Stelle, damit das Gummiband gerade über die Fuge
  läuft.
- Das Gummiband zieht zur Armspitze hin (siehe Skizze), die Armspitze zeigt also zur Fuge.
- Kleben mit **2-Komponenten-Kleber** (Epoxid). Die Klebeflächen vorher anschleifen und
  entfetten. ASA lässt sich auch mit Aceton oder ABS-Kleber verkleben.
- Den Kleber vollständig aushärten lassen, bevor das Gummiband drauf kommt.

Neu erzeugen:

```
openscad -o haken_4x.stl haken.scad
openscad -D anzahl=1 -o haken_1x.stl haken.scad
```

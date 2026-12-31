// Halter für zwei Waveshare ESP32-S3-Touch-AMOLED-2.16 nebeneinander, Model 3, auf der Ablage
// hinter dem Lenkrad, eingehakt in den schmalen Schlitz, Kabelabdeckung bis in die Lüftung
//
// Iteration 5 (14.12.2026): zwei Halbschalen, in der Mitte zwischen den Displays geteilt und
// zusammengeklipst. Jede Hälfte wird auf ihrer Außenseite liegend gedruckt (fast ohne Stützen);
// das Display wird samt angestecktem Kabel von der Fuge her seitlich eingeschoben.
// (Iteration 4, ein Stück: Display mit Kabel ließ sich nicht einsetzen, Stützen im Inneren.)
//   Wiege  - nimmt beide Displays auf; eine Nase unten vor der Front hält sie nach vorn, oben
//            2 mm Platz für Filz.
//            Dach mit Fingerlöchern (flach gesenkt) über den Tasten, Blende nach vorn gegen
//            Sonne/Spiegelung, darunter eine Luftführung (verdeckt die Tasten, Schlitze in der
//            Blende) mit einem Stift an der Fuge. Unten zwei Zapfen-Paare für eine Spange (spange.scad, 31.12.).
//   Fuß    - liegt auf der Ablage, hakt mit einer Lasche in den schmalen Schlitz. Zwei Keile
//            außen und das Kabelgehäuse dahinter tragen die Wiege, eine Abdeckung bis in die
//            Lüftung verdeckt die Kabel. Vorn eine durchgehende senkrechte Front von der Wiege
//            bis auf die Ablage.
//
// Maße der Displays: Waveshare-Maßzeichnung (46 x 46 x 22,5 mm, Ecken R5,8, Tasten oben
// 3 x Ø5,3 im Abstand 10 mm, 9,6 mm hinter der Front; USB-C unten mittig 8,6 mm hinter der
// Front). Nachmessen, sobald die Displays da sind.
//
// Achsen: x quer (vom Fahrer aus gesehen nach links), y zum Fahrer, z nach oben.
// Ausgabe: openscad -D 'teil="rechts"' -o stl/halter_rechts.stl halter.scad
//          (teil: alles = Ansicht mit Displays und Auto; rechts, links = je eine Hälfte
//          druckfertig, beide = beide auf einer Platte; kontur = Probestück)

teil = "alles";
kontur_d = 2.4;   // Probestück "kontur": Dicke
kontur_b = 5;     // Probestück "kontur": Breite des Rahmens
zeige_ablage = true;  // Ablage als Umriss in der Gesamtansicht

/* [Einbau, zum Ausprobieren] */
neigung     = 20;   // Display nach oben geneigt, Grad (0 = senkrecht zum Fahrer)
abstand     = 48;   // hintere Unterkante der Wiege so weit vor dem schmalen Schlitz, mm
wiege_luft  = 0.5;  // ... und so hoch über der Bodenplatte
wiege_tief  = 5;    // Bodenplatte unter der Wiege so viel tiefer (Stufe hinter der Wiege)
// Lasche in den schmalen Schlitz, über die ganze Breite, schräg nach unten zur Lüftung hin
lasche_u    = 5;    // Oberkante fahrerseitig so weit hinter dem Schlitz-Nullpunkt
lasche_t    = 8;    // so tief
lasche_d    = 3.3;  // so dick
lasche_w    = 21.4; // so schräg (Grad gegen die Senkrechte, unten zur Lüftung hin)
lasche_schief = 2;  // der Schlitz liegt nicht ganz quer: rechts (vom Fahrer aus) sitzt die Lasche
                    // so viel weiter hinten, links wie oben; das Ende der Bodenplatte folgt ihr
fuss_dicke  = 4;    // Bodenplatte auf der Ablage
rippe       = 4;    // Seitenwände des Kabelgehäuses
keil_b      = 6;    // Keil unter der Wiege, nur außen so breit
deckel      = 2;    // Wandstärke des Kabelgehäuses

/* [Abdeckung bis zur Lüftung] */
ab_dicke    = 1.6;  // Decke und seitliche Blenden
ab_kanal    = 8.5;  // lichte Höhe über der oberen Fläche (starres Kabelstück 6 mm dick)
ab_vorn_h   = 19;   // Oberkante der Decke vorn, wo sie an das Kabelgehäuse anschließt
ab_runter   = 1;    // Decke als Kurve statt mit Knick; hinten so viel tiefer als die frühere Gerade
// Kabel: je Display 5 cm Flachband, an dessen Ende ein starres Stück (Buchse + Stecker des
// Splitters, 60 x 12 x 6 mm). Es liegt gerade hinter dem Display waagerecht in einer Spur: vorn
// auf einem Sattel am hinteren Ende der Bodenplatte, hinten auf der Kante der Stufe. Dahinter laufen
// die runden Kabel geradeaus unter der offenen Abdeckung in die Lüftung.
spur_b      = 13.5; // lichte Breite der Spur unten (12 mm + Luft), nach oben unter 45° weiter
spur_h      = 2;    // Leisten so hoch über dem Boden der Spur (außen)
spur_innen  = 1;    // innen (zur Fuge hin) nur so hoch: das Stück wird seitlich über sie gehoben
spur_w      = 1.6;  // ... oben so breit; außen fallen sie unter 45° bis auf die Platte
spur_u      = 61;   // Sattel beginnt hier (hinter dem Mittelsteg) und reicht bis ans Ende der Platte
kk_fenster  = 8;    // Kabelrinne hinter der Wiege: so weit flach hinter die Stufe, dann die Rampe
kk_rampe    = 7;    // Länge der Rampe hinauf auf die Bodenplatte
ab_einsteck = 6;    // so weit steckt die Abdeckung gerade in den Lüftungsschlitz; das Ende ist
                    // offen, dort gehen die Kabel hinein

/* [Kanten] */
rund   = 1;     // Außenkanten abgerundet
rund_d = 0.8;   // ... an dünnen Teilen (Dach, Wangen, Laschen)
fase   = 0.6;   // Fase an Löchern und Öffnungen

/* [Blende] */
blende      = 25;   // Dach steht so weit vor der Display-Front
blende_w    = 15;   // ... und knickt dort um so viel Grad nach oben

/* [Filzauflagen am Fuß] */
filz_d      = 10;   // runde Auflagen innen an den Seitenblenden, für Filzgleiter
filz_h      = 2;    // so dick; darüber bis an Platte bzw. Decke massiv unterfüttert
filz_abst   = 12;   // vordere Auflage: Mitte so weit hinter der vorderen Blende
wange_unten = 15;   // Seitenwangen enden vorn so weit unter dem Dach

/* [Display] */
D   = 46;     // Breite = Höhe
DT  = 22.5;   // Tiefe
DR  = 5.8;    // Eckenradius
clr = 0.3;    // Luft ringsum
breiter = 0.25; // jede Hälfte innen so viel breiter: die Displays sind etwas breiter als 46 mm (31.12.)
btn_y  = 9.6; // Tasten hinter der Front
usb_y  = 8.6; // USB-C hinter der Front
rst_x  = 41.3;// Reset-Loch unten, von links in der Frontansicht (aus der Zeichnung abgegriffen)
rst_y  = 3.1; // ... von hinten

/* [Wiege] */
wand  = 2.4;
rw    = 5;    // Rückwand
schiene_h = 7;// Auflage unten: Platz für den Winkelstecker (steht bis 7 mm unter dem Display vor)
fr    = 2.5;  // Wände und Dach stehen so weit vor der Display-Front (Platz für die Rastnase)
dach  = 2.5;
senk_d = 11;  // Flachsenkung um die Tasterlöcher (unten; Rand 45°, sonst beim Druck auf der Seite Stützen)
senk_t = 1;
// Lüftungsschlitze waagerecht ganz oben in der Rückwand, auf Höhe des Filzspalts über den
// Displays (die ESPs liegen hinten an der Rückwand an), gegen Wärmestau unter dem Dach
schlitz_b = 2;   // Höhe, Enden rund
schlitz_l = 36;  // Länge
schlitz_a = 0;   // Abstand der Mitten (bei mehreren)
schlitz_n = 1;   // Anzahl je Display
schlitz_x = 2;   // so weit aus der Mitte des Displays nach außen versetzt: der Trichter bleibt
                 // damit neben dem Falz in der Fuge (sonst dort eine hauchdünne Kante)
schlitz_r = 3;   // außen trichterförmig ausgerundet: Radius, so tief in die Rückwand; nach oben
                 // (zum Dach) nur ein Drittel davon, nach unten und zur Seite voll

/* [Rasten] */
// Eine Nase unten innen vor der Display-Front (Rand Glas-Gehäusekante: 1,35 mm). Über dem
// Display bleibt Platz für Filz. Das Display wird seitlich eingeschoben, nicht über die Nase.
rast   = 1;    // Höhe der Nase
nase_b = 24;   // Breite der Nase je Display
filz   = 2;    // Luft über dem Display für Filz (2 mm)
stecker_b = 15; // Platz für den gewinkelten USB-C-Stecker
hint_s = 7.5; // hintere Auflage, Tiefe (vor dem Stecker)
vord_s = 2.5; // vordere Auflage

/* [Halbschalen] */
// Der Halter ist in der Mitte zwischen den Displays (x = xf) geteilt. Jede Hälfte wird auf ihrer
// Außenseite liegend gedruckt (alles nach oben offen, ohne Stützen im Inneren); das Display wird
// samt Kabel von der Trennfuge her seitlich eingeschoben, dann werden die Hälften zusammengeklipst.
lap_b    = 6;     // Überlappung der Decke (Stufenfalz), so breit, ...
lap_ende = 15;    // ... endet so weit vor dem Ende der Abdeckung
lap_luft = 0.1;   // Luft im Falz zwischen den Lagen
lap_spalt = 0.2;  // Luft vor den Zungenspitzen (eine Schicht: sonst stößt die Zunge an, bevor
                  // die Fuge schließt)
lap_fase = 0.3;   // Einführschräge innen an den Zungenspitzen
// Die Fuge liegt so viel neben der Mitte: damit sind Fugenflächen, Falzstufen und Zungenspitzen
// beim Druck (Hälfte auf der Außenseite, 0,2 mm Schichten) volle Schichthöhen. In der Mitte
// (48,7 mm) rundete der Slicer die eine Hälfte auf, die andere ab.
fuge_x   = 0.1;
// Rastrippen im Falz: auf der unteren Lage der rechten Hälfte eine Rippe längs der Fuge (Flanken
// 45°), in der oberen Lage der linken eine Rille; beim Zusammenschieben federn die Lagen kurz auf
lap_rippe_h = 0.25;
lap_rippen  = [[78, 86], [92, 100], [104, 112]];   // Abdeckung: von u bis u
dach_rippen = [[1, 9], [14, 22]];                  // Dach (Wiegen-y), Falz bis zum Knick der Blende
// Rastnasen: an der rechten Hälfte ein Rastarm, der über die Fuge in eine Tasche der linken greift;
// am Ende eine Rastnase, die in eine Mulde der Tasche schnappt (45°-Flanken: lösbar, druckbar)
rast_l   = 12;    // Arm so lang (über die Fuge hinaus)
rast_b   = 5;     // ... so breit
rast_t   = 1.4;   // ... so dick
rast_h   = 0.6;   // Nase so hoch
rast_f   = 1;     // ... oben flach so lang
rast_luft = 0.15; // Luft in der Tasche
rast_fuss = 0.5;  // Arm an der Wurzel ringsum so viel verstärkt (45°); er steht beim Druck aufrecht
// Lage der Rastarme (Welt-(u, v) der Armwurzel, Arm quer in u, federt in v): A oben im
// Kabelgehäuse über dem Kabelweg, B unter der Wiege vorn hinter der Front, C hinten auf der
// Bodenplatte über der Lasche, zwischen den Sätteln und unter dem Weg der starren Stücke
rast_pos = [[40, 22.5], [2, 1], [75.5, 4.6]];
rast_c   = [71.5, 79.2, 7.8, 7.5];   // Block für C: u von, bis, Oberkante v, so breit je Hälfte

/* [Luftführung vorn] */
// Unter der Blende eine Wand über die ganze Breite (Wange zu Wange): sie verdeckt den Spalt über
// den Displays, in dem die Tasten im Licht der Tasterlöcher hell erscheinen. Die warme Luft aus dem
// Filzspalt zieht unter der Blende nach vorn und vor der Wand durch je einen Schlitz nach oben ab.
lf_schlitz = 10;    // Schlitz in der Blende (Größe wie hinten): Mitte so weit vor der Display-Front
lf_abst    = 12.2;  // Luftführung: Rückseite so weit vor der Display-Front
lf_d       = 2;     // ... so dick
lf_unten   = 0;     // ... Unterkante so weit über der Oberkante der Displays
// An der Fuge ist die Luftführung verdickt: dort ein Stift an der rechten Hälfte und ein Loch in der
// linken; er richtet die beiden Blenden nach oben und unten aus
stift_d     = 2.5;
stift_l     = 3;
stift_luft  = 0.15;
stift_block = [8, 5.2];   // Verdickung: so breit (quer) und so dick

/* [Zapfen für die Spange] */
// Je Stelle zwei Zapfen links und rechts der Fuge, außen an der Wurzel ein 45°-Keil, am Ende ein
// Querriegel. Eine gedruckte Spange (spange.scad) liegt zwischen Platte und Riegel, umfasst beide
// Zapfen und liegt mit angeschrägten Schlitzwänden an den Keilen: sie hält die Hälften zusammen.
// Maße hier ändern heißt spange.scad nachziehen.
haken_abst = 24;              // Außenseiten der Zapfen so weit auseinander
haken_b    = 3;               // Zapfen: so breit (in Schieberichtung der Spange)
haken_t    = 4;               // ... so tief (quer zur Fuge)
haken_l    = 4;               // ... so lang (unter die Platte)
riegel     = [8, 1.2];        // Querriegel am Ende: so lang (in Schieberichtung), so dick
haken_u    = [3.5, 115];      // Lage (u): unter der Wiege hinter der Front, hinten unter der Decke

/* [Verbindung Wiege - Fuß] */
pad_h    = 36;   // das Kabelgehäuse liegt so hoch an der Rückwand der Wiege an (ab Unterkante)

$fn = 48;

// ---------- abgeleitete Maße ----------
W     = 2 * (D + breiter) + 2 * clr;   // Innenbreite für beide Displays
front = DT + clr;                  // Display-Front (y)
zr    = D + filz;                  // Dach unten
Xmax  = W + wand;
xc    = (Xmax - wand) / 2;         // Mitte der Wiege
xf    = xc + fuge_x;               // Trennfuge der Halbschalen
zg    = -schiene_h + pad_h / 2;    // Mitte der Anlage an der Rückwand (z), Drehpunkt der Neigung
function dx(i) = clr + breiter / 2 + i * (D + breiter);   // linke Kante von Display i (Mitte wie beim echten Display)
st_x  = [dx(0) + D / 2 - stecker_b / 2, dx(1) + D / 2 + stecker_b / 2];   // Kabelweg quer: von bis

// ---------- Hilfen ----------
module box(a, b) { translate(a) cube([b[0] - a[0], b[1] - a[1], b[2] - a[2]]); }

module rrect(w, h, r) {  // abgerundetes Rechteck, Ecke unten links im Ursprung
    translate([r, r]) offset(r = r) square([w - 2 * r, h - 2 * r]);
}

// Quader mit abgerundeten Kanten
module rbox(a, b, r) {
    hull() for (x = [a[0] + r, b[0] - r], y = [a[1] + r, b[1] - r], z = [a[2] + r, b[2] - r])
        translate([x, y, z]) sphere(r, $fn = 16);
}

// 2D-Form h hoch extrudieren, alle Außenkanten mit r gerundet
module rund_extr(h, r) {
    minkowski() {
        translate([0, 0, r]) linear_extrude(h - 2 * r) offset(delta = -r) children();
        sphere(r, $fn = 12);
    }
}

// Fase um eine Öffnung: Kegelstumpf, von Ø d unten auf Ø d + 2c oben
module fase_loch(d, c) { cylinder(d1 = d, d2 = d + 2 * c + 0.02, h = c + 0.01); }

// ---------- Wiege ----------
// Sonnenblende: Dach ab der Display-Front (y0) um blende_w nach oben geknickt, Drehpunkt an der
// Unterseite des Dachs. bl(p) dreht einen Punkt (Abstand nach vorn, Höhe über zr) dorthin.
function bl(p) = let (y0 = front + fr, a = blende_w)
    [y0 + p[0] * cos(a) - p[1] * sin(a), zr + p[0] * sin(a) + p[1] * cos(a)];
bl_knie = [front + fr - dach * tan(blende_w / 2), zr + dach];   // Knick auf der Oberseite
module blende2d() {
    polygon([[front + fr - 5, zr], [front + fr - 5, zr + dach], bl_knie,
             bl([blende, dach]), bl([blende, 0]), [front + fr, zr]]);
}
module wange2d(hinten) {
    polygon([[hinten, -schiene_h], [hinten, zr + dach], bl_knie, bl([blende, dach]),
             bl([blende, -wange_unten]), [front + fr, -schiene_h]]);
}

// Hülle der Wiege mit gerundeten Außenkanten; Dach und Wangen setzen 5 mm im Block an, damit
// an den Übergängen keine Rillen entstehen
module wiege_huelle() {
    rbox([-wand, -rw, -schiene_h], [Xmax, front + fr, zr + dach], rund);
    translate([-wand, 0, 0]) rotate([90, 0, 90]) rund_extr(Xmax + wand, rund_d) blende2d();
    for (x0 = [-wand, Xmax - wand])
        translate([x0, 0, 0]) rotate([90, 0, 90]) rund_extr(wand, rund_d) wange2d(front + fr - 5);
}

// Rastnase: Haltefläche bei y = front, Rampe nach vorn bis front + fr (2D in (y, Tiefe))
module nase2d(t) { polygon([[front, 0], [front, t], [front + fr * 0.4, t], [front + fr, 0]]); }

// waagerechtes Langloch mit runden Enden: Länge l, Höhe d, Mitte bei y = yc, entlang z ab z0 um h
module langloch(l, d, yc, z0, h) {
    hull() for (x = [-(l - d) / 2, (l - d) / 2])
        translate([x, yc, z0]) cylinder(d = d, h = h, $fn = 24);
}

// Lüftungsschlitz durch die Rückwand (z = 0 innen, z = rw außen): innen gerade schlitz_b hoch,
// außen auf schlitz_r Tiefe mit einem Viertelkreis aufgeweitet (weniger Luftwiderstand)
module schlitz_trichter() {
    n = 8;
    function e(k) = let (t = schlitz_r * (1 - k / n)) schlitz_r - sqrt(pow(schlitz_r, 2) - pow(schlitz_r - t, 2));
    function z(k) = rw - schlitz_r * (1 - k / n);
    module scheibe(k, h = 0.01) {
        eu = e(k) / 3; ed = e(k);
        langloch(schlitz_l + 2 * e(k), schlitz_b + eu + ed, (eu - ed) / 2, z(k), h);
    }
    langloch(schlitz_l, schlitz_b, 0, -1, z(0) + 1.01);
    for (k = [0 : n - 1]) hull() { scheibe(k); scheibe(k + 1); }
    scheibe(n, 1);
}

// ---------- Luftführung vorn unter der Blende ----------
lf_y = front + lf_abst;                                        // Rückseite der Wand (y)
lf_z = D + lf_unten;                                           // Unterkante
function bl_unten(y) = zr + (y - front - fr) * tan(blende_w);  // Unterseite der Blende bei y
lf_ym = lf_y + lf_d / 2;                                       // Mitte der Wand
lf_zs = (lf_z + bl_unten(lf_ym)) / 2 + 0.6;                    // Höhe des Stifts
// Wand im Profil (y, z) zwischen y1 und y2, oben 1,2 mm in die Blende (Rundung verschwindet dort)
module lf2d(y1, y2) { polygon([[y1, lf_z], [y2, lf_z], [y2, bl_unten(y2) + 1.2], [y1, bl_unten(y1) + 1.2]]); }
module luftfuehrung() {
    // über die ganze Breite, die Enden stecken in den Seitenwangen
    translate([-1, 0, 0]) rotate([90, 0, 90]) rund_extr(W + 2, rund_d) lf2d(lf_y, lf_y + lf_d);
    translate([xf - stift_block[0] / 2, 0, 0]) rotate([90, 0, 90]) rund_extr(stift_block[0], rund_d)
        lf2d(lf_ym - stift_block[1] / 2, lf_ym + stift_block[1] / 2);
}
// Lüftungsschlitz in der Blende (Mitte des Displays in x = 0), senkrecht durch die Blende
module blende_schlitz() {
    p = (lf_schlitz - fr) / cos(blende_w); b = bl([p, 0]);
    translate([0, b[0], b[1]]) rotate([blende_w, 0, 0]) {
        langloch(schlitz_l, schlitz_b, 0, -1, dach + 2);
        hull() {   // Fase oben
            langloch(schlitz_l, schlitz_b, 0, dach - fase, 0.01);
            langloch(schlitz_l + 2 * fase, schlitz_b + 2 * fase, 0, dach + 0.01, 0.01);
        }
    }
}
// Stift (rechte Hälfte) und Loch (linke Hälfte), quer über die Fuge
module stift() {
    translate([xf - 0.5, lf_ym, lf_zs]) rotate([0, 90, 0]) {
        cylinder(d = stift_d, h = 0.5 + stift_l - 0.4, $fn = 24);
        translate([0, 0, 0.5 + stift_l - 0.4]) cylinder(d1 = stift_d, d2 = stift_d - 0.8, h = 0.4, $fn = 24);
    }
}
module stift_loch() {
    translate([xf - 0.01, lf_ym, lf_zs]) rotate([0, 90, 0]) {
        cylinder(d = stift_d + 2 * stift_luft, h = stift_l + 0.41, $fn = 24);
        cylinder(d1 = stift_d + 2 * stift_luft + 0.6, d2 = stift_d + 2 * stift_luft, h = 0.31, $fn = 24);
    }
}

// ---------- Zapfen für die Spange (Welt) ----------
// Beim Druck wächst jede Hälfte zur Fuge hin; die Außenseite eines Zapfens zeigt also nach unten.
// Deshalb läuft sie von der Platte aus unter 45° (Keil) zum Querriegel, der Riegel ist zur
// Außenseite hin unter 45° angeschrägt: alles ohne Stützen. Für einen O-Ring taugen die Zapfen
// nicht (er rutscht den Keil hinunter und über den Riegel ab); die Spange (spange.scad) liegt
// am Keil an und auf den Flügeln des Riegels.
// Lokal: e nach außen (weg von der Fuge), y wie Welt, z ab der Platte nach unten negativ
module zapfen_lokal() {
    L = haken_l; t = riegel[1]; g = L - t; b = haken_b; w = riegel[0] / 2;
    translate([-haken_t + 1.5, -b / 2, -L]) cube([haken_t, b, L + 0.6]);
    rotate([90, 0, 0]) linear_extrude(b, center = true)
        polygon([[1.49, 0.6], [1.5 + g, 0.6], [1.5 + g, 0], [1.5, -g]]);
    hull() {
        translate([1.49, -b / 2, -L]) cube([0.01, b, t]);
        translate([-haken_t + 1.5, -w, -L]) cube([haken_t - (w - b / 2) - 0.01, 2 * w, t]);
    }
}
module haken_alle() {
    for (u = haken_u, d = [-1, 1]) {
        z0 = u < u_stufe ? -wiege_tief : ab_oben(u) - ab_dicke;   // unter der Platte bzw. der Decke
        translate([xf + d * (haken_abst / 2 - 1.5), -u, z0 + 0.01]) mirror([d < 0 ? 1 : 0, 0, 0]) zapfen_lokal();
    }
}

module wiege() {
    wiege_koerper();
    luftfuehrung();
    // Rastnase unten innen, je Display eine
    for (i = [0, 1])
        translate([dx(i) + D / 2 - nase_b / 2, 0, -0.2]) rotate([90, 0, 90]) rund_extr(nase_b, 0.2)
            nase2d(rast + 0.2);   // 0,2 mm in die Auflage, damit die Nase mit ihr verschmilzt
    // (die Front unter der Wiege gehört zum Fuß: front2d())
}

module wiege_koerper() {
    difference() {
        intersection() {
        wiege_huelle();
        union() {
            // Rückwand
            box([-wand, -rw, -schiene_h], [Xmax, 0, zr + dach]);
            // linke Wand
            box([-wand, -rw, -schiene_h], [0, front + fr, zr + dach]);
            // Dach mit Blende
            box([-wand, -rw, zr], [Xmax, front + fr, zr + dach]);
            translate([-wand, 0, 0]) rotate([90, 0, 90]) linear_extrude(Xmax + wand) blende2d();
            // rechte Wand
            box([W, -rw, -schiene_h], [Xmax, front + fr, zr + dach]);
            // Auflagen hinten und vorn
            box([-wand, 0, -schiene_h], [Xmax, hint_s, 0]);
            box([-wand, DT - vord_s, -schiene_h], [Xmax, front + fr, 0]);
            // Seitenwangen
            for (x0 = [-wand, Xmax - wand])
                translate([x0, 0, 0]) rotate([90, 0, 90]) linear_extrude(wand) wange2d(front + fr - 1);
        }
        }
        for (i = [0, 1]) {
            // Fingerlöcher über den Tasten
            for (k = [-1, 0, 1])
                translate([dx(i) + D / 2 + 10 * k, DT - btn_y, zr - 1]) {  // Tasten Ø5,3 im Abstand 10
                    cylinder(d = 8.5, h = dach + 2);
                    translate([0, 0, dach + 1 - senk_t - fase]) fase_loch(8.5, fase);
                }
            // Flachsenkung um die drei Löcher
            hull() for (k = [-1, 1])
                translate([dx(i) + D / 2 + 10 * k, DT - btn_y, zr + dach - senk_t]) cylinder(d1 = senk_d, d2 = senk_d + 2 * (senk_t + 1), h = senk_t + 1);
            // Lüftungsschlitz vorn in der Blende, vor der Luftführung
            translate([dx(i) + D / 2, 0, 0]) blende_schlitz();
            // Reset-Loch unten
            // (x der Wiege zeigt vom Fahrer aus gesehen nach links, daher gespiegelt)
            translate([dx(i) + D - rst_x, rst_y, -schiene_h - 1]) {
                cylinder(d = 5, h = schiene_h + 2);
                translate([0, 0, 1 + fase]) mirror([0, 0, 1]) fase_loch(5, fase);
            }
            // Lüftungsschlitze ganz oben, außen angeschrägt
            for (k = [0 : schlitz_n - 1])
                translate([dx(i) + D / 2 + (i == 0 ? -1 : 1) * schlitz_x + (k - (schlitz_n - 1) / 2) * schlitz_a,
                           0, zr - schlitz_b / 2])
                    rotate([90, 0, 0]) schlitz_trichter();
        }
        // Platz für Stecker und Flachband: durch die hintere Auflage und unten durch die Rückwand,
        // von der Mitte des einen Steckers bis zur Mitte des anderen durchgehend. Die Displays
        // werden samt Kabel von der Trennfuge her seitlich eingeschoben.
        translate([st_x[0], -rw - 1, -schiene_h - 1]) cube([st_x[1] - st_x[0], hint_s + rw + 2, schiene_h + 1]);
        hull() {   // Fase an der Rückseite
            translate([st_x[0], -rw + fase, -schiene_h - 1]) cube([st_x[1] - st_x[0], 0.01, schiene_h + 1]);
            translate([st_x[0] - fase, -rw - 0.01, -schiene_h - 1])
                cube([st_x[1] - st_x[0] + 2 * fase, 0.01, schiene_h + 1 + fase]);
        }
        // Fase an der Vorderkante der Auflage
        hull() {
            box([0, front + fr - fase, -0.01], [W, front + fr - fase + 0.01, 0.01]);
            box([0, front + fr, -fase], [W, front + fr + 0.01, 0.01]);
        }
    }
}

// ---------- Fuß ----------
// Profil des Autos (Seitenansicht, Koordinaten u zur Lüftung hin, v nach oben, Nullpunkt an der
// fahrerseitigen Oberkante des schmalen Schlitzes). Aus der Skizze im Millimeterraster
// (10.12.2026) und einem Halter, der nachweislich passt (vermessen):
//   Ablage (Holzleiste) fällt zum Fahrer hin ab, bis zum Schlitz gekrümmt; die Bodenplatte
//   bleibt gerade und liegt am Schlitz auf.
//   schmaler Schlitz: die Lasche sitzt nach Anprobe mit dem 1:1-Ausdruck lasche_u hinter dem
//   Nullpunkt und läuft schräg nach unten zur Lüftung hin (ohne Haken, dafür war es zu eng).
//   danach eben bis 12,2 mm, Stufe hinauf auf 8,2 mm bei 23 mm, obere Fläche bis 53,3 mm
//   (fällt auf 5,9 mm ab), dahinter die Lüftung. Über der oberen Fläche ab 29,6 mm die Kante
//   des Armaturenbretts bei ca. 14 mm.
// Welt: y = -u (der Fahrer sitzt bei +y), z = v. Der Schlitz liegt bei u = 71,2.

us = 71.2;                                     // Schlitz, Fahrerseite
auto = [[us + 5.6, 0], [us + 12.2, 0], [us + 25, 8.2], [us + 53.3, 5.9]];   // rechts vom Schlitz
ul = us + 53.3;                                // Lüftung
kante = [us + 29.6, 14.1];                     // Unterkante des Armaturenbretts
// Krümmung der Ablage vor dem Schlitz, Radius nicht gleichbleibend: am Schlitz fast gerade, zum
// Fahrer hin immer stärker gekrümmt (vorn etwa R 43 mm), ohne Knick. Nach den Probedrucken:
// 25 mm vor dem Schlitz 3,1 mm tiefer, vorn an der Blende (76 mm) 16,1 mm tiefer.
abl_s = 0.12447;     // Gefälle am Schlitz
abl_c = 2.632e-9;    // Zunahme der Krümmung (Anteil d^5)
function ablage_v(u) = let (d = max(0, us - u)) -abl_s * d - abl_c * pow(d, 5);
function ablage_s(u) = ablage_v(u + 0.5) - ablage_v(u - 0.5);   // Steigung

// Lasche in den schmalen Schlitz (u, v); reicht oben in die Bodenplatte
la = us + lasche_u;                       // Oberkante, Fahrerseite
lx = lasche_t * tan(lasche_w);            // Versatz unten zur Lüftung hin
hook = [[la, 2], [la, 0], [la + lx, -lasche_t], [la + lx + lasche_d, -lasche_t],
        [la + lasche_d, 0], [la + lasche_d, 2]];
up = la + lasche_d;                       // Hinterkante der Bodenplatte
function W2(p) = [-p[0], p[1]];

wiege_u = us - abstand;
rinne_uf    = wiege_u + 3 + kk_fenster;
rinne_innen = [[wiege_u - 1, fuss_dicke - wiege_tief], [rinne_uf, fuss_dicke - wiege_tief],
               [rinne_uf + kk_rampe, fuss_dicke], [rinne_uf + kk_rampe, fuss_dicke + 1],
               [wiege_u - 1, fuss_dicke + 1]];
rinne_aussen = [[wiege_u + 2, fuss_dicke - wiege_tief - 1.6], [rinne_uf + 1, fuss_dicke - wiege_tief - 1.6],
                [rinne_uf + kk_rampe + 1, fuss_dicke - 1.6], [rinne_uf + kk_rampe + 1, fuss_dicke],
                [wiege_u + 2, fuss_dicke]];
R2 = [[cos(neigung), -sin(neigung)], [sin(neigung), cos(neigung)]];  // Drehung in (y, z)
// Hintere Unterkante der Wiege (Rückwand außen, z = -schiene_h) liegt bei u = wiege_u, wiege_luft über der Platte
ecke = [-wiege_u, fuss_dicke - wiege_tief + wiege_luft];
u_stufe = wiege_u + 3;   // bis hier reicht die tiefere Platte unter der Wiege
function platte_unten(u) = u < u_stufe ? -wiege_tief : 0;
P3 = ecke - R2 * [0, -schiene_h - zg];          // Außenseite der Rückwand in Mitte der Anlage
pad_t = 4;

function auf_wiege2(q) = P3 + R2 * [q[0] + rw, q[1] - zg];   // Wiegen-(y, z) -> Welt-(y, z)
function in_wiege2(p) = let (d = p - P3)                       // Welt-(y, z) -> Wiegen-(y, z)
    [cos(neigung) * d[0] + sin(neigung) * d[1] - rw, -sin(neigung) * d[0] + cos(neigung) * d[1] + zg];

u_steg = us;   // Gehäuse reicht bis zum Schlitz

// Front: eine durchgehende senkrechte Fläche über die ganze Breite, von der Unterkante der
// Wiegenfront (dort der Knick zur geneigten Wiege) bis auf die Ablage. Bodenplatte, Keile und
// Blenden enden bündig dahinter. Oben reicht sie ein Stück in die vordere Auflage der Wiege
// (nicht weiter: dahinter liegt der Winkelstecker) und füllt deren gerundete Unterkante.
front_w = auf_wiege2([front + fr, -schiene_h]);   // Knick (Welt-(y, z))
module front2d() {
    F = front_w[0]; zb = ablage_v(-F + ab_dicke) + 0.3;
    c = auf_wiege2([front + fr - 0.01, -schiene_h + 2.2]);
    d = auf_wiege2([front + fr - 2, -schiene_h + 2.2]);
    e = auf_wiege2([front + fr - 2, -schiene_h]);
    polygon([[F, zb], front_w, c, d, e, [F - ab_dicke, e[1] - 0.3], [F - ab_dicke, zb]]);
}

// Steg von der Platte hinter der Wiege hinunter auf die Bodenplatte (2D, Welt-(y, z))
module steg2d() {
    pad = [for (q = [[-rw - pad_t, -schiene_h], [-rw + 0.5, -schiene_h], [-rw + 0.5, -schiene_h + pad_h],
                     [-rw - pad_t, -schiene_h + pad_h]]) auf_wiege2(q)];
    intersection() {
        hull() {
            polygon(pad);
            translate(W2([u_stufe, -wiege_tief])) square([u_stufe - wiege_u, fuss_dicke]);
            translate(W2([u_steg, 0])) square([u_steg - u_stufe, fuss_dicke]);
            // Dach bis an den Anfang der Abdeckung, damit dazwischen kein Spalt bleibt
            translate(W2([u_steg, 0])) square([u_steg - ab_u[0], ab_oben(ab_u[0])]);
        }
        // unten: unter der Wiege bis zur tiefen Stufe, dahinter nicht unter die Bodenplatte
        // (die Ablage steigt zum Schlitz hin an)
        union() {
            translate([-u_stufe, -wiege_tief]) square([200 + u_stufe, 200]);
            translate([-400, 0]) square([400 - u_stufe, 200]);
        }
    }
}

// Innenraum des Kabelgehäuses: Gehäuse-Umriss minus Wand, vorn zur Wiege hin offen,
// unten bis auf die Bodenplatte
module gehaeuse_innen2d() {
    n = R2 * [1, 0];   // Richtung zur Wiege
    intersection() {
        hull() {
            offset(delta = -deckel) steg2d();
            translate(4 * n) offset(delta = -deckel) steg2d();
        }
        translate([-200, fuss_dicke]) square([400, 200]);
    }
}

// Keil unter der Wiege (Profil): trägt die Wiege außen, fest mit ihr verbunden
module keil2d() {
    hb = auf_wiege2([-rw, -schiene_h + 0.5]);           // 0,5 mm in die Wiege: verschmilzt
    vb = auf_wiege2([front + fr, -schiene_h + 0.5]);
    polygon([vb, [vb[0], 1 - wiege_tief], [hb[0] - 3, 1 - wiege_tief], [hb[0] - 3, hb[1]], hb]);
}

// Lasche samt Anschluss an die Bodenplatte (2D, Welt-(y, z))
module lasche2d() { polygon([for (p = hook) W2(p)]); }

// schert in der Draufsicht so, dass rechts (x0) um lasche_schief weiter hinten liegt, links nicht
module schief() {
    k = lasche_schief / (Xmax + wand);
    multmatrix([[1, 0, 0, 0], [k, 1, 0, -k * Xmax], [0, 0, 1, 0], [0, 0, 0, 1]]) children();
}

// Abdeckung von der Wiege bis in die Lüftung: Decke, Blenden an den Seiten bis auf das Auto,
// am Ende steckt sie gerade in den Lüftungsschlitz; unten und am Ende offen, darunter laufen die
// Kabel.
ue     = ul + ab_einsteck;
ab_u   = [us - 5, us, auto[1][0], auto[2][0], ul, ue];                  // Stationen
ab_bod = [0.3, 0.3, 0.3, auto[2][1] + 0.3, auto[3][1] + 0.3, auto[3][1] + 0.3];   // Unterkante der Blenden
// Oberkante der Decke: Parabel durch drei Punkte - vorn ab_vorn_h, über der Stufe ab_kanal lichte
// Höhe (wie bisher), am Ende ab_runter tiefer als die frühere Gerade von der Stufe zur Lüftung
ab_p = let (z1 = auto[2][1] + ab_kanal + ab_dicke,
            z2 = auto[2][1] + (ue - auto[2][0]) / (ul - auto[2][0]) * (auto[3][1] - auto[2][1])
                 + ab_kanal + ab_dicke - ab_runter,
            d1 = auto[2][0] - ab_u[0], d2 = ue - ab_u[0],
            b = ((z2 - ab_vorn_h) / d2 - (z1 - ab_vorn_h) / d1) / (d2 - d1),
            a = (z1 - ab_vorn_h) / d1 - b * d1)
    [a, b];
function ab_oben(u) = let (d = u - ab_u[0]) ab_vorn_h + ab_p[0] * d + ab_p[1] * d * d;
// Stationen für die gekrümmte Decke: alle 3 mm, dazu die Knickpunkte der Blenden-Unterkante
function ab_stationen() = let (f = [for (u = [ab_u[0] : 3 : ue]) u], a = concat(f, ab_u, [ue]))
    sortiere(a);
function sortiere(l) = len(l) <= 1 ? l : let (p = l[0], r = [for (i = [1 : len(l) - 1]) l[i]])
    concat(sortiere([for (x = r) if (x < p) x]), [p], sortiere([for (x = r) if (x >= p) x]));
// halbe Breite: bis hinten so breit wie die Wiege (zulaufende Blenden wurden auf der Seite
// liegend gedruckt fasrig)
function ab_halb(u) = (Xmax + wand) / 2;

// Platte mit gerundeten Kanten zwischen zwei Stationen; q = [u, x_links, x_rechts, z_unten, z_oben].
// In u-Richtung reicht sie r über die Stationen hinaus, damit die Stücke lückenlos ineinandergehen.
module ab_stueck(q1, q2, r = 0.7) {
    hull() for (q = [q1, q2], x = [q[1] + r, q[2] - r], z = [q[3] + r, q[4] - r])
        translate([x, -q[0], z]) sphere(r, $fn = 12);
}

// Sattel für das starre Kabelstück je Display: Boden der Spur auf Höhe der Stufe (das Stück liegt
// waagerecht), Leisten an den Seiten; alle Flanken 45° (auf der Seite liegend ohne Stützen)
spur_boden = auto[2][1] + 0.2;
module spuren() {
    a = spur_b / 2; t = spur_boden;
    for (i = [0, 1]) {
        hl = i == 0 ? spur_h : spur_innen;  hr = i == 0 ? spur_innen : spur_h;   // links / rechts (in x)
        ol = t + hl; or = t + hr; bl = a + hl + spur_w; br = a + hr + spur_w;
        translate([dx(i) + D / 2, -spur_u, 0]) rotate([90, 0, 0]) linear_extrude(up - 0.5 - spur_u)
            polygon([[-bl - (ol - fuss_dicke + 0.5), fuss_dicke - 0.5], [-bl, ol], [-a - hl, ol], [-a, t],
                     [a, t], [a + hr, or], [br, or], [br + (or - fuss_dicke + 0.5), fuss_dicke - 0.5]]);
    }
}

module abdeckung_roh() {
    t = ab_dicke;
    st = [for (u = ab_stationen()) u];
    for (k = [0 : len(st) - 2]) {
        u1 = st[k]; u2 = st[k + 1];
        if (u2 - u1 > 0.01) {
            h1 = ab_halb(u1); h2 = ab_halb(u2);
            // Decke
            ab_stueck([u1, xc - h1, xc + h1, ab_oben(u1) - t, ab_oben(u1)],
                      [u2, xc - h2, xc + h2, ab_oben(u2) - t, ab_oben(u2)]);
            // Blenden links und rechts
            for (sg = [-1, 1])
                ab_stueck([u1, sg < 0 ? xc - h1 : xc + h1 - t, sg < 0 ? xc - h1 + t : xc + h1, ab_unten(u1), ab_oben(u1)],
                          [u2, sg < 0 ? xc - h2 : xc + h2 - t, sg < 0 ? xc - h2 + t : xc + h2, ab_unten(u2), ab_oben(u2)]);
        }
    }
}

// runde Auflage für einen Filzgleiter innen an einer Blende: Mitte (x, u), Unterseite bei z, um
// kipp nach vorn geneigt (wie die Ablage dort), um dreh in der Ebene gedreht (wie die Blende),
// sg = -1 an der linken, +1 an der rechten Blende. Massiv unterfüttert: Keil von der Scheibe bis
// zur Blende, dort hoch bis top über der Unterseite (an die Bodenplatte bzw. die Decke).
module filzauflage(x, u, z, kipp, dreh, sg, top) {
    r = filz_d / 2;
    wx = sg * (r - 1);                     // Innenseite der Blende, von der Mitte aus
    translate([x, -u, z]) rotate([0, 0, dreh]) rotate([kipp, 0, 0]) hull() {
        translate([0, 0, 0.4]) cylinder(d = filz_d, h = filz_h - 0.4, $fn = 40);
        cylinder(d = filz_d - 0.8, h = 0.4, $fn = 40);
        translate([wx + sg * 0.5, 0, max(top, filz_h) / 2]) cube([1, filz_d, max(top, filz_h)], center = true);
    }
}

// Filzauflagen an den Blenden der Abdeckung: auf der Schräge zur Lüftung und ganz hinten im
// Lüftungsschlitz
function ab_unten(u) = lookup(u, [for (k = [0 : len(ab_u) - 1]) [ab_u[k], ab_bod[k]]]);
module filz_abdeckung() {
    r = filz_d / 2;
    sch = (auto[2][1] - auto[1][1]) / (auto[2][0] - auto[1][0]);
    for (sg = [-1, 1], st = [[(auto[1][0] + auto[2][0]) / 2, -atan(sch)], [ue - r - 0.5, 0]])
        filzauflage(xc + sg * (ab_halb(st[0]) - ab_dicke - (r - 1)), st[0], ab_unten(st[0]),
                    st[1], 0, sg, ab_oben(st[0]) - ab_dicke / 2 - ab_unten(st[0]));
}

module seitlich(x, b, r) { translate([x, 0, 0]) rotate([90, 0, 90]) rund_extr(b, r) children(); }

module fuss() {
    x0 = -wand;
    u0 = -front_w[0];   // Vorderkante: bündig mit der Front
    difference() {
        union() {
            // Bodenplatte über die ganze Breite, gerade
            rbox([x0, -up, 0], [Xmax, -u_stufe, fuss_dicke], rund);
            schief() rbox([x0, -up, 0], [Xmax, -(up - 6), fuss_dicke], rund);   // Ende folgt der Lasche
            // unter der Wiege eine Stufe tiefer
            rbox([x0, -u_stufe, -wiege_tief], [Xmax, -u0, fuss_dicke - wiege_tief], rund);
            // Blenden links und rechts bis auf die gekrümmte Ablage
            for (x = [x0, Xmax - ab_dicke]) seitlich(x, ab_dicke, 0.6)
                polygon([for (p = concat([for (u = [u0 : 1 : us]) [u, ablage_v(u) + 0.3]],
                                         [[us, fuss_dicke], [u_stufe, fuss_dicke],
                                          [u_stufe, fuss_dicke - wiege_tief], [u0, fuss_dicke - wiege_tief]]))
                         W2(p)]);
            // Front quer über die ganze Breite, von der Wiege bis auf die Ablage
            seitlich(x0, Xmax - x0, 0.6) front2d();
            // Filzauflagen innen an den Blenden, Unterseite bündig mit der Blende
            for (sg = [-1, 1], u = [u0 + filz_abst, (u0 + us) / 2])
                filzauflage(sg < 0 ? x0 + ab_dicke - 1 + filz_d / 2 : Xmax - ab_dicke + 1 - filz_d / 2,
                            u, ablage_v(u) + 0.3, -atan(ablage_s(u)), 0, sg,
                            platte_unten(u) + fuss_dicke / 2 - ablage_v(u) - 0.3);
            // Keil unter der Wiege, nur außen; in der Mitte schwebt die Wiege
            for (x = [x0, Xmax - keil_b]) seitlich(x, keil_b, rund) keil2d();
            // Kabelgehäuse hinter der Wiege, innen hohl; die Wiege schließt es vorn
            difference() {
                seitlich(x0, Xmax - x0, rund) steg2d();
                translate([x0 + rippe, 0, 0]) rotate([90, 0, 90])
                    linear_extrude(Xmax - x0 - 2 * rippe) gehaeuse_innen2d();
            }
            // Wanne unter der Kabelrinne
            seitlich(st_x[0] - 1.6, st_x[1] - st_x[0] + 3.2, 0.6) polygon([for (p = rinne_aussen) W2(p)]);
        }
        // Durchgang vom Kabelgehäuse unter die Abdeckung
        translate([x0 + rippe, -us - 1, fuss_dicke]) cube([Xmax - x0 - 2 * rippe, 12, ab_oben(us) - ab_dicke - fuss_dicke]);
        // hinter den Steckeraussparungen der Wiege: Rinne durch die Stufe mit Rampe hinauf auf
        // die Bodenplatte, damit die Kabel aus der tiefer sitzenden Wiege nicht an die Stufe stoßen;
        // wie die Aussparung bis zur Mitte durchgehend (seitlich einlegen)
        translate([st_x[0], 0, 0]) rotate([90, 0, 90])
            linear_extrude(st_x[1] - st_x[0]) polygon([for (p = rinne_innen) W2(p)]);
    }
    abdeckung_roh();
    filz_abdeckung();
    spuren();
    // Lasche in den Schlitz über die ganze Breite
    schief() seitlich(x0, Xmax - x0, rund_d) lasche2d();
}

// Wiegen-Koordinaten -> Einbaulage: Außenseite der Rückwand in Mitte der Anlage liegt auf P3
module auf_wiege() {
    translate([0, P3[0], P3[1]]) rotate([neigung, 0, 0]) translate([0, rw, -zg]) children();
}

// Auto zur Kontrolle (aus der Skizze): Ablage, schmaler Schlitz, Stufe, obere Fläche, Lüftung,
// Kante des Armaturenbretts
module ablage() {
    translate([-20, 0, 0]) rotate([90, 0, 90]) linear_extrude(Xmax + 40) {
        polygon([for (p = concat([for (u = [us - 90 : 2 : us]) [u, ablage_v(u)]],
                                 [[la - 0.3, 0], [la + lx - 4, -lasche_t - 3],
                                  [la + lx + lasche_d + 1, -lasche_t - 3], [up + 0.3, 0]],
                                 [for (k = [1 : len(auto) - 1]) auto[k]],
                                 [[ul, -20], [us - 90, -20]])) W2(p)]);
        polygon([W2(kante), W2([ul + 15, kante[1]]), W2([ul + 15, 30]), W2([kante[0], 30])]);
    }
}

// ---------- Halbschalen ----------
// Wiege und Fuß in einem Stück, vor dem Teilen
module halter() { fuss(); auf_wiege() wiege(); bett_kante(); haken_alle(); }

// Halbraum der rechten (s = 0, x <= xf) bzw. linken (s = 1) Hälfte
module halbraum(s) { translate([s == 0 ? -100 : xf, -300, -100]) cube([100 + (s == 0 ? xf : 0), 400, 300]); }

// Stege für die Rastnasen, je Hälfte von der Außenwand bis zur Fuge (Welt-(y, z))
module rast_steg2d(k) {
    if (k == 0)   // A: oben im Kabelgehäuse, unter dem Dach und hinter der Rückwand der Wiege
        intersection() { gehaeuse_innen2d(); translate(W2([46, 18.5])) square([14, 30]); }
    else {        // B: Keil zwischen abgesenkter Platte und Unterseite der Wiege, hinter der Front
        h = auf_wiege2([-rw, -schiene_h]); v = auf_wiege2([front + fr, -schiene_h]);
        intersection() {
            polygon([v, h, [h[0], fuss_dicke - wiege_tief - 0.5], [v[0], fuss_dicke - wiege_tief - 0.5]]);
            translate([-12, -20]) square([v[0] + 12, 40]);
        }
    }
}
module rast_stege(s) {
    // C: Block auf der Bodenplatte an der Fuge, links reicht er bis in den Sattel; rechts fällt er
    // außen unter 45° auf die Platte (beim Druck sonst ein Überhang)
    if (s == 0) hull() {
        translate([xf - rast_c[3], -rast_c[1], fuss_dicke - 0.5]) cube([rast_c[3], rast_c[1] - rast_c[0], rast_c[2] - fuss_dicke + 0.5]);
        translate([xf - rast_c[3] - (rast_c[2] - fuss_dicke), -rast_c[1], fuss_dicke - 0.5]) cube([rast_c[3], rast_c[1] - rast_c[0], 0.5]);
    } else translate([xf, -rast_c[1], fuss_dicke - 0.5])
        cube([rast_l + 1.5, rast_c[1] - rast_c[0], rast_c[2] - fuss_dicke + 0.5]);
    for (k = [0, 1]) {
        xa = k == 0 ? -wand + rippe - 0.01 : -wand + keil_b - 0.5;   // Außenwand bzw. Keil
        xb = Xmax - wand - xa;   // gespiegelt an der Mitte der Wiege
        translate([s == 0 ? xa : xf, 0, 0]) rotate([90, 0, 90])
            linear_extrude(s == 0 ? xf - xa : xb - xf) rast_steg2d(k);
    }
}
// lokales System eines Rastarms: x quer, y entlang der Armbreite (= -u), z federnd (= v)
module rast_ort(k) { translate([0, -rast_pos[k][0], rast_pos[k][1]]) children(); }
// Nase im Profil (x, z): Spitze am Armende, 45° hinauf, flach, 45° zurück
function rast_nase(d = 0) = let (e = xf + rast_l, t = rast_t, h = rast_h + d, f = rast_f)
    [[e + d, t], [e - h + d, t + h], [e - h - f - d, t + h], [e - 2 * h - f - 2 * d, t]];
module rast_arm() {
    r = rast_fuss;
    translate([xf - 1, -rast_b / 2, 0]) cube([rast_l + 1, rast_b, rast_t]);
    // Wurzel: unter 45° auf die Fugenfläche auslaufend (liegt in der Einführfase der Tasche)
    hull() {
        translate([xf - 0.01, -rast_b / 2 - r, -r]) cube([0.01, rast_b + 2 * r, rast_t + 2 * r]);
        translate([xf + r, -rast_b / 2, 0]) cube([0.01, rast_b, rast_t]);
    }
    translate([0, rast_b / 2, 0]) rotate([90, 0, 0]) linear_extrude(rast_b) polygon(rast_nase());
}
module rast_tasche() {
    c = rast_luft; e = xf + rast_l;
    translate([xf - 0.01, -rast_b / 2 - c, -rast_h - 0.2]) cube([rast_l + 0.4 + 0.01, rast_b + 2 * c, rast_t + c + rast_h + 0.2]);
    // Mulde für die Nase in der Taschenwand, Flanken 45°. Die Flanke zur Fuge hin liegt (bis auf
    // 0,02 mm) auf der Flanke der Nase: die Nase zieht die Hälften zusammen, ohne Spiel in
    // Fugenrichtung (druckt die Mulde enger, bleibt der Arm etwas gespannt).
    translate([0, rast_b / 2 + c, 0]) rotate([90, 0, 0]) linear_extrude(rast_b + 2 * c)
        polygon([[e + 0.4, rast_t + c - 0.01], [e + 0.4, rast_t + rast_h + 0.1], [e - rast_h - rast_f + 0.08, rast_t + rast_h + 0.1],
                 [e - rast_h - rast_f + 0.08 - (rast_h + 0.1 - c + 0.01), rast_t + c - 0.01]]);
    // Einführfase an der Fuge
    translate([xf - 0.01, 0, (rast_t + c - rast_h - 0.2) / 2]) rotate([0, 90, 0])
        linear_extrude(0.6, scale = [(rast_t + c + rast_h + 0.2) / (rast_t + c + rast_h + 1.4), (rast_b + 2 * c) / (rast_b + 2 * c + 1.2)])
            square([rast_t + c + rast_h + 1.4, rast_b + 2 * c + 1.2], center = true);
}

// Stufenfalz in der Decke der Abdeckung: über lap_b greift die linke Hälfte oben, die rechte unten
// über die Fuge; die Fuge auf der Oberseite liegt damit nicht über einem Spalt. Der Falz endet
// lap_ende vor dem Ende der Abdeckung (dort steckt sie in der Lüftung).
lap_u = [us + 1, ue - lap_ende];
// Profil eines Falzbands quer zur Fuge (x, Höhe): Rechteck, an der Spitze innen angeschrägt.
// f > 0: Spitze bei x2, Schräge oben (untere Lage); f < 0: Spitze bei x1, Schräge unten (obere Lage)
function lap_profil(x1, x2, unten, oben, f = 0) =
    f > 0 ? [[x1, unten], [x2, unten], [x2, oben - f], [x2 - f, oben], [x1, oben]] :
    f < 0 ? [[x1, unten - f], [x1 - f, unten], [x2, unten], [x2, oben], [x1, oben]] :
            [[x1, unten], [x2, unten], [x2, oben], [x1, oben]];
module lap_band(x1, x2, unten, oben, f = 0) {   // unten/oben: Abstand zur Mitte der Decke
    st = [for (u = ab_stationen()) if (u > lap_u[0] && u < lap_u[1]) u];
    us2 = concat([lap_u[0]], st, [lap_u[1]]);
    for (k = [0 : len(us2) - 2]) hull() for (u = [us2[k], us2[k + 1]])
        translate([0, -u + (u == us2[k] ? 0.001 : 0), ab_oben(u) - ab_dicke / 2]) rotate([90, 0, 0])
            linear_extrude(0.001) polygon(lap_profil(x1, x2, unten, oben, f));
}
// Rippe (r = 1) bzw. Rille (r = 0) im Profil (quer zur Fuge, Höhe über der Oberseite der unteren Lage)
function rippe2d(r) = let (h = lap_rippe_h)
    r == 1 ? [[-0.45, -0.01], [-0.45, 0], [-0.2, h], [0.2, h], [0.45, 0], [0.45, -0.01]]
           : [[-0.6, -0.01], [-0.6, 0], [-0.3, h + 0.05], [0.3, h + 0.05], [0.6, 0], [0.6, -0.01]];
module rippen_decke(r) {   // in der Decke der Abdeckung
    for (a = lap_rippen) hull() for (u = a)
        translate([xf + lap_b / 4, -u, ab_oben(u) - ab_dicke / 2 - lap_luft / 2]) rotate([90, 0, 0])
            linear_extrude(0.01) polygon(rippe2d(r));
}
// Falz im Dach der Wiege (Wiegen-Koordinaten), vom Rücken bis zum Knick der Blende
dach_m = zr + dach / 2;
module dach_band(x1, x2, z1, z2, f = 0) {
    translate([0, bl_knie[0], 0]) rotate([90, 0, 0]) linear_extrude(bl_knie[0] + rw)
        polygon(lap_profil(x1, x2, z1, z2, f));
}
module rippen_dach(r) {
    for (a = dach_rippen) translate([xf + lap_b / 4, a[1], dach_m - lap_luft / 2]) rotate([90, 0, 0])
        linear_extrude(a[1] - a[0]) polygon(rippe2d(r));
}
module haelfte(s) {
    g = lap_luft; o = lap_b / 2; sp = lap_spalt; f = lap_fase;
    if (s == 0) difference() {
        union() {
            intersection() { halter(); halbraum(0); }
            // (die Zungen reichen 0,01 mm in die eigene Hälfte, damit sie fest mit ihr verschmelzen)
            rast_stege(0);
            for (k = [0 : 2]) rast_ort(k) rast_arm();
            intersection() { halter(); lap_band(xf - 0.01, xf + o - sp, -ab_dicke, -g / 2, f); }
            intersection() { halter(); auf_wiege() dach_band(xf - 0.01, xf + o - sp, zr, dach_m - g / 2, f); }
            rippen_decke(1);
            auf_wiege() rippen_dach(1);
            auf_wiege() stift();
        }
        lap_band(xf - o, xf + 0.01, -g / 2, ab_dicke);
        auf_wiege() dach_band(xf - o, xf + 0.01, dach_m - g / 2, zr + dach + 2);
    } else difference() {
        union() {
            intersection() { halter(); halbraum(1); }
            rast_stege(1);
            intersection() { halter(); lap_band(xf - o + sp, xf + 0.01, g / 2, ab_dicke, -f); }
            intersection() { halter(); auf_wiege() dach_band(xf - o + sp, xf + 0.01, dach_m + g / 2, zr + dach + 2, -f); }
        }
        lap_band(xf - 0.01, xf + o, -ab_dicke, g / 2);
        auf_wiege() dach_band(xf - 0.01, xf + o, zr, dach_m + g / 2);
        for (k = [0 : 2]) rast_ort(k) rast_tasche();
        rippen_decke(0);
        auf_wiege() rippen_dach(0);
        auf_wiege() stift_loch();
    }
}

// ---------- Ausgabe ----------

// Beim Druck liegt die rechte Seite (vom Fahrer aus, x = -wand) auf dem Bett. Dort sind die Kanten
// nicht gerundet, sonst ist die erste Schicht kleiner als das Teil und die Rundung darüber biegt
// sich als dünne Lippe hoch (ASA löste sich am Ende ab). Der Umriss knapp innerhalb der Rundung
// wird bis an die Seitenfläche durchgezogen: unten die ganze Länge, oben und hinten bis zur
// Wiege; die Wiege bleibt rund. Links (x = Xmax) genauso, damit beide Seiten gleich aussehen.
bett_d = 0.95;   // Tiefe der Rundung an den Seitenflächen (rund = 1 mm)
module bett_kante() {
    bett_kante_seite(-wand, 1);
    bett_kante_seite(Xmax, -1);
}
// eine Seitenfläche bei x = xs, sg = Richtung nach innen
module bett_kante_seite(xs, sg) {
    // Welt -> (y, z) in der Ebene x = xs + sg * bett_d
    m = [[0, 1, 0, 0], [0, 0, 1, 0], [1, 0, 0, -(xs + sg * bett_d)], [0, 0, 0, 1]];
    translate([min(xs, xs + sg * (bett_d + 0.01)), 0, 0]) rotate([90, 0, 90])
        linear_extrude(bett_d + 0.01) difference() {
            projection(cut = true) multmatrix(m) { fuss(); auf_wiege() wiege(); }
            projection() multmatrix(m) auf_wiege() wiege_huelle();
        }
}

if (teil == "alles") {
    color("SteelBlue") haelfte(0);
    color("LightSteelBlue") haelfte(1);
    // Displays und Ablage zur Kontrolle
    %auf_wiege() for (i = [0, 1]) translate([dx(i), 0, 0]) rotate([90, 0, 0]) mirror([0, 0, 1])
        linear_extrude(DT) rrect(D, D, DR);
    if (zeige_ablage) %ablage();
} else if (teil == "rechts") {
    translate([0, 0, wand]) rotate([0, -90, 0]) haelfte(0);   // auf der Außenseite liegend
} else if (teil == "links") {
    translate([0, 0, Xmax]) rotate([0, 90, 0]) haelfte(1);
} else if (teil == "beide") {   // beide nebeneinander auf einer Platte
    translate([0, 0, wand]) rotate([0, -90, 0]) haelfte(0);
    translate([20, 0, Xmax]) rotate([0, 90, 0]) haelfte(1);
} else if (teil == "kontur") {
    // Probestück: nur der Umriss des Fußes von der Seite als flacher Rahmen, um die Passung
    // auf der Ablage, im Schlitz und in der Lüftung mit wenig Material zu prüfen
    linear_extrude(kontur_d) difference() {
        kontur2d();
        offset(r = -kontur_b) kontur2d();
    }
}

module kontur2d() { rotate(-90) projection() rotate([0, -90, 0]) fuss(); }

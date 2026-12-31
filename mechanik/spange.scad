// Spange für die Haken-Paare unter dem Halter (31.12.2026)
//
// Unter dem Halter sitzen links und rechts der Fuge je ein Zapfen mit 45°-Keil an der Wurzel
// (außen) und einem Querriegel an der Spitze (siehe zapfen_lokal in halter.scad). Die Spange
// liegt zwischen Platte und Querriegel und umfasst beide Zapfen: die Außenwand jedes Schlitzes
// ist unter 45° angeschrägt und liegt flächig am Keil. Ziehen die Hälften auseinander, drückt
// der Keil die Spange auf die Flügel des Querriegels. Die Mitte ist eine Feder (zwei Bügel um
// ein Langloch): die Spange ist um `vorspannung` kürzer als der Abstand der Keile, wird beim
// Einsetzen gedehnt und zieht die Hälften zusammen; das gleicht auch Druckmaße aus.
//
// Einbau (Halter auf dem Kopf): die Spange mit dem geschlossenen Ende voraus neben dem Zapfen-
// Paar von unten an die Platte legen (Schlitzöffnungen zu den Zapfen), dann 4 mm über die
// Zapfen schieben, bis das geschlossene Ende am Zapfen anliegt; es liegt dann auf den Flügeln.
// Hinten (Paar u = 115) von vorn nach hinten schieben, vorn (u = 3,5) von hinten nach vorn.
//
// Druck: flach, Unterseite (die zu den Querriegeln) auf dem Bett, ohne Stützen.
// Ausgabe: openscad -D 'teil="varianten"' -o stl/spange_varianten.stl spange.scad
//          (teil: einzeln = eine Spange mit `vorspannung`; varianten = drei nebeneinander mit
//          `varianten`, gekennzeichnet mit 1, 2, 3 Kerben an der Außenkante)

teil        = "varianten";
vorspannung = 0.4;              // gesamt: so viel kürzer als der Abstand der Keile
varianten   = [0.2, 0.4, 0.6];  // Probesatz

/* [Zapfen, aus halter.scad] */
z_aussen = 12;    // Außenseite des Zapfens ab Fuge (haken_abst / 2)
z_innen  = 8;     // Innenseite (z_aussen - haken_t)
keil     = 2.8;   // Keil: an der Platte so weit nach außen, endet so tief (haken_l - riegel[1])
spalt    = 2.8;   // von der Platte bis auf die Flügel des Querriegels (haken_l - riegel[1])

/* [Spange] */
dicke   = 2.2;    // liegt auf den Flügeln, 0,6 mm Luft zur Platte (hinten fällt die Decke ab)
ende    = 3;      // geschlossenes Ende (längs); liegt 2,5 mm auf den Flügeln
schlitz = 4;      // Schlitzlänge (Zapfen 3 + Einführung)
fase_l  = 1;      // Einführung an der Schlitzöffnung: so lang, ...
fase_a  = 1;      // ... außen so weit aufgeweitet, ...
fase_i  = 0.5;    // ... innen so weit
luft_i  = 0.3;    // Luft zur Innenseite des Zapfens (dort trägt nichts)
steg_i  = 1.5;    // Steg innen neben dem Schlitz
rand_a  = 2.5;    // Rand außen neben dem Schlitz (an der Oberseite)
feder_w = 0.9;    // Federbügel an der dünnsten Stelle
rund    = 1;      // Eckenradius
$fn = 48;

B = ende + schlitz;

module spange(v = vorspannung, kerben = 0) {
    p  = v / 2;
    xi = z_innen - luft_i - p;                     // Innenwand des Schlitzes
    xr = z_aussen + keil - spalt + dicke + rand_a - p;   // Außenkante
    xm = xi - steg_i;                              // Feder bis hier
    // Außenwand des Schlitzes in der Höhe z: parallel zum Keil
    function wand(z) = z_aussen + keil - spalt + z - p;
    module quer(da, di) polygon([[xi - di, -1], [wand(-1) + da, -1],
                                 [wand(dicke + 1) + da, dicke + 1], [xi - di, dicke + 1]]);
    module scheibe(y, da, di) translate([0, y + 0.005, 0]) rotate([90, 0, 0])
        linear_extrude(0.01) quer(da, di);
    difference() {
        linear_extrude(dicke) difference() {
            offset(r = rund) offset(delta = -rund) translate([-xr, 0]) square([2 * xr, B]);
            translate([0, B / 2]) scale([xm, B / 2 - feder_w]) circle(r = 1);
        }
        for (s = [-1, 1]) mirror([s < 0 ? 1 : 0, 0, 0]) {
            hull() { scheibe(ende, 0, 0); scheibe(B - fase_l, 0, 0); }
            hull() { scheibe(B - fase_l, 0, 0); scheibe(B + 0.5, fase_a, fase_i); }
        }
        for (k = [1 : kerben]) translate([xr, 0.8 + 1.1 * k, -1]) cylinder(d = 0.7, h = dicke + 2);
    }
}

if (teil == "einzeln") spange();
if (teil == "varianten")
    for (k = [0 : len(varianten) - 1]) translate([0, k * (B + 4), 0]) spange(varianten[k], k + 1);

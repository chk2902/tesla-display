// Kleiner Haken für Gummiband, parametrisch (Maße in mm)
// Profil: Auflagefläche + senkrechter Steg + Arm (L-Form) mit Spalt für den Gummi,
// hinter dem Steg ein Stützdreieck. Der Gummi zieht in +X-Richtung (zur Armspitze).

/* [Auflagefläche] */
basis_l   = 20;    // Länge
basis_b   = 5;     // Breite
basis_d   = 1.5;   // Dicke

/* [Haken] */
spalt     = 1.0;   // Spalt zwischen Auflage und Arm (für den Gummi)
steg_d    = 2.0;   // Dicke des senkrechten Stegs (hier zieht der Gummi)
steg_x    = 8;     // Position des Stegs (Vorderkante hinten) ab Basis-Anfang
arm_l     = 4.0;   // Länge des Arms ab Steg
arm_d     = 1.5;   // Dicke des Arms
dreieck_l = 4.0;   // Länge des Stützdreiecks hinter dem Steg
nase_h    = 0.5;   // Nase an der Armspitze: Höhe nach unten (Rest-Öffnung = spalt - nase_h)
nase_l    = 1.0;   // Nase: Länge; innen senkrecht (hält den Gummi), außen schräg (leichtes Einfädeln)

/* [Ausgabe] */
druck_lage = true; // true: auf der Seite liegend (stützfrei drucken), false: Einbaulage
anzahl     = 4;
abstand    = 8;    // Abstand der Teile auf dem Druckbett

hoehe = basis_d + spalt + arm_d;

module profil() {
    union() {
        square([basis_l, basis_d]);                                   // Auflage
        translate([steg_x, 0]) square([steg_d, hoehe]);               // Steg
        translate([steg_x + steg_d - 0.01, basis_d + spalt])
            square([arm_l + 0.01, arm_d]);                            // Arm
        polygon([[steg_x - dreieck_l, basis_d - 0.01],
                 [steg_x + 0.01,      basis_d - 0.01],
                 [steg_x + 0.01,      hoehe]]);                       // Stützdreieck
        spitze = steg_x + steg_d + arm_l;
        polygon([[spitze - nase_l, basis_d + spalt + 0.01],
                 [spitze,          basis_d + spalt + 0.01],
                 [spitze - nase_l, basis_d + spalt - nase_h]]);       // Nase
    }
}

// Einbaulage: Auflage auf XY, Profil in XZ, Breite in Y
module haken() {
    rotate([90, 0, 0]) translate([0, 0, -basis_b]) linear_extrude(basis_b) profil();
}

if (druck_lage) {
    for (i = [0 : anzahl - 1])
        translate([0, i * (hoehe + abstand), 0]) linear_extrude(basis_b) profil();
} else {
    haken();
}

# Macht aus Plus Jakarta Sans (variabel) die Tacho-Schrift mit gleich breiten Ziffern.
#
# lv_font_conv kennt keine OpenType-Features, das Feature "tnum" (Tabellenziffern) lässt sich
# dort nicht einschalten. Dieses Skript legt die Tabellenziffern deshalb fest auf 0-9:
#   - Gewicht SemiBold (600) aus der variablen Schrift
#   - 0, 2-9: Tabellenziffern (alle gleich breit)
#   - 1: die normale 1 ohne Fuß (die Tabellen-1 hat Serifen); in der Anzeige steht sie mittig
#     in einer Zelle so breit wie die anderen Ziffern
#   - A, B: die normale, schmale 1 und 2 für die Hunderterstelle
#
# Dazu eine schmale Fassung (alle Glyphen auf COND der Breite gestaucht) für Tacho und Werte:
# schmaler laufen lassen, dafür größer setzen (chk, 13.12.2026). Dort ist auch die 1 so breit
# wie die anderen Ziffern (Tinte mittig), damit Werte in frei laufendem Text nicht zucken.
#
# Braucht fontTools (py -m pip install fonttools). Aufruf aus dem Projektordner:
#   py firmware\fonts\make_tnum.py
# Ergebnis: firmware/fonts/src/PlusJakartaSans-SemiBold-tnum.ttf und ...-tnum-cond.ttf (liegen
# im Repo, generate.ps1 braucht also kein Python).

import os
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "src", "PlusJakartaSans-Variable.ttf")
DST = os.path.join(HERE, "src", "PlusJakartaSans-SemiBold-tnum.ttf")
DST_COND = os.path.join(HERE, "src", "PlusJakartaSans-SemiBold-tnum-cond.ttf")
COND = 0.85
DIGITS = "0123456789"


def tnum_map(font):
    """Glyph -> Tabellen-Glyph aus den GSUB-Lookups des Features tnum."""
    gsub = font["GSUB"].table
    lookups = set()
    for rec in gsub.FeatureList.FeatureRecord:
        if rec.FeatureTag == "tnum":
            lookups.update(rec.Feature.LookupListIndex)
    mapping = {}
    for i in sorted(lookups):
        lookup = gsub.LookupList.Lookup[i]
        for sub in lookup.SubTable:
            if lookup.LookupType == 7:  # Extension
                sub = sub.ExtSubTable
            if hasattr(sub, "mapping"):
                mapping.update(sub.mapping)
    return mapping


def main():
    font = instancer.instantiateVariableFont(TTFont(SRC), {"wght": 600})
    cmap = font.getBestCmap()
    prop = {d: cmap[ord(d)] for d in DIGITS}
    tnum = tnum_map(font)
    tab = {d: tnum.get(prop[d], prop[d]) for d in DIGITS}

    widths = {font["hmtx"].metrics[tab[d]][0] for d in DIGITS if d != "1"}
    if len(widths) != 1:
        raise SystemExit(f"Tabellenziffern nicht gleich breit: {widths}")

    for table in font["cmap"].tables:
        if table.isUnicode():
            for d in DIGITS:
                table.cmap[ord(d)] = prop[d] if d == "1" else tab[d]
            table.cmap[ord("A")] = prop["1"]
            table.cmap[ord("B")] = prop["2"]
    font.save(DST)
    w = widths.pop()
    print(f"{DST}: Ziffernbreite {w} von {font['head'].unitsPerEm} Einheiten")

    condense(font, COND)
    center_one(font, prop["1"], tab["0"])
    font.save(DST_COND)
    print(f"{DST_COND}: Ziffernbreite {round(w * COND)} (x{COND})")


def center_one(font, one, ref):
    """'1' als eigene Glyphe so breit wie die anderen Ziffern, Tinte mittig: in frei laufendem
    Text (Seite 2) ändert sich die Breite der Zahl sonst mit jeder 1. 'A' bleibt die schmale 1."""
    import copy
    glyf = font["glyf"]
    hmtx = font["hmtx"].metrics
    w = hmtx[ref][0]
    g = copy.deepcopy(glyf[one])
    adv = hmtx[one][0]
    dx = (w - adv) // 2
    if g.isComposite():
        for c in g.components:
            c.x += dx
    else:
        g.coordinates.translate((dx, 0))
    name = "one.tabc"
    order = font.getGlyphOrder() + [name]
    font.setGlyphOrder(order)
    glyf.glyphOrder = order
    glyf[name] = g
    g.recalcBounds(glyf)
    hmtx[name] = (w, g.xMin)
    font["maxp"].numGlyphs = len(order)
    for table in font["cmap"].tables:
        if table.isUnicode():
            table.cmap[ord("1")] = name


def condense(font, f):
    """Alle Glyphen waagerecht auf f stauchen (Umrisse, Vorschub, linker Rand)."""
    glyf = font["glyf"]
    hmtx = font["hmtx"].metrics
    for name in font.getGlyphOrder():
        g = glyf[name]
        if g.isComposite():
            for c in g.components:
                c.x = round(c.x * f)
        elif g.numberOfContours > 0:
            g.coordinates.scale((f, 1))
            g.coordinates.toInt()
        g.recalcBounds(glyf)
        adv, lsb = hmtx[name]
        hmtx[name] = (round(adv * f), getattr(g, "xMin", round(lsb * f)))
    for t in ("GPOS", "kern"):
        if t in font:
            del font[t]  # Kerning passte nur zur alten Breite; Ziffern brauchen keins


if __name__ == "__main__":
    main()

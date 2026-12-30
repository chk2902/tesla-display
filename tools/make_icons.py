"""Zeichnet die Symbole der Anzeige als LVGL-Bilder (A8: nur Deckkraft, Farbe per Recolor).

Aufruf (braucht Pillow):  py tools/make_icons.py
Ergebnis: firmware/main/icons.c  mit  td_icon_<name>  (lv_image_dsc_t, quadratisch, Größe je
Symbol in ICONS)

Gezeichnet wird 8-fach vergrößert und dann verkleinert, das ergibt glatte Kanten. Koordinaten
in den Funktionen laufen von 0 bis 1.
"""

import math
import pathlib

from PIL import Image, ImageChops, ImageDraw, ImageFont

ICON = 64                   # Standardgröße
SS = 8                      # Überabtastung
N = ICON * SS               # Zeichenfläche (wird je Symbol gesetzt)
ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "firmware" / "main" / "icons.c"
FONT = ROOT / "firmware" / "fonts" / "src" / "Montserrat-SemiBold.ttf"  # MIN/MAX, STOP
# Auto von hinten: Vorlage (16.12.2026), schwarz/weiß, ohne Antenne; Helligkeit wird Deckkraft
HECK = Image.open(ROOT / "tools" / "car" / "heck.png").convert("L").point(
    lambda v: max(0, min(255, round((v - 30) * 255 / 200))))
CANVAS = None              # Zeichenfläche des Symbols (car_rear setzt das Bild hinein)


def P(x, y):
    return (x * N, y * N)


def icon_hand(d):
    # Offene Hand, Handfläche nach vorn: vier Finger, Daumen links, darunter der Ballen
    r = W(0.07)
    for x0, top in ((0.30, 0.12), (0.43, 0.04), (0.56, 0.08), (0.69, 0.18)):
        d.rounded_rectangle([P(x0, top), P(x0 + 0.115, 0.60)], radius=r, fill=255)
    d.rounded_rectangle([P(0.29, 0.42), P(0.81, 0.96)], radius=W(0.18), fill=255)
    # Daumen: schräges Rechteck mit runden Enden
    d.line([P(0.17, 0.42), P(0.34, 0.66)], fill=255, width=W(0.12))
    for cx, cy in ((0.17, 0.42), (0.34, 0.66)):
        d.ellipse([P(cx - 0.06, cy - 0.06), P(cx + 0.06, cy + 0.06)], fill=255)


def W(w):
    return max(1, round(w * N))


def bolt(d, box=(0.0, 0.0, 1.0, 1.0)):
    x0, y0, x1, y1 = box
    pts = [(0.62, 0.02), (0.16, 0.58), (0.46, 0.58), (0.38, 0.98), (0.84, 0.40), (0.54, 0.40)]
    d.polygon([P(x0 + (x1 - x0) * x, y0 + (y1 - y0) * y) for x, y in pts], fill=255)


def icon_power(d):
    bolt(d, (0.08, 0.0, 0.92, 1.0))


def icon_consumption(d):
    # Straße in die Tiefe, darüber ein kleiner Blitz: Energie je Strecke
    w = 0.08
    d.line([P(0.06, 0.98), P(0.36, 0.42)], fill=255, width=W(w))
    d.line([P(0.94, 0.98), P(0.64, 0.42)], fill=255, width=W(w))
    for y0, y1 in ((0.86, 0.98), (0.62, 0.72), (0.46, 0.52)):
        d.line([P(0.5, y0), P(0.5, y1)], fill=255, width=W(0.06))
    bolt(d, (0.34, 0.0, 0.66, 0.34))


def icon_motor(d):
    # Zahnrad mit 8 Zähnen
    cx = cy = 0.5
    teeth, r_out, r_in = 8, 0.49, 0.37
    pts = []
    for i in range(teeth):
        a = 2 * math.pi * i / teeth
        half = math.pi / teeth
        for da, r in ((-half * 0.95, r_in), (-half * 0.45, r_out), (half * 0.45, r_out), (half * 0.95, r_in)):
            pts.append(P(cx + r * math.cos(a + da), cy + r * math.sin(a + da)))
    d.polygon(pts, fill=255)
    r = 0.16
    d.ellipse([P(cx - r, cy - r), P(cx + r, cy + r)], fill=0)


def icon_inverter(d):
    # Kasten mit Sinus: Gleich- zu Wechselstrom
    d.rounded_rectangle([P(0.04, 0.14), P(0.96, 0.86)], radius=W(0.14), outline=255, width=W(0.08))
    pts = [P(0.20 + 0.60 * i / 40, 0.5 - 0.18 * math.sin(2 * math.pi * i / 40)) for i in range(41)]
    d.line(pts, fill=255, width=W(0.08), joint="curve")


def icon_charger(d):
    # Kasten, darin Wechsel- über Gleichstrom, schräg getrennt: Bordlader (wandelt ~ in =)
    d.rounded_rectangle([P(0.04, 0.14), P(0.96, 0.86)], radius=W(0.14), outline=255, width=W(0.08))
    d.line([P(0.20, 0.80), P(0.80, 0.20)], fill=255, width=W(0.06))
    pts = [P(0.16 + 0.30 * i / 30, 0.36 - 0.09 * math.sin(2 * math.pi * i / 30)) for i in range(31)]
    d.line(pts, fill=255, width=W(0.07), joint="curve")
    for y in (0.60, 0.72):
        d.line([P(0.54, y), P(0.84, y)], fill=255, width=W(0.07))


def icon_coolant(d):
    # Zwei Wellen (Flüssigkeit) über dem liegenden Akku: Kühlmittel am Akku-Einlass
    for y in (0.22, 0.46):
        pts = [P(0.10 + 0.80 * i / 40, y - 0.08 * math.sin(2 * math.pi * 2 * i / 40)) for i in range(41)]
        d.line(pts, fill=255, width=W(0.08), joint="curve")
    battery_flat(d)


def battery_flat(d):
    # Liegender Akku unten im Symbol, gleich in allen Zeilen der Seite 3 beim Laden
    d.rounded_rectangle([P(0.08, 0.70), P(0.86, 0.98)], radius=W(0.05), outline=255, width=W(0.07))
    d.rectangle([P(0.86, 0.78), P(0.96, 0.90)], fill=255)
    d.rectangle([P(0.16, 0.78), P(0.60, 0.90)], fill=255)


def label_above(d, text):
    # Text mittig über dem liegenden Akku, so breit es geht
    size = N // 2
    while True:
        font = ImageFont.truetype(str(FONT), size)
        x0, y0, x1, y1 = d.textbbox((0, 0), text, font=font)
        if x1 - x0 <= 0.92 * N and y1 - y0 <= 0.50 * N:
            break
        size -= SS
    d.text(((N - (x1 - x0)) / 2 - x0, 0.33 * N - (y1 - y0) / 2 - y0), text, font=font, fill=255)


def icon_batt_min(d):
    battery_flat(d)
    label_above(d, "MIN")


def icon_batt_max(d):
    battery_flat(d)
    label_above(d, "MAX")


def icon_car_top(d):
    # Auto von oben, Front nach oben: Karosserie mit Spiegeln, Front- und Heckscheibe ausgespart
    d.rounded_rectangle([P(0.25, 0.03), P(0.75, 0.97)], radius=W(0.17), fill=255)
    for x0, x1 in ((0.13, 0.27), (0.73, 0.87)):  # Spiegel
        d.rounded_rectangle([P(x0, 0.30), P(x1, 0.37)], radius=W(0.03), fill=255)
    d.polygon([P(0.32, 0.42), P(0.68, 0.42), P(0.64, 0.29), P(0.36, 0.29)], fill=0)  # Frontscheibe
    d.polygon([P(0.34, 0.76), P(0.66, 0.76), P(0.63, 0.84), P(0.37, 0.84)], fill=0)  # Heckscheibe
    for x0, x1 in ((0.29, 0.32), (0.68, 0.71)):  # Seitenscheiben
        d.rectangle([P(x0, 0.45), P(x1, 0.72)], fill=0)


# ---------- Seite 1 rechts ----------

def icon_cam(d):
    # Kamera: Gehäuse, Sucherbuckel, Objektiv ausgespart
    d.rounded_rectangle([P(0.04, 0.28), P(0.96, 0.88)], radius=W(0.12), fill=255)
    d.rounded_rectangle([P(0.32, 0.14), P(0.68, 0.34)], radius=W(0.06), fill=255)
    r = 0.21
    d.ellipse([P(0.5 - r, 0.58 - r), P(0.5 + r, 0.58 + r)], fill=0)
    r = 0.12
    d.ellipse([P(0.5 - r, 0.58 - r), P(0.5 + r, 0.58 + r)], fill=255)


def icon_map(d):
    # Gefaltete Karte: drei Bahnen im Zickzack
    pts = [(0.04, 0.20), (0.34, 0.08), (0.66, 0.20), (0.96, 0.08), (0.96, 0.80), (0.66, 0.92),
           (0.34, 0.80), (0.04, 0.92)]
    d.polygon([P(x, y) for x, y in pts], fill=255)
    for x, y0, y1 in ((0.34, 0.08, 0.80), (0.66, 0.20, 0.92)):
        d.line([P(x, y0 + 0.04), P(x, y1 - 0.02)], fill=0, width=W(0.06))


def icon_limit_to(d):
    # Limit: waagerechter Strich oben, senkrechter Pfeil zeigt von unten hinauf darauf
    d.rounded_rectangle([P(0.10, 0.08), P(0.90, 0.20)], radius=W(0.05), fill=255)
    d.line([P(0.5, 0.94), P(0.5, 0.50)], fill=255, width=W(0.12))
    d.polygon([P(0.24, 0.58), P(0.76, 0.58), P(0.5, 0.30)], fill=255)


# ---------- Grund der Tempomat-Regelung (144 px) ----------

def car_rear(d, x0, y0, x1, y1):
    # Auto von hinten (tools/car/heck.png, Helligkeit = Deckkraft) in die Box, Seitenverhältnis bleibt
    k = min((x1 - x0) * N / HECK.width, (y1 - y0) * N / HECK.height)
    w, h = round(HECK.width * k), round(HECK.height * k)
    car = HECK.resize((w, h), Image.LANCZOS)
    x = round(x0 * N + ((x1 - x0) * N - w) / 2)
    y = round(y0 * N + ((y1 - y0) * N - h) / 2)
    CANVAS.paste(ImageChops.lighter(CANVAS.crop((x, y, x + w, y + h)), car), (x, y))


def lane_lines(d, xs=(0.30, 0.70)):
    for x in xs:
        for y in (0.04, 0.38, 0.72):
            d.line([P(x, y), P(x, y + 0.22)], fill=255, width=W(0.04))


def icon_car(d):
    # Vorausfahrendes Fahrzeug
    car_rear(d, 0.08, 0.17, 0.92, 0.83)


def icon_car_two(d):
    # Fahrzeug vor dem Vordermann: kleines Auto hinter dem großen
    car_rear(d, 0.30, 0.04, 0.70, 0.36)
    car_rear(d, 0.08, 0.36, 0.92, 0.96)


def icon_car_left(d):
    # Fahrzeug links neben der eigenen Spur
    lane_lines(d, (0.62,))
    car_rear(d, 0.02, 0.26, 0.54, 0.70)


def icon_car_right(d):
    lane_lines(d, (0.38,))
    car_rear(d, 0.46, 0.26, 0.98, 0.70)


def curved_arrow(d, pts, width, head):
    d.line([P(*p) for p in pts], fill=255, width=W(width), joint="curve")
    (xa, ya), (xb, yb) = pts[-2], pts[-1]
    a = math.atan2(yb - ya, xb - xa)
    tip = (xb + math.cos(a) * head, yb + math.sin(a) * head)
    l = (xb + math.cos(a + 2.2) * head * 0.9, yb + math.sin(a + 2.2) * head * 0.9)
    r = (xb + math.cos(a - 2.2) * head * 0.9, yb + math.sin(a - 2.2) * head * 0.9)
    d.polygon([P(*tip), P(*l), P(*r)], fill=255)


def icon_cutin(d):
    # Einscherer: Auto vorn links, Bogenpfeil herüber in die eigene Spur (nach unten)
    car_rear(d, 0.02, 0.04, 0.44, 0.40)
    pts = [(0.30, 0.42)] + [(0.30 + 0.34 * math.sin(math.pi / 2 * t), 0.46 + 0.30 * (1 - math.cos(math.pi / 2 * t)))
                            for t in [i / 12 for i in range(13)]] + [(0.64, 0.82)]
    curved_arrow(d, pts, 0.08, 0.15)


def icon_cutout(d):
    # Vordermann schert aus: Auto in der Mitte, Bogenpfeil nach rechts vorn hinaus
    car_rear(d, 0.26, 0.56, 0.74, 0.96)
    pts = [(0.5, 0.50)] + [(0.5 + 0.30 * (1 - math.cos(math.pi / 2 * t)), 0.46 - 0.30 * math.sin(math.pi / 2 * t))
                           for t in [i / 12 for i in range(13)]] + [(0.86, 0.16)]
    curved_arrow(d, pts, 0.08, 0.15)


def icon_stop(d):
    # Stoppschild: Achteck, "STOP" ausgespart
    r = 0.48
    pts = [P(0.5 + r * math.cos(math.pi / 8 + i * math.pi / 4), 0.5 + r * math.sin(math.pi / 8 + i * math.pi / 4))
           for i in range(8)]
    d.polygon(pts, fill=255)
    font = ImageFont.truetype(str(FONT), round(0.26 * N))
    x0, y0, x1, y1 = d.textbbox((0, 0), "STOP", font=font)
    d.text(((N - (x1 - x0)) / 2 - x0, (N - (y1 - y0)) / 2 - y0), "STOP", font=font, fill=0)


def icon_light(d):
    # Ampel: Gehäuse, drei Lichter ausgespart, das obere gefüllt
    d.rounded_rectangle([P(0.30, 0.02), P(0.70, 0.98)], radius=W(0.12), fill=255)
    for i, y in enumerate((0.19, 0.50, 0.81)):
        r = 0.12
        d.ellipse([P(0.5 - r, y - r), P(0.5 + r, y + r)], fill=0)
        if i == 0:
            r = 0.07
            d.ellipse([P(0.5 - r, y - r), P(0.5 + r, y + r)], fill=255)


def icon_obstacle(d):
    # Hindernis: Warndreieck mit Ausrufezeichen
    d.polygon([P(0.5, 0.06), P(0.97, 0.92), P(0.03, 0.92)], fill=255)
    d.polygon([P(0.5, 0.24), P(0.82, 0.83), P(0.18, 0.83)], fill=0)
    d.rounded_rectangle([P(0.455, 0.38), P(0.545, 0.66)], radius=W(0.04), fill=255)
    r = 0.05
    d.ellipse([P(0.5 - r, 0.74 - r), P(0.5 + r, 0.74 + r)], fill=255)


def icon_curve(d):
    # Kurventempo: Straße mit Rechtskurve, Pfeil
    pts = [(0.30, 0.96)] + [(0.30 + 0.38 * (1 - math.cos(math.pi / 2 * t)), 0.62 - 0.40 * math.sin(math.pi / 2 * t))
                            for t in [i / 16 for i in range(17)]]
    curved_arrow(d, pts, 0.13, 0.20)


def icon_lane_change(d):
    # Spurwechsel: Spurlinie in der Mitte, Pfeil von links unten nach rechts oben
    lane_lines(d, (0.5,))
    pts = [(0.25, 0.96), (0.25, 0.70)] + [(0.25 + 0.42 * (1 - math.cos(math.pi * t)) / 2, 0.70 - 0.40 * t)
                                         for t in [i / 16 for i in range(1, 17)]] + [(0.67, 0.24)]
    curved_arrow(d, pts, 0.10, 0.17)


def icon_fleet(d):
    # Flottentempo: Tacho mit Zeiger
    d.arc([P(0.04, 0.10), P(0.96, 1.02)], 180, 360, fill=255, width=W(0.10))
    for k in range(5):
        a = math.pi + k * math.pi / 4
        d.line([P(0.5 + 0.30 * math.cos(a), 0.56 + 0.30 * math.sin(a)),
                P(0.5 + 0.38 * math.cos(a), 0.56 + 0.38 * math.sin(a))], fill=255, width=W(0.05))
    d.line([P(0.5, 0.56), P(0.74, 0.30)], fill=255, width=W(0.08))
    r = 0.08
    d.ellipse([P(0.5 - r, 0.56 - r), P(0.5 + r, 0.56 + r)], fill=255)
    d.rectangle([P(0.20, 0.72), P(0.80, 0.80)], fill=255)


def icon_pedestrian(d):
    # Fußgänger im Schritt
    r = 0.09
    d.ellipse([P(0.52 - r, 0.10 - r), P(0.52 + r, 0.10 + r)], fill=255)
    w = W(0.10)
    d.line([P(0.50, 0.26), P(0.44, 0.58)], fill=255, width=w)  # Rumpf
    d.line([P(0.44, 0.58), P(0.62, 0.76), P(0.60, 0.96)], fill=255, width=w, joint="curve")
    d.line([P(0.44, 0.58), P(0.32, 0.78), P(0.18, 0.90)], fill=255, width=w, joint="curve")
    d.line([P(0.50, 0.30), P(0.68, 0.46), P(0.80, 0.42)], fill=255, width=W(0.08), joint="curve")
    d.line([P(0.48, 0.32), P(0.32, 0.44), P(0.24, 0.58)], fill=255, width=W(0.08), joint="curve")


ICONS = [
    ("power", icon_power, ICON),
    ("consumption", icon_consumption, ICON),
    ("motor", icon_motor, ICON),
    ("inverter", icon_inverter, ICON),
    ("batt_min", icon_batt_min, ICON),
    ("batt_max", icon_batt_max, ICON),
    ("charger", icon_charger, ICON),  # Seite 3 beim Laden statt Motor (Bordlader)
    ("coolant", icon_coolant, ICON),  # Seite 3 beim Laden statt Inverter (Kühlmittel am Akku)
    ("hand", icon_hand, 320),  # Warnung "Hände ans Lenkrad", groß über der Anzeige
    ("car_top", icon_car_top, 96),  # Totwinkel: Auto neben einem
    # Seite 1 rechts: Ecksymbole an den Schildern
    ("cam", icon_cam, 40),
    ("map", icon_map, 40),
    ("limit_to", icon_limit_to, 40),
    # Seite 1 rechts unten: worauf der Tempomat regelt (DAS_ACC_report), Kollisionswarnung
    ("acc_car", icon_car, 144),
    ("acc_car_two", icon_car_two, 144),
    ("acc_car_left", icon_car_left, 144),
    ("acc_car_right", icon_car_right, 144),
    ("acc_cutin", icon_cutin, 144),
    ("acc_cutout", icon_cutout, 144),
    ("acc_stop", icon_stop, 144),
    ("acc_light", icon_light, 144),
    ("acc_obstacle", icon_obstacle, 144),
    ("acc_curve", icon_curve, 144),
    ("acc_lane_change", icon_lane_change, 144),
    ("acc_fleet", icon_fleet, 144),
    ("acc_pedestrian", icon_pedestrian, 144),
]


def main():
    lines = ["// Erzeugt von tools/make_icons.py, nicht von Hand ändern.", '#include "lvgl.h"', ""]
    global N, CANVAS
    for name, fn, size in ICONS:
        N = size * SS
        img = Image.new("L", (N, N), 0)
        CANVAS = img
        fn(ImageDraw.Draw(img))
        img = img.resize((size, size), Image.LANCZOS)
        data = img.tobytes()
        lines.append(f"static const uint8_t td_icon_{name}_map[] = {{")
        for i in range(0, len(data), 32):
            lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 32]) + ",")
        lines += ["};", "",
                  f"const lv_image_dsc_t td_icon_{name} = {{",
                  "    .header.magic = LV_IMAGE_HEADER_MAGIC,",
                  "    .header.cf = LV_COLOR_FORMAT_A8,",
                  f"    .header.w = {size},", f"    .header.h = {size},", f"    .header.stride = {size},",
                  f"    .data_size = sizeof(td_icon_{name}_map),", f"    .data = td_icon_{name}_map,",
                  "};", ""]
    OUT.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    print(f"{OUT} ({len(ICONS)} Symbole)")


if __name__ == "__main__":
    main()

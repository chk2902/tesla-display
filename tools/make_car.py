"""Erzeugt das Autobild fuer die Anzeige "Fahrt" (in P statt der Geschwindigkeit) aus tools/car/tesla.jpg.

Uebernommen aus wallbox-display/tools/make_cars.py, dort fuer 180 px Breite.

Edge stellt den Hintergrund frei (vom Rand her zusammenhaengend, beim weissen samt hellem Schatten), schneidet das Auto
aus und verkleinert es. Daraus wird ein RGB565A8-Bild fuer LVGL, dazu eine Vorschau auf Schwarz in build/car/.
Aufruf: py -I tools/make_car.py
"""
import base64
import html
import json
import pathlib
import struct
import subprocess
import tempfile
import zlib

TOOLS = pathlib.Path(__file__).resolve().parent
TARGET = TOOLS.parent / "firmware" / "main"
PREVIEW = TOOLS.parent / "build" / "car"     # Vorschau auf Schwarz, nur zum Ansehen
EDGE = r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe"
# Groessen: Name-Zusatz -> (Breite, Hoehe, Datei)
SIZES = {
    "": (460, 300, "car_image.c"),            # in P statt der Geschwindigkeit; Bildschirm 480, Rand fuer den Pixel-Shift,
                                              # unter den Blinkerpfeilen
    "_charge": (360, 300, "car_image_charge.c"),  # Lade-Animation: rechts Platz fuer das Kabel
}

# Hintergrund: hell und kaum farbig oder (dark) fast schwarz; erode = so viele Pixel des Autos am Rand fallen weg (gegen hellen Saum)
SCRIPT = """
const done = [];
function convert(name, image, settings, maxWidth, maxHeight) {
  const w = image.naturalWidth, h = image.naturalHeight;
  const canvas = new OffscreenCanvas(w, h), context = canvas.getContext('2d');
  context.drawImage(image, 0, 0);
  const data = context.getImageData(0, 0, w, h), p = data.data;
  const light = i => {
    const r = p[4 * i], g = p[4 * i + 1], b = p[4 * i + 2];
    if (settings.dark !== undefined) return Math.max(r, g, b) <= settings.dark;
    return Math.min(r, g, b) >= settings.light && Math.max(r, g, b) - Math.min(r, g, b) <= settings.gray;
  };
  const background = new Uint8Array(w * h), stack = [];
  const push = i => { if (!background[i] && light(i)) { background[i] = 1; stack.push(i); } };
  for (let x = 0; x < w; x++) { push(x); push((h - 1) * w + x); }
  for (let y = 0; y < h; y++) { push(y * w); push(y * w + w - 1); }
  while (stack.length) {
    const i = stack.pop(), x = i % w;
    if (x > 0) push(i - 1);
    if (x < w - 1) push(i + 1);
    if (i >= w) push(i - w);
    if (i < w * (h - 1)) push(i + w);
  }
  let mask = background;
  for (let step = 0; step < settings.erode; step++) {
    const next = mask.slice();
    for (let i = 0; i < w * h; i++) {
      const x = i % w;
      if (!mask[i] && ((x > 0 && mask[i - 1]) || (x < w - 1 && mask[i + 1]) || (i >= w && mask[i - w]) || (i < w * (h - 1) && mask[i + w]))) next[i] = 1;
    }
    mask = next;
  }
  let left = w, top = h, right = -1, bottom = -1;
  for (let i = 0; i < w * h; i++) {
    if (mask[i]) { p[4 * i + 3] = 0; continue; }
    const x = i % w, y = (i - x) / w;
    left = Math.min(left, x); right = Math.max(right, x); top = Math.min(top, y); bottom = Math.max(bottom, y);
  }
  context.putImageData(data, 0, 0);
  const cw = right - left + 1, ch = bottom - top + 1;
  const scale = Math.min(maxWidth / cw, maxHeight / ch);
  const tw = Math.round(cw * scale) & ~1, th = Math.round(ch * scale) & ~1;
  // in Schritten verkleinern, sonst flimmern feine Linien
  let source = canvas, sx = left, sy = top, sw = cw, sh = ch;
  while (sw / 2 > tw) {
    const half = new OffscreenCanvas(Math.ceil(sw / 2), Math.ceil(sh / 2)), hc = half.getContext('2d');
    hc.imageSmoothingQuality = 'high';
    hc.drawImage(source, sx, sy, sw, sh, 0, 0, half.width, half.height);
    source = half; sx = 0; sy = 0; sw = half.width; sh = half.height;
  }
  const target = new OffscreenCanvas(tw, th), tc = target.getContext('2d');
  tc.imageSmoothingQuality = 'high';
  tc.drawImage(source, sx, sy, sw, sh, 0, 0, tw, th);
  const out = tc.getImageData(0, 0, tw, th).data;
  let hex = '';
  for (const v of out) hex += v.toString(16).padStart(2, '0');
  done.push({name, w: tw, h: th, hex});
}
"""

SETTINGS = {
    "tesla": {"dark": 18, "erode": 1},
    # Ladesäule rechts in der Lade-Animation (Bild aus ChatGPT, von chk); eigene Größe und Datei
    "supercharger": {"dark": 18, "erode": 1, "prefix": "img_",
                     "sizes": {"": (160, 243, "charger_image.c")}},  # 1,5 x Autohöhe (chk)
}


def png(path, width, height, rgb):
    raw = b"".join(b"\0" + bytes(rgb[y * width * 3:(y + 1) * width * 3]) for y in range(height))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def c_bytes(values):
    return ",\n".join("    " + ", ".join(f"0x{v:02x}" for v in values[i:i + 24]) for i in range(0, len(values), 24))


def main():
    files = sorted(f for f in (TOOLS / "car").iterdir() if f.suffix in (".jpg", ".png"))
    images = "".join(f'<img id="{f.stem}" src="data:image/{"png" if f.suffix == ".png" else "jpeg"};base64,{base64.b64encode(f.read_bytes()).decode()}">' for f in files)
    jobs = {}  # Name im C-Code -> Datei
    calls = ""
    for f in files:
        settings = SETTINGS[f.stem]
        for suffix, (w, h, file) in settings.get("sizes", SIZES).items():
            name = settings.get("prefix", "car_") + f.stem + suffix
            jobs[name] = file
            calls += f'convert("{name}", document.getElementById("{f.stem}"), {json.dumps(settings)}, {w}, {h});'
    script = SCRIPT
    page_text = (f'<!DOCTYPE html><body>{images}<pre id="out"></pre><script>{script}'
                 f'window.addEventListener("load", () => {{ {calls} document.getElementById("out").textContent = JSON.stringify(done); }});'
                 '</script>')
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as folder:
        page = pathlib.Path(folder, "c.html")
        page.write_text(page_text, encoding="utf-8")
        result = subprocess.run([EDGE, "--headless", "--disable-gpu", f"--user-data-dir={folder}/p", "--virtual-time-budget=20000",
                                 "--dump-dom", page.as_uri()], check=True, capture_output=True, timeout=120, text=True, encoding="utf-8")
    text = result.stdout
    start = text.index('<pre id="out">') + len('<pre id="out">')
    cars = json.loads(html.unescape(text[start:text.index("</pre>", start)]))
    assert len(cars) == len(jobs), cars

    outputs = {file: ["// Erzeugt von tools/make_car.py, nicht von Hand aendern", '#include "lvgl.h"', ""]
               for file in jobs.values()}
    for car in cars:
        out = outputs[jobs[car["name"]]]
        name, w, h = car["name"], car["w"], car["h"]
        rgba = bytes.fromhex(car["hex"])
        colors, alphas, preview = [], [], bytearray()
        for i in range(w * h):
            r, g, b, a = rgba[4 * i:4 * i + 4]
            value = (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3
            colors += [value & 0xFF, value >> 8]
            alphas.append(a)
            preview += bytes(v * a // 255 for v in (r, g, b))
        PREVIEW.mkdir(parents=True, exist_ok=True)
        png(PREVIEW / f"{car['name']}.png", w, h, preview)
        out += [f"static const uint8_t {name}_map[] = {{", c_bytes(colors + alphas), "};", "",
                f"const lv_image_dsc_t {name} = {{", "    .header.magic = LV_IMAGE_HEADER_MAGIC,",
                "    .header.cf = LV_COLOR_FORMAT_RGB565A8,", f"    .header.w = {w},", f"    .header.h = {h},",
                f"    .header.stride = {w * 2},", f"    .data_size = sizeof({name}_map),", f"    .data = {name}_map,", "};", ""]
        print(name, w, h)
    for file, out in outputs.items():
        (TARGET / file).write_text("\n".join(out), encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

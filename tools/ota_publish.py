"""Firmware für das Update aus dem Internet bereitstellen (Weg über den Handy-Hotspot).

Gegenstück zu common/components/td_core/ota_pull.c. Kopiert die drei Firmware-Dateien in den
Google-Drive-Ordner (Meine Ablage\\public\\tesla-display), schreibt die mit dem OTA-Passwort
unterschriebene Inhaltsliste dazu, wartet, bis Google Drive sie unter den Freigabelinks
ausliefert, und zeigt die Rückmeldungen der Boards (ntfy.sh). Die Boards holen sich ihre
Firmware, sobald das Auto in P steht und der Hotspot an ist. Anleitung: docs/update-unterwegs.md.

  tools\\ota_publish.cmd            alle drei bereitstellen, dann Rückmeldungen ansehen
  tools\\ota_publish.cmd --watch    nur Rückmeldungen ansehen
  tools\\ota_publish.cmd --init     Ordner und Platzhalter anlegen (für die Freigabelinks)
  tools\\ota_publish.cmd --ntfy     Link zum Abonnieren der Rückmeldungen (ntfy-App)
  --umzug https://...              Inhaltsliste zieht um (Boards merken sich die neue Adresse)

Es wird nicht gebaut: vorher firmware\\build-all.ps1 -Profiles receiver-drive,receiver-power,can.
Immer alle drei: Gateway und Displays müssen zur selben Paketversion passen.

Einstellungen (nicht im Repo):
  can-gateway/sdkconfig.local   CONFIG_TD_OTA_PASSWORD, CONFIG_TD_UPDATE_URL (Link der
                                Inhaltsliste), CONFIG_TD_NTFY_TOPIC, CONFIG_TD_HOTSPOT_*
  tools/ota_publish.local       je Zeile <Name>=<Freigabelink der .bin>, Namen gateway,
                                anzeige-links, anzeige-rechts; optional ordner=<Pfad>
"""

import argparse
import datetime
import hashlib
import hmac
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ota  # noqa: E402  (load_image, TARGETS, read_cfg)

ROOT = ota.ROOT
LOCAL = os.path.join(ROOT, "can-gateway", "sdkconfig.local")
LINKS = os.path.join(ROOT, "tools", "ota_publish.local")
SUBDIR = os.path.join("public", "tesla-display")
MANIFEST = "inhalt.txt"
ORDER = ["links", "rechts", "gateway"]  # Reihenfolge in der Liste
WATCH_S = 30 * 60
ELF_DIR = os.path.join(ROOT, "build-elf")  # für tools/absturz.py, nicht im Repo
ELF_KEEP = 8  # je Ziel


def direct(url):
    """Google-Drive-Freigabelink ("Jeder mit dem Link") zum direkten Herunterladen."""
    m = re.search(r"/file/d/([\w-]+)", url) or re.search(r"[?&]id=([\w-]+)", url)
    if m:
        return f"https://drive.google.com/uc?export=download&id={m.group(1)}"
    return url


def read_local():
    vals = {}
    try:
        with open(LINKS, encoding="utf-8") as f:
            for line in f:
                m = re.match(r"\s*([\w-]+)\s*=\s*(.+?)\s*$", line)
                if m and not line.lstrip().startswith("#"):
                    vals[m.group(1)] = m.group(2)
    except OSError:
        pass
    return vals


def read_links():
    return {k: direct(v) for k, v in read_local().items() if v.startswith("https://")}


def drive_root():
    """Meine Ablage von Google Drive für Desktop. Gespiegelt liegt sie im Benutzerordner, gestreamt
    auf dem Laufwerk mit der Bezeichnung "Google Drive" (Buchstabe frei wählbar)."""
    home = os.path.expanduser("~")
    for name in ("Meine Ablage", "My Drive"):
        if os.path.isdir(os.path.join(home, name)):
            return os.path.join(home, name)
    if os.name == "nt":
        import ctypes
        import string
        for d in string.ascii_uppercase:
            buf = ctypes.create_unicode_buffer(261)
            if ctypes.windll.kernel32.GetVolumeInformationW(f"{d}:\\", buf, 261, None, None, None,
                                                            None, 0) and buf.value == "Google Drive":
                for name in ("Meine Ablage", "My Drive"):
                    if os.path.isdir(f"{d}:\\{name}"):
                        return f"{d}:\\{name}"
    return None


def folder():
    override = read_local().get("ordner")
    if override:
        return override
    root = drive_root()
    if not root:
        sys.exit("Google Drive (Meine Ablage) nicht gefunden: läuft Google Drive für Desktop? "
                 f"Sonst ordner=<Pfad> in {LINKS}")
    return os.path.join(root, SUBDIR)


def fetch(url, timeout=60):
    req = urllib.request.Request(url, headers={"User-Agent": "tesla-display-ota"})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read()


def init():
    path = folder()
    os.makedirs(path, exist_ok=True)
    for name in [MANIFEST] + [ota.TARGETS[t][0] + ".bin" for t in ORDER]:
        p = os.path.join(path, name)
        if not os.path.exists(p):
            with open(p, "wb") as f:
                f.write(b"Platzhalter\n")
    print(f"Ordner {path}")
    print("Für diese vier Dateien in Google Drive je einen Link freigeben (\"Jeder mit dem Link\"):")
    print(f"  {MANIFEST}  -> can-gateway/sdkconfig.local: CONFIG_TD_UPDATE_URL=\"<Link>\"")
    for t in ORDER:
        n = ota.TARGETS[t][0]
        print(f"  {n}.bin  -> tools/ota_publish.local: {n}=<Link>")
    print("Die Links dürfen in der Form .../file/d/<ID>/view stehen; das Skript wandelt sie um.")


def git_stand():
    try:
        rev = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"],
                             capture_output=True, text=True).stdout.strip()
        dirty = subprocess.run(["git", "-C", ROOT, "status", "--porcelain", "--untracked-files=no"],
                               capture_output=True, text=True).stdout.strip()
        return rev + ("+" if dirty else "")
    except OSError:
        return "?"


def keep_elf(name, path, image):
    """Hebt die .elf zur veröffentlichten Firmware auf: Nur mit ihr lassen sich die Adressen einer
    Absturzmeldung auflösen, und der nächste Build überschreibt sie."""
    elf = os.path.splitext(path)[0] + ".elf"
    try:
        with open(elf, "rb") as f:
            passt = hashlib.sha256(f.read()).digest() == image[0xB0:0xD0]
        if not passt:
            print(f"Hinweis: {elf} passt nicht zur Firmware, nicht aufgehoben")
            return
        os.makedirs(ELF_DIR, exist_ok=True)
        shutil.copyfile(elf, os.path.join(ELF_DIR, f"{name}-{image[0xB0:0xB4].hex()}.elf"))
        alt = sorted((os.path.join(ELF_DIR, n) for n in os.listdir(ELF_DIR)
                      if re.fullmatch(re.escape(name) + r"-[0-9a-f]{8}\.elf", n)),
                     key=os.path.getmtime, reverse=True)
        for p in alt[ELF_KEEP:]:
            os.remove(p)
    except OSError as e:
        print(f"Hinweis: .elf für {name} nicht aufgehoben ({e})")


def publish(password, umzug, bins):
    links = read_links()
    lines = ["td-manifest 1",
             f"stand {datetime.datetime.now():%Y-%m-%d %H:%M} {git_stand()}"]
    images = {}
    for t in ORDER:
        name, path = ota.TARGETS[t]
        path = bins.get(t, path)
        if name not in links:
            sys.exit(f"Freigabelink für {name} fehlt in {LINKS} (erst --init)")
        image = ota.load_image(path, name)
        images[name] = image
        keep_elf(name, path, image)
        kennung = image[0xB0:0xB4].hex()
        lines.append(f"ziel {name} {kennung} {len(image)} {hashlib.sha256(image).hexdigest()} "
                     f"{links[name]}")
    if umzug:
        lines.append(f"umzug {direct(umzug)}")
    body = ("\n".join(lines) + "\n").encode()
    sig = hmac.new(password.encode(), body, hashlib.sha256).hexdigest()
    manifest = body + f"sig {sig}\n".encode()

    path = folder()
    if not os.path.isdir(path):
        sys.exit(f"Ordner {path} fehlt (erst --init)")
    for name, image in images.items():
        # an Ort und Stelle überschreiben: Datei-ID und Freigabelink bleiben gleich
        with open(os.path.join(path, name + ".bin"), "wb") as f:
            f.write(image)
    with open(os.path.join(path, MANIFEST), "wb") as f:
        f.write(manifest)
    print(manifest.decode().replace(sig, sig[:12] + "..."), end="")
    return manifest, images, links


def wait_dropbox(url, manifest, images, links):
    """Wartet, bis Google Drive die neuen Dateien unter den Links ausliefert."""
    print("warte, bis Google Drive die Dateien ausliefert ...", flush=True)
    end = time.time() + 300
    todo = {MANIFEST: (url, manifest)}
    todo.update({n: (links[n], img) for n, img in images.items()})
    while todo and time.time() < end:
        for n, (u, want) in list(todo.items()):
            try:
                if hashlib.sha256(fetch(u)).digest() == hashlib.sha256(want).digest():
                    print(f"  {n}: ok")
                    del todo[n]
            except (urllib.error.URLError, OSError):
                pass
        if todo:
            time.sleep(10)
    if todo:
        sys.exit(f"Google Drive liefert nach 5 Minuten noch nicht aus: {', '.join(todo)} "
                 "(synchronisiert Google Drive für Desktop? Links für jeden mit dem Link frei?)")


def watch(topic, want, since):
    """Rückmeldungen der Boards; want: Name -> Kennung (leer = nur ansehen)."""
    if not topic:
        sys.exit("kein CONFIG_TD_NTFY_TOPIC in can-gateway/sdkconfig.local")
    print("Rückmeldungen der Boards (Auto in P, Hotspot an; Strg+C beendet):", flush=True)
    seen = set()
    done = set()
    end = time.time() + WATCH_S
    while time.time() < end:
        try:
            raw = fetch(f"https://ntfy.sh/{topic}/json?poll=1&since={since}", timeout=30)
        except (urllib.error.URLError, OSError) as e:
            print(f"ntfy.sh nicht erreichbar: {e}")
            raw = b""
        for line in raw.decode("utf-8", "replace").splitlines():
            try:
                m = json.loads(line)
            except ValueError:
                continue
            if m.get("event") != "message" or m.get("id") in seen:
                continue
            seen.add(m.get("id"))
            t = datetime.datetime.fromtimestamp(m.get("time", 0))
            msg = m.get("message", "")
            print(f"{t:%H:%M:%S} {msg}", flush=True)
            name = msg.split(":", 1)[0]
            if name in want and f"Kennung {want[name]}" in msg and (
                    "aktuell" in msg or "bestätigt" in msg):
                done.add(name)
        if want and done >= set(want):
            print("fertig: alle drei laufen mit der neuen Firmware")
            return 0
        time.sleep(10)
    if want:
        print("noch nicht gemeldet:", ", ".join(sorted(set(want) - done)))
        return 1
    return 0


def main():
    ap = argparse.ArgumentParser(description="Firmware für das Update aus dem Internet bereitstellen")
    ap.add_argument("--watch", action="store_true", help="nur Rückmeldungen ansehen")
    ap.add_argument("--init", action="store_true", help="Ordner und Platzhalter anlegen")
    ap.add_argument("--ntfy", action="store_true", help="Link zum Abonnieren der Rückmeldungen")
    ap.add_argument("--umzug", help="neue Adresse der Inhaltsliste")
    ap.add_argument("--bin", action="append", default=[], metavar="ZIEL=PFAD",
                    help="andere Firmware für links/rechts/gateway (Test)")
    ap.add_argument("--since", default="1h", help="Rückmeldungen ab (ntfy: 1h, 10m, Unix-Zeit)")
    a = ap.parse_args()

    if a.init:
        init()
        return 0
    topic = ota.read_cfg(LOCAL, "CONFIG_TD_NTFY_TOPIC")
    if a.ntfy:
        if not topic:
            sys.exit("kein CONFIG_TD_NTFY_TOPIC in can-gateway/sdkconfig.local")
        print(f"ntfy-App: + , Thema {topic}, Server ntfy.sh  (oder https://ntfy.sh/{topic})")
        return 0
    if a.watch:
        return watch(topic, {}, a.since)

    password = ota.read_cfg(LOCAL, "CONFIG_TD_OTA_PASSWORD")
    url = ota.read_cfg(LOCAL, "CONFIG_TD_UPDATE_URL")
    if not password or not url:
        sys.exit("CONFIG_TD_OTA_PASSWORD oder CONFIG_TD_UPDATE_URL fehlt in can-gateway/sdkconfig.local")
    since = int(time.time())
    bins = dict(b.split("=", 1) for b in a.bin)
    if set(bins) - set(ORDER):
        sys.exit("--bin: Ziel links, rechts oder gateway")
    manifest, images, links = publish(password, a.umzug, bins)
    wait_dropbox(direct(url), manifest, images, links)
    want = {n: img[0xB0:0xB4].hex() for n, img in images.items()}
    return watch(topic, want, since)


if __name__ == "__main__":
    sys.exit(main())

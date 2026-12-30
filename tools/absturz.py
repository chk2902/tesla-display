"""Absturzmeldung des Gateways auflösen (can-gateway/main/crash.c).

  py -I tools\\absturz.py "gateway: ABSTURZ a0fe1aca hotspot/1 LoadProhibited 00000000: 42012345 ..."

Braucht die .elf der gemeldeten Kennung: tools/ota_publish.py hebt sie in build-elf/ auf.
"""

import glob
import hashlib
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ADDR2LINE = "xtensa-esp32s3-elf-addr2line"


def find_addr2line():
    """Im PATH (nach tools/umgebung.ps1), sonst in den üblichen Werkzeugordnern von ESP-IDF."""
    im_pfad = shutil.which(ADDR2LINE)
    if im_pfad:
        return im_pfad
    ordner = [os.environ.get("IDF_TOOLS_PATH"), os.path.join(os.path.dirname(ROOT), ".espressif"),
              r"C:\Espressif", os.path.join(os.path.expanduser("~"), ".espressif")]
    for o in filter(None, ordner):
        treffer = sorted(glob.glob(os.path.join(o, "tools", "xtensa-esp-elf", "*", "xtensa-esp-elf", "bin",
                                                ADDR2LINE + "*")))
        if treffer:
            return treffer[-1]
    return None


def find_elf(kennung):
    kandidaten = glob.glob(os.path.join(ROOT, "build-elf", f"*-{kennung}.elf"))
    kandidaten.append(os.path.join(ROOT, "can-gateway", "build", "tesla_can_gateway.elf"))
    for p in kandidaten:
        if os.path.isfile(p):
            with open(p, "rb") as f:
                if hashlib.sha256(f.read()).hexdigest().startswith(kennung):
                    return p
    return None


def main():
    m = re.search(r"ABSTURZ ([0-9a-f]{8}) (.+?) ([0-9a-f]{8}):((?: [0-9a-f]{8})+)", " ".join(sys.argv[1:]))
    if not m:
        sys.exit(__doc__)
    kennung, wo, vaddr, kette = m.groups()
    elf = find_elf(kennung)
    if not elf:
        sys.exit(f"keine .elf zur Kennung {kennung} in build-elf/ (Firmware nicht von diesem Rechner?)")
    addr2line = find_addr2line()
    if not addr2line:
        sys.exit(f"{ADDR2LINE} nicht gefunden (vorher . .\\tools\\umgebung.ps1)")
    print(f"{wo}, Zugriff auf 0x{vaddr}\n{elf}")
    r = subprocess.run([addr2line, "-pfiaC", "-e", elf] + ["0x" + a for a in kette.split()],
                       capture_output=True, text=True, encoding="utf-8", errors="replace")
    print(r.stdout or r.stderr)
    return r.returncode


if __name__ == "__main__":
    sys.exit(main())

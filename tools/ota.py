"""Firmware-Update von Gateway und Displays über das WLAN des Gateways.

Gegenstück zu can-gateway/main/ota.c (Gateway, öffnet das WLAN) und firmware/main/ota_join.c
(Displays). Ablauf: mit dem WLAN des Gateways verbinden (netsh, Windows), Firmware hochladen,
Neustart abwarten, prüfen, dass die neue Firmware läuft und sich bestätigt, zurück ins vorige
WLAN. Das Auto muss wach sein (Gateway-Strom per USB aus der 12-V-Steckdose) und in P stehen.

Die Displays sind nicht ständig im WLAN: Sucht das Skript sie (GET /?anzeigen am Gateway),
wählen sie sich für 10 Minuten ein. Welches Gerät welches Display ist, sagt dessen Infozeile.
Ein Update nur des Gateways lässt sie draußen.

Gateway und Displays immer zusammen aktualisieren (alle), sobald sich das ESP-NOW-Paket
geändert hat: Bis alle gleich weit sind, zeigen die Displays nichts an, kommen aber ins
Update-WLAN.

  tools\\ota.cmd                  Gateway  (can-gateway\\build\\tesla_can_gateway.bin)
  tools\\ota.cmd links            linkes Display  (firmware\\build-receiver-drive\\tesla_display.bin)
  tools\\ota.cmd rechts           rechtes Display (firmware\\build-receiver-power\\tesla_display.bin)
  tools\\ota.cmd anzeigen         beide Displays
  tools\\ota.cmd alle             beide Displays, dann das Gateway
  tools\\ota.cmd --info           nur anzeigen, was wo läuft
  tools\\ota.cmd links --bin x.bin  andere Firmware
  --no-wlan                      Laptop ist schon im Gateway-WLAN

Es wird nicht gebaut: vorher firmware\\build-all.ps1 -Profiles receiver-drive,receiver-power,can.
Passwort und Name des WLANs: can-gateway/sdkconfig.local bzw. Kconfig (td-gateway).
"""

import argparse
import os
import re
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GW = os.path.join(ROOT, "can-gateway")
FW = os.path.join(ROOT, "firmware")
GW_IP = "192.168.4.1"

# Ziel: (Name in der Infozeile, Firmware)
TARGETS = {
    "gateway": ("gateway", os.path.join(GW, "build", "tesla_can_gateway.bin")),
    "links": ("anzeige-links", os.path.join(FW, "build-receiver-drive", "tesla_display.bin")),
    "rechts": ("anzeige-rechts", os.path.join(FW, "build-receiver-power", "tesla_display.bin")),
}
GROUPS = {"anzeigen": ["links", "rechts"], "alle": ["links", "rechts", "gateway"]}


def read_cfg(path, key):
    try:
        with open(path, encoding="utf-8") as f:
            for line in f:
                m = re.match(rf'{key}="(.*)"\s*$', line.strip())
                if m:
                    return m.group(1)
    except OSError:
        pass
    return None


def netsh(*args):
    r = subprocess.run(["netsh", "wlan", *args], capture_output=True, text=True,
                       encoding="cp850", errors="replace")
    return r.returncode, r.stdout + r.stderr


def current_profile():
    """Profil des gerade verbundenen WLANs (für die Rückkehr), sonst None."""
    _, out = netsh("show", "interfaces")
    if re.search(r"^\s*(Status|State)\s*:\s*(Verbunden|connected)", out, re.M | re.I):
        m = re.search(r"^\s*(Profil|Profile)\s*:\s*(.+)$", out, re.M)
        if m:
            return m.group(2).strip()
    return None


def add_profile(ssid, password):
    xml = f"""<?xml version="1.0"?>
<WLANProfile xmlns="http://www.microsoft.com/networking/WLAN/profile/v1">
  <name>{ssid}</name>
  <SSIDConfig><SSID><name>{ssid}</name></SSID></SSIDConfig>
  <connectionType>ESS</connectionType>
  <connectionMode>manual</connectionMode>
  <MSM><security>
    <authEncryption><authentication>WPA2PSK</authentication><encryption>AES</encryption><useOneX>false</useOneX></authEncryption>
    <sharedKey><keyType>passPhrase</keyType><protected>false</protected><keyMaterial>{password}</keyMaterial></sharedKey>
  </security></MSM>
</WLANProfile>
"""
    fd, path = tempfile.mkstemp(suffix=".xml")
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as f:
            f.write(xml)
        code, out = netsh("add", "profile", f"filename={path}", "user=current")
        if code != 0:
            sys.exit(f"WLAN-Profil nicht angelegt: {out.strip()}")
    finally:
        os.remove(path)


def get_info(ip, timeout=3, query=""):
    try:
        with urllib.request.urlopen(f"http://{ip}/{query}", timeout=timeout) as r:
            return r.read().decode("utf-8", "replace").strip()
    except (urllib.error.URLError, OSError):
        return None


def leave_gateway(ssid, back):
    """Zurück ins vorige WLAN. Ist es gerade nicht da (Hotspot wird neu gestartet), bis 60 s
    wiederholen; klappt es nicht, wenigstens das WLAN des Gateways verlassen: Solange ein Laptop
    dort hängt, sucht das Gateway keinen Hotspot."""
    if back:
        end = time.time() + 60
        while time.time() < end:
            netsh("connect", f"name={back}")
            for _ in range(8):
                time.sleep(1)
                if current_profile() == back:
                    print(f"zurück ins WLAN {back}")
                    return
            print(f"WLAN {back} noch nicht erreichbar, versuche erneut ...", flush=True)
    if current_profile() == ssid:
        netsh("disconnect")
    if back:
        print(f"WLAN {back} nicht erreichbar: vom WLAN {ssid} getrennt, bitte selbst verbinden")
    else:
        print(f"vom WLAN {ssid} getrennt")


class Link:
    """WLAN des Gateways; verbindet bei Bedarf neu."""

    def __init__(self, ssid, wlan):
        self.ssid = ssid
        self.wlan = wlan
        self.last_connect = 0

    def gateway(self, secs, displays=False):
        """Infozeile des Gateways; displays=True holt zugleich die Displays ins WLAN."""
        end = time.time() + secs
        while time.time() < end:
            info = get_info(GW_IP, query="?anzeigen" if displays else "")
            if info:
                return info
            if self.wlan and time.time() - self.last_connect > 8:
                netsh("connect", f"name={self.ssid}", f"ssid={self.ssid}")
                self.last_connect = time.time()
            time.sleep(1)
        return None

    def find(self, name, secs):
        """(IP, Infozeile) des Geräts mit diesem Namen; das Gateway selbst unter 192.168.4.1."""
        end = time.time() + secs
        while time.time() < end:
            # hält zugleich das Update-Fenster der Displays offen
            gw = self.gateway(max(5, end - time.time()), displays=name != "gateway")
            if not gw:
                return None, None
            if name == "gateway":
                return GW_IP, gw
            m = re.search(r"Geräte([\d. ]*)", gw)
            for ip in (m.group(1).split() if m else []):
                info = get_info(ip, timeout=2)
                if info and f"tesla-display {name} " in info:
                    return ip, info
            time.sleep(2)
        return None, None


def load_image(path, name):
    if not os.path.isfile(path):
        sys.exit(f"Firmware fehlt: {path} (erst bauen: firmware\\build-all.ps1)")
    with open(path, "rb") as f:
        image = f.read()
    if len(image) < 1024 or image[0] != 0xE9:
        sys.exit(f"{path} ist keine ESP32-Firmware")
    if name != "gateway" and name.encode() + b"\0" not in image:
        sys.exit(f"{path} ist keine Firmware für {name}")
    if name == "gateway" and b"anzeige-" in image:
        sys.exit(f"{path} ist eine Display-Firmware")
    # td_core/ota_server.c: ohne Passwort gebaut käme das Gerät nie wieder ins WLAN
    if b"td-ota=1\0" not in image:
        sys.exit(f"{path} ist ohne OTA-Passwort gebaut (can-gateway/sdkconfig.local fehlte): "
                 "danach ginge nur noch USB. Neu bauen.")
    return image


def update(link, target, path):
    name = TARGETS[target][0]
    image = load_image(path, name)
    # esp_app_desc_t ab 0x20, darin app_elf_sha256 bei +0x90: dieselbe Kennung meldet das Gerät
    want = image[0xB0:0xB4].hex()
    print(f"--- {target}: suche {name} ...", flush=True)
    ip, before = link.find(name, 60)
    if not ip:
        print(f"{name} meldet sich nicht im Gateway-WLAN (Display an? Gateway mit neuer Firmware?)")
        return False
    print("läuft:", before)
    if f"Kennung {want}" in before:
        print("schon aktuell, nichts zu tun")
        return True

    print(f"lade {os.path.basename(path)} ({len(image) // 1024} KB) nach {ip} hoch ...", flush=True)
    req = urllib.request.Request(f"http://{ip}/update", data=image, method="POST",
                                 headers={"Content-Type": "application/octet-stream"})
    t0 = time.time()
    try:
        with urllib.request.urlopen(req, timeout=300) as r:
            print(f"{name}: {r.read().decode('utf-8', 'replace').strip()} ({time.time() - t0:.0f} s)")
    except urllib.error.HTTPError as e:
        print(f"abgelehnt: {e.read().decode('utf-8', 'replace').strip()}")
        return False
    except (urllib.error.URLError, OSError) as e:
        print(f"Übertragung fehlgeschlagen: {e}")
        return False

    print("warte auf Neustart ...", flush=True)
    time.sleep(5)
    ip, after = link.find(name, 90)
    if not after:
        print(f"{name} nach dem Neustart nicht erreichbar (alte Firmware läuft ggf. weiter)")
        return False
    # bestätigt sich nach ~5 s (Display: sobald es wieder im WLAN ist); danach kein "Probestart"
    for _ in range(15):
        if "Probestart" not in after:
            break
        time.sleep(1)
        after = get_info(ip) or after
    print("läuft:", after)
    if "Probestart" in after:
        print("WARNUNG: neue Firmware noch nicht bestätigt (startet sie stabil?)")
        return False
    if f"Kennung {want}" not in after:
        print(f"WARNUNG: es läuft nicht die hochgeladene Firmware (erwartet Kennung {want})")
        return False
    return True


def main():
    ap = argparse.ArgumentParser(description="Firmware-Update von Gateway und Displays über WLAN")
    ap.add_argument("ziel", nargs="?", default="gateway",
                    choices=sorted(list(TARGETS) + list(GROUPS)))
    ap.add_argument("--bin", help="andere Firmware (nur mit einem einzelnen Ziel)")
    ap.add_argument("--info", action="store_true", help="nur anzeigen, was wo läuft")
    ap.add_argument("--no-wlan", action="store_true", help="WLAN nicht selbst wechseln")
    a = ap.parse_args()

    targets = GROUPS.get(a.ziel, [a.ziel])
    if a.bin and len(targets) > 1:
        sys.exit("--bin geht nur mit einem einzelnen Ziel")
    paths = {t: (a.bin if a.bin else TARGETS[t][1]) for t in targets}
    if not a.info:
        for t in targets:
            load_image(paths[t], TARGETS[t][0])  # vorab prüfen, bevor das WLAN wechselt

    ssid = read_cfg(os.path.join(GW, "build", "sdkconfig"), "CONFIG_TD_OTA_SSID") or "td-gateway"
    password = read_cfg(os.path.join(GW, "sdkconfig.local"), "CONFIG_TD_OTA_PASSWORD")
    if not a.no_wlan and not password:
        sys.exit("kein Passwort in can-gateway/sdkconfig.local")

    back = None
    if not a.no_wlan:
        back = current_profile()
        if back == ssid:
            back = None
        add_profile(ssid, password)
        print(f"verbinde mit WLAN {ssid} ...", flush=True)
    link = Link(ssid, not a.no_wlan)
    try:
        if not link.gateway(40):
            sys.exit("Gateway antwortet nicht: Auto wach? WLAN des Gateways in Reichweite?")
        if a.info:
            for t in ("gateway", "links", "rechts"):
                ip, info = link.find(TARGETS[t][0], 30 if t != "gateway" else 5)
                print(f"{t}: {info or 'meldet sich nicht'}")
            return 0
        failed = [t for t in targets if not update(link, t, paths[t])]
        if failed:
            print("fehlgeschlagen:", ", ".join(failed))
            return 1
        print("fertig")
        return 0
    finally:
        if not a.no_wlan:
            leave_gateway(ssid, back)


if __name__ == "__main__":
    sys.exit(main())

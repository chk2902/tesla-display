#!/usr/bin/env python3
"""Mitschnitt vom CAN-Gateway (LilyGO T-2CAN, can-gateway/) über dessen USB-C-Buchse.

Gateway am Auto (A-Säule) und per USB am Laptop, Auto wach:

    tools\\usb_capture.cmd                       # nur die IDs der Anzeige, live dekodiert
    tools\\usb_capture.cmd --all -t 60            # alle IDs beider Busse, Übersicht je ID/Bus
    tools\\usb_capture.cmd --all --csv mitschnitt.csv
    tools\\usb_capture.cmd --port COM7            # falls mehrere Espressif-Geräte stecken

Bus 0 = Vehicle-CAN, Bus 1 = Chassis-CAN. Protokoll: can-gateway/main/usb_link.h.
Braucht pyserial (im ESP-IDF-venv vorhanden; usb_capture.cmd nimmt dieses Python).
"""

import argparse
import csv
import sys
import time
from collections import defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from panda_capture import IDS, decode  # noqa: E402  (gleicher Dekoder wie beim Commander)

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    print("pyserial fehlt: tools\\usb_capture.cmd benutzen (ESP-IDF-Python) oder 'py -m pip install pyserial'")
    sys.exit(2)

ESPRESSIF_VID = 0x303A
BUS_NAMES = {0: "Vehicle", 1: "Chassis"}


def find_port() -> str | None:
    ports = [p for p in list_ports.comports() if p.vid == ESPRESSIF_VID]
    if len(ports) == 1:
        return ports[0].device
    if ports:
        print("Mehrere Espressif-Geräte:", ", ".join(p.device for p in ports), "-> --port angeben")
    return None


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="COM-Port des Gateways (sonst automatisch)")
    ap.add_argument("--all", action="store_true", help="alle IDs (Filter im CAN-Chip aus)")
    ap.add_argument("-t", "--time", type=float, default=0, help="Dauer in s (0 = bis Strg+C)")
    ap.add_argument("--csv", help="jeden Frame in diese CSV-Datei schreiben")
    ap.add_argument("--log", action="store_true", help="auch die Logzeilen des Gateways zeigen")
    args = ap.parse_args()

    port = args.port or find_port()
    if not port:
        print("Kein Gateway gefunden (USB-Kabel? Treiber? --port angeben)")
        return 1

    ser = serial.Serial(port, 115200, timeout=0.2)
    writer = None
    if args.csv:
        f = open(args.csv, "w", newline="", encoding="utf-8")
        writer = csv.writer(f, delimiter=";")
        writer.writerow(["t_ms", "bus", "id", "len", "data"])

    stats = defaultdict(lambda: [0, ""])  # (id, bus) -> [Anzahl, letzte Daten]
    last = {}
    lost_first = None   # Verlustzähler des Gateways läuft seit dessen Start: Differenz zählt
    lost_now = 0
    bad_lines = 0
    pending = b""
    mode_cmd = b"a" if args.all else b"w"
    start = time.time()
    last_beat = 0.0
    print(f"{port}: Mitschnitt {'aller IDs' if args.all else 'der Anzeige-IDs'} …", flush=True)
    ser.write(b"i")
    try:
        while not args.time or time.time() - start < args.time:
            now = time.time()
            if now - last_beat >= 1:
                ser.write(mode_cmd)   # Lebenszeichen: ohne beendet das Gateway den Mitschnitt nach 5 s
                last_beat = now
            # readline() liefert beim Timeout auch halbe Zeilen: selbst bis "\n" sammeln
            pending += ser.readline()
            if not pending.endswith(b"\n"):
                continue
            raw, pending = pending, b""
            line = raw.decode("utf-8", "replace").strip()
            try:
                if line.startswith("F "):
                    handle_frame(line, args, stats, last, writer, start)
                elif line.startswith("S "):
                    parts = line.split()
                    lost_now = int(parts[3])
                    if lost_first is None:
                        lost_first = lost_now
                    if args.all:
                        print(f"{now - start:7.2f}s  Vehicle {parts[1]:>5}/s  Chassis {parts[2]:>5}/s"
                              f"  verloren {lost_now - lost_first}", flush=True)
                elif line.startswith("G "):
                    print("Gateway:", line[2:], flush=True)
                elif args.log and line:
                    print("  |", line, flush=True)
            except (ValueError, IndexError):
                bad_lines += 1
    except KeyboardInterrupt:
        pass
    finally:
        ser.write(b"q")
        ser.close()

    dur = max(time.time() - start, 0.001)
    lost = lost_now - lost_first if lost_first is not None else 0
    print(f"\n{dur:.0f} s, {sum(v[0] for v in stats.values())} Frames, verloren {lost}"
          + (f", unlesbare Zeilen {bad_lines}" if bad_lines else ""))
    print("ID      Bus      Frames/s  letzte Daten")
    for (cid, bus), (n, data) in sorted(stats.items()):
        print(f"0x{cid:03X}  {BUS_NAMES.get(bus, bus):7}  {n / dur:8.1f}  {data}")
    if not stats:
        print("Keine CAN-Frames. Auto wach? Kabel an der A-Säule? Pinbelegung OBD (6/14, 3/11) geprüft?")
    missing = [f"0x{c:03X}" for c in IDS if not any(k[0] == c for k in stats)]
    if missing:
        print("Nicht empfangen:", ", ".join(missing))
    return 0


def handle_frame(line, args, stats, last, writer, start):
    parts = line.split()
    t_ms, bus, cid, ln = int(parts[1]), int(parts[2]), int(parts[3], 16), int(parts[4])
    data = bytes.fromhex(parts[5] if len(parts) > 5 else "")
    if len(data) != ln:
        raise ValueError("Länge passt nicht")
    st = stats[(cid, bus)]
    st[0] += 1
    st[1] = data.hex(" ")
    if writer:
        writer.writerow([t_ms, bus, f"0x{cid:03X}", ln, data.hex(" ")])
    if not args.all:
        txt = decode(cid, data)
        if txt and last.get((cid, bus)) != txt:
            last[(cid, bus)] = txt
            print(f"{time.time() - start:7.2f}s {BUS_NAMES.get(bus, bus):7} 0x{cid:03X}  {txt}", flush=True)


if __name__ == "__main__":
    sys.exit(main())

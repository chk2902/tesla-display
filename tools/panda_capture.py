#!/usr/bin/env python3
"""Mitschnitt vom S3XY Commander über dessen Panda-Schnittstelle (UDP 1338).

Zum Prüfen ohne ESP32: Laptop ins WLAN "S3XY_OBD" (Passwort 12345678, vorher in der
S3XY-App "ScanMyTesla support" einschalten), dann im Auto bei wachem Fahrzeug:

    py -I tools\\panda_capture.py                 # nur die IDs der Anzeige, live dekodiert
    py -I tools\\panda_capture.py --all -t 60     # alle IDs 60 s lang, Übersicht je ID/Bus
    py -I tools\\panda_capture.py --all --csv mitschnitt.csv

Protokoll: docs/commander-panda.md. Nur Python-Standardbibliothek.
Achtung: Der Commander erlaubt nur einen WLAN-Client (Handy/ESP32 vorher trennen).
"""

import argparse
import csv
import socket
import struct
import sys
import time
from collections import defaultdict

HELLO = bytes([0x65, 0x68, 0x6C, 0x6C, 0x6F])  # "ehllo", wörtlich so

# Muss zu common/components/td_core/can_decode.c passen (usb_capture.py nutzt diese Tabelle mit)
IDS = [0x257, 0x3F5, 0x118, 0x238, 0x3FD, 0x347, 0x33A, 0x528]

SPEED_LIMITS = [None, 5, 7, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85,
                90, 95, 100, 105, 110, 115, 120, 130, 140, 150, 160, 0, None]


def bits(data: bytes, start: int, n: int) -> int:
    v = int.from_bytes(data.ljust(8, b"\0")[:8], "little")
    return (v >> start) & ((1 << n) - 1)


def signed(v: int, n: int) -> int:
    return v - (1 << n) if v & (1 << (n - 1)) else v


def decode(cid: int, d: bytes) -> str | None:
    if cid == 0x257 and len(d) >= 5:
        s = bits(d, 24, 9)
        return f"Tacho {'SNA' if s == 511 else s} {'km/h' if bits(d, 33, 1) else 'mph'}"
    if cid == 0x3F5 and len(d) >= 1:
        names = {0: "aus", 1: "dunkel", 2: "AN"}
        return (f"Blinker L {names.get(bits(d, 0, 2), '?')} R {names.get(bits(d, 2, 2), '?')}"
                f" Warnblinker {bits(d, 4, 4)}")
    if cid == 0x118 and len(d) >= 3:
        return f"Gang {['?', 'P', 'R', 'N', 'D', '?', '?', 'SNA'][bits(d, 21, 3)]}"
    if cid == 0x238 and len(d) >= 4:
        lim = SPEED_LIMITS[bits(d, 8, 5)]
        return f"Navi aktiv {bits(d, 29, 1)} Tempolimit {lim if lim is not None else '-'}"
    if cid == 0x3FD and len(d) >= 4:
        if bits(d, 0, 3) == 2:
            return f"Minuten bis Ankunft {bits(d, 17, 10)}"
        return None
    if cid == 0x347 and len(d) >= 8:
        e = signed(bits(d, 48, 16), 16)
        return f"Energie am Ziel {'-' if e <= -32767 else f'{e / 100:.2f} kWh'} Planung {bits(d, 0, 1)}"
    if cid == 0x33A and len(d) >= 5:
        return f"Akku {bits(d, 27, 7)} % Reichweite {bits(d, 0, 10)} mi"
    if cid == 0x528 and len(d) >= 4:
        t = struct.unpack(">I", d[:4])[0]
        return "Zeit " + time.strftime("%d.%m.%Y %H:%M:%S UTC", time.gmtime(t))
    return None


def subscribe(sock, addr, ids):
    sock.sendto(bytes([0x18]), addr)  # Filter leeren
    for i in range(0, len(ids), 42):
        pkt = bytearray([0x0F])
        for cid in ids[i:i + 42]:
            pkt += bytes([0xFF, cid >> 8, cid & 0xFF])
        sock.sendto(bytes(pkt), addr)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ip", default="192.168.4.1")
    ap.add_argument("--port", type=int, default=1338)
    ap.add_argument("--all", action="store_true", help="alle IDs anfordern (0x0C)")
    ap.add_argument("-t", "--time", type=float, default=0, help="Dauer in s (0 = bis Strg+C)")
    ap.add_argument("--csv", help="jeden Frame in diese CSV-Datei schreiben")
    args = ap.parse_args()

    addr = (args.ip, args.port)
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.settimeout(0.2)
    writer = None
    if args.csv:
        f = open(args.csv, "w", newline="", encoding="utf-8")
        writer = csv.writer(f, delimiter=";")
        writer.writerow(["t", "bus", "id", "len", "data"])

    stats = defaultdict(lambda: [0, b""])  # (id, bus) -> [Anzahl, letzte Daten]
    last = {}
    start = time.time()
    last_hello = 0.0
    last_frame = 0.0
    acks = 0

    def request():
        if args.all:
            sock.sendto(bytes([0x0C]), addr)
        else:
            subscribe(sock, addr, IDS)

    print(f"Hallo an {args.ip}:{args.port} …", flush=True)
    try:
        while not args.time or time.time() - start < args.time:
            now = time.time()
            if now - last_hello >= 1:
                sock.sendto(HELLO, addr)
                last_hello = now
                if last_frame and now - last_frame > 3:
                    print("seit 3 s keine Frames, Filter neu", flush=True)
                    request()
            try:
                pkt, _ = sock.recvfrom(4096)
            except socket.timeout:
                continue
            if len(pkt) % 16:
                continue
            for o in range(0, len(pkt), 16):
                w0, w1 = struct.unpack_from("<II", pkt, o)
                cid, ln, bus = w0 >> 21, w1 & 0x0F, w1 >> 4
                if cid == 0:
                    continue
                if bus == 15 and cid == 6:
                    acks += 1
                    if not last_frame or now - last_frame > 2:
                        request()
                    continue
                if not 1 <= ln <= 8:
                    continue
                data = pkt[o + 8:o + 8 + ln]
                last_frame = now
                st = stats[(cid, bus)]
                st[0] += 1
                st[1] = data
                if writer:
                    writer.writerow([f"{now - start:.3f}", bus, f"0x{cid:03X}", ln, data.hex(" ")])
                if not args.all:
                    txt = decode(cid, data)
                    if txt and last.get(cid) != txt:
                        last[cid] = txt
                        print(f"{now - start:7.2f}s bus {bus} 0x{cid:03X}  {txt}", flush=True)
    except KeyboardInterrupt:
        pass

    dur = max(time.time() - start, 0.001)
    print(f"\n{dur:.0f} s, {acks} ACKs, {sum(v[0] for v in stats.values())} Frames")
    print("ID     Bus  Frames/s  letzte Daten")
    for (cid, bus), (n, data) in sorted(stats.items()):
        print(f"0x{cid:03X}  {bus:3d}  {n / dur:8.1f}  {data.hex(' ')}")
    if not stats:
        print("Keine CAN-Frames. Auto wach? ScanMyTesla support an? Anderes Gerät im S3XY_OBD-WLAN?")
    missing = [f"0x{c:03X}" for c in IDS if not any(k[0] == c for k in stats)]
    if missing:
        print("Nicht empfangen:", ", ".join(missing))
    return 0


if __name__ == "__main__":
    sys.exit(main())

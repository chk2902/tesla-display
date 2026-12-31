# Baut aus einer Halbschale (stl/halter_rechts.stl bzw. halter_links.stl) ein Slicer-Projekt (.3mf),
# in dem die oberen Flächen (Dach, Sonnenblende, Kabelgehäuse, Abdeckung) und die Front für
# "Fuzzy Skin" markiert sind (im ElegooSlicer das Malwerkzeug "Fuzzy Skin"). Diese Flächen stehen beim
# Druck senkrecht, die Struktur entsteht also in den Außenwänden.
#
# Aufruf: py -I matt3mf.py <vorlage.3mf> <halbschale.stl> <ausgabe.3mf> rechts|links
#             [--filament <profil.json>] [--svg <vorschau.svg>]
#   vorlage.3mf: ein im Slicer gespeichertes Projekt mit EINEM Objekt; von ihm kommen Drucker,
#   Filament und alle Einstellungen, nur das Netz wird ersetzt.
#   --filament: ein eigenes Filamentprofil des Slicers (%APPDATA%/ElegooSlicer/user/default/filament/
#   <Name>.json). Es wird samt den Profilen, von denen es erbt, in den ersten Filamentplatz der
#   Vorlage eingetragen (Betttemperatur, Lüfter, Start-G-Code mit Vorheizzeit usw.).
#
# Die Maße unten müssen zu halter.scad passen (dort mit echo() nachprüfen, wenn sich Neigung,
# Abstand oder die Abdeckung ändern).
import sys, re, zipfile, json, math, os, glob

tpl, stl, out, seite = sys.argv[1:5]
opt = dict(zip(sys.argv[5::2], sys.argv[6::2]))
svg = opt.get('--svg')
S = 0 if seite == 'rechts' else 1

# --- Maße aus halter.scad ---
WAND, D, CLR, BREITER, FUGE_X = 2.4, 46.0, 0.3, 0.25, 0.1
XMAX = 2 * (D + BREITER) + 2 * CLR + WAND   # 95,5
XF = (XMAX - WAND) / 2 + FUGE_X              # Trennfuge, 46,65
P3, ZG, NEIG, RW = (-29.3564, 16.4145), 11.0, 20.0, 5.0
ZR, DACH, FRONT_Y = 48.0, 2.5, 25.3          # Dach unten, Dachstärke, Wiegenfront (front + fr)
SCHIENE_H, BLENDE_W = 7.0, 15.0
US, AB_VORN_H, AB_KANAL, AB_DICKE, AB_RUNTER, AB_EINSTECK = 71.2, 19.0, 8.5, 1.6, 1.0, 6.0
AUTO = [(US + 5.6, 0), (US + 12.2, 0), (US + 25, 8.2), (US + 53.3, 5.9)]
LAP_B = 6.0
# Modus "none" = nur gemalte Flächen (mit "disabled_fuzzy" wirkt auch Gemaltes nicht); Dicke und
# Punktabstand bleiben wie in der Vorlage
FUZZY = {'fuzzy_skin': 'none'}

# Filamentprofil samt Vererbung auflösen: das eigene Profil, darunter die Systemprofile
def filament_profil(pfad):
    system = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(pfad))))), 'system')
    kette = [json.load(open(pfad, encoding='utf-8'))]
    while kette[-1].get('inherits'):
        name = kette[-1]['inherits']
        f = sorted(glob.glob(os.path.join(system, '**', 'filament', '**', name + '.json'), recursive=True),
                   key=lambda q: 'OrcaFilamentLibrary' in q)      # das Profil des Druckerherstellers zuerst
        assert f, 'Filamentprofil nicht gefunden: ' + name
        kette.append(json.load(open(f[0], encoding='utf-8')))
    werte = {}
    for prof in reversed(kette): werte.update(prof)
    for k in ('type', 'name', 'inherits', 'from', 'setting_id', 'instantiation', 'version', 'filament_id',
              'compatible_printers', 'compatible_printers_condition', 'compatible_prints', 'compatible_prints_condition'):
        werte.pop(k, None)
    return kette[0]['name'], kette[0], werte

ca, sa = math.cos(math.radians(NEIG)), math.sin(math.radians(NEIG))
def to_world(p):                              # Drucklage -> Einbaulage
    x, y, z = p
    return (z - WAND, y, -x) if S == 0 else (XMAX - z, y, x)
def to_wiege(w):                              # Einbaulage -> Wiegen-Koordinaten
    y, z = w[1] - P3[0], w[2] - P3[1]
    return (w[0], ca * y + sa * z - RW, -sa * y + ca * z + ZG)
def vec_wiege(n): return (n[0], ca * n[1] + sa * n[2], -sa * n[1] + ca * n[2])
def auf_wiege2(q): return (P3[0] + ca * (q[0] + RW) - sa * (q[1] - ZG), P3[1] + sa * (q[0] + RW) + ca * (q[1] - ZG))

# Oberkante der Abdeckung (Parabel wie in halter.scad)
UL = US + 53.3; UE = UL + AB_EINSTECK; AB_U0 = US - 5
_z1 = AUTO[2][1] + AB_KANAL + AB_DICKE
_z2 = AUTO[2][1] + (UE - AUTO[2][0]) / (UL - AUTO[2][0]) * (AUTO[3][1] - AUTO[2][1]) + AB_KANAL + AB_DICKE - AB_RUNTER
_d1, _d2 = AUTO[2][0] - AB_U0, UE - AB_U0
_b = ((_z2 - AB_VORN_H) / _d2 - (_z1 - AB_VORN_H) / _d1) / (_d2 - _d1)
_a = (_z1 - AB_VORN_H) / _d1 - _b * _d1
def ab_oben(u): d = u - AB_U0; return AB_VORN_H + _a * d + _b * d * d

KNIE_Y = FRONT_Y - DACH * math.tan(math.radians(BLENDE_W / 2))   # Knick der Blende (Oberseite)
cb, sb = math.cos(math.radians(BLENDE_W)), math.sin(math.radians(BLENDE_W))
FRONT_W = auf_wiege2((FRONT_Y, -SCHIENE_H))                      # Knick der Front (Welt-(y, z))

def read_stl(p):
    v = [tuple(map(float, m)) for m in re.findall(r'vertex\s+(\S+)\s+(\S+)\s+(\S+)', open(p, encoding='ascii', errors='replace').read())]
    return [v[i:i + 3] for i in range(0, len(v), 3)]
def normale(t):
    a, b, c = t
    u = [b[i] - a[i] for i in range(3)]; v = [c[i] - a[i] for i in range(3)]
    n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
    l = math.sqrt(sum(k * k for k in n))
    return tuple(k / l for k in n) if l > 1e-12 else (0, 0, 0)

druck = read_stl(stl)
welt = [[to_world(p) for p in t] for t in druck]
norm = [normale(t) for t in welt]

# Höhenkarte von oben (Einbaulage): was ist von oben zu sehen?
G = 0.25
hm = {}
for t, n in zip(welt, norm):
    if n[2] < 0.05: continue
    (x1, y1, z1), (x2, y2, z2), (x3, y3, z3) = t
    den = (y2 - y3) * (x1 - x3) + (x3 - x2) * (y1 - y3)
    if abs(den) < 1e-12: continue
    for i in range(int(math.floor(min(x1, x2, x3) / G)), int(math.ceil(max(x1, x2, x3) / G)) + 1):
        for j in range(int(math.floor(min(y1, y2, y3) / G)), int(math.ceil(max(y1, y2, y3) / G)) + 1):
            x, y = i * G, j * G
            a = ((y2 - y3) * (x - x3) + (x3 - x2) * (y - y3)) / den
            b = ((y3 - y1) * (x - x3) + (x1 - x3) * (y - y3)) / den
            c = 1 - a - b
            if a < -1e-6 or b < -1e-6 or c < -1e-6: continue
            z = a * z1 + b * z2 + c * z3
            if z > hm.get((i, j), -1e9): hm[(i, j)] = z
def oben_sichtbar(p):
    i, j = round(p[0] / G), round(p[1] / G)
    h = max(hm.get((i + di, j + dj), -1e9) for di in (-1, 0, 1) for dj in (-1, 0, 1))
    return p[2] >= h - 0.3

def matt(t, n):
    c = tuple(sum(p[i] for p in t) / 3 for i in range(3))
    tw = [to_wiege(p) for p in t]; nw = vec_wiege(n); cw = to_wiege(c)
    # Dach der Wiege (bis zum Knick der Blende)
    if nw[2] >= 0.7 and all(p[2] >= ZR + DACH - 0.4 for p in tw) and cw[1] <= KNIE_Y + 0.3:
        return 'dach'
    # Sonnenblende: Oberseite, um BLENDE_W nach oben geknickt
    nv = -sb * nw[1] + cb * nw[2]
    if nv >= 0.7 and cw[1] >= KNIE_Y - 0.3 and all(-sb * (p[1] - KNIE_Y) + cb * (p[2] - ZR - DACH) >= -0.4 for p in tw):
        return 'blende'
    # Kabelgehäuse und Abdeckung: von oben sichtbar, hinter der Wiege; im Falz nur die volle Höhe
    # (nicht die Rastarme und unteren Falzzungen der rechten Hälfte, die über die Fuge ragen)
    if n[2] >= 0.7 and c[2] >= 10 and cw[1] < -RW + 0.3 and oben_sichtbar(c) and (S == 1 or all(p[0] <= XF + 0.02 for p in t)):
        u = -c[1]
        if u < AB_U0 + 1 or c[2] >= ab_oben(u) - 0.3: return 'decke'
    # Front: senkrechte Fläche unter der Wiege und die vordere Auflage der Wiege darüber
    if n[1] >= 0.85 and all(p[1] >= FRONT_W[0] - 0.65 for p in t) and c[2] <= FRONT_W[1] + 0.5:
        return 'front'
    if nw[1] >= 0.85 and all(p[1] >= FRONT_Y - 0.65 and p[2] <= 0.05 for p in tw):
        return 'front'
    return None

wahl = [matt(t, n) for t, n in zip(welt, norm)]
flaeche = {}
for t, w in zip(welt, wahl):
    if w:
        a, b, c = t
        u = [b[i] - a[i] for i in range(3)]; v = [c[i] - a[i] for i in range(3)]
        cr = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        flaeche[w] = flaeche.get(w, 0) + math.sqrt(sum(k * k for k in cr)) / 2
print(seite, 'matt:', sum(1 for w in wahl if w), 'von', len(wahl), 'Dreiecken;',
      ', '.join(f'{k} {v / 100:.1f} cm²' for k, v in sorted(flaeche.items())))

# --- 3mf schreiben: Netz zentriert, wie es der Slicer beim Import ablegt ---
allv = [v for t in druck for v in t]
lo = [min(v[i] for v in allv) for i in range(3)]; hi = [max(v[i] for v in allv) for i in range(3)]
mid = [(lo[i] + hi[i]) / 2 for i in range(3)]
idx, verts, faces = {}, [], []
for t, w in zip(druck, wahl):
    f = []
    for v in t:
        k = tuple(round(v[i] - mid[i], 5) for i in range(3))
        if k not in idx: idx[k] = len(verts); verts.append(k)
        f.append(idx[k])
    if len(set(f)) == 3: faces.append((f, w))
tz = (hi[2] - lo[2]) / 2
zin = zipfile.ZipFile(tpl)
modell = [n for n in zin.namelist() if n.startswith('3D/Objects/') and n.endswith('.model')]
assert len(modell) == 1, 'Die Vorlage muss genau ein Objekt enthalten'
zout = zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED)
for item in zin.infolist():
    d = zin.read(item.filename)
    if item.filename == modell[0]:
        s = d.decode('utf-8')
        head = s[:s.index('<vertices>')]; tail = s[s.index('</triangles>') + len('</triangles>'):]
        body = ('<vertices>\n' + ''.join(f'<vertex x="{v[0]}" y="{v[1]}" z="{v[2]}"/>\n' for v in verts) + '</vertices>\n<triangles>\n'
                + ''.join(f'<triangle v1="{f[0]}" v2="{f[1]}" v3="{f[2]}"' + (' paint_fuzzy_skin="4"' if w else '') + '/>\n' for f, w in faces)
                + '</triangles>')
        d = (head + body + tail).encode('utf-8')
    elif item.filename == '3D/3dmodel.model':
        s = re.sub(r'(<item objectid="\d+"[^>]*transform=")[^"]*"', lambda m: m.group(1) + f'1 0 0 0 1 0 0 0 1 128 128 {tz}"', d.decode('utf-8'))
        d = s.encode('utf-8')
    elif item.filename == 'Metadata/model_settings.config':
        s = d.decode('utf-8')
        s = re.sub(r'(assemble_item object_id="\d+" instance_id="0" transform=")[^"]*"', lambda m: m.group(1) + f'1 0 0 0 1 0 0 0 1 0 0 {tz}"', s)
        s = re.sub(r'(source_offset_[xyz]" value=")[^"]*"', lambda m: m.group(1) + '0"', s)
        s = re.sub(r'(<metadata key="(?:name|source_file)" value=")[^"]*"', lambda m: m.group(1) + f'halter_{seite}.stl"', s)
        d = s.encode('utf-8')
    elif item.filename == 'Metadata/project_settings.config':
        cfg = json.loads(d.decode('utf-8')); cfg.update(FUZZY)
        anders = cfg.get('different_settings_to_system')
        if isinstance(anders, list) and anders and 'fuzzy_skin' not in anders[0].split(';'):
            anders[0] = ';'.join([q for q in anders[0].split(';') if q] + ['fuzzy_skin'])
        if '--filament' in opt:
            name, eigen, werte = filament_profil(opt['--filament'])
            n = len(cfg['filament_settings_id'])
            for k, v in werte.items():       # nur Werte, die das Projekt je Filamentplatz führt
                w = v[0] if isinstance(v, list) and v else v
                if isinstance(cfg.get(k), list) and len(cfg[k]) == n: cfg[k][0] = w
            cfg['filament_settings_id'][0] = name
            if isinstance(anders, list) and len(anders) > 1:
                anders[1] = ';'.join(sorted(k for k in eigen if k in werte and k != 'filament_settings_id'))
            print('Filament:', name, '| Bett', cfg['textured_plate_temp_initial_layer'][0], '/', cfg['textured_plate_temp'][0],
                  '°C | Lüfter', cfg['fan_min_speed'][0], 'bis', cfg['fan_max_speed'][0], '% | Düse', cfg['nozzle_temperature'][0], '°C')
        d = json.dumps(cfg, indent=4, ensure_ascii=False).encode('utf-8')
    elif item.filename.endswith('.png') or item.filename.endswith('.gcode'):
        continue                               # Vorschaubilder der Vorlage passen nicht mehr
    zout.writestr(item, d)
zout.close()

# --- Vorschau: markierte Flächen von oben und von vorn (Einbaulage) ---
if svg:
    farbe = {'dach': '#c0392b', 'blende': '#e67e22', 'decke': '#2980b9', 'front': '#27ae60'}
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="1300" height="900" viewBox="-20 -150 325 225" style="background:white">',
         f'<text x="-15" y="-140" font-size="5">{seite}: von oben (links) und von vorn (rechts); markiert = matt</text>']
    def poly(pts, col, op): o.append('<polygon points="' + ' '.join(f'{x:.2f},{y:.2f}' for x, y in pts) + f'" fill="{col}" fill-opacity="{op}" stroke="#555" stroke-width="0.05"/>')
    for t, n, w in sorted(zip(welt, norm, wahl), key=lambda q: max(p[2] for p in q[0])):
        if n[2] > 0.05: poly([(p[0], p[1]) for p in t], farbe.get(w, '#ddd'), 1)
    for t, n, w in sorted(zip(welt, norm, wahl), key=lambda q: max(p[1] for p in q[0])):
        if n[1] > 0.05: poly([(p[0] + 160, -p[2] - 20) for p in t], farbe.get(w, '#ddd'), 1)
    o.append('</svg>')
    open(svg, 'w', encoding='utf-8', newline='\n').write('\n'.join(o))

# Legt die beiden mattierten Halbschalen (aus matt3mf.py) nebeneinander auf eine Druckplatte.
# Einstellungen (Drucker, Filament, Fuzzy Skin) kommen aus der rechten Datei, die Netze samt
# Bemalung bleiben unverändert. Dazu ein Rand nur außen, der bei ASA gegen Verzug hilft.
#
# Aufruf: py -I platte3mf.py <rechts_matt.3mf> <links_matt.3mf> <ausgabe.3mf> [--rand <mm>] [--abstand <mm>]
#   --rand: Randbreite (brim) in mm, Standard 10
#   --abstand: Lücke zwischen den Teilen in mm, Standard 25 (bei 10 mm Rand bleiben 5 mm frei)
import sys, re, zipfile, json

r_pfad, l_pfad, out = sys.argv[1:4]
opt = dict(zip(sys.argv[4::2], sys.argv[5::2]))
RAND = float(opt.get('--rand', 10))
ABSTAND = float(opt.get('--abstand', 25))

def lies(pfad):
    z = zipfile.ZipFile(pfad)
    obj = [n for n in z.namelist() if n.startswith('3D/Objects/') and n.endswith('.model')]
    assert len(obj) == 1, pfad + ': genau ein Objekt erwartet'
    netz = z.read(obj[0]).decode('utf-8')
    xs = [float(x) for x in re.findall(r'<vertex x="([^"]+)"', netz)]
    zs = [float(x) for x in re.findall(r'<vertex [^>]*z="([^"]+)"', netz)]
    return z, netz, max(xs) - min(xs), (max(zs) - min(zs)) / 2

zr, netz_r, breite_r, tz_r = lies(r_pfad)
zl, netz_l, breite_l, tz_l = lies(l_pfad)
cfg = json.loads(zr.read('Metadata/project_settings.config').decode('utf-8'))
bett_x = float(cfg['printable_area'][1].split('x')[0]); bett_y = float(cfg['printable_area'][2].split('x')[1])
gesamt = breite_r + ABSTAND + breite_l
assert gesamt + 2 * RAND <= bett_x, f'passt nicht auf die Platte: {gesamt + 2 * RAND:.1f} mm > {bett_x:.0f} mm'
x0 = (bett_x - gesamt) / 2
lage = {'rechts': (x0 + breite_r / 2, bett_y / 2, tz_r), 'links': (x0 + breite_r + ABSTAND + breite_l / 2, bett_y / 2, tz_l)}

# Objekt-Nummern wie beim Speichern im Slicer: Netz 1 / Objekt 2 (rechts), Netz 3 / Objekt 4 (links)
NR = {'rechts': (1, 2, 'a1'), 'links': (3, 4, 'b2')}
netz_l = netz_l.replace('<object id="1"', '<object id="3"', 1)
netz_l = re.sub(r'p:UUID="0001(\d{4})-', 'p:UUID="0003\\1-', netz_l, count=1)

def komponente(seite):
    innen, aussen, k = NR[seite]
    return (f'  <object id="{aussen}" p:UUID="0000000{aussen // 2}-61cb-4c03-9d28-80fed5dfa1{k}" type="model">\n'
            f'   <components>\n'
            f'    <component p:path="/3D/Objects/halter_{seite}.model" objectid="{innen}" p:UUID="000{innen}0000-b206-40ff-9872-83e8017abe{k}" transform="1 0 0 0 1 0 0 0 1 0 0 0"/>\n'
            f'   </components>\n  </object>\n')
def item(seite):
    x, y, z = lage[seite]
    aussen, k = NR[seite][1], NR[seite][2]
    return (f'  <item objectid="{aussen}" p:UUID="0000000{aussen}-b1ec-4553-aec9-835e5b724b{k}" '
            f'transform="1 0 0 0 1 0 0 0 1 {x:.4f} {y:.4f} {z}" printable="1" auto_drop="1"/>\n')

modell = zr.read('3D/3dmodel.model').decode('utf-8')
modell = re.sub(r'<resources>.*</resources>', lambda m: '<resources>\n' + komponente('rechts') + komponente('links') + ' </resources>', modell, flags=re.S)
modell = re.sub(r'(<build[^>]*>).*(</build>)', lambda m: m.group(1) + '\n' + item('rechts') + item('links') + ' ' + m.group(2), modell, flags=re.S)

rels = ('<?xml version="1.0" encoding="UTF-8"?>\n<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">\n'
        + ''.join(f' <Relationship Target="/3D/Objects/halter_{s}.model" Id="rel-{i}" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/>\n'
                  for i, s in ((1, 'rechts'), (2, 'links')))
        + '</Relationships>\n')

ms = zr.read('Metadata/model_settings.config').decode('utf-8')
obj_r = re.search(r'  <object id="2">.*?</object>\n', ms, re.S).group(0)
obj_l = obj_r.replace('<object id="2">', '<object id="4">').replace('halter_rechts.stl', 'halter_links.stl')
inst = re.search(r'    <model_instance>.*?</model_instance>\n', ms, re.S).group(0)
inst_l = re.sub(r'(object_id" value=")2"', r'\g<1>4"', inst)
inst_l = re.sub(r'(identify_id" value=")(\d+)"', lambda m: m.group(1) + str(int(m.group(2)) + 1) + '"', inst_l)
asm = ''.join(f'   <assemble_item object_id="{NR[s][1]}" instance_id="0" transform="1 0 0 0 1 0 0 0 1 0 0 {lage[s][2]}" offset="0 0 0" />\n'
              for s in ('rechts', 'links'))
ms = ms.replace(obj_r, obj_r + obj_l).replace(inst, inst + inst_l)
ms = re.sub(r'(<assemble>\n).*?(  </assemble>)', lambda m: m.group(1) + asm + m.group(2), ms, flags=re.S)

cfg.update({'brim_type': 'outer_only', 'brim_width': f'{RAND:g}'})
anders = cfg.get('different_settings_to_system')
if isinstance(anders, list) and anders:
    anders[0] = ';'.join(sorted(set(q for q in anders[0].split(';') if q) | {'brim_type', 'brim_width'}))

zout = zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED)
for it in zr.infolist():
    n = it.filename
    if n.startswith('3D/Objects/') or n == 'Metadata/plate_1.json': continue   # Plattenbild gilt nicht mehr
    d = zr.read(n)
    if n == '3D/3dmodel.model': d = modell.encode('utf-8')
    elif n == '3D/_rels/3dmodel.model.rels': d = rels.encode('utf-8')
    elif n == 'Metadata/model_settings.config': d = ms.encode('utf-8')
    elif n == 'Metadata/project_settings.config': d = json.dumps(cfg, indent=4, ensure_ascii=False).encode('utf-8')
    zout.writestr(it, d)
zout.writestr('3D/Objects/halter_rechts.model', netz_r.encode('utf-8'), zipfile.ZIP_DEFLATED)
zout.writestr('3D/Objects/halter_links.model', netz_l.encode('utf-8'), zipfile.ZIP_DEFLATED)
zout.close()
for s in ('rechts', 'links'):
    print(f'{s}: Mitte x {lage[s][0]:.1f} y {lage[s][1]:.1f}')
print(f'Platte: {gesamt:.1f} mm breit, mit Rand {gesamt + 2 * RAND:.1f} von {bett_x:.0f} mm; Rand {RAND:g} mm nur außen')

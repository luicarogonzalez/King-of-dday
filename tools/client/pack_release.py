"""Packs the client that people download, from the folder of make_client.py: only what the maps of the rotation and the game use.

    python pack_release.py <version> <out folder> [--client D:\\2022\\dday-client] [--maps "a b c"]

Leaves in <out folder> dday-client-<version>.zip (whole), dday-client-update-<version>.zip (what changes with each version: the
program, zz_mod.pak and our own maps) and latest.json (sizes and sha256). Uploading them is another script (deploy/deploy-client.ps1).

- The data of Quake 2 (baseq2/pak0-2.pak) is not inside: the launcher copies it from the player's Quake 2, or downloads it.
- The config of the player is not inside either, so an update never goes over it.
- What it keeps: the maps of the rotation, their textures (the .wal and the picture that the client loads over it), their skies,
  every model, picture and sound that the source of the game or those maps name, and the soldiers and weapons whole.
  Anything else (a map voted that is not here) comes from the server.
"""
import argparse, hashlib, json, os, re, struct, sys, time, zipfile
HERE = os.path.dirname(os.path.abspath(__file__)); MOD = os.path.dirname(os.path.dirname(HERE))
a = argparse.ArgumentParser(); a.add_argument('version'); a.add_argument('out'); a.add_argument('--client', default=r'D:\2022\dday-client'); a.add_argument('--maps', default=''); a.add_argument('--dry', action='store_true'); a = a.parse_args()
# the two rotations of deploy/server.cfg and play.ps1, and the classics that people ask for in a vote
MAPS = a.maps.split() or 'ffa_juno ffa_jungle ffa_reactor ffa_stcroix ffa_omaha ffa_bocage dday1 dday2 dday3 dday4 dday5 inland2 inland4 inland7 toujane poldday5 soviet7 desert7'.split()
DDAY = os.path.join(a.client, 'dday'); IMG = ('.tga', '.png', '.jpg')       # in the order of the renderer (gl_model.c)
WHOLE = ('players/', 'models/weapons/', 'models/objects/', 'sprites/')     # soldiers and weapons: their names are put together with the nation
NATIONS = ('usa', 'grm', 'gbr', 'rus', 'jpn', 'ita', 'pol', 'usm')

# ---- everything there is, as the engine sees it: the folder first and each pak over it
def pak_table(p):
    with open(p, 'rb') as f:
        _, o, n = struct.unpack('<4sii', f.read(12)); f.seek(o); t = f.read(n)
    return [(t[i:i + 56].split(b'\0')[0].decode('latin-1'),) + struct.unpack_from('<ii', t, i + 56) for i in range(0, n, 64)]
FILES = {}              # lower name -> (name, path, offset, size)
for r, _, names in os.walk(DDAY):
    top = os.path.relpath(r, DDAY).replace('\\', '/').split('/')[0]
    if top in ('save', 'scrnshot', 'screenshots', 'demos', '.'): continue
    for x in names:
        p = os.path.join(r, x); n = os.path.relpath(p, DDAY).replace('\\', '/'); FILES[n.lower()] = (n, p, None, os.path.getsize(p))
paks = [x for x in os.listdir(DDAY) if x.lower().endswith('.pak')]; num = lambda x: int(re.match(r'pak(\d+)\.pak$', x, re.I)[1])
paks = sorted((x for x in paks if re.match(r'pak\d+\.pak$', x, re.I)), key=num) + sorted((x for x in paks if not re.match(r'pak\d+\.pak$', x, re.I)), key=str.lower)
for x in paks:
    if x.lower() == 'zz_mod.pak': continue
    for n, o, z in pak_table(os.path.join(DDAY, x)): FILES[n.replace('\\', '/').lower()] = (n.replace('\\', '/'), os.path.join(DDAY, x), o, z)
MINE = {n.replace('\\', '/').lower() for n, _, _ in pak_table(os.path.join(DDAY, 'zz_mod.pak'))}
def data(k):
    n, p, o, z = FILES[k]
    with open(p, 'rb') as f:
        if o is not None: f.seek(o)
        return f.read(z)

# ---- what is used
keep, missing = set(), set()
def want(k, always=False):
    k = k.lower().replace('\\', '/').lstrip('/*')
    if k in FILES: keep.add(k)
    elif always and k not in MINE: missing.add(k)
def image(base):                # the .pcx and the picture that goes over it
    want(base + '.pcx')
    for e in ('.tga', '.png', '.jpg'):
        if base + e in FILES: want(base + e); break
def model(k):
    k = k.lower()
    if k not in FILES: return
    keep.add(k); d = data(k)
    if d[:4] == b'IDP2':
        ns, off = struct.unpack_from('<i', d, 20)[0], struct.unpack_from('<i', d, 44)[0]
        for i in range(ns): s = d[off + 64 * i:off + 64 * i + 64].split(b'\0')[0].decode('latin-1').lower(); image(os.path.splitext(s)[0])
def texts(t):                   # every path that a text names
    for p in re.findall(r'[\w./-]+\.(?:wav|md2|sp2|pcx|tga|jpg|png|wal)', t, re.I):
        p = p.lower().lstrip('/'); e = os.path.splitext(p)
        if e[1] == '.wav': want('sound/' + p); want(p)
        elif e[1] == '.md2': model(p)
        elif e[1] == '.sp2': want(p)
        else: image(e[0]); image('pics/' + e[0]); want(p)
for r, _, names in os.walk(os.path.join(MOD, 'src')):
    for x in names:
        if x.endswith(('.c', '.h')): texts(open(os.path.join(r, x), encoding='latin-1').read())
for k in FILES:
    if k.startswith(WHOLE) or k.startswith(tuple('sound/%s/' % n for n in NATIONS)) or k.startswith(tuple('models/%s/' % n for n in NATIONS)) or (k.startswith('pics/') and not k.startswith('pics/objectives/')): keep.add(k)
bmodels = {}
for m in MAPS:
    k = 'maps/%s.bsp' % m
    if k not in FILES: sys.exit('no map ' + m)
    keep.add(k); d = data(k); lump = lambda i: d[struct.unpack_from('<ii', d, 8 + 8 * i)[0]:][:struct.unpack_from('<ii', d, 8 + 8 * i)[1]]
    ents = lump(0).split(b'\0')[0].decode('latin-1')
    for e in ('', '_tdm', '_ffa'):
        p = os.path.join(MOD, 'ents', m + e + '.ent')
        if os.path.exists(p): ents += open(p, encoding='latin-1').read()
    texts(ents)
    for w in re.findall(r'"(?:noise|sound|soundlocation|musictrack|model|usermodel)" "([^"*]+)"', ents, re.I):
        w = w.lower(); want('sound/' + w); want('sound/' + w + '.wav'); model(w); model('models/' + w); model('models/' + w + '/tris.md2')
    sky = (re.findall(r'"sky" "([^"]*)"', ents, re.I) or ['unit1_'])[-1].lower()
    for s in ('rt', 'bk', 'lf', 'ft', 'up', 'dn'): image('env/' + sky + s)
    t = lump(5); todo = {t[i + 40:i + 72].split(b'\0')[0].decode('latin-1').lower() for i in range(0, len(t), 76)}; seen = set()
    while todo:
        x = todo.pop(); seen.add(x); w = 'textures/%s.wal' % x
        if w in FILES:
            keep.add(w); nxt = data(w)[56:88].split(b'\0')[0].decode('latin-1').lower()      # the next one of an animation
            if nxt and nxt not in seen: todo.add(nxt)
        for e in IMG:
            if 'textures/' + x + e in FILES: keep.add('textures/' + x + e); break
        else:
            if w not in FILES: missing.add(w)
keep = {k for k in keep if not k.endswith(('.db', '.cfg'))} - MINE
own = {'maps/%s.bsp' % m for m in MAPS if os.path.exists(os.path.join(MOD, 'maps', m + '.bsp'))}
by = {}
for k in keep: t = k.split('/')[0]; by[t] = by.get(t, 0) + FILES[k][3]
print('%i of %i files, %.0f MB:' % (len(keep), len(FILES), sum(by.values()) / 1048576), ', '.join('%s %.0f' % (t, z / 1048576) for t, z in sorted(by.items(), key=lambda x: -x[1])))
print('not there (%i): %s' % (len(missing), ' '.join(sorted(missing)[:20])))
if a.dry: sys.exit()

# ---- the packages
os.makedirs(a.out, exist_ok=True); TOP = 'KingsOfNormandy/'
def write_pak(path, names):
    table = b''
    with open(path, 'wb') as f:
        f.write(bytes(12))
        for k in names: d = data(k); raw = FILES[k][0].encode('latin-1'); table += raw.ljust(56, b'\0') + struct.pack('<ii', f.tell(), len(d)); f.write(d)
        o = f.tell(); f.write(table); f.seek(0); f.write(b'PACK' + struct.pack('<ii', o, len(table)))
long_ = {k for k in keep if len(FILES[k][0]) > 55}; base = sorted(keep - own - long_)
write_pak(os.path.join(a.out, 'pak0.pak'), base)
README = """Kings of Normandy %s

The easy way: use the launcher of quake2.cl, that installs and updates everything.

By hand: this folder needs pak0.pak, pak1.pak and pak2.pak of your Quake II in the folder baseq2. Then open r1q2.exe.

Free and non-commercial. Based on D-Day: Normandy, by Vipersoft, and on the work of the D-Day Chile community (dday.cl).
The program is r1q2 (GPL). Quake II is of id Software.
""" % a.version
root = [f for f in ('r1q2.exe', 'ref_gl.dll', 'jpeg62.dll', 'libpng16.dll', 'zlib1.dll')]
def make(name, whole):
    p = os.path.join(a.out, name)
    with zipfile.ZipFile(p, 'w', zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for f in root: z.write(os.path.join(a.client, f), TOP + f)
        z.write(os.path.join(DDAY, 'zz_mod.pak'), TOP + 'dday/zz_mod.pak'); z.writestr(TOP + 'README.txt', README.replace('\n', '\r\n')); z.writestr(TOP + '.dday-pvp-version', a.version)
        for k in sorted(own): z.writestr(TOP + 'dday/' + FILES[k][0], data(k))
        if whole:
            z.write(os.path.join(a.out, 'pak0.pak'), TOP + 'dday/pak0.pak')
            for k in sorted(long_): z.writestr(TOP + 'dday/' + FILES[k][0], data(k))
    h = hashlib.sha256(open(p, 'rb').read()).hexdigest(); print('%s  %.1f MB  %s' % (name, os.path.getsize(p) / 1048576, h)); return dict(name=name, bytes=os.path.getsize(p), sha256=h)
full, up = make('dday-client-%s.zip' % a.version, True), make('dday-client-update-%s.zip' % a.version, False); os.remove(os.path.join(a.out, 'pak0.pak'))
json.dump(dict(version=a.version, date=time.strftime('%Y-%m-%d'), maps=MAPS, full=full, update=up), open(os.path.join(a.out, 'latest.json'), 'w'), indent=1)

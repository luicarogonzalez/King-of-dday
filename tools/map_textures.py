"""Which textures of each map our client does not have (they are drawn as a red net), and its sky.

    python tools/map_textures.py [<map> ...]          without maps: the ones that have routes for the bots
"""
import os, struct, glob, sys
GAME = r'D:\2022\dday-client\dday'; NAV = r'D:\2022\ddaychile\installer\Dday Normandy\dday\navigation'; have = set()
for p in glob.glob(GAME + r'\*.pak') + glob.glob(r'D:\2022\dday-client\baseq2\*.pak'):
    with open(p, 'rb') as f:
        o, l = struct.unpack('<ii', f.read(12)[4:]); f.seek(o); d = f.read(l)
    for i in range(0, l, 64): have.add(d[i:i + 56].split(b'\0')[0].decode('latin-1').lower())
for base in (GAME, r'D:\2022\dday-client\baseq2'):
    for sub in ('textures', 'env'):
        for r, _, fs in os.walk(os.path.join(base, sub)):
            for f in fs: have.add(os.path.relpath(os.path.join(r, f), base).replace('\\', '/').lower())
files = {os.path.splitext(f)[0].lower(): f for f in os.listdir(GAME + r'\maps') if f.lower().endswith('.bsp')}
for m in [x.lower() for x in sys.argv[1:]] or sorted(os.path.splitext(f)[0].lower() for f in os.listdir(NAV) if f.endswith('.nav')):
    if m not in files: print('%-14s no map' % m); continue
    b = open(os.path.join(GAME, 'maps', files[m]), 'rb').read(); h = struct.unpack_from('<38i', b, 8); o, l = h[10], h[11]; fo, fl = h[12], h[13]
    tex = [b[o + i + 40:o + i + 72].split(b'\0')[0].decode('latin-1').lower() for i in range(0, l, 76)]; flags = [struct.unpack_from('<i', b, o + i + 32)[0] for i in range(0, l, 76)]; used = {}
    for i in range(fo, fo + fl, 20):
        t = struct.unpack_from('<H', b, i + 10)[0]
        if t < len(tex) and not flags[t] & 0x84: used[tex[t]] = used.get(tex[t], 0) + 1          # not sky nor nodraw
    miss = {t: n for t, n in used.items() if not any('textures/' + t + e in have for e in ('.wal', '.tga', '.jpg', '.png'))}; ent = b[h[0]:h[0] + h[1]].decode('latin-1'); sky = ent.split('"sky"')[1].split('"')[1].lower() if '"sky"' in ent else '-'
    print('%-14s faces without texture %5.1f%%  (%d of %d textures) sky %s %s  %s' % (m, 100 * sum(miss.values()) / max(1, sum(used.values())), len(miss), len(used), sky, 'ok' if sky == '-' or any('env/' + sky + 'rt' + e in have for e in ('.pcx', '.tga', '.jpg', '.png')) else 'MISSING', ' '.join(sorted(miss, key=miss.get, reverse=True)[:4])))

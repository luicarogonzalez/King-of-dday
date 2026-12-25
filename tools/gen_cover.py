"""Builds the cover that src/p_cover.c scatters over the maps, out of D-Day's own textures and models.

    python tools/gen_cover.py [--preview picture.png]          reads D:\\2022\\dday-client\\dday, writes models/objects/cover/

  null      nothing to see, for the collision boxes without a look (the clients still get them, so they predict them)
  crate     frames 0-2: cubes of 32, 48 and 64          supply   crates under a canvas, 64 x 64 x 56
  drums     four oil drums, 64 x 64 x 40                bags     a wall of sandbags, 96 x 32 x 40
  ruin      what is left of a wall, 96 x 32 x 80, down in steps to 64 and 40
  hay       four bales, 64 x 64 x 64                    rock     mapmodels/ed/rock1, 96 x 96 x 56
  tank      the burnt Panther of kfhd, 200 long, with the gun over its nose            tree     mapmodels/afrowuk/tree1

Sizes are the collision boxes of p_cover.c: what is drawn stays inside them (the gun and the rock's corners do not). The floor is
at z -16 (LIFT there): the light of a model is the one at its origin, and a piece may sink a bit. x and y centered, the long side along x. One picture (skin0-2) for all, in three paints; rock and tank have theirs.
"""
import argparse, glob, io, math, os, struct
import numpy as np
from PIL import Image, ImageEnhance

HERE = os.path.dirname(os.path.abspath(__file__)); MOD = os.path.dirname(HERE); GAME = r'D:\2022\dday-client\dday'; OUT = os.path.join(MOD, 'models', 'objects', 'cover')
rng = np.random.default_rng(44); S = 512

# --- files of the game, loose or in its paks
INDEX = {}
def index():
    for p in [r'D:\Quake 2\baseq2\pak0.pak'] + sorted(p for p in glob.glob(GAME + r'\*.pak') if 'zz_mod' not in p):
        with open(p, 'rb') as f:
            o, l = struct.unpack('<ii', f.read(12)[4:]); f.seek(o); d = f.read(l)
        for i in range(0, l, 64): INDEX[d[i:i + 56].split(b'\0')[0].decode('latin-1').lower()] = (p, *struct.unpack_from('<ii', d, i + 56))
def load(name):
    if name in INDEX:
        p, o, l = INDEX[name]
        with open(p, 'rb') as f: f.seek(o); return f.read(l)
    q = os.path.join(GAME, name); return open(q, 'rb').read() if os.path.exists(q) else None
def picture(name):
    for e in ('.tga', '.png', '.jpg', '.pcx'):
        d = load(name + e)
        if d: return Image.open(io.BytesIO(d)).convert('RGB')
    d = load(name + '.wal'); w, h, o = struct.unpack_from('<3I', d, 32); im = Image.frombytes('P', (w, h), d[o:o + w * h]); im.putpalette(load('pics/colormap.pcx')[-768:]); return im.convert('RGB')

# --- the picture: where each texture goes (x y w h), and what it is in each paint
TILES = dict(crate=(0, 0, 128, 128), cratetop=(128, 0, 128, 128), canvas=(256, 0, 128, 128), canvastop=(384, 0, 128, 128), drum=(0, 128, 128, 64), drumtop=(128, 128, 64, 64), hayside=(192, 128, 128, 64), hayend=(320, 128, 64, 64),
             bag=(384, 128, 64, 64), bagend=(448, 128, 64, 64), wall=(0, 192, 256, 128), walltop=(256, 192, 128, 128), rubble=(384, 192, 128, 128))
PAINT = [dict(crate='beach/cratex1', cratetop='beach/cratex2', canvas='aaron/crateside1', canvastop='aaron/cratetop1', drum='olive', drumtop='afrowuk2/afrow_barrel4t', hayside='rabid/1_hayside', hayend='rabid/1_hayfront',
              bag='dday/sandbag3', bagend='dday/sandbag3', wall='carentan/v_stonewall03', walltop='carentan/v_stonewalltop01', rubble='debris/dirtrubble')]
PAINT.append(dict(PAINT[0], crate='afrowuk2/afrow_box6a', cratetop='afrowuk2/afrow_box6a', drum='afrowuk2/afrow_barrel4d', wall='carentan/v_stonewall01', rubble='debris/rubble_brick_1'))
PAINT.append(dict(PAINT[0], crate='afrowuk2/afrow_box1', cratetop='beach/cratex2', drum='afrowuk2/afrow_barrel4b', wall='inland/sandbag64', rubble='debris/rubble_brick_1'))
LIGHT = {'dday/sandbag3': .6, 'carentan/v_stonewall03': .65, 'carentan/v_stonewall01': .55, 'carentan/v_stonewalltop01': .6, 'afrowuk2/afrow_box6a': 1.35, 'afrowuk2/afrow_barrel4b': 1.5, 'afrowuk2/afrow_barrel4d': 1.25,
         'debris/dirtrubble': 1.3, 'aaron/crateside1': .62, 'aaron/cratetop1': .62, 'rabid/1_hayside': 1.3, 'rabid/1_hayfront': 1.3}
def skin(paint):
    im = Image.new('RGB', (S, S))
    for t, (x, y, w, h) in TILES.items():
        p = picture('textures/' + ('afrowuk2/afrow_barrel4b' if paint[t] == 'olive' else paint[t])); W, H = p.size
        if t in ('bag', 'bagend'): p = p.crop((2, 2, W // 2 - 2, H // 2 - 2)) if t == 'bag' else p.crop((W // 2 + 2, H // 2 + 2, W - 2, H - 2))
        if t == 'wall' and W == H: q = Image.new('RGB', (2 * W, H)); q.paste(p, (0, 0)); q.paste(p, (W, 0)); p = q
        if t == 'drum': q = Image.new('RGB', (2 * W, H)); q.paste(p, (0, 0)); q.paste(p, (W, 0)); p = q
        if paint[t] == 'olive': p = Image.fromarray(np.clip(np.asarray(p, float).mean(2, keepdims=True) * [1.75, 1.85, 1.15], 0, 255).astype(np.uint8))
        if t == 'drumtop': p = p.crop((4, 4, W - 4, H - 4))
        im.paste(ImageEnhance.Brightness(p.resize((w, h), Image.LANCZOS)).enhance(LIGHT.get(paint[t], 1)), (x, y))
    return im

# --- meshes: vertices are shared inside a part, so that its light is smooth, and not between faces that make an edge
class Mesh:
    def __init__(m): m.v = []; m.st = []; m.t = []
    def uv(m, tile, u, v): x, y, w, h = TILES[tile]; m.st.append((x + .8 + u * (w - 1.6), y + .8 + v * (h - 1.6))); return len(m.st) - 1
    def face(m, first, inside):
        """the triangles from first on look away from inside(their middle), a point behind them"""
        for i in range(first, len(m.t)):
            v, s = m.t[i]; a, b, c = (np.array(m.v[k]) for k in v); mid = (a + b + c) / 3
            if np.dot(np.cross(c - a, b - a), mid - np.array(inside(mid))) < 0: m.t[i] = (v[::-1], s[::-1])
    def grid(m, P, tile, uv=None):
        """P[i][j]: points, i along u, j along v"""
        P = np.asarray(P, float); a, b = P.shape[:2]; n = len(m.v); s = len(m.st); m.v += [tuple(p) for p in P.reshape(-1, 3)]
        for i in range(a):
            for j in range(b): m.uv(tile, *(uv(i / (a - 1), j / (b - 1)) if uv else (i / (a - 1), j / (b - 1))))
        for i in range(a - 1):
            for j in range(b - 1):
                q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]; k = [x * b + y for x, y in q]
                for c in ((0, 1, 2), (0, 2, 3)): m.t.append(([n + k[x] for x in c], [s + k[x] for x in c]))
    def box(m, c, size, side, top, yaw=0, taper=0, uvs=None, bottom=False):
        """standing on c, turned yaw degrees; taper: how much smaller its top is"""
        first = len(m.t); x, y, z = [s / 2 for s in size[:2]] + [size[2]]; a = math.radians(yaw); X, Y = x - taper, y - taper
        rot = lambda p: (c[0] + p[0] * math.cos(a) - p[1] * math.sin(a), c[1] + p[0] * math.sin(a) + p[1] * math.cos(a), c[2] + p[2])
        B = [(x, -y), (x, y), (-x, y), (-x, -y)]; T = [(X, -Y), (X, Y), (-X, Y), (-X, -Y)]
        for i in range(4):
            j = (i + 1) % 4; t = side[i % 2] if isinstance(side, tuple) else side
            m.grid([[rot((*T[i], z)), rot((*B[i], 0))], [rot((*T[j], z)), rot((*B[j], 0))]], t, uvs)
        m.grid([[rot((-X, Y, z)), rot((-X, -Y, z))], [rot((X, Y, z)), rot((X, -Y, z))]], top)
        if bottom: m.grid([[rot((-x, y, 0)), rot((-x, -y, 0))], [rot((x, y, 0)), rot((x, -y, 0))]], top)
        m.face(first, lambda q: (c[0], c[1], c[2] + z / 2))
    def drum(m, cx, cy, z, r, h, n=14, turn=0.):
        first = len(m.t); ring = lambda R, Z: [(cx + R * math.cos(turn + 2 * math.pi * k / n), cy + R * math.sin(turn + 2 * math.pi * k / n), Z) for k in range(n + 1)]
        prof = [(r - .7, h), (r, h - 1), (r - .7, h * .68), (r, h * .65), (r - .7, h * .62), (r - .7, h * .36), (r, h * .33), (r - .7, h * .30), (r, 1), (r - .7, 0)]
        R = [ring(q, z + Z) for q, Z in prof]; n0 = len(m.v); s0 = len(m.st); b = len(prof)
        for k in range(n + 1):
            for j, (q, Z) in enumerate(prof): m.v.append(R[j][k]); m.uv('drum', k / n, 1 - Z / h)
        for k in range(n):
            for j in range(b - 1):
                q = [k * b + j, k * b + j + 1, (k + 1) * b + j + 1, (k + 1) * b + j]
                for c in ((0, 1, 2), (0, 2, 3)): m.t.append(([n0 + q[x] for x in c], [s0 + q[x] for x in c]))
        n1 = len(m.v); s1 = len(m.st); top = ring(r - .8, z + h - .8); m.v += top[:n]
        for k in range(n): m.uv('drumtop', .5 + .5 * math.cos(2 * math.pi * k / n), .5 - .5 * math.sin(2 * math.pi * k / n))
        for k in range(1, n - 1): m.t.append(([n1, n1 + k, n1 + k + 1], [s1, s1 + k, s1 + k + 1]))
        m.face(first, lambda q: (cx, cy, z + h / 2 if q[2] > z + h - 1 else q[2]))
    def bag(m, c, size, yaw):
        """a full sandbag: a pillow, flat where the others press it"""
        first = len(m.t); a = math.radians(yaw); x, y, z = [s / 2 for s in size]; nu, nv = 8, 5; P = []
        for i in range(nu + 1):
            t = 2 * math.pi * i / nu + math.pi / 8; row = []
            for j in range(nv + 1):
                f = math.pi * j / nv; k = lambda w, e: math.copysign(abs(w) ** e, w); r = k(math.sin(f), .45)
                p = (x * r * k(math.cos(t), .5), y * r * k(math.sin(t), .5), z * k(math.cos(f), .55)); row.append((c[0] + p[0] * math.cos(a) - p[1] * math.sin(a), c[1] + p[0] * math.sin(a) + p[1] * math.cos(a), c[2] + z + p[2]))
            P.append(row)
        m.grid(P, 'bag', lambda u, v: (abs(2 * u - 1), v)); m.face(first, lambda q: (c[0], c[1], c[2] + z))
    def arrays(m, V=None): return (np.array(m.v, float) if V is None else V), np.array(m.st, float), np.array([a + b for a, b in m.t], int)

def crate():
    F = []
    for s in (32, 48, 64):
        m = Mesh(); m.box((0, 0, 0), (s, s, s), 'crate', 'cratetop'); F.append(np.array(m.v, float))
    return F, m
def supply():
    m = Mesh(); m.box((0, 0, 0), (62, 62, 52), 'canvas', 'canvastop', taper=2)
    P = [[(-30 + 60 * i / 4, 30 - 60 * j / 4, 52 + (3.6 * math.sin(math.pi * i / 4) * math.sin(math.pi * j / 4))) for j in range(5)] for i in range(5)]; n = len(m.t); m.grid(P, 'canvastop'); m.face(n, lambda q: (0, 0, 0)); return [np.array(m.v, float)], m
def drums():
    m = Mesh()
    for i, (x, y) in enumerate(((-16, -15.5), (15.5, -16), (-15.5, 16), (16, 15.5))): m.drum(x, y, 0, 14.8, 40 - (i % 2) * .6, turn=rng.random() * 6)
    return [np.array(m.v, float)], m
def bags():
    m = Mesh(); h = 10.4
    for tier in range(4):
        n = 4 - tier % 2; w = 96 / 4; x0 = -48 + w / 2 + (w / 2 if tier % 2 else 0); deep = 15.6 - tier * .7
        for side in (-1, 1):
            for i in range(n): m.bag((x0 + i * w + rng.normal() * .5, side * (deep / 2 + .1), tier * 9.6), (w + .8, deep, h), rng.normal() * 2.5)
        if tier % 2:                     # half a bag on each end, across
            for e in (-1, 1): m.bag((e * (48 - w / 4 - .4), 0, tier * 9.6), (2 * deep, w / 2, h), 90 + rng.normal() * 2)
    return [np.array(m.v, float)], m
def ruin():
    m = Mesh(); n = 13; X = np.linspace(-46, 46, n); top = np.interp(X, [-46, -30, -16, -8, 10, 18, 46], [78, 80, 74, 62, 60, 40, 30]) + rng.normal(size=n) * 2.2; top = np.minimum(top, np.where(X < -15.9, 80, np.where(X < 16.1, 64, 40))); th = 9
    for s in (-1, 1): m.grid([[(X[i], s * th, top[i]), (X[i], s * (th + .6), 0)] for i in range(n)], 'wall', lambda u, v: (u, 1 - top[int(round(u * (n - 1)))] / 82 * (1 - v)))
    m.face(0, lambda q: (q[0], 0, q[2])); k = len(m.t)
    m.grid([[(X[i], th, top[i]), (X[i], 0, top[i] + rng.random() * 2.5 - 1.5), (X[i], -th, top[i])] for i in range(n)], 'walltop', lambda u, v: (u, .25 + .4 * v))
    m.face(k, lambda q: (q[0], 0, q[2] - 40)); k = len(m.t)
    for e in (0, n - 1): m.grid([[(X[e], -th, top[e]), (X[e], -th, 0)], [(X[e], th, top[e]), (X[e], th, 0)]], 'wall', lambda u, v: (.2 * u, 1 - top[e] / 82 * (1 - v)))
    m.face(k, lambda q: (0, 0, q[2])); k = len(m.t)
    for s in (-1, 1):                    # what fell at its feet
        a, b = 10, 4; hgt = np.outer(np.sin(np.linspace(.35, math.pi - .2, a)), [1, .72, .4, 0]) * 13 * (rng.random((a, b)) * .7 + .6)
        m.grid([[(-47 + 94 * i / (a - 1), s * (8 + 7.5 * j / (b - 1) + (rng.random() - .5) * (0 < j < b - 1)), hgt[i, j]) for j in range(b)] for i in range(a)], 'rubble', lambda u, v: (u, .3 * v + (.5 if s > 0 else 0)))
    m.face(k, lambda q: (q[0], 0, -30))
    return [np.array(m.v, float)], m
def hay():
    m = Mesh(); side = ('hayend', 'hayside')
    for x, y, z, yaw in ((-15.6, 0, 0, 90), (15.8, .4, 0, 91), (.2, -15.6, 31.5, 1), (0, 15.7, 31.5, -1)): m.box((x, y, z), (62, 31, 31.5), side, 'hayside', yaw=yaw, taper=.8, bottom=z > 0)
    return [np.array(m.v, float)], m

# --- the ones that D-Day has whole
def md2(name):
    b = load(name); h = struct.unpack_from('<17i', b); s = np.array(struct.unpack_from('<3f', b, h[14])); t = np.array(struct.unpack_from('<3f', b, h[14] + 12))
    V = np.frombuffer(b, np.uint8, h[6] * 4, h[14] + 40).reshape(-1, 4)[:, :3] * s + t; st = np.array([struct.unpack_from('<hh', b, h[12] + 4 * i) for i in range(h[7])], float); return V, st, np.array([struct.unpack_from('<6H', b, h[13] + 12 * i) for i in range(h[8])], int), h[2:4]
def rock():
    V, st, T, size = md2('models/mapmodels/ed/rock1.md2'); V = V - [*(V.min(0) + V.max(0))[:2] / 2, 0]; V = V * [100 / np.ptp(V[:, 0]), 100 / np.ptp(V[:, 1]), 62 / np.ptp(V[:, 2])]; V[:, 2] -= V[:, 2].max() - 56; return V, st, T, size, picture('models/mapmodels/ed/rock1')
def tree():
    V, st, T, size = md2('models/mapmodels/afrowuk/tree1.md2'); return V, st, T, size, picture('models/mapmodels/afrowuk/tree1_skin')
def weld(V, T):
    """the ones in the same place are one: no more than 2048 fit"""
    k = np.round((V - V.min(0)) / np.maximum(np.ptp(V, axis=0) / 255, 1e-4)).astype(int); u, first, back = np.unique(k, axis=0, return_index=True, return_inverse=True); back = back.reshape(-1); T = T.copy(); T[:, :3] = back[T[:, :3]]
    return V[first], T[(T[:, 0] != T[:, 1]) & (T[:, 1] != T[:, 2]) & (T[:, 0] != T[:, 2])]
def tank():
    V, st, T, size = md2('models/kfhd/tank.md2'); V = V @ np.array([[0, -1, 0], [1, 0, 0], [0, 0, 1.]]); V[:, 2] -= V[:, 2].min(); low = V[V[:, 2] < 25]; V[:, 0] -= (low[:, 0].min() + low[:, 0].max()) / 2; V[:, 1] -= (low[:, 1].min() + low[:, 1].max()) / 2
    V, T = weld(V, T); print('tank: tracks %s, all %s to %s' % (np.ptp(low, axis=0).round(), V.min(0).round(), V.max(0).round())); hi = V[V[:, 2] > 62]; mid = V[(V[:, 2] > 40) & (V[:, 2] < 60)]; print('      turret %s to %s, hull top %s to %s' % (np.percentile(hi, 4, 0).round(), np.percentile(hi, 96, 0).round(), np.percentile(mid, 4, 0).round(), np.percentile(mid, 96, 0).round())); return V, st, T, size, picture('models/kfhd/skin')

def anorms():
    return np.array([[float(x) for x in l.replace('f', '').strip(' {},\t\r\n').split(',')] for l in open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'engine', 'ref_gl', 'anorms.h')) if l.strip().startswith('{')])
def normals(V, T):
    n = np.zeros_like(V); a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; f = np.cross(c - a, b - a)
    for k in range(3): np.add.at(n, T[:, k], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
def write(name, frames, st, T, size, skins, A):
    # quarter units and small steps: 8 bits for each axis of the whole model
    assert len(frames[0]) <= 2048 and len(T) <= 4096, (name, len(frames[0]), len(T)); F = b''
    frames = [V - [0, 0, 0 if name == 'null' else 16] for V in frames]
    for V in frames:
        lo, hi = V.min(0), V.max(0); s = np.maximum((hi - lo) / 255, 1e-4); q = np.clip(np.round((V - lo) / s), 0, 255).astype(np.uint8); n = np.argmax(normals(V, T) @ A.T, 1).astype(np.uint8)
        F += struct.pack('<6f16s', *s, *lo, name.encode()) + np.column_stack([q, n]).tobytes()
    sk = b''.join(x.encode().ljust(64, b'\0') for x in skins); s_ = np.round(st).astype('<i2').tobytes(); t_ = T.astype('<u2').tobytes()
    gl = b''.join(struct.pack('<i', 3) + b''.join(struct.pack('<ffi', st[t[3 + k]][0] / size[0], st[t[3 + k]][1] / size[1], t[k]) for k in range(3)) for t in T) + struct.pack('<i', 0)
    o = [68]; [o.append(o[-1] + len(x)) for x in (sk, s_, t_, F, gl)]
    head = struct.pack('<17i', 0x32504449, 8, size[0], size[1], len(F) // len(frames), len(skins), len(frames[0]), len(st), len(T), len(gl) // 4, len(frames), *o)
    V = frames[-1]; a, b_, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; out = np.einsum('ij,ij->i', np.cross(c - a, b_ - a), (a + b_ + c) / 3 - V.mean(0))
    p = os.path.join(OUT, name, 'tris.md2'); os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(head + sk + s_ + t_ + F + gl)
    print('%-8s %4d vertices %4d triangles  %s to %s' % (name, len(frames[0]), len(T), (frames[-1].min(0) + [0, 0, 16]).round(1), (frames[-1].max(0) + [0, 0, 16]).round(1)), '  faces that look out %.0f%%' % (100 * (out > 0).mean()))
def save_skin(im, path):
    """.pcx in the palette of the game for any client, and .tga with all the colors, that ours takes first"""
    pal = Image.new('P', (1, 1)); raw = load('pics/colormap.pcx')[-768:]; pal.putpalette(raw); os.makedirs(os.path.dirname(path), exist_ok=True); im.quantize(palette=pal, dither=Image.FLOYDSTEINBERG).save(path + '.pcx'); im.save(path + '.tga')

if __name__ == '__main__':
    ap = argparse.ArgumentParser(); ap.add_argument('--preview'); a = ap.parse_args(); index(); A = anorms(); assert len(A) == 162; base = 'models/objects/cover/'; seen = []
    skins = [base + 'skin%d.pcx' % i for i in range(3)]; ims = [skin(p) for p in PAINT]
    for i, im in enumerate(ims): save_skin(im, os.path.join(OUT, 'skin%d' % i))
    for f in (crate, supply, drums, bags, ruin, hay):
        F, m = f(); V, st, T = m.arrays(); write(f.__name__, F, st, T, (S, S), skins, A); seen += [(f.__name__, F[-1], st / S, T, ims)]
    write('null', [np.zeros((3, 3))], np.zeros((3, 2)), np.array([[0, 1, 2, 0, 1, 2]]), (S, S), skins[:1], A)
    for f in (rock, tree, tank):
        V, st, T, size, im = f(); n = f.__name__; W, H = im.size; k = min(1, 512 / max(W, H)); im = im.resize((max(1, int(W * k)), max(1, int(H * k))), Image.LANCZOS) if k < 1 else im
        q = np.asarray(im).copy(); blue = (q[..., 2] > 150) & (q[..., 0] < 60) & (q[..., 1] < 60); q[blue] = np.median(q[~blue], axis=0); im = Image.fromarray(q)
        save_skin(im, os.path.join(OUT, n, 'skin')); write(n, [V], st, T, size, [base + n + '/skin.pcx'], A); seen += [(n, V, st / np.array(size), T, [im])]
    if a.preview:
        import look_md2 as L
        out = Image.new('RGB', (4 * 300, 5 * 230))
        k = 0
        for n, V, st, T, im in seen:
            for q in range(2): out.paste(L.render(V, st, T, im[q % len(im)], (30, 205)[q]), (k % 4 * 300, k // 4 * 230)); k += 1
        out.save(a.preview)

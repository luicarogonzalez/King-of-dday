"""The flag on the back of who has a killing spree (src/p_spree.c): a pole with the flag of his country.

Writes models/objects/spreeflag/<nation>.md2, .pcx and .png. The soldiers of all the nations have the same skeleton and 302
frames, and an attached model uses the frame of the soldier: the pole is fastened to the back of players/usa/tris.md2 in
each one of them, almost upright (also when he crawls), and the cloth waves with the frames.
    python gen_spreeflag.py <anorms.h> [preview.png]
"""
import os, re, struct, sys, itertools
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import gen_moneybag as g

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'models', 'objects', 'spreeflag')
SOLDIER = r'D:\2022\ddaychile\installer\Dday Normandy\dday\players\usa\tris.md2'
W, H = 256, 128
CLOTH, WOOD, METAL = (0, 0, 224, 128), (232, 0, 256, 96), (232, 100, 256, 128)
LONG, WIDE, TALL = 47.0, 27.0, 16.5         # the pole and the cloth
NU, NV = 7, 3


def soldier():
    d = open(SOLDIER, 'rb').read(); h = struct.unpack('<17i', d[:68]); F, N = [], []
    for i in range(h[10]):
        o = h[14] + i * h[4]; s, t = np.frombuffer(d, '<f4', 3, o), np.frombuffer(d, '<f4', 3, o + 12)
        N.append(re.sub(r'\d+$', '', d[o + 24:o + 40].split(b'\0')[0].decode('latin-1')))
        F.append(np.frombuffer(d, np.uint8, h[6] * 4, o + 40).reshape(-1, 4)[:, :3] * s + t)
    return N, np.array(F, float)


def torso(F):
    """the vertices of the chest: the ones that keep their distances in all the frames; rotation and place of them in each frame"""
    a = F[0]; near = np.where((a[:, 2] > 1) & (a[:, 2] < 14) & (np.abs(a[:, 1] + 1.5) < 6) & (a[:, 0] < 8))[0]
    P = F[::5, near]; D = np.linalg.norm(P[:, :, None] - P[:, None], axis=3); dev = D.std(0); score = np.median(dev, 1)
    keep = near[np.argsort(score)[:max(24, len(near) // 3)]]; A = a[keep]; ca = A.mean(0); R, T = [], []
    for f in F:
        B = f[keep]; cb = B.mean(0); u, _, vt = np.linalg.svd((A - ca).T @ (B - cb)); d = np.sign(np.linalg.det(vt.T @ u.T)); r = vt.T @ np.diag([1, 1, d]) @ u.T
        R.append(r); T.append(cb - r @ ca)
    err = np.mean([np.linalg.norm((F[i][keep] - T[i]) @ R[i] - A, axis=1).mean() for i in range(len(F))])
    print('chest: %i vertices, %.2f units off' % (len(keep), err)); back = a[near]; back = back[back[:, 2] > 7]
    return np.array(R), np.array(T), np.array([back[:, 0].min() - .6, float(np.median(a[keep][:, 1])), 5.])


def phases(N):
    """of the wave: whole turns in each animation, that a loop has no jump"""
    out = []
    for _, v in itertools.groupby(N):
        n = len(list(v)); turns = max(1, round(n / 9)); out += [k * turns / n for k in range(n)]
    return out


def shape(R, T, back, phase):
    """vertices of one frame: pole (4 sides, 3 rings and a tip), then both sides of the cloth"""
    base = R @ back + T; up = R @ np.array([0, 0, 1.]); d = up * .3 + np.array([0, 0, .8]); fwd = R @ np.array([1., 0, 0])
    head = np.array([fwd[0], fwd[1], 0]) if np.hypot(fwd[0], fwd[1]) > .35 else np.array([up[0], up[1], 0]); head /= max(np.linalg.norm(head), 1e-6)
    d -= head * .10; d /= np.linalg.norm(d)
    side = np.array([-head[1], head[0], 0]); out = -head * .72 + side * .69; out -= d * (out @ d); out /= np.linalg.norm(out); across = np.cross(d, out)
    V = []
    for z, r in ((-7, .75), (LONG - 1.5, .6), (LONG - .5, 1.15)):
        for k in range(4): a = np.pi / 2 * k + .8; V.append(base + d * z + (out * np.cos(a) + across * np.sin(a)) * r)
    V.append(base + d * (LONG + 3))
    for j in range(NV + 1):
        for i in range(NU + 1):
            u, v = i / NU, j / NV; w = 2 * np.pi * (u * 1.15 - phase + v * .08)
            V.append(base + d * (LONG - 2 - v * TALL - 2.6 * u * u + .7 * u * np.cos(w)) + out * (.6 + u * WIDE * .96) + across * (3.4 * u ** .7 * np.sin(w)))
    return V


def topology():
    st, tris = [], []
    def tri(v, s): tris.append([*v, *s])
    x0, y0, x1, y1 = WOOD
    for ring in range(2):
        for k in range(4):
            a, b = ring * 4 + k, ring * 4 + (k + 1) % 4; s = len(st); r = WOOD if ring == 0 else METAL
            st.extend([(r[0] + 2, r[3] - 2), (r[2] - 2, r[3] - 2), (r[2] - 2, r[1] + 2), (r[0] + 2, r[1] + 2)])
            tri((a, b, b + 4), (s, s + 1, s + 2)); tri((a, b + 4, a + 4), (s, s + 2, s + 3))
    for k in range(4):
        s = len(st); r = METAL; st.extend([(r[0] + 2, r[3] - 2), (r[2] - 2, r[3] - 2), ((r[0] + r[2]) // 2, r[1] + 2)]); tri((8 + k, 8 + (k + 1) % 4, 12), (s, s + 1, s + 2))
    s0 = len(st); x0, y0, x1, y1 = CLOTH
    for j in range(NV + 1):
        for i in range(NU + 1): st.append((round(x0 + 1 + i / NU * (x1 - x0 - 3)), round(y0 + 1 + j / NV * (y1 - y0 - 3))))
    n = NU + 1
    for j in range(NV):
        for i in range(NU):
            a, b, c, d = j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i
            for t in ((a, b, c), (a, c, d)): tri([13 + x for x in t], [s0 + x for x in t]); tri([13 + x for x in t[::-1]], [s0 + x for x in t[::-1]])
    return st, tris


def write(path, frames, st, tris, skin, anorms):
    T = np.array(tris); body = b''
    for name, V in frames:
        v = np.array(V); f = np.cross(v[T[:, 1]] - v[T[:, 0]], v[T[:, 2]] - v[T[:, 0]]); f[24:][1::2] = 0       # the cloth: the normals of one side
        n = np.zeros_like(v)
        for k in range(3): np.add.at(n, T[:, k], f)
        n = -n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9); n[13:, 2] = np.abs(n[13:, 2]) + .5; n /= np.linalg.norm(n, axis=1, keepdims=True)
        lo = v.min(0); sc = (v.max(0) - lo) / 255; q = np.clip(np.round((v - lo) / sc), 0, 255).astype(np.uint8); a = np.argmax(n @ anorms.T, 1)
        body += struct.pack('<6f', *sc, *lo) + name.encode().ljust(16, b'\0') + np.column_stack([q, a.astype(np.uint8)]).astype(np.uint8).tobytes()
    size = len(body) // len(frames)
    gl = b''.join(struct.pack('<i', 3) + b''.join(struct.pack('<ffi', st[x[3 + k]][0] / W, st[x[3 + k]][1] / H, x[k]) for k in range(3)) for x in tris) + struct.pack('<i', 0)
    o1 = 68 + 64; o2 = o1 + 4 * len(st); o3 = o2 + 12 * len(tris); o4 = o3 + len(body)
    head = struct.pack('<4s16i', b'IDP2', 8, W, H, size, 1, len(frames[0][1]), len(st), len(tris), len(gl) // 4, len(frames), 68, o1, o2, o3, o4, o4 + len(gl))
    open(path, 'wb').write(head + skin.ljust(64, b'\0') + b''.join(struct.pack('<2h', *x) for x in st) + b''.join(struct.pack('<6h', *x) for x in tris) + body + gl)


# the flags, drawn four times bigger than the skin
CW, CH = CLOTH[2] * 4, CLOTH[3] * 4


def star(d, x, y, r, color):
    d.polygon([(x + (r if k % 2 == 0 else r * .4) * np.sin(np.pi * k / 5), y - (r if k % 2 == 0 else r * .4) * np.cos(np.pi * k / 5)) for k in range(10)], fill=color)


def usa(d):
    for k in range(13): d.rectangle([0, CH * k / 13, CW, CH * (k + 1) / 13], fill=(186, 30, 44) if k % 2 == 0 else (238, 236, 228))
    w, h = CW * .42, CH * 7 / 13; d.rectangle([0, 0, w, h], fill=(32, 44, 100))
    for j in range(6):
        for i in range(8): star(d, w * (i + .5) / 8, h * (j + .5) / 6, h / 15, (240, 240, 240))     # 48 until 1959


def gbr(d):
    red, white = (196, 24, 42), (240, 240, 236); d.rectangle([0, 0, CW, CH], fill=(18, 36, 104)); L = lambda a, b, c, w: d.line([a, b], fill=c, width=round(w * CH))
    for a, b in (((0, 0), (CW, CH)), ((0, CH), (CW, 0))): L(a, b, white, .24)
    for a, b in (((0, 0), (CW, CH)), ((0, CH), (CW, 0))): L(a, b, red, .09)
    for c, w in ((white, .34), (red, .20)): L((CW / 2, 0), (CW / 2, CH), c, w); L((0, CH / 2), (CW, CH / 2), c, w)


def rus(d):
    gold = (244, 200, 48); d.rectangle([0, 0, CW, CH], fill=(196, 26, 30)); x, y, r = CW * .24, CH * .40, CH * .22
    d.arc([x - r, y - r, x + r, y + r], -70, 150, fill=gold, width=round(CH * .065)); d.line([x - r * .95, y + r * 1.05, x - r * .45, y + r * .55], fill=gold, width=round(CH * .07))
    d.line([x - r * .55, y - r * .55, x + r * .95, y + r * .95], fill=gold, width=round(CH * .06)); d.line([x - r * .95, y - r * .25, x - r * .2, y - r * .98], fill=gold, width=round(CH * .11)); star(d, x, CH * .10, CH * .075, gold)


def pol(d): d.rectangle([0, 0, CW, CH / 2], fill=(238, 236, 230)); d.rectangle([0, CH / 2, CW, CH], fill=(204, 28, 52))


def ita(d):
    for k, c in enumerate(((20, 122, 62), (238, 236, 230), (200, 32, 44))): d.rectangle([CW * k / 3, 0, CW * (k + 1) / 3, CH], fill=c)
    x, y, w, h = CW / 2, CH / 2, CH * .19, CH * .25        # the shield of Savoy
    for m, c in ((1.22, (30, 60, 150)), (1, (200, 32, 44))): d.polygon([(x - w * m, y - h * m), (x + w * m, y - h * m), (x + w * m, y + h * .3 * m), (x, y + h * 1.1 * m), (x - w * m, y + h * .3 * m)], fill=c)
    d.rectangle([x - w * .26, y - h, x + w * .26, y + h * .9], fill=(238, 236, 230)); d.rectangle([x - w, y - h * .38, x + w, y + h * .1], fill=(238, 236, 230))


def jpn(d): r = CH * .32; d.rectangle([0, 0, CW, CH], fill=(238, 236, 230)); d.ellipse([CW / 2 - r, CH / 2 - r, CW / 2 + r, CH / 2 + r], fill=(196, 22, 40))


def grm(d):
    """black, white and red with the cross of the army"""
    for k, c in enumerate(((22, 22, 24), (236, 234, 228), (190, 26, 34))): d.rectangle([0, CH * k / 3, CW, CH * (k + 1) / 3], fill=c)
    x, y = CW / 2, CH / 2
    for r, t, c in ((.40, .15, (236, 234, 228)), (.36, .105, (22, 22, 24))): d.rectangle([x - r * CH, y - t * CH, x + r * CH, y + t * CH], fill=c); d.rectangle([x - t * CH, y - r * CH, x + t * CH, y + r * CH], fill=c)


def skin(draw):
    rng = np.random.default_rng(1944); im = Image.new('RGB', (CW, CH)); draw(ImageDraw.Draw(im)); im = im.resize((CLOTH[2], CLOTH[3]), Image.LANCZOS)
    a = np.asarray(im, float); y, x = np.mgrid[0:CH // 4, 0:CW // 4]; a = a * (.93 + .05 * np.sin(x / 9 + y / 23) + ((x + y) % 2) * .025)[..., None] + rng.normal(0, 3, a.shape)
    a[:, :5] = (206, 200, 180); a[:, -3:] *= .75; out = np.zeros((H, W, 3)); out[:, :CLOTH[2]] = a
    x0, y0, x1, y1 = WOOD; w = np.array([118, 82, 48]) * (1 + .12 * np.sin(np.arange(x1 - x0) * 1.3))[None, :, None]; out[y0:y1 + 2, x0 - 6:x1] = 90; out[y0:y1, x0:x1] = w + rng.normal(0, 5, (y1 - y0, x1 - x0, 1))
    out[METAL[1]:METAL[3], METAL[0]:METAL[2]] = np.array([196, 164, 84]) + rng.normal(0, 7, (28, 24, 1))
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8)).point(lambda c: int(c * .5))        # the engine multiplies the skins by 2


FLAGS = dict(usa=usa, gbr=gbr, rus=rus, pol=pol, ita=ita, jpn=jpn, grm=grm)

if __name__ == '__main__':
    anorms = g.load_anorms(sys.argv[1]); os.makedirs(OUT, exist_ok=True); N, F = soldier(); R, T, back = torso(F); P = phases(N); st, tris = topology()
    frames = [('%s%i' % (N[i][:12], i), shape(R[i], T[i], back, P[i])) for i in range(len(F))]; hi = np.array([np.max(v, 0) for _, v in frames])[:, 2]; print('back', back.round(1), 'top %.0f to %.0f' % (hi.min(), hi.max()))
    for name, draw in FLAGS.items():
        im = skin(draw); im.save(os.path.join(OUT, name + '.png')); im.quantize(256, dither=Image.Dither.FLOYDSTEINBERG).save(os.path.join(OUT, name + '.pcx'))
        write(os.path.join(OUT, name + '.md2'), frames, st, tris, b'models/objects/spreeflag/%s.pcx' % name.encode(), anorms)
    print(len(frames[0][1]), 'verts', len(tris), 'tris', os.path.getsize(os.path.join(OUT, 'usa.md2')) // 1024, 'KB each')

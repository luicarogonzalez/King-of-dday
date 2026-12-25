"""Money bag that a dead player drops: a canvas haversack of the time, with two leather straps and banknotes showing.

Writes models/items/moneybag/{tris.md2,skin.pcx,skin.png}. Needs numpy and Pillow, and anorms.h of any Quake 2 engine.
    python gen_moneybag.py <anorms.h> [preview.png]
"""
import os, re, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'models', 'items', 'moneybag')
W = H = 256
rng = np.random.default_rng(1944)
verts, st, tris = [], [], []            # tris: 3 vertex + 3 st indexes


def grid(fn, rect, nu, nv):
    """surface fn(u,v)->xyz, seen from outside with u to the LEFT and v down (the fronts of an md2 are clockwise), mapped on the rect of the skin"""
    x0, y0, x1, y1 = rect
    base, sb = len(verts), len(st)
    for j in range(nv + 1):
        for i in range(nu + 1):
            u, v = i / nu, j / nv
            verts.append(fn(1 - u, v)); st.append((int(x0 + u * (x1 - x0)), int(y0 + v * (y1 - y0))))
    n = nu + 1
    for j in range(nv):
        for i in range(nu):
            a, b, c, d = j * n + i, j * n + i + 1, (j + 1) * n + i + 1, (j + 1) * n + i
            tris.append([base + a, base + b, base + c, sb + a, sb + b, sb + c])
            tris.append([base + a, base + c, base + d, sb + a, sb + c, sb + d])


def bulge(p, k=0.62):
    """squashes the box towards an ellipsoid: a full bag, not a crate"""
    p = np.array(p, float)
    r = np.linalg.norm(p) or 1
    q = p * (1 - k) + p / r * k * 1.18
    q[2] = max(q[2], -0.80)             # flat on the floor
    return q


SX, SY, SZ = 5.0, 9.0, 7.0              # half sizes: x = depth, y = width, z = height (the origin is the middle)
S = lambda p, g=1.0: tuple(bulge(p) * np.array([SX * g, SY * g, SZ * g]))
FRONT, BACK, SIDE, TOP = (0, 0, 128, 96), (128, 0, 256, 96), (0, 96, 64, 192), (64, 96, 192, 160)
grid(lambda u, v: S((1, 1 - 2 * u, 1 - 2 * v)), FRONT, 6, 5)
grid(lambda u, v: S((-1, 2 * u - 1, 1 - 2 * v)), BACK, 6, 4)
grid(lambda u, v: S((2 * u - 1, 1, 1 - 2 * v)), SIDE, 3, 4)
grid(lambda u, v: S((1 - 2 * u, -1, 1 - 2 * v)), SIDE, 3, 4)
grid(lambda u, v: S((2 * v - 1, 1 - 2 * u, 1)), TOP, 6, 3)
grid(lambda u, v: S((1 - 2 * v, 1 - 2 * u, -1)), SIDE, 2, 2)
# flap: a second layer over the top and half of the front
FLAP = (0, 192, 128, 256)


def flap(u, v):
    y, a = 1.02 - 2.04 * u, v * 1.72
    p = (2 * a - 1, y, 1) if a < 1 else (1, y, 1 - 2 * (a - 1))
    return tuple(np.array(S(p, 1.05)) + (0.25, 0, 0.15))


grid(flap, FLAP, 6, 6)
# banknotes that stick out at both sides of the flap
NOTE = (192, 96, 256, 128)
for y, tilt, z in ((5.6, 0.5, 6.1), (3.2, -0.35, 6.9), (-5.2, -0.6, 6.2)):
    for side in (1, -1):
        def note(u, v, y=y, tilt=tilt, z=z, side=side):
            a = (0.5 - u) * 4.6 * side
            return (0.9 + 0.05 * side + 1.2 * (0.5 - v), y + a * np.cos(tilt), z + 2.6 * (1 - v) - 0.6 + a * np.sin(tilt))
        grid(note, NOTE, 1, 1)
# shoulder strap: an arch over the bag, both faces
STRAP = (192, 128, 256, 144)
for side in (1, -1):
    def strap(u, v, side=side):
        a = np.pi * (u if side > 0 else 1 - u)
        return (-1.2 + 1.3 * (0.5 - v), 7.6 * np.cos(a), 3.2 + 8.2 * np.sin(a) ** 0.8)
    grid(strap, STRAP, 8, 1)


def skin():
    n = rng.normal(0, 1, (H, W))
    soft = np.asarray(Image.fromarray(((rng.random((16, 16))) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC), float) / 255 - .5
    weave = ((np.add.outer(np.arange(H), np.arange(W)) % 2) - .5) * 7 + ((np.arange(H)[:, None] % 4 == 0) * -5)
    img = np.array([112, 104, 70], float)[None, None] + (n * 4 + soft * 34 + weave)[..., None]
    im = Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)); d = ImageDraw.Draw(im)
    seam = (66, 60, 38)
    for r in (FRONT, BACK, SIDE, TOP):
        d.rectangle([r[0], r[1], r[2] - 1, r[3] - 1], outline=seam, width=3)
        for x in range(r[0] + 6, r[2] - 6, 5): d.line([x, r[1] + 6, x + 2, r[1] + 6], fill=(168, 158, 116))
    f = np.asarray(im.crop(FLAP), float) * 0.86 + 6
    im.paste(Image.fromarray(np.clip(f, 0, 255).astype(np.uint8)), FLAP[:2]); d = ImageDraw.Draw(im)
    x0, y0, x1, y1 = FLAP
    d.rectangle([x0, y0, x1 - 1, y1 - 1], outline=(52, 47, 30), width=3)
    for x in range(x0 + 5, x1 - 5, 5): d.line([x, y1 - 7, x + 2, y1 - 7], fill=(160, 150, 108))

    def leather(xa, ya, xb, yb):
        d.rectangle([xa, ya, xb, yb], fill=(98, 58, 30), outline=(48, 27, 13), width=2)
        d.line([xa + 3, ya + 2, xa + 3, yb - 2], fill=(140, 90, 52))
    for x in (30, 90):                  # straps on the flap, going on down the front, with a brass buckle
        leather(x, y0 + 4, x + 11, y1 - 1); leather(x, 34, x + 11, 74)
        d.rectangle([x - 3, y1 - 17, x + 14, y1 - 7], outline=(222, 186, 92), width=3)
    d.ellipse([53, 218, 75, 240], fill=(58, 52, 32)); d.text((61, 223), '$', fill=(232, 208, 120))
    x0, y0, x1, y1 = NOTE
    d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=(150, 178, 128), outline=(58, 88, 56), width=3)
    d.ellipse([x0 + 22, y0 + 7, x0 + 42, y0 + 25], outline=(58, 88, 56), width=2)
    for x in (x0 + 7, x1 - 15): d.rectangle([x, y0 + 7, x + 7, y0 + 14], fill=(74, 108, 70))
    leather(*STRAP[:2], STRAP[2] - 1, STRAP[3] - 1)
    # the engine multiplies the skins by 2 (cvar intensity): the colors above are the ones of the screen
    return im.filter(ImageFilter.UnsharpMask(1, 60, 2)).point(lambda c: int(c * 0.5))


def write_md2(path, anorms, skin=b'models/items/moneybag/skin.pcx', W=W, H=H):
    v = np.array(verts); t = np.array(tris)
    n = np.zeros_like(v); face = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
    for k in range(3): np.add.at(n, t[:, k], face)
    n = -n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)
    lo = v.min(0); sc = (v.max(0) - lo) / 255
    q = np.clip(np.round((v - lo) / sc), 0, 255).astype(np.uint8)
    fr = struct.pack('<6f', *sc, *lo) + b'bag'.ljust(16, b'\0')
    for p, a in zip(q, np.argmax(n @ anorms.T, axis=1)): fr += struct.pack('<4B', *p, a)
    gl = b''.join(struct.pack('<i', 3) + b''.join(struct.pack('<ffi', st[x[3 + k]][0] / W, st[x[3 + k]][1] / H, x[k]) for k in range(3)) for x in tris) + struct.pack('<i', 0)
    sk = skin.ljust(64, b'\0')
    o1 = 68 + 64; o2 = o1 + 4 * len(st); o3 = o2 + 12 * len(tris); o4 = o3 + len(fr)
    head = struct.pack('<4s16i', b'IDP2', 8, W, H, len(fr), 1, len(v), len(st), len(tris), len(gl) // 4, 1, 68, o1, o2, o3, o4, o4 + len(gl))
    open(path, 'wb').write(head + sk + b''.join(struct.pack('<2h', *x) for x in st) + b''.join(struct.pack('<6h', *x) for x in tris) + fr + gl)
    return n


def preview(path, im, n, k=15, W=W, H=H):
    v = np.array(verts); tex = np.asarray(im, float); S0, out = 380, []
    for yaw, pitch in ((25, 20), (160, 20), (75, 35)):
        a, b = np.radians(yaw), np.radians(pitch)
        f = np.array([np.cos(a) * np.cos(b), np.sin(a) * np.cos(b), np.sin(b)]); r = np.array([-np.sin(a), np.cos(a), 0]); u = np.cross(f, r)
        img = np.full((S0, S0, 3), 62.); z = np.full((S0, S0), -1e9)
        X, Y, Z = S0 / 2 + v @ r * k, S0 / 2 + 25 - v @ u * k, v @ f
        for t in tris:
            i = t[:3]; x, y = X[i], Y[i]
            ar = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0])
            if ar <= 0.01: continue     # back face: clockwise on the screen is the front, as in the engine
            gx, gy = np.meshgrid(np.arange(int(x.min()), int(x.max()) + 2), np.arange(int(y.min()), int(y.max()) + 2))
            w1 = ((gx - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (gy - y[0])) / ar
            w2 = ((x[1] - x[0]) * (gy - y[0]) - (gx - x[0]) * (y[1] - y[0])) / ar; w0 = 1 - w1 - w2
            m = (w0 >= -.01) & (w1 >= -.01) & (w2 >= -.01) & (gx >= 0) & (gy >= 0) & (gx < S0) & (gy < S0)
            gx, gy, w = gx[m], gy[m], np.stack([w0[m], w1[m], w2[m]], 1); zz = w @ Z[i]; ok = zz > z[gy, gx]
            gx, gy, w, zz = gx[ok], gy[ok], w[ok], zz[ok]; z[gy, gx] = zz
            s = w @ np.array([st[j] for j in t[3:]], float); li = .55 + .6 * np.clip((w @ n[i]) @ (f * .6 + [0, 0, .7]), 0, 1)
            img[gy, gx] = tex[np.clip(s[:, 1], 0, H - 1).astype(int), np.clip(s[:, 0], 0, W - 1).astype(int)] * li[:, None]
        out.append(img)
    Image.fromarray(np.clip(np.hstack(out), 0, 255).astype(np.uint8)).save(path)


def load_anorms(path):
    a = np.array([[float(x) for x in m] for m in re.findall(r'\{\s*([-\d.]+)f?,\s*([-\d.]+)f?,\s*([-\d.]+)f?\s*\}', open(path).read())])
    assert len(a) == 162, len(a)
    return a


if __name__ == '__main__':
    anorms = load_anorms(sys.argv[1])
    os.makedirs(OUT, exist_ok=True)
    im = skin(); im.save(os.path.join(OUT, 'skin.png'))
    im.quantize(256, dither=Image.Dither.FLOYDSTEINBERG).save(os.path.join(OUT, 'skin.pcx'))
    n = write_md2(os.path.join(OUT, 'tris.md2'), anorms)
    print(len(verts), 'verts', len(tris), 'tris', 'z', np.array(verts)[:, 2].min().round(2), np.array(verts)[:, 2].max().round(2))
    if len(sys.argv) > 2: preview(sys.argv[2], im, n)

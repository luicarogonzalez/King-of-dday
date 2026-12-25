"""Models of the bear trap and of the cloud of smoke, both with several frames. Same use as gen_moneybag.py:
    python gen_beartrap.py <anorms.h> [preview prefix]

beartrap    frame 0 open, 1 closing, 2 closed. The jaws turn on the X axis; the origin is on the floor
smokecloud  frames 0 to 9 it grows, 10 to 19 it goes. For the clients that are not ours (ours draws soft smoke in its place,
            client/cl_smoke.c): a closed lump, with an inner side too, so nobody sees through it
"""
import os, struct, sys
import numpy as np
from PIL import Image, ImageDraw
import gen_moneybag as g
from gen_traps_util import noise, OBJ, DARK

rng = np.random.default_rng(1945)


def write(name, im, frames, anorms, prev, k):
    """frames: function that fills g.verts, g.st and g.tris, once for each frame"""
    d = os.path.join(OBJ, name); os.makedirs(d, exist_ok=True); out, im = [], im.point(lambda c: int(c * DARK))
    for f in frames:
        for l in (g.verts, g.st, g.tris): l.clear()
        f(); v, t = np.array(g.verts), np.array(g.tris); n = np.zeros_like(v); face = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
        for i in range(3): np.add.at(n, t[:, i], face)
        n = -n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9); lo = v.min(0); sc = np.maximum((v.max(0) - lo) / 255, 1e-4)
        q = np.clip(np.round((v - lo) / sc), 0, 255).astype(np.uint8)
        out.append(struct.pack('<6f16s', *sc, *lo, b'f%i' % len(out)) + b''.join(struct.pack('<4B', *p, a) for p, a in zip(q, np.argmax(n @ anorms.T, axis=1))))
        if prev: g.preview('%s%s%i.png' % (prev, name, len(out) - 1), im, n, k, im.width, im.height)
    W, H, st, tris = im.width, im.height, g.st, g.tris; fr = b''.join(out)
    gl = b''.join(struct.pack('<i', 3) + b''.join(struct.pack('<ffi', st[x[3 + i]][0] / W, st[x[3 + i]][1] / H, x[i]) for i in range(3)) for x in tris) + struct.pack('<i', 0)
    o1 = 68 + 64; o2 = o1 + 4 * len(st); o3 = o2 + 12 * len(tris); o4 = o3 + len(fr)
    head = struct.pack('<4s16i', b'IDP2', 8, W, H, len(out[0]), 1, len(g.verts), len(st), len(tris), len(gl) // 4, len(out), 68, o1, o2, o3, o4, o4 + len(gl))
    open(os.path.join(d, 'tris.md2'), 'wb').write(head + ('models/objects/%s/skin.pcx' % name).encode().ljust(64, b'\0') + b''.join(struct.pack('<2h', *x) for x in st) + b''.join(struct.pack('<6h', *x) for x in tris) + fr + gl)
    im.save(os.path.join(d, 'skin.png')); im.quantize(256).save(os.path.join(d, 'skin.pcx')); print(name, len(g.verts), 'verts', len(tris), 'tris', len(out), 'frames')


STEEL, TOOTH, PAN, SPRING = (0, 0, 128, 32), (0, 32, 64, 64), (64, 32, 128, 64), (0, 64, 128, 96)


def both(fn, rect, nu=1, nv=1):
    g.grid(fn, rect, nu, nv); g.grid(lambda u, v: fn(1 - u, v), rect, nu, nv)


def trap(angle):
    def make():
        R, a = 13.0, np.radians(angle)
        for s in (1, -1):
            out = lambda p, s=s: np.array([np.cos(p), s * np.sin(p) * np.cos(a), np.sin(p) * np.sin(a)])           # along the jaw, from its hinge
            to = np.array([0, -s * np.sin(a), np.cos(a)])                                                         # towards the other jaw: up when it is open
            base = np.array([0, 0, 1.2])
            for (r0, h0), (r1, h1) in (((R, 0), (R + 1.8, 0)), ((R + 1.8, 0), (R + 1.8, 1.5)), ((R + 1.8, 1.5), (R, 1.5)), ((R, 1.5), (R, 0))):       # a square bar
                both(lambda u, v: tuple(base + out(np.pi * u) * (r0 + (r1 - r0) * v) + to * (h0 + (h1 - h0) * v)), STEEL, 9, 1)
            for i in range(8):
                p = np.pi * (i + .75) / 8.5; c = base + out(p) * (R + .9) + to * 1.4; side = out(p + .1) - out(p - .1); side = side / np.linalg.norm(side)
                for w in (side * 1.25, out(p) * .9):
                    both(lambda u, v, w=w: tuple(c + w * (2 * u - 1) * v + to * 4.2 * (1 - v)), TOOTH)
        for s in (1, -1):                       # the leaf springs at both ends, that push the jaws up when it closes
            up = 1.0 + 5.0 * np.sin(a)
            for z in (0, 1.1):
                both(lambda u, v, z=z: (s * (11.5 + 10 * v), (2 * u - 1) * (2.6 - 1.2 * v), z + .4 + (up if z else 0) * (1 - v)), SPRING, 1, 3)
        both(lambda u, v: (22 * (2 * u - 1), 1.1 * (2 * v - 1), .35), SPRING, 4, 1)
        def pan(u, v): p = -2 * np.pi * u; return (4.6 * v * np.cos(p), 4.6 * v * np.sin(p), 2.4 * np.cos(a) ** .5 + .5)
        both(pan, PAN, 10, 1)
    return make


def cloud(size, low):
    def make():
        def lump(u, v, inner=1.0):
            a, b = -2 * np.pi * u, np.pi * v; w = 1 + .10 * np.sin(3 * a + 1) * np.sin(b) + .08 * np.sin(5 * a + 4 * b) * np.sin(b) + .06 * np.cos(7 * b + 2 * a) * np.sin(b)
            return (size * 118 * w * np.sin(b) * np.cos(a), size * 118 * w * np.sin(b) * np.sin(a), low * size * (46 + 62 * w * np.cos(b)))
        g.grid(lump, (0, 0, 128, 128), 18, 10); g.grid(lambda u, v: lump(1 - u, v), (0, 0, 128, 128), 18, 10)
    return make


if __name__ == '__main__':
    anorms = g.load_anorms(sys.argv[1]); prev = sys.argv[2] if len(sys.argv) > 2 else None
    im = noise(128, 128, (92, 84, 78), 22); d = ImageDraw.Draw(im); im.paste(noise(32, 64, (150, 146, 140), 14), (0, 32)); im.paste(noise(32, 64, (104, 74, 50), 24), (64, 32)); im.paste(noise(32, 128, (78, 70, 64), 20), (0, 64)); d = ImageDraw.Draw(im)
    for _ in range(70):
        x, y = rng.integers(0, 124), rng.choice([*range(0, 30), *range(66, 94)]); d.rectangle([x, y, x + rng.integers(1, 7), y + rng.integers(0, 3)], fill=[(118, 66, 34), (62, 48, 40), (132, 122, 112)][rng.integers(0, 3)])
    for x in range(0, 128, 32): d.rectangle([x, 0, x + 31, 31], outline=(56, 48, 44))
    write('beartrap', im, [trap(a) for a in (6, 45, 84)], anorms, prev, 9)
    grey = noise(128, 128, (168, 166, 158), 26)
    write('smokecloud', grey, [cloud(.12 + .88 * (1 - (1 - i / 9) ** 2), 1) for i in range(10)] + [cloud(1 - .35 * i / 10, 1 - i / 10.5) for i in range(1, 11)], anorms, prev if False else None, 1)

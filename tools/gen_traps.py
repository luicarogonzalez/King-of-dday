"""Models of the traps: landmine, coil of barbed wire, mud and hedgehog. Same use as gen_moneybag.py:
    python gen_traps.py <anorms.h> [preview prefix]
"""
import os, sys
import numpy as np
from PIL import Image, ImageDraw
import gen_moneybag as g

OBJ = os.path.join(g.HERE, '..', 'models', 'objects')
rng = np.random.default_rng(1944)
DARK = 0.5              # the engine multiplies the skins by 2 (cvar intensity): here the colors are the ones of the screen


def clear():
    for l in (g.verts, g.st, g.tris): l.clear()


def save(name, im, anorms, prev, k):
    d = os.path.join(OBJ, name); os.makedirs(d, exist_ok=True)
    im = im.point(lambda c: int(c * DARK))
    im.save(os.path.join(d, 'skin.png')); im.quantize(256).save(os.path.join(d, 'skin.pcx'))
    n = g.write_md2(os.path.join(d, 'tris.md2'), anorms, ('models/objects/%s/skin.pcx' % name).encode(), im.width, im.height)
    v = np.array(g.verts); print(name, len(v), 'verts', len(g.tris), 'tris', v.min(0).round(1), v.max(0).round(1))
    if prev: g.preview(prev + name + '.png', im, n, k, im.width, im.height)


def noise(h, w, base, a=10):
    soft = np.asarray(Image.fromarray((rng.random((8, 8)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC), float) / 255 - .5
    return Image.fromarray(np.clip(np.array(base, float)[None, None] + (rng.normal(0, 1, (h, w)) * a * .4 + soft * a * 3)[..., None], 0, 255).astype(np.uint8))


def mine(anorms, prev):
    """a flat round antipersonnel mine: body, pressure plate and fuze. The origin is on the floor"""
    clear()
    def ring(r0, z0, r1, z1, rect, n=14):
        g.grid(lambda u, v: ((r0 + (r1 - r0) * v) * np.cos(-2 * np.pi * u), (r0 + (r1 - r0) * v) * np.sin(-2 * np.pi * u), z0 + (z1 - z0) * v), rect, n, 1)
    SIDE, TOP, PLATE, FUZE = (0, 0, 128, 24), (0, 24, 128, 56), (0, 56, 128, 88), (0, 88, 128, 128)
    ring(6.6, 2.6, 7.0, 0, SIDE); ring(3.8, 3.0, 6.6, 2.6, TOP)
    ring(3.6, 4.0, 3.8, 3.0, SIDE); ring(1.0, 4.2, 3.6, 4.0, PLATE)
    ring(0.7, 5.4, 1.0, 4.2, FUZE, 8); ring(0.01, 5.5, 0.7, 5.4, FUZE, 8)
    im = noise(128, 128, (92, 92, 62), 14); d = ImageDraw.Draw(im)
    im.paste(noise(32, 128, (74, 74, 50), 12), (0, 56)); im.paste(noise(40, 128, (150, 120, 62), 12), (0, 88)); d = ImageDraw.Draw(im)
    d.rectangle([0, 18, 127, 23], fill=(52, 50, 34)); d.rectangle([0, 24, 127, 27], fill=(56, 54, 36)); d.rectangle([0, 82, 127, 87], fill=(44, 42, 28))
    for x in range(6, 128, 21): d.ellipse([x, 38, x + 5, 43], fill=(150, 144, 108), outline=(46, 44, 30))
    save('landmine', im, anorms, prev, 24)


def wire(anorms, prev):
    """concertina wire: a coil of 72 units along Y between two stakes, with barbs. The origin is on the floor"""
    clear()
    WIRE, WOOD = (0, 0, 64, 32), (0, 32, 64, 128)
    turns, n, R, L = 6, 13, 12.5, 68.0
    pts = [np.array([R * np.cos(2 * np.pi * i / n), -L / 2 + L * i / (turns * n), 13.0 + R * np.sin(2 * np.pi * i / n)]) for i in range(turns * n + 1)]
    def strip(a, b, w):
        for s in (1, -1):               # flat ribbons seen from both faces
            g.grid(lambda u, v: tuple((a if (u < .5) == (s > 0) else b) + w * (0.5 - v)), WIRE, 1, 1)
    for i, (a, b) in enumerate(zip(pts, pts[1:])):
        out = a - np.array([0, a[1], 13.0]); out = out / np.linalg.norm(out)
        strip(a, b, out * 0.75 + np.array([0, 0.45, 0]))
        if i % 3 == 0:                  # a barb: two crossed spikes
            t = (b - a) / np.linalg.norm(b - a); c = np.cross(out, t)
            strip(a - (out + c) * 1.7, a + (out + c) * 1.7, t * 0.55); strip(a - (out - c) * 1.7, a + (out - c) * 1.7, t * 0.55)
    for y in (-35.0, 35.0):             # stakes
        def post(u, v, y=y):
            a = -2 * np.pi * u; r = 1.5 if v > .12 else .5
            return (r * np.cos(a), y + r * np.sin(a), 29.0 * (1 - v))
        g.grid(post, WOOD, 6, 4)
    im = noise(128, 64, (80, 62, 46), 16); im.paste(noise(32, 64, (104, 101, 98), 26), (0, 0)); d = ImageDraw.Draw(im)
    for _ in range(26):
        x, y = rng.integers(0, 62), rng.integers(0, 30); d.rectangle([x, y, x + rng.integers(1, 5), y + 1], fill=(112, 64, 34))
    for x in range(3, 64, 7): d.line([x, 34, x + int(rng.integers(-2, 3)), 127], fill=(62, 42, 26))
    save('barbwire', im, anorms, prev, 4.6)


def mud(anorms, prev):
    """a puddle of mud of about 100 units, almost flat, with an uneven edge and the skin seen from above. The origin is on the floor"""
    clear()
    n, half = 36, 56.0
    lobes = np.convolve(np.r_[(r := rng.random(n)), r[:2]], [.3, .4, .3], 'valid')[:n]
    edge = 44 + 22 * (lobes - lobes.mean()) + 3 * np.sin(3 * 2 * np.pi * np.arange(n) / n + 1)
    def vert(x, y, z):
        g.verts.append((x, y, z)); g.st.append((int((x + half) / (2 * half) * 255), int((half - y) / (2 * half) * 255)))
    vert(0, 0, 0.9)
    for k, z in ((.4, 0.8), (.75, 1.1), (.93, 0.9), (1.0, 0.1)):
        for i in range(n):
            a = 2 * np.pi * i / n; vert(edge[i] * k * np.cos(a), edge[i] * k * np.sin(a), z)
    tri = lambda a, b, c: g.tris.append([a, c, b, a, c, b])             # clockwise from above
    for i in range(n):
        j = (i + 1) % n; tri(0, 1 + i, 1 + j)
        for q in range(3):
            a, b = 1 + q * n, 1 + (q + 1) * n; tri(a + i, b + i, b + j); tri(a + i, b + j, a + j)
    def soft(cells): return np.asarray(Image.fromarray((rng.random((cells, cells)) * 255).astype(np.uint8)).resize((256, 256), Image.BICUBIC), float) / 255 - .5
    lump = soft(9) * .5 + soft(24) * .35 + soft(64) * .3
    px = np.array([78., 59, 41])[None, None] * (1 + .75 * lump[..., None]) + rng.normal(0, 3, (256, 256))[..., None]
    pool = np.clip((soft(7) + soft(16) * .4 - .13) / .07, 0, 1)[..., None]    # water in the low parts, a bit of the sky in it
    px = px * (1 - pool * .8) + (np.array([66., 62, 58]) * (1 + .3 * soft(12)[..., None])) * pool * .8
    yy, xx = np.mgrid[0:256, 0:256]; x, y = (xx / 255 * 2 - 1) * half, (1 - yy / 255 * 2) * half
    rim = np.hypot(x, y) / np.interp(np.arctan2(y, x) % (2 * np.pi), np.r_[np.arange(n), n] * 2 * np.pi / n, np.r_[edge, edge[0]])
    px *= (1 - .45 * np.clip((rim - .72) / .28, 0, 1))[..., None]             # darker at the edge, where it goes into the ground
    save('mud', Image.fromarray(np.clip(px, 0, 255).astype(np.uint8)), anorms, prev, 3.4)


def hedgehog(anorms, prev):
    """the czech hedgehog of the beaches: three steel beams crossed at right angles, resting on three ends"""
    clear()
    L, w, t = 31.0, 3.6, 0.9
    up = np.array([1, 1, 1]) / np.sqrt(3); e1 = np.array([1, -1, 0]) / np.sqrt(2); e2 = np.cross(up, e1)
    M = np.array([e1, e2, up])              # turns the cube so that its diagonal is vertical
    STEEL = (0, 0, 256, 48); PLATE = (0, 48, 64, 112)
    def box(c, ax, half, rect):
        for i in range(3):
            j, k = (i + 1) % 3, (i + 2) % 3
            for s in (1, -1):
                f = lambda u, v, i=i, j=j, k=k, s=s: tuple(M @ (c + ax[i] * half[i] * s + ax[j] * half[j] * (2 * u - 1) * -s + ax[k] * half[k] * (1 - 2 * v)))
                g.grid(f if half[j] >= half[k] else (lambda u, v, f=f: f(1 - v, u)), rect, 1, 1)
    I = np.eye(3)
    for a in range(3):
        b, c = (a + 1) % 3, (a + 2) % 3; off = I[b] * 1.9            # each beam goes beside the others
        ax = [I[a], I[b], I[c]]
        box(off, ax, (L, t / 2, w), STEEL)                          # web of the I beam
        for s in (1, -1): box(off + I[c] * w * s, ax, (L, 2.6, t / 2), STEEL)
    for a in range(3): box(I[a] * 4.2, [I[a], I[(a + 1) % 3], I[(a + 2) % 3]], (.4, 5.2, 5.2), PLATE)
    z = min(v[2] for v in g.verts); g.verts[:] = [(v[0], v[1], v[2] - z) for v in g.verts]
    im = noise(128, 256, (66, 64, 66), 20); d = ImageDraw.Draw(im)
    for _ in range(90):
        x, y, r = rng.integers(0, 250), rng.integers(0, 126), rng.integers(1, 7)
        d.rectangle([x, y, x + r * 2, y + max(1, r // 2)], fill=[(88, 56, 36), (46, 44, 44), (84, 84, 86)][rng.integers(0, 3)])
    d.rectangle([0, 0, 255, 3], fill=(40, 38, 38)); d.rectangle([0, 44, 255, 47], fill=(40, 38, 38))
    d.rectangle([0, 48, 63, 111], outline=(40, 38, 38), width=3)
    for x in (10, 48):
        for y in (58, 96): d.ellipse([x, y, x + 6, y + 6], fill=(110, 104, 100), outline=(36, 32, 32))
    save('hedgehog', im, anorms, prev, 5)


a = g.load_anorms(sys.argv[1]); prev = sys.argv[2] if len(sys.argv) > 2 else None
mine(a, prev); wire(a, prev); mud(a, prev); hedgehog(a, prev)

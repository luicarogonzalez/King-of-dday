"""Models of the gear (src/p_gear.c): helmet, armor, weapon kit, belt and boots. Same use as gen_moneybag.py:
    python gen_gear.py <anorms.h>

Writes models/gear/<kind>/{tris.md2,skin.pcx,skin.png}. One frame each; the front looks to +x, z -8 is the floor and the origin is
over the middle, as the game turns them on the ground (p_gear.c) and the panel shows them in small squares (client/cl_panel.c):
big shapes and clear colors, nothing thin.
"""
import os, struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import gen_moneybag as g
from gen_traps_util import noise, DARK

OUT = os.path.join(g.HERE, '..', 'models', 'gear')
rng = np.random.default_rng(1944)
sin, cos, pi = np.sin, np.cos, np.pi


def write(name, make, im, anorms):
    for l in (g.verts, g.st, g.tris): l.clear()
    make(); d = os.path.join(OUT, name); os.makedirs(d, exist_ok=True); im = im.filter(ImageFilter.UnsharpMask(1, 60, 2)).point(lambda c: int(c * DARK))
    v = np.array(g.verts, float); v[:, 2] -= v[:, 2].min() + 8; v[:, :2] -= (v[:, :2].max(0) + v[:, :2].min(0)) / 2; g.verts[:] = [tuple(p) for p in v]
    g.write_md2(os.path.join(d, 'tris.md2'), anorms, ('models/gear/%s/skin.pcx' % name).encode(), im.width, im.height)
    im.save(os.path.join(d, 'skin.png')); im.quantize(256).save(os.path.join(d, 'skin.pcx'))
    print('%-7s %4i verts %4i tris  size %s' % (name, len(g.verts), len(g.tris), np.round(np.ptp(v, axis=0), 1)))


def both(fn, out, inside, nu, nv):
    """the outer side with its part of the skin, and the inner one with another"""
    g.grid(fn, out, nu, nv); g.grid(lambda u, v: fn(1 - u, v), inside, nu, nv)


def box(c, h, rects, turn=0.0, lean=0.0, top=1.0):
    """center, half sizes, (front, side, top) of the skin; turn on z, lean back; top: how wide it is up there"""
    c, h = np.array(c, float), np.array(h, float); a, b = np.radians(turn), np.radians(lean)
    def put(x, y, z):
        k = top if z > 0 else 1.0; p = np.array([x * h[0] * k, y * h[1] * k, z * h[2]]); p = np.array([p[0] * cos(b) - p[2] * sin(b), p[1], p[0] * sin(b) + p[2] * cos(b)])
        return tuple(c + (p[0] * cos(a) - p[1] * sin(a), p[0] * sin(a) + p[1] * cos(a), p[2]))
    f, s, t = rects
    g.grid(lambda u, v: put(1, 1 - 2 * u, 1 - 2 * v), f, 1, 1); g.grid(lambda u, v: put(-1, 2 * u - 1, 1 - 2 * v), f, 1, 1)
    g.grid(lambda u, v: put(2 * u - 1, 1, 1 - 2 * v), s, 1, 1); g.grid(lambda u, v: put(1 - 2 * u, -1, 1 - 2 * v), s, 1, 1)
    g.grid(lambda u, v: put(2 * v - 1, 1 - 2 * u, 1), t, 1, 1); g.grid(lambda u, v: put(1 - 2 * v, 1 - 2 * u, -1), t, 1, 1)


def tube(path, r, rect, n=6):
    """a round bar along some points"""
    P = np.array(path, float); T = np.gradient(P, axis=0); T /= np.linalg.norm(T, axis=1, keepdims=True); side = np.array([0.0, 1, 0]) if abs(T[0][1]) < .8 else np.array([1.0, 0, 0])
    def fn(u, v):
        i = int(round(v * (len(P) - 1))); a = np.cross(T[i], side); a /= np.linalg.norm(a); b = np.cross(T[i], a); w = 2 * pi * u
        return tuple(P[i] + r * (cos(w) * a + sin(w) * b))
    g.grid(fn, rect, n, len(P) - 1)


def worn(im, box_, colors, n, long=6):
    """scratches and dirt"""
    d = ImageDraw.Draw(im); x0, y0, x1, y1 = box_
    for _ in range(n):
        x, y = rng.integers(x0, x1 - 2), rng.integers(y0, y1 - 1); d.line([x, y, min(x + rng.integers(1, long), x1 - 1), min(y + rng.integers(-1, 2), y1 - 1)], fill=colors[rng.integers(0, len(colors))])


# ---- helmet: the M1, with its net and the strap over the brim
def helmet():
    def dome(u, v, k=1.0):
        a = -2 * pi * u; b = v * 1.72; r = sin(min(b, pi / 2)) ** .86; z = 6.6 * cos(b) if b < pi / 2 else -7.5 * (b - pi / 2) * (1 + .25 * abs(cos(a)))
        flare = 1 + .16 * max(0, v - .86) / .14; front = 1 + .10 * max(0, v - .80) / .20 * max(0, cos(a)) ** 2
        return (8.2 * r * flare * front * cos(a) * k, 7.0 * r * flare * sin(a) * k, z * k)
    g.grid(dome, (0, 0, 256, 150), 20, 10); g.grid(lambda u, v: dome(1 - u, .18 + .82 * v, .95), (0, 152, 128, 200), 16, 5)
    def strap(u, v):
        a = 1.75 * (1 - 2 * u); w = 1.0 + .02 * abs(a); x, y, z = dome(-.5 * a / pi, .80); return (x * 1.03 * w, y * 1.03 * w, z + .9 - 1.9 * v - .5 * cos(a) + .4)
    g.grid(strap, (128, 152, 256, 170), 12, 1); g.grid(lambda u, v: strap(1 - u, v), (128, 152, 256, 170), 12, 1)
    box((9.0, 0, .9), (.35, 1.2, 1.3), [(200, 174, 226, 200)] * 3)


def helmet_skin():
    im = Image.new('RGB', (256, 256)); im.paste(noise(152, 256, (104, 108, 66), 16), (0, 0)); im.paste(noise(50, 128, (70, 58, 40), 14), (0, 150)); im.paste(noise(20, 128, (132, 104, 62), 14), (128, 151)); d = ImageDraw.Draw(im)
    # the net: a mesh of string, seen from above it closes in the middle
    for i in range(-20, 44):
        d.line([i * 13, 0, i * 13 + 150, 150], fill=(62, 62, 38), width=2); d.line([i * 13 + 150, 0, i * 13, 150], fill=(62, 62, 38), width=2)
        d.line([i * 13 + 1, 0, i * 13 + 151, 150], fill=(138, 136, 92)); d.line([i * 13 + 151, 0, i * 13 + 1, 150], fill=(138, 136, 92))
    for _ in range(26):     # bits of cloth and leaves in it
        x, y = rng.integers(0, 246), rng.integers(20, 120); d.ellipse([x, y, x + rng.integers(6, 15), y + rng.integers(4, 9)], fill=[(84, 98, 48), (120, 110, 64), (66, 76, 40)][rng.integers(0, 3)])
    d.rectangle([0, 136, 255, 150], fill=(82, 86, 52)); d.line([0, 136, 255, 136], fill=(50, 52, 30), width=2); d.line([0, 148, 255, 148], fill=(152, 150, 112), width=2)
    d.rectangle([128, 152, 255, 170], outline=(74, 54, 30)); [d.line([x, 155, x + 3, 155], fill=(176, 146, 96)) or d.line([x, 167, x + 3, 167], fill=(176, 146, 96)) for x in range(131, 254, 6)]
    d.rectangle([200, 174, 226, 200], fill=(176, 142, 66), outline=(96, 72, 30), width=3); return im


# ---- armor: the steel breastplate of the assault sappers, with its leather straps
def armor():
    def plate(u, v, k=1.0, z0=6.8, z1=-3.6, w0=6.4, w1=6.9):
        y = 1 - 2 * u; z = z0 + (z1 - z0) * v; w = w0 + (w1 - w0) * v
        if v < .34: w *= .80 + .20 * (v / .34) ** .5                                   # the arms
        neck = 2.4 * max(0, 1 - v / .22) * max(0, 1 - (y / .55) ** 2)                  # and the neck
        return ((4.6 * (1 - .92 * y * y) + 1.3 * sin(pi * min(1, v * .9 + .1)) * (1 - y * y)) * k, y * w * k, z - neck)
    both(plate, (0, 0, 128, 116), (128, 0, 256, 116), 12, 9)
    for i, (z0, z1, w0, w1) in enumerate(((-2.7, -6.2, 7.0, 6.9), (-5.7, -9.0, 6.8, 5.6))):     # two more plates hang from it
        def skirt(u, v, z0=z0, z1=z1, w0=w0, w1=w1, i=i):
            y = 1 - 2 * u; w = w0 + (w1 - w0) * v; return (4.6 * (1 - .92 * y * y) + 1.7 * (1 - y * y) + .55 - .9 * v * (i + .4), y * w, z0 + (z1 - z0) * v + (0 if i < 1 or v < 1 else 1.3 * y * y))
        both(skirt, (0, 118 + 34 * i, 128, 150 + 34 * i), (128, 118, 256, 150), 12, 2)
    for s in (1, -1):       # straps: from the shoulder to the back
        def strap(u, v, s=s):
            a = pi * v; return (2.6 - 4.6 * (1 - cos(a)) * .5 * 1.55, s * (4.1 - .3 * v) + (.5 - u) * 1.9, 6.0 + 3.4 * sin(a) ** .8 - 7.0 * max(0, v - .72) / .28)
        both(strap, (0, 190, 32, 256), (0, 190, 32, 256), 1, 9)
        box((2.75, s * 4.1, 5.9), (.5, 1.25, 1.0), [(36, 192, 60, 216)] * 3)


def armor_skin():
    im = Image.new('RGB', (256, 256)); im.paste(noise(188, 128, (98, 108, 74), 14), (0, 0)); im.paste(noise(152, 128, (92, 74, 52), 14), (128, 0)); im.paste(noise(66, 32, (120, 74, 38), 14), (0, 190)); d = ImageDraw.Draw(im)
    worn(im, (0, 0, 128, 186), [(158, 160, 150), (70, 78, 52), (62, 58, 44)], 130, 9)
    for y0, y1 in ((0, 116), (118, 150), (152, 184)):
        d.rectangle([0, y0, 127, y1 - 1], outline=(166, 168, 156), width=2); d.rectangle([2, y0 + 2, 125, y1 - 3], outline=(58, 64, 42), width=2)
        for x in range(10, 124, 21): d.ellipse([x, y1 - 12, x + 5, y1 - 7], fill=(178, 180, 168), outline=(50, 54, 36))
    d.line([64, 6, 64, 112], fill=(128, 138, 100), width=3); d.line([67, 6, 67, 112], fill=(64, 70, 46), width=2)
    for x, y in ((34, 48), (88, 70)):       # it has stopped two already
        d.ellipse([x - 7, y - 7, x + 7, y + 7], fill=(78, 82, 62), outline=(196, 198, 190), width=2); d.ellipse([x - 3, y - 3, x + 3, y + 3], fill=(38, 38, 32))
    d.rectangle([0, 190, 31, 255], outline=(66, 38, 18), width=3); d.rectangle([36, 192, 60, 216], fill=(186, 150, 72), outline=(98, 74, 32), width=4); return im


# ---- weapon kit: a can of ammunition with two loaded magazines
def weapon():
    F, S, T = (0, 0, 128, 88), (128, 0, 208, 88), (0, 90, 128, 150); M, B = (0, 154, 56, 250), (60, 154, 100, 194)
    box((-1.4, 0, 0), (3.4, 6.4, 4.4), (F, S, T)); box((-1.4, 0, 4.9), (3.7, 6.8, .75), ((0, 90, 128, 102), (0, 90, 80, 102), T))
    tube([(-1.4, 3.2 * cos(a), 5.5 + 2.4 * sin(a)) for a in np.linspace(0, pi, 7)], .45, (104, 154, 128, 194)); tube([(-1.4, -3.2 * cos(a), 5.5 + 2.4 * sin(a)) for a in np.linspace(0, pi, 7)], .30, (104, 154, 128, 194))
    for y, turn, x in ((3.0, 14, 4.2), (-2.6, -16, 4.5)):
        box((x, y, -.35), (.95, 1.75, 4.1), (M, (0, 154, 26, 250), B), turn, 14); a = np.radians(turn)
        box((x - 1.05, y - .1, 4.1), (.5, 1.2, .55), [B] * 3, turn, 14, .5)


def weapon_skin():
    im = Image.new('RGB', (256, 256)); im.paste(noise(152, 210, (92, 100, 58), 14), (0, 0)); im.paste(noise(100, 58, (74, 78, 84), 12), (0, 152)); d = ImageDraw.Draw(im)
    worn(im, (0, 0, 208, 150), [(150, 150, 132), (62, 66, 38), (112, 74, 44)], 120, 7)
    for r in ((0, 0, 127, 87), (128, 0, 207, 87), (0, 90, 127, 149)): d.rectangle(r, outline=(56, 60, 34), width=3); d.rectangle([r[0] + 6, r[1] + 6, r[2] - 6, r[3] - 6], outline=(122, 130, 82), width=2)
    from PIL import ImageFont
    big = ImageFont.load_default(26); small = ImageFont.load_default(15); d.text((64, 30), 'CAL .30', fill=(232, 208, 92), font=big, anchor='mm'); d.text((64, 58), '250 CARTRIDGES', fill=(226, 204, 98), font=small, anchor='mm'); d.text((168, 44), 'M1', fill=(232, 208, 92), font=big, anchor='mm')
    d.rectangle([0, 90, 127, 101], fill=(72, 78, 44)); d.rectangle([0, 154, 56, 250], outline=(34, 36, 40), width=4); d.rectangle([16, 160, 40, 244], outline=(112, 118, 126), width=2)
    for y in range(172, 244, 14): d.ellipse([25, y, 31, y + 6], fill=(214, 172, 84), outline=(30, 32, 34))
    d.rectangle([60, 154, 100, 194], fill=(206, 160, 70), outline=(108, 76, 30), width=3); d.line([60, 174, 100, 174], fill=(150, 88, 52), width=6); d.rectangle([104, 154, 128, 194], fill=(58, 60, 58)); return im


# ---- belt: rolled round, with its pouches and the buckle in front
def belt():
    R = lambda a, k=1.0: np.array([6.6 * cos(a) * k, 8.6 * sin(a) * k])
    def band(u, v, k=1.0, h=1.9): a = -2 * pi * u; x, y = R(a, k); return (x, y, h * (1 - 2 * v) + .35 * cos(2 * a))
    g.grid(band, (0, 0, 256, 36), 24, 1); g.grid(lambda u, v: band(1 - u, v, .93), (0, 38, 256, 60), 24, 1)
    g.grid(lambda u, v: band(u, 0, .93 + .07 * v), (0, 38, 256, 44), 24, 1); g.grid(lambda u, v: band(1 - u, 1, .93 + .07 * v), (0, 38, 256, 44), 24, 1)
    P = ((0, 64, 64, 140), (66, 64, 98, 140), (0, 142, 64, 168))
    for a in (38, 74, 142, 180, 218, 286, 322):
        r = np.radians(a); x, y = R(r, 1.10); box((x, y, .1), (1.15, 1.95, 2.9), P, np.degrees(np.arctan2(y / 8.6 ** 2, x / 6.6 ** 2)), 0, .94)
    box((7.0, 0, .3), (.55, 2.2, 2.2), ((102, 64, 166, 128), (102, 64, 110, 128), (102, 64, 166, 72)))


def belt_skin():
    im = Image.new('RGB', (256, 256)); im.paste(noise(62, 256, (142, 124, 78), 12), (0, 0)); im.paste(noise(106, 100, (128, 112, 68), 14), (0, 64)); d = ImageDraw.Draw(im)
    for y in range(2, 36, 4): d.line([0, y, 255, y], fill=(118, 102, 62))
    for y in (1, 34): d.line([0, y, 255, y], fill=(78, 66, 38), width=3)
    for x in range(6, 256, 14): d.ellipse([x, 15, x + 6, 21], fill=(48, 42, 26), outline=(196, 164, 92))
    d.rectangle([0, 38, 255, 61], fill=(84, 72, 46)); d.rectangle([0, 64, 63, 139], outline=(66, 56, 32), width=3); d.rectangle([66, 64, 97, 139], outline=(66, 56, 32), width=3); d.rectangle([0, 142, 63, 167], outline=(66, 56, 32), width=2)
    d.rectangle([3, 67, 60, 100], fill=(148, 130, 82)); d.line([3, 101, 60, 101], fill=(58, 48, 28), width=4); d.line([66, 101, 97, 101], fill=(70, 60, 34), width=3); d.ellipse([25, 86, 39, 100], fill=(206, 170, 84), outline=(84, 62, 26), width=2)
    d.rectangle([102, 64, 166, 128], fill=(192, 154, 72), outline=(92, 68, 28), width=6); d.rectangle([118, 80, 150, 112], fill=(120, 92, 42), outline=(232, 200, 116), width=3); d.line([134, 72, 134, 120], fill=(240, 214, 136), width=5); return im


# ---- boots: a pair, with their laces
def boots():
    path = np.array([(-2.2, 7.2), (-2.3, 4.6), (-2.3, 2.0), (-2.2, -.6), (-1.9, -2.8), (-.2, -4.6), (2.4, -5.4), (5.2, -5.9), (7.6, -6.25), (8.9, -6.5)])
    size = np.array([(2.75, 2.65), (2.6, 2.5), (2.4, 2.25), (2.2, 2.05), (2.75, 2.1), (3.0, 2.25), (2.35, 2.45), (1.9, 2.6), (1.5, 2.1), (.35, .7)])
    tilt = np.radians([0, 0, 0, 6, 32, 58, 74, 80, 86, 90])
    for s in (1, -1):
        cx, cy, turn = (0 if s > 0 else 1.6), s * 3.6, np.radians(7 * s)
        put = lambda x, y, z, cx=cx, cy=cy, turn=turn: (cx + x * cos(turn) - y * sin(turn), cy + x * sin(turn) + y * cos(turn), z)
        def leg(u, v, k=1.0, last=9):
            i = v * last; j = min(int(i), last - 1); f = i - j; p, r, t = [q[j] * (1 - f) + q[j + 1] * f for q in (path, size, tilt)]
            a = -2 * pi * u; e, w = r[0] * cos(a) * k, r[1] * sin(a) * k                      # e: towards the front of the leg, that is the top of the foot
            return put(p[0] + e * cos(t), w, max(p[1] + e * sin(t), -7.0))
        g.grid(leg, (0, 0, 256, 150), 14, 18); g.grid(lambda u, v: leg(1 - u, v, .86, 2), (0, 152, 100, 180), 12, 2)
        def rim(u, v): p, q = np.array(leg(u, 0)), np.array(leg(u, 0, .86)); return tuple(p * v + q * (1 - v))
        g.grid(rim, (104, 152, 200, 158), 12, 1)
        def edge(u): a = -2 * pi * u; c = cos(a); x = 2.7 + 6.6 * c; w = (2.75 if x > 2 else 2.35) * abs(sin(a)) ** .7 * np.sign(sin(a)); return x - .4, w * (1.0 if x > 2 else 1.04)
        def sole(u, v): x, y = edge(u); return put(x, y, -6.6 - 1.5 * v)
        def under(u, v): x, y = edge(u); return put(2.3 + (x - 2.3) * (1 - v), y * (1 - v), -8.1)
        g.grid(sole, (0, 184, 200, 200), 18, 1); g.grid(under, (0, 202, 100, 240), 18, 1); g.grid(lambda u, v: put(*[2.3 + (edge(1 - u)[0] - 2.3) * (1 - v), edge(1 - u)[1] * (1 - v)], -6.6), (0, 184, 200, 200), 18, 1)


def boots_skin():
    im = Image.new('RGB', (256, 256)); im.paste(noise(152, 256, (124, 76, 40), 16), (0, 0)); im.paste(noise(32, 256, (72, 48, 30), 12), (0, 152)); im.paste(noise(72, 256, (54, 46, 40), 12), (0, 184)); d = ImageDraw.Draw(im)
    worn(im, (0, 90, 256, 150), [(160, 112, 66), (88, 52, 26), (146, 120, 86)], 110, 8)
    d.line([0, 2, 255, 2], fill=(66, 38, 18), width=5); d.line([0, 122, 255, 122], fill=(70, 40, 20), width=3)
    # the front of the leg is at both ends of the skin: u = 0
    for y in range(12, 92, 11):
        for x0 in (0, 255):
            s = 1 if x0 == 0 else -1; d.line([x0, y + 6, x0 + s * 20, y], fill=(226, 206, 160), width=3); d.ellipse([x0 + s * 20 - 4, y - 4, x0 + s * 20 + 4, y + 4], fill=(212, 176, 92), outline=(60, 36, 18))
    for x in (28, 227): d.line([x, 4, x, 96], fill=(70, 40, 20), width=3)
    d.line([0, 184, 255, 184], fill=(118, 92, 62), width=3); [d.line([x, 188, x + 3, 188], fill=(170, 146, 104)) for x in range(0, 200, 7)]; d.rectangle([104, 152, 200, 158], fill=(98, 58, 30)); return im


if __name__ == '__main__':
    anorms = g.load_anorms(sys.argv[1])
    for name, make, skin in (('helmet', helmet, helmet_skin), ('armor', armor, armor_skin), ('weapon', weapon, weapon_skin), ('belt', belt, belt_skin), ('boots', boots, boots_skin)):
        write(name, make, skin(), anorms)

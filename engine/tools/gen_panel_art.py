#!/usr/bin/env python3
"""
Art of the D-Day panels and menus: olive drab steel with its paint worn, canvas, paper, plates,
shadows and the mouse pointer, all made here with noise. Writes assets/dday/pics/ui/*.png (the
letters are made by gen_panel_font.py).

  python tools/gen_panel_art.py

The renderer loads at most 1024 px a side and shrinks these with mipmaps. The pictures with borders
(plate, shadow, inset, wear) have their corners in the outer quarters: UI_Nine in client/cl_ui.c.
"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "assets", "dday", "pics", "ui")
rng = np.random.default_rng(1944)


def save(name, rgb, alpha=None):
    """rgb HxWx3 0-1, alpha HxW 0-1. The color goes on under what is transparent."""
    a = np.clip(rgb, 0, 1)
    if alpha is not None:
        a = np.dstack([a, np.clip(alpha, 0, 1)])
    img = Image.fromarray((a * 255 + 0.5).astype(np.uint8), "RGBA" if alpha is not None else "RGB")
    img.save(os.path.join(OUT, name + ".png"), optimize=True)
    print(name, img.size)


def blur(a, r):
    """gaussian that wraps round, so textures repeat"""
    h, w = a.shape
    fy = np.fft.fftfreq(h)[:, None]
    fx = np.fft.rfftfreq(w)[None, :]
    k = np.exp(-2 * (np.pi * r) ** 2 * (fx * fx + fy * fy))
    return np.fft.irfft2(np.fft.rfft2(a) * k, s=a.shape)


def noise(h, w, r):
    """smooth noise of that size, 0 mean, 1 deviation"""
    n = blur(rng.standard_normal((h, w)), r)
    return (n - n.mean()) / (n.std() + 1e-9)


def clouds(h, w, sizes):
    out = np.zeros((h, w))
    for r, k in sizes:
        out += k * noise(h, w, r)
    return out


def tint(gray, color):
    return gray[..., None] * np.array(color)


def steel(n=512):
    """old olive drab paint: brushed on unevenly, dusty, with small scratches"""
    tone = 1 + clouds(n, n, [(60, 0.035), (18, 0.025), (4, 0.012), (0.8, 0.028)])
    # the brush went across
    brush = np.repeat(rng.standard_normal((n, 1)), n, 1) + 1.5 * noise(n, n, 1)
    brush = blur(brush, 0.7)
    fx = np.abs(np.fft.rfftfreq(n))[None, :]
    streak = np.fft.irfft2(np.fft.rfft2(rng.standard_normal((n, n))) * np.exp(-(fx * 90) ** 2), s=(n, n))
    tone += 0.028 * streak / streak.std() + 0.006 * brush
    rgb = tint(tone, (0.330, 0.345, 0.215))
    # dust, warmer
    dust = np.clip(clouds(n, n, [(40, 0.7), (9, 0.5)]) - 0.4, 0, 2)[..., None]
    rgb += dust * np.array([0.022, 0.017, 0.004])
    # scratches: thin, short, lighter than the paint
    img = Image.new("L", (n * 2, n * 2), 0)
    d = ImageDraw.Draw(img)
    for _ in range(46):
        x, y = rng.uniform(0, n * 2, 2)
        a = rng.normal(0.25, 0.5)
        length = rng.exponential(26) + 8
        x2, y2 = x + np.cos(a) * length, y + np.sin(a) * length
        v = int(rng.uniform(40, 130))
        for ox in (-2 * n, 0, 2 * n):
            for oy in (-2 * n, 0, 2 * n):
                d.line([x + ox, y + oy, x2 + ox, y2 + oy], fill=v, width=1)
    s = np.asarray(img.resize((n, n), Image.BOX), float) / 255
    rgb += s[..., None] * np.array([0.30, 0.30, 0.22])
    save("steel", rgb)


def canvas(n=512):
    """tent canvas, dark, seen from near: its threads hardly show"""
    y, x = np.mgrid[0:n, 0:n]
    step = 8
    over = ((x // (step // 2) + y // (step // 2)) % 2) * 2 - 1
    weave = 0.5 + 0.5 * np.sin(2 * np.pi * x / step) * (over > 0) + 0.5 * np.sin(2 * np.pi * y / step) * (over < 0)
    tone = 1 + 0.075 * (weave - weave.mean()) + clouds(n, n, [(90, 0.035), (24, 0.022), (6, 0.012), (0.8, 0.035)])
    save("canvas", tint(tone, (0.265, 0.270, 0.190)))


def paper(n=512):
    """a sheet that has been in a pocket"""
    tone = 1 + clouds(n, n, [(70, 0.022), (20, 0.016), (3, 0.010), (0.7, 0.014)])
    rgb = tint(tone, (0.835, 0.775, 0.600))
    # damp stains, browner at their edge
    m = clouds(n, n, [(46, 1.0), (12, 0.25)])
    edge = np.exp(-((m - 0.9) / 0.10) ** 2) + 0.35 * (m > 0.9)
    rgb -= blur(edge, 1.5)[..., None] * np.array([0.045, 0.060, 0.075])
    # fibers
    f = np.clip(noise(n, n, 1.0) - 2.4, 0, 1)[..., None]
    rgb -= f * np.array([0.16, 0.16, 0.13])
    save("paper", rgb)


def rounded(n, box, radius):
    """distance inside a rounded box, in pixels: positive inside"""
    x0, y0, x1, y1 = box
    y, x = np.mgrid[0:n, 0:n] + 0.5
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    qx = np.abs(x - cx) - (x1 - x0) / 2 + radius
    qy = np.abs(y - cy) - (y1 - y0) / 2 + radius
    d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - radius
    return -d


def plate(n=128):
    """a stamped plate, white: the client tints it. Its corner (32 px) is 4 units"""
    d = rounded(n, (1, 1, n - 1, n - 1), 11)
    alpha = np.clip(d + 0.5, 0, 1)
    y, x = np.mgrid[0:n, 0:n] / (n - 1.0)
    # a black line around, then the edge, bright above and dark below, then nearly flat
    tone = 0.90 - 0.16 * y
    gy, gx = np.gradient(d)
    light = -(gy * 0.9 + gx * 0.35)
    bevel = np.clip(1 - np.abs(d - 7.5) / 4.0, 0, 1)
    tone = tone + bevel * np.where(light < 0, 0.30, -0.34) * np.abs(light)
    tone *= np.clip((d - 2.0) / 3.0, 0.10, 1)
    tone += 0.012 * noise(n, n, 0.8)
    save("plate", np.repeat(tone[..., None], 3, 2), alpha)


def shadow(n=128):
    """a soft shadow around a box that starts at the outer quarter's middle"""
    m = n // 4
    box = np.zeros((n, n))
    box[m // 2 + 4:n - m // 2 - 4, m // 2 + 4:n - m // 2 - 4] = 1
    img = Image.fromarray((box * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(m / 3.4))
    a = np.asarray(img, float) / 255
    # nothing at the very edge
    e = rounded(n, (0, 0, n, n), 1)
    a *= np.clip(e / 6, 0, 1)
    save("shadow", np.zeros((n, n, 3)), a * 0.9)


def inset(n=128):
    """the shade the edge of a hole throws inside it, more from above"""
    y, x = np.mgrid[0:n, 0:n] + 0.5
    r = n / 4.0
    a = 0.60 * np.exp(-(y / (r * 0.42))) + 0.34 * np.exp(-(x / (r * 0.34))) + 0.30 * np.exp(-((n - x) / (r * 0.30))) \
        + 0.18 * np.exp(-((n - y) / (r * 0.26)))
    save("inset", np.zeros((n, n, 3)), np.clip(a, 0, 0.85))


def wear(n=512):
    """what lies over the steel of a window: chipped paint at the edges, dirt in the corners, rivets.
    Its corners (128 px) are 32 units"""
    y, x = np.mgrid[0:n, 0:n] + 0.5
    edge = np.minimum(np.minimum(x, n - x), np.minimum(y, n - y))
    rgb = np.zeros((n, n, 3))
    alpha = np.zeros((n, n))

    def over(color, a):
        nonlocal rgb, alpha
        a = np.clip(a, 0, 1)
        out = a + alpha * (1 - a)
        k = np.where(out > 0, a / np.maximum(out, 1e-6), 0)[..., None]
        rgb = rgb * (1 - k) + np.array(color) * k
        alpha = out

    # the sides between the corners are stretched: what has grain stays in the corners
    corner = np.hypot(np.minimum(x, n - x), np.minimum(y, n - y))
    near = np.clip((n / 4 - corner) / 40, 0, 1)
    # dirt towards the edges
    over((0.05, 0.045, 0.02), 0.34 * np.exp(-edge / 16) * (0.8 + 0.35 * noise(n, n, 10) * near))
    # chips: the paint is gone in spots, only near the edge; the primer, then the metal
    field = clouds(n, n, [(5, 0.75), (2, 0.55)])
    level = 1.15 + edge * 0.16 + (1 - near) * 9
    over((0.33, 0.20, 0.12), np.clip((field - level + 0.28) * 4, 0, 0.85))
    over((0.56, 0.56, 0.50), np.clip((field - level) * 4, 0, 0.9))

    # rivets, one in each corner of the frame, in the middle of its 5 units: 4 px are 1 unit
    for cx in (11, n - 11):
        for cy in (11, n - 11):
            d = np.hypot(x - cx, y - cy)
            over((0.02, 0.02, 0.01), np.clip((8.6 - np.hypot(x - cx - 0.6, y - cy - 1.2)) / 2.4, 0, 0.75))
            lit = np.clip(0.55 - ((x - cx) * 0.35 + (y - cy) * 0.75) / 9, 0, 1)
            a = np.clip(6.6 - d, 0, 1)
            k = a[..., None]
            tone = (0.18 + 0.36 * lit)[..., None] * np.array([1.0, 1.03, 0.70])
            rgb = rgb * (1 - k) + tone * k
            alpha = a + alpha * (1 - a)
    save("wear", rgb, alpha)


def pointer(n=128):
    """the arrow: khaki with a dark edge; its tip is at 1/16 of the picture"""
    s = 8
    tip = n / 16.0
    shape = [(0, 0), (0, 76), (17, 60), (29, 88), (42, 82), (30, 55), (54, 54)]
    pts = [((tip + px * 1.02) * s, (tip + py * 1.02) * s) for px, py in shape]
    img = Image.new("L", (n * s, n * s), 0)
    ImageDraw.Draw(img).polygon(pts, fill=255)
    body = np.asarray(img.resize((n, n), Image.LANCZOS), float) / 255
    fat = Image.new("L", (n * s, n * s), 0)
    d = ImageDraw.Draw(fat)
    d.polygon(pts, fill=255)
    d.line(pts + [pts[0], pts[1]], fill=255, width=int(8.5 * s), joint="curve")
    out = np.asarray(fat.resize((n, n), Image.LANCZOS), float) / 255
    sh = np.asarray(Image.fromarray((np.roll(out, (5, 4), (0, 1)) * 255).astype(np.uint8))
                    .filter(ImageFilter.GaussianBlur(3)), float) / 255 * 0.5
    y, x = np.mgrid[0:n, 0:n] / float(n)
    fill = np.array([0.97, 0.90, 0.68])[None, None] * (1.04 - 0.28 * y)[..., None]
    rgb = np.array([0.07, 0.065, 0.04]) * (1 - body[..., None]) + fill * body[..., None]
    a = out + sh * (1 - out)
    rgb = rgb * np.where(a > 0, out / np.maximum(a, 1e-6), 1)[..., None]
    save("pointer", rgb, a)


def icon(name, draw, n=64):
    """a small white sign with a dark edge, for the client to tint: draw (ImageDraw, k) in a 64 x 64 box"""
    s = 8
    img = Image.new("L", (n * s, n * s), 0)
    draw(ImageDraw.Draw(img), n * s / 64.0)
    fat = img.filter(ImageFilter.MaxFilter(2 * int(1.6 * s) + 1)).filter(ImageFilter.MaxFilter(2 * int(1.6 * s) + 1))
    body = np.asarray(img.resize((n, n), Image.LANCZOS), float) / 255
    edge = np.asarray(fat.resize((n, n), Image.LANCZOS), float) / 255
    y = np.mgrid[0:n, 0:n][0] / float(n)
    rgb = (body * (1.05 - 0.25 * y))[..., None] * np.ones(3)
    save(name, rgb, np.maximum(body, edge * 0.85))


def hud_health(d, k):
    d.rounded_rectangle([24 * k, 8 * k, 40 * k, 56 * k], 3 * k, fill=255)
    d.rounded_rectangle([8 * k, 24 * k, 56 * k, 40 * k], 3 * k, fill=255)


def hud_stamina(d, k):
    d.polygon([(x * k, y * k) for x, y in ((37, 6), (13, 36), (29, 36), (24, 58), (51, 25), (34, 25), (43, 6))], fill=255)


def hud_mag(d, k):
    """a box magazine, a bit curved, with its first round"""
    d.polygon([(x * k, y * k) for x, y in ((18, 22), (44, 22), (45, 34), (49, 46), (54, 56), (29, 60), (23, 48), (19, 35))], fill=255)
    d.polygon([(x * k, y * k) for x, y in ((18, 17), (36, 17), (44, 14), (48, 11), (44, 8), (36, 5), (18, 5))], fill=255)


def hud():
    icon("hud_health", hud_health)
    icon("hud_stamina", hud_stamina)
    icon("hud_mag", hud_mag)


def body(w=128, h=256):
    """a soldier from the front in five parts, each one in its own picture of the same size, for the client to tint:
    head, chest (with the arms), stomach, legs and feet, as the game counts the hits"""
    s = 6
    parts = {}

    def part(name):
        parts[name] = Image.new("L", (w * s, h * s), 0)
        d = ImageDraw.Draw(parts[name])
        return (lambda pts: d.polygon([(x * s, y * s) for x, y in pts], fill=255),
                lambda x0, y0, x1, y1: d.ellipse([x0 * s, y0 * s, x1 * s, y1 * s], fill=255),
                lambda x0, y0, x1, y1, r: d.rounded_rectangle([x0 * s, y0 * s, x1 * s, y1 * s], r * s, fill=255))

    def both(poly, pts):
        poly(pts)
        poly([(w - x, y) for x, y in pts])

    poly, oval, box = part("head")
    oval(52, 14, 76, 42)                                        # face
    poly([(57, 36), (71, 36), (72, 45), (56, 45)])
    dome = parts["head"]
    cut = Image.new("L", dome.size, 0)
    d = ImageDraw.Draw(cut)
    d.ellipse([45 * s, 3 * s, 83 * s, 41 * s], fill=255)        # the helmet, down to its rim
    d.rectangle([0, 23 * s, w * s, h * s], fill=0)
    dome.paste(255, mask=cut)
    box(42, 21, 86, 25.5, 2)

    poly, oval, box = part("chest")
    poly([(54, 47), (74, 47), (92, 53), (89, 92), (39, 92), (36, 53)])
    both(poly, [(35, 54), (28, 60), (22, 88), (20, 118), (29, 119), (33, 92), (37, 70)])      # arms
    oval(18, 117, 30, 133)
    oval(98, 117, 110, 133)

    poly, oval, box = part("stomach")
    poly([(39, 94), (89, 94), (90, 128), (38, 128)])

    poly, oval, box = part("legs")
    both(poly, [(38, 130), (63, 130), (63, 150), (59, 184), (57, 226), (41, 226), (39, 184), (36, 150)])

    poly, oval, box = part("feet")
    both(poly, [(42, 228), (57, 228), (59, 243), (59, 251), (33, 251), (34, 245), (41, 240)])

    # light from the upper left, the same on the five; straps, pockets and folds darker
    y, x = np.mgrid[0:h, 0:w]
    light = 1.06 - 0.24 * y / h - 0.16 * np.abs(x - w * 0.46) / (w * 0.5)
    lines = Image.new("L", (w * s, h * s), 0)
    d = ImageDraw.Draw(lines)

    def line(pts, width):
        d.line([(x * s, y * s) for x, y in pts], fill=255, width=int(width * s), joint="curve")

    for m in (lambda x: x, lambda x: w - x):
        line([(m(49), 50), (m(52), 92)], 3)                     # suspenders
        line([(m(42), 62), (m(48), 62)], 1.4)
        line([(m(43), 146), (m(58), 142)], 1.2)
        line([(m(41), 164), (m(41), 180), (m(47), 181)], 1.2)
        line([(m(42), 208), (m(56), 208)], 1.4)                 # leggings
        line([(m(42), 217), (m(56), 217)], 1.4)
        line([(m(23), 92), (m(32), 90)], 1.2)
    line([(64, 48), (64, 92)], 1.4)
    line([(39, 100), (89, 100)], 5)                             # belt and its pouches
    for px in (42, 52, 68, 78):
        d.rounded_rectangle([px * s, 102 * s, (px + 8) * s, 114 * s], s, outline=255, width=int(1.3 * s))
    line([(50, 32), (54, 41), (64, 44), (74, 41), (78, 32)], 1.2)       # chin strap
    dark = np.asarray(lines.resize((w, h), Image.LANCZOS), float) / 255
    dark = np.asarray(Image.fromarray((dark * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5)), float) / 255

    for name, img in parts.items():
        fat = img.filter(ImageFilter.MaxFilter(2 * int(1.1 * s) + 1))
        inside = np.asarray(img.resize((w, h), Image.LANCZOS), float) / 255
        edge = np.asarray(fat.resize((w, h), Image.LANCZOS), float) / 255
        gray = inside * light * (1 - 0.5 * dark)
        save("body_" + name, gray[..., None] * np.ones(3), np.maximum(inside, edge * 0.9))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for make in (steel, canvas, paper, plate, shadow, inset, wear, pointer, hud, body):
        make()

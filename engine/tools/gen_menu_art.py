"""The pictures behind the main menu and the console: soldiers of the mod advancing at dawn, drawn by this script with
the game's own models (nothing comes from photos). Writes assets/dday/pics/ui/menu_left.jpg, menu_right.jpg (the two
halves of a 2032 x 1024 picture: 1024 is the most a texture has) and conback.jpg.

    python gen_menu_art.py [--draft] [--out <folder>]
"""
import argparse, math, os, struct
import numpy as np
from numba import njit
from PIL import Image, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'assets', 'dday', 'pics', 'ui')
GAME = r'D:\2022\ddaychile\installer\Dday Normandy\dday'
MOD = r'D:\2022\dday-poc'
a = argparse.ArgumentParser(); a.add_argument('--draft', action='store_true'); a.add_argument('--out', default=OUT); a = a.parse_args()
W, H = 2048, 1024
SS = 1 if a.draft else 2                    # supersampling
w, h = W * SS, H * SS
HOR = 0.60 * h                              # the horizon
F = 0.62 * w                                # focal length
EYE = 47.0
SUNX = 0.70 * w                             # where it comes up
rng = np.random.default_rng(6644)
SUN = np.array([1.0, (w / 2 - SUNX) / F, 0.10]); SUN /= np.linalg.norm(SUN)

# ---------------------------------------------------------------------------------------------- noise

def tile_noise(n, cells):
    """smooth noise of n x n that repeats"""
    g = rng.random((cells, cells)).astype(np.float32); t = np.arange(n) * cells / n
    i = t.astype(int); f = t - i; f = f * f * (3 - 2 * f); j = (i + 1) % cells
    top = g[i][:, i] * (1 - f) + g[i][:, j] * f; low = g[j][:, i] * (1 - f) + g[j][:, j] * f
    return top * (1 - f[:, None]) + low * f[:, None]

def fbm(n, cells, octaves, gain=0.5):
    out = np.zeros((n, n), np.float32); amp = 1; total = 0
    for o in range(octaves):
        if cells << o > n // 2:
            break
        out += tile_noise(n, cells << o) * amp; total += amp; amp *= gain
    return out / total

@njit(cache=True)
def sample(tex, u, v):
    n = tex.shape[0]; out = np.empty(u.shape, np.float32)
    for k in range(u.size):
        x = u.flat[k] * n; y = v.flat[k] * n; xi = math.floor(x); yi = math.floor(y); fx = x - xi; fy = y - yi
        a = xi % n; b = yi % n; c = (a + 1) % n; d = (b + 1) % n
        out.flat[k] = (tex[b, a] * (1 - fx) + tex[b, c] * fx) * (1 - fy) + (tex[d, a] * (1 - fx) + tex[d, c] * fx) * fy
    return out

N1, N2 = fbm(1024, 4, 8, 0.55), fbm(1024, 6, 8, 0.55)

def smooth(lo, hi, x):
    t = np.clip((x - lo) / (hi - lo), 0, 1); return t * t * (3 - 2 * t)

def rgb(r, g, b):
    return np.array([r, g, b], np.float32) / 255

def mix(a, b, t):
    return a + (b - a) * (t[..., None] if isinstance(t, np.ndarray) and t.ndim == 2 else t)

yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
toward = np.exp(-((xx - SUNX) / (0.30 * w)) ** 2)        # 1 in front of the sun

# ---------------------------------------------------------------------------------------------- sky

up = np.clip((HOR - yy) / HOR, 0, 1)
horizon = mix(rgb(112, 106, 80), rgb(236, 196, 124), toward)
sky = mix(horizon, rgb(98, 97, 74), smooth(0.0, 0.42, up)); sky = mix(sky, rgb(48, 53, 45), smooth(0.25, 1.0, up))
glow = np.exp(-(((xx - SUNX) / (0.10 * w)) ** 2 + ((yy - HOR + 0.035 * h) / (0.13 * h)) ** 2))
sky += glow[..., None] * rgb(120, 92, 40)
e = np.maximum(HOR - yy, 2) / F + 0.045                  # clouds are a ceiling that goes away
u = 0.16 * (xx - w / 2) / F / e; v = 0.16 / e
c1 = sample(N1, u + 0.3, v * 1.6); c2 = sample(N2, u * 2.3, v * 3.1)
cloud = smooth(0.42, 0.66, c1 * 0.72 + c2 * 0.28)
lit = sample(N1, u + 0.3 + 0.012 * np.clip((SUNX - xx) / (0.12 * w), -1, 1), v * 1.6 + 0.02)
edge = np.clip((c1 - lit) * 9 + 0.25, 0, 1) * (0.35 + 0.65 * toward)
cc = mix(np.broadcast_to(rgb(52, 55, 45), sky.shape), rgb(226, 188, 122), edge * smooth(0.95, 0.1, up))
sky = mix(sky, cc, cloud * 0.86 * smooth(0.0, 0.10, up))
img = sky.astype(np.float32); del cloud, lit, edge, cc, c1, c2, u, v, e

# planes that drop the paratroopers, far away
def plane(draw, x, y, s, tilt):
    """a C-47 from below and behind: a round body, a straight wing with two engines, a small tail"""
    ca, sa = math.cos(tilt), math.sin(tilt); flat = 0.50
    p = lambda pts: [(x + s * (px * ca - py * flat * sa - py * 0.16), y + s * (px * sa + py * flat * ca)) for px, py in pts]
    draw.polygon(p([(-1.0, -.05), (-.5, -.13), (.45, -.15), (.78, -.10), (.86, 0), (.78, .10), (.45, .15), (-.5, .13), (-1.0, .05)]), 255)
    draw.polygon(p([(.42, -.1), (.20, -1.32), (.06, -1.32), (-.06, -.1), (-.06, .1), (.06, 1.32), (.20, 1.32), (.42, .1)]), 255)
    for side in (-1, 1):
        draw.polygon(p([(.66, side * .40), (.66, side * .54), (.0, side * .52), (.0, side * .42)]), 255)
    draw.polygon(p([(-.72, -.04), (-.80, -.48), (-.96, -.46), (-1.0, 0), (-.96, .46), (-.80, .48), (-.72, .04)]), 255)

m = Image.new('L', (w, h)); d = ImageDraw.Draw(m)
for i, (px, py, s) in enumerate([(0.665, 0.115, 1), (0.625, 0.083, .94), (0.615, 0.145, .94), (0.582, 0.057, .88), (0.562, 0.171, .88),
                                 (0.775, 0.215, .62), (0.750, 0.198, .60), (0.745, 0.232, .60)]):
    plane(d, px * w, py * h, 0.0185 * w * s, -0.10)
m = np.asarray(m.filter(ImageFilter.GaussianBlur(0.6 * SS)), np.float32) / 255
img = mix(img, rgb(38, 41, 34), m * 0.80)

# ---------------------------------------------------------------------------------------------- far land

def land(base, rough, seed, color, fog, trees=0, town=None):
    """a line of hills in silhouette, with hedgerows and a village"""
    global img
    m = Image.new('L', (w, h)); d = ImageDraw.Draw(m); x = np.arange(0, w + 8, 4); r = np.random.default_rng(seed)
    line = N1[seed * 37 % 1024][(x * 0.35 / SS).astype(int) % 1024]; line = HOR - h * (base + rough * (line - 0.5))
    d.polygon([(0, h)] + list(zip(x.tolist(), line.tolist())) + [(w, h)], 255)
    for _ in range(trees):
        i = r.integers(0, len(x)); s = h * r.uniform(0.006, 0.016)
        for _ in range(5):
            ox, oy, q = r.uniform(-1, 1) * s, r.uniform(-1.1, 0.1) * s, r.uniform(0.4, 0.8) * s
            d.ellipse((x[i] + ox - q, line[i] + oy - q, x[i] + ox + q, line[i] + oy + q), 255)
    if town:
        cx, k = town[0] * w, town[1] * h; g = float(np.interp(cx, x, line)) + 0.02 * h
        def box(x0, x1, top, roof=None, broken=0):
            x0, x1, top = cx + x0 * k, cx + x1 * k, g - top * k
            if broken:
                pts = [(x0, g)] + [(x0 + (x1 - x0) * t / 6, top + abs(math.sin(t * 2.1 + broken)) * 0.35 * k) for t in range(7)] + [(x1, g)]
                d.polygon(pts, 255)
            else:
                d.rectangle((x0, top, x1, g), 255)
            if roof:
                d.polygon([(x0 - 0.03 * k, top), ((x0 + x1) / 2, top - roof * k), (x1 + 0.03 * k, top)], 255)
        box(-.16, .16, 1.15, .95); box(.12, .95, .62, .28); box(-1.35, -.75, .42, .30); box(-.72, -.36, .50, broken=1); box(1.15, 1.7, .40, .26)
        box(1.8, 2.3, .52, broken=2); box(-2.2, -1.6, .34, .24); box(-3.0, -2.5, .30, broken=3); box(2.5, 3.0, .32, .22)
    m = np.asarray(m.filter(ImageFilter.GaussianBlur(0.8 * SS)), np.float32) / 255
    img = mix(img, mix(np.broadcast_to(rgb(*color), img.shape), horizon * 0.86, np.full(xx.shape, fog, np.float32) + 0.22 * toward), m)

def smoke(x, base, top, wide, drift, seed, dark, alpha):
    """a column that opens and leans as it goes up"""
    global img
    t = np.clip((base * h - yy) / ((base - top) * h), 0, 1)
    n = sample(N1, xx / w * 2.6 + seed * .13, yy / h * 1.7 + seed * .31); n2 = sample(N2, xx / w * 7 + seed, yy / h * 5.2)
    mid = (x + drift * t ** 1.5) * w + (n - 0.5) * 0.16 * w * (0.25 + t); half = wide * w * (0.12 + t ** 0.75)
    body = smooth(1.05, 0.25, np.abs(xx - mid) / half + (0.5 - n2) * 0.9)
    m = body * smooth(0.0, 0.02, t) * smooth(1.0, 0.45, t) * alpha
    c = mix(np.broadcast_to(rgb(*dark), img.shape), horizon, np.clip((n2 - 0.42) * 2.0, 0, 1) * (0.25 + 0.45 * toward))
    img = mix(img, c, m)

smoke(0.90, 0.60, 0.10, 0.050, -0.16, 1, (40, 40, 33), 0.85)
land(0.020, 0.050, 3, (64, 66, 50), 0.60, trees=60)
smoke(0.60, 0.59, 0.22, 0.026, -0.10, 5, (46, 46, 37), 0.80)
land(0.008, 0.045, 9, (46, 48, 37), 0.38, trees=90, town=(0.585, 0.060))
smoke(0.335, 0.605, 0.26, 0.030, -0.13, 8, (38, 39, 32), 0.75)

# ---------------------------------------------------------------------------------------------- ground

below = yy > HOR
X = F * EYE / np.maximum(yy - HOR, 0.35); Y = -(xx - w / 2) * X / F
def ground_noise(ox, oy):
    fine = np.exp(-X / 260)
    return sample(N1, (X + ox) / 760, (Y + oy) / 760) + 0.42 * sample(N2, (X + ox) / 170, (Y + oy) / 170) * np.exp(-X / 900) + 0.26 * sample(N1, (X + ox) / 44, (Y + oy) / 44) * fine
g0 = ground_noise(0, 0); slope = (g0 - ground_noise(5 * SUN[0], 5 * SUN[1])) * 5.5
ground = mix(np.broadcast_to(rgb(34, 33, 24), img.shape), rgb(96, 84, 56), np.clip(0.30 + 0.38 * (g0 / 1.6 - 0.45) + slope, 0, 1))
ground = ground * (0.55 + 0.75 * toward[..., None])
wet = smooth(0.66, 0.50, g0) * np.exp(-((xx - SUNX) / (0.17 * w)) ** 2) * np.exp(-X / 2600)     # puddles that take the light of the sky
ground = mix(ground, rgb(206, 170, 108), np.clip(wet * 0.75, 0, 1))

# ---------------------------------------------------------------------------------------------- models

def md2(path, frame, skin=None):
    d = open(path, 'rb').read(); hd = struct.unpack_from('<17i', d); sw, sh = hd[2], hd[3]
    names = [d[hd[14] + i * hd[4] + 24:hd[14] + i * hd[4] + 40].split(b'\0')[0].decode('latin-1') for i in range(hd[10])]
    o = hd[14] + (names.index(frame) if isinstance(frame, str) else frame) * hd[4]
    sc = np.frombuffer(d, '<f4', 3, o); tr = np.frombuffer(d, '<f4', 3, o + 12)
    xyz = np.frombuffer(d, np.uint8, hd[6] * 4, o + 40).reshape(-1, 4)[:, :3] * sc + tr
    st = np.frombuffer(d, '<i2', hd[7] * 2, hd[12]).reshape(-1, 2).astype(np.float64) / [sw, sh]
    tri = np.frombuffer(d, '<i2', hd[8] * 6, hd[13]).reshape(-1, 6).astype(np.int64)
    im = np.asarray(Image.open(skin).convert('RGB'), np.float32) / 255 if skin else np.full((4, 4, 3), 0.25, np.float32)
    n = np.zeros_like(xyz, np.float64); v = xyz[tri[:, :3]]; fn = np.cross(v[:, 2] - v[:, 0], v[:, 1] - v[:, 0])
    for i in range(3):
        np.add.at(n, tri[:, i], fn)
    return xyz.astype(np.float64), n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-9), st, tri, im

@njit(cache=True)
def raster(p, n, st, tri, tex, zb, nb, cb, w, h):
    th, tw = tex.shape[:2]
    for k in range(tri.shape[0]):
        a, b, c = tri[k, 0], tri[k, 1], tri[k, 2]
        if p[a, 2] < 6 or p[b, 2] < 6 or p[c, 2] < 6:
            continue
        ax, ay, bx, by, cx, cy = p[a, 0], p[a, 1], p[b, 0], p[b, 1], p[c, 0], p[c, 1]
        area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if area == 0:
            continue
        x0 = max(int(min(ax, bx, cx)), 0); x1 = min(int(max(ax, bx, cx)) + 1, w - 1); y0 = max(int(min(ay, by, cy)), 0); y1 = min(int(max(ay, by, cy)) + 1, h - 1)
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                px, py = x + 0.5, y + 0.5
                l0 = ((bx - px) * (cy - py) - (by - py) * (cx - px)) / area; l1 = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) / area; l2 = 1 - l0 - l1
                if l0 < 0 or l1 < 0 or l2 < 0:
                    continue
                iz = l0 / p[a, 2] + l1 / p[b, 2] + l2 / p[c, 2]
                if iz <= zb[y, x]:
                    continue
                zb[y, x] = iz; l0 = l0 / p[a, 2] / iz; l1 = l1 / p[b, 2] / iz; l2 = l2 / p[c, 2] / iz
                for i in range(3):
                    nb[y, x, i] = l0 * n[a, i] + l1 * n[b, i] + l2 * n[c, i]
                u = l0 * st[tri[k, 3], 0] + l1 * st[tri[k, 4], 0] + l2 * st[tri[k, 5], 0]; v = l0 * st[tri[k, 3], 1] + l1 * st[tri[k, 4], 1] + l2 * st[tri[k, 5], 1]
                tx = min(max(int(u * tw), 0), tw - 1); ty = min(max(int(v * th), 0), th - 1)
                for i in range(3):
                    cb[y, x, i] = tex[ty, tx, i]

def project(P):
    x = np.maximum(P[:, 0], 0.01); return np.stack([w / 2 - F * P[:, 1] / x, HOR + F * (EYE - P[:, 2]) / x, P[:, 0]], 1)

zb = np.zeros((h, w)); nb = np.zeros((h, w, 3), np.float32); cb = np.zeros((h, w, 3), np.float32); sz = np.zeros((h, w)); trash = (np.zeros((h, w, 3), np.float32), np.zeros((h, w, 3), np.float32))
SHADE = np.array([SUN[0], SUN[1], 0.42])
def put(model, x, y, yaw, z=0.0, scale=1.0, sink=True, shadow=True):
    xyz, n, st, tri, tex = model; c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)); R = np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
    P = xyz @ R.T * scale; N = n @ R.T
    P += [x, y, z - (P[:, 2].min() if sink else 0)]
    raster(project(P), N, st, tri, tex, zb, nb, cb, w, h)
    if shadow:
        Q = P - SHADE * (np.maximum(P[:, 2:3], 0) / SHADE[2]); Q[:, 2] = 0.05
        raster(project(Q), N, st, tri, tex, sz, trash[0], trash[1], w, h)
    return P

US = os.path.join(GAME, 'players', 'usa')
def soldier(x, y, yaw, frame, skin='class_infantry', weapon='w_m1', scale=1.0):
    body = md2(os.path.join(US, 'tris.md2'), frame, os.path.join(US, skin + '.pcx')); low = (body[0][:, 2].min()) * scale
    put(body, x, y, yaw, z=-low, scale=scale, sink=False); put(md2(os.path.join(US, weapon + '.md2'), frame), x, y, yaw, z=-low, scale=scale, sink=False)

obj = os.path.join(MOD, 'models', 'objects')
hedge = md2(os.path.join(obj, 'hedgehog', 'tris.md2'), 0, os.path.join(obj, 'hedgehog', 'skin.png')); wire = md2(os.path.join(obj, 'barbwire', 'tris.md2'), 0, os.path.join(obj, 'barbwire', 'skin.png'))

soldier(150, -52, -12, 'run03', 'class_infantry', 'w_m1')
soldier(205, -118, 6, 'run06', 'class_lmg', 'w_bar')
soldier(262, -14, -20, 'run01', 'class_officer', 'w_thompson')
soldier(330, -196, 4, 'kneefire03', 'class_infantry', 'w_m1')
soldier(415, -96, -8, 'run04', 'class_medic', 'w_m1')
soldier(520, -20, -10, 'run02', 'class_infantry', 'w_m1')
soldier(560, -250, 0, 'run05', 'class_infantry', 'w_thompson')
soldier(690, -140, -5, 'run03', 'class_infantry', 'w_m1')
soldier(790, -60, -5, 'run06', 'class_infantry', 'w_m1')
soldier(900, -300, -5, 'run01', 'class_infantry', 'w_m1')
for x, y, yaw, s in [(235, 92, 20, 1.15), (300, -262, 50, 1.2), (400, 60, 75, 1.2), (520, 190, 10, 1.2), (560, -120, 35, 1.2), (700, 60, 60, 1.2), (760, -330, 15, 1.2),
                     (900, 240, 80, 1.25), (980, -160, 40, 1.25), (1200, 40, 25, 1.3), (1250, 380, 70, 1.3), (1300, -420, 5, 1.3)]:
    put(hedge, x, y, yaw, scale=s)
for i in range(9):
    put(wire, 330 + 14 * math.sin(i * 1.7), 330 - i * 34, 90 + 9 * math.sin(i * 2.3), scale=1.2)
for i in range(6):
    put(wire, 128 + 9 * math.sin(i * 1.3), -86 - i * 30, 90 + 12 * math.sin(i * 1.9 + 1), scale=1.0)

mask = zb > 0
shadow = np.asarray(Image.fromarray(((sz > 0) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2.2 * SS)), np.float32) / 255
ground = ground * (1 - 0.62 * shadow[..., None])
fog = np.clip(1 - np.exp(-X / 1500), 0, 0.93); ground = mix(ground, horizon * 0.88, fog)
img = np.where(below[..., None], ground, img)

# against the light: dark towards us, a bright edge on the side of the sun
view = np.stack([np.ones_like(xx), -(xx - w / 2) / F, (HOR - yy) / F], -1); view /= np.linalg.norm(view, axis=-1, keepdims=True)
nn = nb / (np.linalg.norm(nb, axis=-1, keepdims=True) + 1e-6); facing = -np.sum(nn * view, -1); nn = np.where(facing[..., None] < 0, -nn, nn); facing = np.abs(facing)
grey = cb.mean(-1, keepdims=True); albedo = grey + (cb - grey) * 0.55
sunny = np.clip(np.sum(nn * SUN, -1) + 0.42, 0, 1); rim = np.clip(1.15 - facing, 0, 1) ** 2.4 * sunny * 2.1
top = np.clip(nn[..., 2], 0, 1)
fig = albedo * (rgb(112, 112, 90) * (0.45 + 0.85 * top[..., None]) + rgb(78, 74, 58) * facing[..., None]) + rim[..., None] * rgb(236, 182, 104) * (0.35 + 0.65 * toward[..., None])
dist = np.where(mask, 1 / np.maximum(zb, 1e-9), 0); ff = np.clip(1 - np.exp(-np.maximum(dist - 110, 0) / 1150), 0, 0.92).astype(np.float32)
fig = mix(fig.astype(np.float32), horizon * 0.88, ff)
img = np.where(mask[..., None], fig, img)

# ---------------------------------------------------------------------------------------------- air

# a shell in the sand, dust along the ground, sparks
def burst(x, y, s, seed):
    global img
    dx, dy = (xx - x * w) / (s * h), (y * h - yy) / (s * h); t = np.clip(dy, 0, 1.6)
    n = sample(N1, dx * 0.16 + seed, dy * 0.13 + seed); n2 = sample(N2, dx * 0.45 + seed, dy * 0.38)
    wide = 0.22 + 0.62 * t ** 0.8 - 0.22 * t * t
    m = smooth(1.0, 0.30, np.abs(dx + (n - 0.5) * 0.7 * t) / wide + (0.5 - n2) * 1.1) * smooth(-0.04, 0.03, dy) * smooth(1.45, 0.35, t + (0.5 - n) * 0.9)
    img = mix(img, mix(np.broadcast_to(rgb(50, 45, 33), img.shape), rgb(214, 174, 108), np.clip((n2 - 0.42) * 2.4, 0, 1) * (0.25 + 0.6 * toward)), m * 0.90)
    k = np.random.default_rng(int(seed * 1000)); spray = Image.new('L', (w, h)); q = ImageDraw.Draw(spray)    # stones and sand
    for _ in range(90):
        an, r = k.normal(math.pi / 2, 0.42), k.uniform(0.45, 1.35); cx, cy, z = x * w + math.cos(an) * r * s * h, y * h - math.sin(an) * r * s * h, k.uniform(0.4, 1.3) * SS
        q.ellipse((cx - z, cy - z, cx + z, cy + z), fill=int(k.uniform(90, 230)))
    img = mix(img, rgb(46, 41, 30), np.asarray(spray, np.float32) / 255 * 0.8)
save = np.where(mask & (dist < 600), 1.0, 0.0).astype(np.float32); front = img.copy()
burst(0.475, 0.640, 0.120, 0.37); burst(0.905, 0.632, 0.085, 0.81)
low = np.exp(-((yy - HOR - 0.012 * h) / (0.035 * h)) ** 2) * smooth(0.30, 0.75, sample(N1, xx / w * 3, yy / h * 9)); img = mix(img, horizon * 0.95, low * 0.55)
save = np.asarray(Image.fromarray((save * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.5 * SS)), np.float32) / 255
img = mix(img, front, save)
bloom = np.stack([np.asarray(Image.fromarray((np.clip((img[..., i] - 0.62) * 2.2, 0, 1) * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(26 * SS)), np.float32) for i in range(3)], -1); img = img + bloom * 0.55 / 255

out = np.stack([np.asarray(Image.fromarray(img[..., i]).resize((W, H), Image.BOX if SS > 1 else Image.NEAREST), np.float32) for i in range(3)], -1)
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
v = 1 - 0.50 * np.clip(((xx / W - 0.56) / 0.62) ** 2 + ((yy / H - 0.52) / 0.78) ** 2, 0, 1); out *= v[..., None]
out *= (1 - 0.34 * smooth(0.46 * W, 0.06 * W, xx))[..., None]           # quieter behind the buttons
out += rng.normal(0, 0.014, (H, W, 1)).astype(np.float32)
g = out.mean(-1, keepdims=True); out = g + (out - g) * 0.86; out = np.clip(out * 1.10, 0, 1) ** 0.94
im = Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8))
os.makedirs(a.out, exist_ok=True)
if a.draft:
    im.save(os.path.join(a.out, 'menu_draft.png'))
else:
    # they share 16 columns, of which each half shows 8: a texture goes on from its other edge, and that line was seen
    im.crop((8, 0, 1032, 1024)).save(os.path.join(a.out, 'menu_left.jpg'), quality=91, subsampling=0); im.crop((1016, 0, 2040, 1024)).save(os.path.join(a.out, 'menu_right.jpg'), quality=91, subsampling=0)
    # the console: the same place, dark and out of focus, so the letters are read
    c = im.resize((1024, 512), Image.LANCZOS).filter(ImageFilter.GaussianBlur(3)); c = np.asarray(c, np.float32) / 255; g = c.mean(-1, keepdims=True); c = (g + (c - g) * 0.7) * 0.34 + rgb(14, 15, 10)
    Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8)).save(os.path.join(a.out, 'conback.jpg'), quality=90, subsampling=0)

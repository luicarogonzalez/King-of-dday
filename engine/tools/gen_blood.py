"""Blood of client/cl_blood.c: one flat square that is laid on walls and floors (the stains) or turned to the eyes (the mist).

Writes assets/dday/models/fx/blood/{tris.md2,splat0..3.png,mist.png}. Needs numpy and Pillow.
    python gen_blood.py [preview.png]
The md2 has two frames, half a side of 1 and of 32 units: what is between them is the size (backlerp). Its front looks up (+Z).
"""
import os, struct, sys
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'dday', 'models', 'fx', 'blood')
N = 128
NAMES = ['splat0', 'splat1', 'splat2', 'splat3', 'mist']
yy, xx = np.mgrid[0:N, 0:N]; X, Y = (xx + .5) / N * 2 - 1, (yy + .5) / N * 2 - 1


def soft(rng, cells):
    a = Image.fromarray((rng.random((cells, cells)) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC)
    return np.asarray(a, float) / 255 - .5


def ball(cx, cy, r, squash=1.0, ang=0.0):
    """how deep each pixel is inside a drop, 1 in the middle and 0 at its edge"""
    dx, dy = X - cx, Y - cy; c, s = np.cos(ang), np.sin(ang); u, v = dx * c + dy * s, (dy * c - dx * s) * squash
    return 1 - np.hypot(u, v) / r


def splat(seed):
    rng = np.random.default_rng(seed); wobble = soft(rng, 7) * .5 + soft(rng, 15) * .3
    f = ball(0, 0, .40) + wobble * .55
    for _ in range(9):                                      # lobes of the middle
        a, d = rng.random() * 6.28, .16 + rng.random() * .2; f = np.maximum(f, ball(d * np.cos(a), d * np.sin(a), .12 + rng.random() * .12) + wobble * .3)
    for _ in range(16):                                     # tongues and the drops at their end
        a = rng.random() * 6.28; far = .5 + rng.random() * .38; r = .018 + rng.random() * .035
        f = np.maximum(f, ball(far * np.cos(a), far * np.sin(a), r * 1.7, 2.0, a))
        if rng.random() < .6: f = np.maximum(f, ball(far * .66 * np.cos(a), far * .66 * np.sin(a), far * .34, 9 + rng.random() * 5, a))
    for _ in range(22):
        a = rng.random() * 6.28; d = .35 + rng.random() * .58; f = np.maximum(f, ball(d * np.cos(a), d * np.sin(a), .010 + rng.random() * .022))
    f = np.where(np.hypot(X, Y) > .97, -1, f)
    alpha = np.clip(f / .06, 0, 1) * (.80 + .2 * np.clip(f * 3, 0, 1))
    thick = np.clip(f * 2.2, 0, 1)                          # thin at the edge, where it lets the wall through
    shade = 1 - .38 * thick + .35 * soft(rng, 24) + .25 * soft(rng, 9)
    rgb = np.array([112., 9, 7])[None, None] * shade[..., None]
    return rgb, alpha


def mist(seed):
    rng = np.random.default_rng(seed); r = np.hypot(X, Y)
    a = np.clip(1 - r / .95 + soft(rng, 6) * .7 + soft(rng, 13) * .45 + soft(rng, 30) * .2, 0, 1) * np.clip((.98 - r) * 4, 0, 1)
    return np.array([140., 12, 9])[None, None] * (.85 + .5 * soft(rng, 10))[..., None], a ** 1.2 * .9


os.makedirs(OUT, exist_ok=True); sheet = Image.new('RGB', (N * 5, N), (120, 116, 108))
for i, n in enumerate(NAMES):
    rgb, a = mist(5) if n == 'mist' else splat(40 + i * 7)
    im = Image.fromarray(np.dstack([np.clip(rgb * .5, 0, 255), a * 255]).astype(np.uint8), 'RGBA')      # the engine multiplies the skins by 2
    im.save(os.path.join(OUT, n + '.png'))
    show = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), a * 255]).astype(np.uint8), 'RGBA'); sheet.paste(show, (N * i, 0), show)
if len(sys.argv) > 1: sheet.save(sys.argv[1])

corners = [(-1, 1), (1, 1), (1, -1), (-1, -1)]              # clockwise from above: the front of an md2
st = [(0, 0), (N - 1, 0), (N - 1, N - 1), (0, N - 1)]; tris = [(0, 1, 2), (0, 2, 3)]
UP = 5                                                      # (0,0,1) in anorms.h
skins = b''.join(('models/fx/blood/%s.pcx' % n).encode().ljust(64, b'\0') for n in NAMES)
b_st = b''.join(struct.pack('<2h', *p) for p in st); b_tri = b''.join(struct.pack('<6h', *t, *t) for t in tris)
frames = b''
for k, half in enumerate((1.0, 32.0)):
    s = 2 * half / 255
    frames += struct.pack('<6f16s', s, s, 1.0, -half, -half, 0, b'size%i' % k) + b''.join(struct.pack('<4B', 0 if x < 0 else 255, 0 if y < 0 else 255, 0, UP) for x, y in corners)
gl = b''                                                    # one fan of 4
gl += struct.pack('<i', -4) + b''.join(struct.pack('<2fi', (st[i][0] + .5) / N, (st[i][1] + .5) / N, i) for i in range(4)) + struct.pack('<i', 0)
o = 68; o_skins = o; o_st = o_skins + len(skins); o_tri = o_st + len(b_st); o_fr = o_tri + len(b_tri); o_gl = o_fr + len(frames); end = o_gl + len(gl)
head = struct.pack('<17i', 844121161, 8, N, N, 40 + 16, len(NAMES), 4, 4, 2, len(gl) // 4, 2, o_skins, o_st, o_tri, o_fr, o_gl, end)
open(os.path.join(OUT, 'tris.md2'), 'wb').write(head + skins + b_st + b_tri + frames + gl)
print('tris.md2', end, 'bytes')

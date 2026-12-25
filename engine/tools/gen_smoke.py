"""Smoke of client/cl_smoke.c: a flat square turned to the eyes, as the one of gen_blood.py, with three soft puffs.

Writes assets/dday/models/fx/smoke/{tris.md2,puff0..2.png}. Needs numpy and Pillow.
    python gen_smoke.py [preview.png]
Two frames, half a side of 1 and of 96 units: what is between them is the size (backlerp).
"""
import os, struct, sys
import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'assets', 'dday', 'models', 'fx', 'smoke'); N = 128; NAMES = ['puff0', 'puff1', 'puff2']
yy, xx = np.mgrid[0:N, 0:N]; R = np.hypot((xx + .5) / N * 2 - 1, (yy + .5) / N * 2 - 1)


def soft(rng, cells):
    a = Image.fromarray((rng.random((cells, cells)) * 255).astype(np.uint8)).resize((N, N), Image.BICUBIC); return np.asarray(a, float) / 255 - .5


os.makedirs(OUT, exist_ok=True); sheet = Image.new('RGB', (N * 3, N), (60, 70, 90))
for i, name in enumerate(NAMES):
    rng = np.random.default_rng(70 + i); lump = soft(rng, 5) * .55 + soft(rng, 10) * .4 + soft(rng, 22) * .22
    a = np.clip((.98 - R + lump * .55) * 2.1, 0, 1) * np.clip((.99 - R) * 3.2, 0, 1); shade = 1 + .20 * soft(rng, 7) + .16 * soft(rng, 16) + .06 * lump
    rgb = np.array([188., 186, 178])[None, None] * shade[..., None]
    im = Image.fromarray(np.dstack([np.clip(rgb * .5, 0, 255), a * 255]).astype(np.uint8), 'RGBA'); im.save(os.path.join(OUT, name + '.png'))      # the engine multiplies the skins by 2
    show = Image.fromarray(np.dstack([np.clip(rgb, 0, 255), a * 255]).astype(np.uint8), 'RGBA'); sheet.paste(show, (N * i, 0), show)
if len(sys.argv) > 1: sheet.save(sys.argv[1])
corners = [(-1, 1), (1, 1), (1, -1), (-1, -1)]; st = [(0, 0), (N - 1, 0), (N - 1, N - 1), (0, N - 1)]; tris = [(0, 1, 2), (0, 2, 3)]
skins = b''.join(('models/fx/smoke/%s.pcx' % n).encode().ljust(64, b'\0') for n in NAMES); b_st = b''.join(struct.pack('<2h', *p) for p in st); b_tri = b''.join(struct.pack('<6h', *t, *t) for t in tris); frames = b''
for k, half in enumerate((1.0, 96.0)):
    s = 2 * half / 255; frames += struct.pack('<6f16s', s, s, 1.0, -half, -half, 0, b'size%i' % k) + b''.join(struct.pack('<4B', 0 if x < 0 else 255, 0 if y < 0 else 255, 0, 5) for x, y in corners)
gl = struct.pack('<i', -4) + b''.join(struct.pack('<2fi', (st[i][0] + .5) / N, (st[i][1] + .5) / N, i) for i in range(4)) + struct.pack('<i', 0)
o_st = 68 + len(skins); o_tri = o_st + len(b_st); o_fr = o_tri + len(b_tri); o_gl = o_fr + len(frames)
head = struct.pack('<17i', 844121161, 8, N, N, 56, len(NAMES), 4, 4, 2, len(gl) // 4, 2, 68, o_st, o_tri, o_fr, o_gl, o_gl + len(gl))
open(os.path.join(OUT, 'tris.md2'), 'wb').write(head + skins + b_st + b_tri + frames + gl)

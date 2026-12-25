"""Pictures of the textures that a map can use, as the client shows them, with their names (a .bsp takes 31 letters):

    python texsheet.py <out.png> <regular expression> [not this]      (150 per sheet: out.png, out-2.png...)
"""
import re, sys
from PIL import Image, ImageDraw
from kit import fs
from render import picture
out, pat, no = sys.argv[1], re.compile(sys.argv[2], re.I), re.compile(sys.argv[3], re.I) if len(sys.argv) > 3 else None
N = [n for n in sorted(fs().names('textures/', '.wal')) if pat.search(n) and not (no and no.search(n)) and len(n) < 32]; print(len(N), 'textures')
C, W, H = 15, 128, 128
for p in range(0, len(N), 150):
    part = N[p:p + 150]; im = Image.new('RGB', (C * W, -(-len(part) // C) * (H + 12)), (30, 30, 30)); d = ImageDraw.Draw(im)
    for i, n in enumerate(part):
        x, y = i % C * W, i // C * (H + 12)
        try: a, w, h, _ = picture(n); t = Image.fromarray(a.astype('uint8')); t.thumbnail((W - 2, H - 2)); im.paste(t, (x, y)); d.text((x, y + H - 1), n[-21:], fill=(255, 255, 120))
        except Exception as e: d.text((x, y + 40), 'bad ' + n, fill=(255, 0, 0))
    q = out if not p else out[:-4] + '-%d.png' % (p // 150 + 1); im.save(q); print(q, part[0], '...', part[-1])

"""Where one looks when coming in: python spots.py <map>... [write]

For each info_reinforcements_start of maps/<map>.bsp, how far one sees ahead. Who would come in facing a wall (under 180) is turned to the
nearest side that is open. With write it changes the .bsp, only its text: make.sh does it at the end, so the angles of the scripts are a hint.
"""
import math, os, re, struct, sys
import numpy as np
import render as R
HERE = os.path.dirname(os.path.abspath(__file__)); WRITE = 'write' in sys.argv
for name in [a for a in sys.argv[1:] if a != 'write']:
    p = os.path.join(HERE, '..', '..', 'maps', name + '.bsp'); m = R.load(p, None); A = [m[k] for k in ('planes', 'np_', 'nc', 'nff', 'nnf', 'fp', 'fs', 'vstart', 'V')]; SN, S0, S1 = np.zeros(512, np.int64), np.zeros(512), np.zeros(512)

    def far(o, yaw, pitch=0):
        a, b = math.radians(yaw), math.radians(pitch); v = np.array((math.cos(a) * math.cos(b), math.sin(a) * math.cos(b), -math.sin(b)))
        return min(R.trace(int(h), o - m['offs'][i], v, 1200.0, *A, SN, S0, S1)[1] for i, h in enumerate(m['heads']))

    def view(o, yaw): return float(np.median([far(o, yaw + d, t) for d in (-24, -12, 0, 12, 24) for t in (-4, 4)]) * .5 + min(far(o, yaw + d) for d in (-8, 0, 8)) * .5)
    d = bytearray(open(p, 'rb').read()); e0, el = struct.unpack_from('<ii', d, 8); text = bytes(d[e0:e0 + el]).split(b'\0')[0].decode('latin-1'); turned = 0

    def one(x):
        global turned
        b = x.group(0)
        if '"info_reinforcements_start"' not in b: return b
        o = np.array([float(v) for v in re.search(r'"origin" "([^"]+)"', b).group(1).split()]) + (0, 0, 22); a = int(re.search(r'"angle" "(-?\d+)"', b).group(1)); now = view(o, a)
        if now >= 180: return b
        best = max(range(0, 360, 10), key=lambda q: min(view(o, q), 420) - abs((q - a + 180) % 360 - 180) * .8); there = view(o, best)
        if there < now * 1.3: print('  %s at %s: %d ahead, and nothing better' % (name, o.astype(int).tolist(), now)); return b
        print('  %s at %s: from %d (%d ahead) to %d (%d)' % (name, o.astype(int).tolist(), a, now, best, there)); turned += 1
        return b.replace('"angle" "%d"' % a, '"angle" "%d"' % best)
    text = re.sub(r'\{[^{}]*\}', one, text); print(name, turned, 'turned')
    if WRITE and turned:
        t = text.encode('latin-1') + b'\0'; at_ = len(d) + -len(d) % 4; d += bytes(at_ - len(d)) + t; struct.pack_into('<ii', d, 8, at_, len(t))
        open(p + '.new', 'wb').write(d); os.replace(p + '.new', p)

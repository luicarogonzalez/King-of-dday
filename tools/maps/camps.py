"""Where the bots go: navigation/<map>.cmp from its routes. Places all over the map, each for both sides, looking where there is most to see.

    python camps.py <map> [how many]
"""
import math, os, struct, sys
import numpy as np
from probe import Clip
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'); name = sys.argv[1]; want = int(sys.argv[2]) if len(sys.argv) > 2 else 44
d = open(os.path.join(ROOT, 'navigation', name + '.nav'), 'rb').read(); n = struct.unpack_from('<i', d, 4)[0]; P = np.array([struct.unpack_from('<3f', d, 8 + 20 * i) for i in range(n)]); links = [struct.unpack_from('<i', d, 8 + 20 * n + 196 * i)[0] for i in range(n)]
ok = [i for i in range(1, n) if links[i] >= 3]; W = P * (1, 1, 2.2); pick = [ok[0]]          # one floor up is far
while len(pick) < min(want, len(ok)): D = np.min(np.linalg.norm(W[ok][:, None] - W[pick][None], axis=2), 1); pick.append(ok[int(D.argmax())])
c = Clip(os.path.join(ROOT, 'maps', name + '.bsp')); out = []
for i in pick:
    far = []
    for a in range(0, 360, 30):
        for k in range(1, 28):
            if c.hit(P[i] + (math.cos(math.radians(a)) * 40 * k, math.sin(math.radians(a)) * 40 * k, 20)) >= 0: break
        far.append((k, a))
    k, a = max(far)
    for team in (0, 1): out += [team, *map(int, P[i]), a if a <= 180 else a - 360, 2 if P[i][2] > 120 else 1]
open(os.path.join(ROOT, 'navigation', name + '.cmp'), 'w', newline='\n').write('\n'.join(map(str, out)) + '\n'); print(len(pick), 'places')

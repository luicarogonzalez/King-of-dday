"""Walks a line of points like a player (steps up to 18): python climb.py <map.bsp> <z> x,y x,y ..."""
import sys
import numpy as np
from probe import Clip
c = Clip(sys.argv[1]); z = float(sys.argv[2]); W = [tuple(map(float, a.split(','))) for a in sys.argv[3:]]; m, M = (-15.9, -15.9, 0), (15.9, 15.9, 56)
def who(p): i = c.hit(p, m, M); return None if i < 0 else (c.lo[i].round().tolist(), c.hi[i].round().tolist())
for (ax, ay), (bx, by) in zip(W, W[1:]):
    n = max(1, int(np.hypot(bx - ax, by - ay) / 4))
    for k in range(1, n + 1):
        x, y = ax + (bx - ax) * k / n, ay + (by - ay) * k / n; b = who((x, y, z + .1)); up = 0
        while b and up < 40: up += 1; b = who((x, y, z + up + .1))
        if b: print('BLOCKED at %d %d z %d by' % (x, y, z), who((x, y, z + 18.1))); sys.exit(1)
        if up > 18: print('step of %d at %d %d z %d' % (up, x, y, z))
        z += up
        while up == 0 and z > -300 and not who((x, y, z - 1)): z -= 1
    print('%d %d z %d' % (bx, by, z))

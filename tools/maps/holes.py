"""Places where the sky or the void would be seen through a wall: from every node of the bots, rays that get into solid without meeting a face.

    python holes.py <map.bsp> <map.nav>      (10 to 40 rays at the seams are normal)
"""
import sys, struct, numpy as np, math
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(__file__)))
import render as R
from numba import njit
P, NAV = sys.argv[1:3]; m = R.load(P, None); d = open(P, 'rb').read()
o, l = struct.unpack_from('<ii', d, 8 + 8 * 8); leaf = np.array([struct.unpack_from('<i', d, o + i)[0] for i in range(0, l, 28)], np.int32)
A = [m[k] for k in ('planes', 'np_', 'nc', 'nff', 'nnf', 'fp', 'fs', 'vstart', 'V')]
@njit(cache=False)
def solid(x, y, z, planes, np_, nc, leaf):
    n = 0
    while n >= 0:
        p = planes[np_[n]]; n = nc[n, 0] if p[0] * x + p[1] * y + p[2] * z - p[3] >= 0 else nc[n, 1]
    return leaf[-1 - n] & 1
def run():
    n = open(NAV, 'rb').read(); k = struct.unpack_from('<i', n, 4)[0]; N = [struct.unpack_from('<3f', n, 8 + 20 * i) for i in range(1, k)]; g = np.random.default_rng(1); out = []
    s0, s1 = np.zeros(4096, np.int32), np.zeros((4096, 2))
    import inspect
    for p in N:
        e = np.array(p, float) + (0, 0, 22)
        for v in g.normal(size=(500, 3)):
            v /= np.linalg.norm(v); f, t = cast(e, v)
            q = 4.0
            while q < t - 3:
                if solid(e[0] + v[0] * q, e[1] + v[1] * q, e[2] + v[2] * q, A[0], A[1], A[2], leaf): out.append((*(e + v * q).round(), *e.round(), f)); break
                q += 4
    return out
src = open(R.__file__).read(); i = src.index('def trace('); sig = src[i:src.index('\n', i)]
SN, S0, S1 = np.zeros(512, np.int32), np.zeros(512), np.zeros(512)
def cast(e, v): return R.trace(int(m['heads'][0]), e, v, 8192.0, *A, SN, S0, S1)
H = run(); print(len(H), 'rays through')
import collections
c = collections.Counter((int(h[0] // 64 * 64), int(h[1] // 64 * 64), int(h[2] // 64 * 64)) for h in H)
for k, n in c.most_common(25): h = next(h for h in H if (int(h[0] // 64 * 64), int(h[1] // 64 * 64), int(h[2] // 64 * 64)) == k); print(n, 'at', [int(x) for x in h[:3]], 'seen from', [int(x) for x in h[3:6]])

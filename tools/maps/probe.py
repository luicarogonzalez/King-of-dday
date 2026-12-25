"""What is solid in a level of a .bsp: python probe.py <map.bsp> <x0> <y0> <x1> <y1> <z> [step]    '#' solid, '.' free (a player's box 32 x 32 x 56 whose feet are at z: 'o' fits)"""
import struct, sys
import numpy as np
class Clip:
    def __init__(s, path):
        d = open(path, 'rb').read(); L = [struct.unpack_from('<ii', d, 8 + 8 * i) for i in range(19)]; l = lambda i: d[L[i][0]:L[i][0] + L[i][1]]
        P = np.frombuffer(l(1), np.dtype([('n', '<f4', 3), ('d', '<f4'), ('t', '<i4')])); B = np.frombuffer(l(14), '<i4').reshape(-1, 3); S = np.frombuffer(l(15), np.dtype([('p', '<u2'), ('t', '<i2')])); s.b = []
        for f, n, c in B:
            if c & (1 | 2 | 0x10000): p = S['p'][f:f + n]; s.b.append((P['n'][p].astype(float), P['d'][p].astype(float)))
        s.lo = np.array([[-D[(N @ (-e)) > .9999].min() if ((N @ (-e)) > .9999).any() else -9e9 for e in np.eye(3)] for N, D in s.b]); s.hi = np.array([[D[(N @ e) > .9999].min() if ((N @ e) > .9999).any() else 9e9 for e in np.eye(3)] for N, D in s.b])
    def hit(s, p, m=(0, 0, 0), M=(0, 0, 0)):
        """the brush that a box touches there, or -1"""
        p, m, M = (np.asarray(v, float) for v in (p, m, M))
        for i in np.nonzero(((p + M > s.lo) & (p + m < s.hi)).all(1))[0]:
            N, D = s.b[i]; off = np.where(N < 0, M, m)
            if ((N * (p + off)).sum(1) - D < -.03).all(): return i
        return -1
if __name__ == '__main__':
    c = Clip(sys.argv[1]); x0, y0, x1, y1, z = map(float, sys.argv[2:7]); st = float(sys.argv[7]) if len(sys.argv) > 7 else 16
    for y in np.arange(y1, y0 - 1, -st): print('%6d ' % y + ''.join('o' if c.hit((x, y, z + .2), (-16, -16, 0), (16, 16, 56)) < 0 else '.' if c.hit((x, y, z + 20)) < 0 else '#' for x in np.arange(x0, x1 + 1, st)))

"""Takes out of navigation/<map>.nav the jumps that no soldier can do: python navclean.py <map> [highest jump, 44]

The game (AI_IsJumpLink) joins by a jump places with something 60 high between them, or a ledge even higher: a bot sent that
way stays in front of it until something kills it. Here every jump is tried in maps/<map>.bsp: walk, step up 18, jump 44, land.
A link stays when without it a place could not be reached or left. After routes.py; writes the file again.
"""
import math, os, struct, sys
from probe import Clip
P = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'navigation', sys.argv[1] + '.nav'); top = float(sys.argv[2]) if len(sys.argv) > 2 else 44
d = bytearray(open(P, 'rb').read()); n = struct.unpack_from('<i', d, 4)[0]; N = [struct.unpack_from('<3f', d, 8 + 20 * i) for i in range(n)]; o = 8 + 20 * n; JUMP, M = 0x400, 16
L = [struct.unpack_from('<49i', d, o + 196 * i) for i in range(n)]; G = [[(l[1 + j], l[1 + M + j], l[1 + 2 * M + j]) for j in range(l[0])] for l in L]


def joined(G):
    """How many places are reached from the biggest group and get back to it."""
    B = [[] for _ in range(n)]; best = 0
    for i, g in enumerate(G):
        for t, _, _ in g: B[t].append(i)
    def reach(E, s):
        seen, q = {s}, [s]
        while q:
            for t in E[q.pop()]:
                if t not in seen: seen.add(t); q.append(t)
        return seen
    F = [[t for t, _, _ in g] for g in G]
    for s in (1, n // 3, n // 2, 2 * n // 3): best = max(best, len(reach(F, s) & reach(B, s)), key=int)
    return best


all_, out = joined(G), 0
c = Clip(os.path.join(os.path.dirname(P), '..', 'maps', sys.argv[1] + '.bsp')); m, M_ = (-15.5, -15.5, -24), (15.5, 15.5, 32); hit = lambda x, y, z: c.hit((x, y, z), m, M_) >= 0


def jumps(a, b):
    """Does a soldier get from a to b, straight, with steps and jumps?"""
    x, y, z = a; D = math.dist(a[:2], b[:2]); k = 0; z += 1; air = None
    while hit(x, y, z) and z < a[2] + 12: z += 1
    while k < D:
        k = min(k + 3, D); x, y = a[0] + (b[0] - a[0]) * k / D, a[1] + (b[1] - a[1]) * k / D
        if air is not None:                                        # over it: at the height of the jump until there is room to come down
            if hit(x, y, air): return False
            q = air
            while q > z - 400 and not hit(x, y, q - 2): q -= 2
            if q < air - 6 or q <= z + 20 or k >= D: z, air = q, None
            continue
        up = 0
        while up <= 18 and hit(x, y, z + up): up += 2
        if up > 18:
            if hit(x, y, z + top): return False
            air = z + top; continue
        z += up; q = 0
        while q < 400 and not hit(x, y, z - 2): z -= 2; q += 2
    return abs(z - b[2]) < 30


bad = [(i, l) for i, g in enumerate(G) for l in g if l[2] & JUMP and not jumps(N[i], N[l[0]])]
B_ = set(bad); H = [[l for l in g if (i, l) not in B_] for i, g in enumerate(G)]
if joined(H) == all_: out, G = len(bad), H
else:                                                              # one at a time, those that nothing needs
    for i, l in bad:
        G[i].remove(l)
        if joined(G) < all_: G[i].append(l)
        else: out += 1
for i, g in enumerate(G):
    a = [[l[k] for l in g] + list(L[i][1 + M * k + len(g):1 + M * (k + 1)]) for k in range(3)]; struct.pack_into('<49i', d, o + 196 * i, len(g), *a[0], *a[1], *a[2])
open(P, 'wb').write(d); print('%s: %d jumps that cannot be done, %d taken out; %d of %d places joined, as before' % (sys.argv[1], len(bad), out, joined(G), n - 1))

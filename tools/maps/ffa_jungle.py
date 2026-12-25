"""ffa_jungle, "Hill 47": a hill with its trenches in the jungle, made for a free for all.

    python ffa_jungle.py <folder> [fast] [dark] [quick]

In the middle the hill: a ring of trenches round a bunker of logs, and under it the dugouts, that go out to the trenches by
two stairs, to the east by a tunnel, to the stream by another, and to the cave behind the waterfall. The stream closes the
west in a gorge with needles of rock: ford, plank bridge, fallen trunk, ford. Beyond it the village on stilts. North, a
terrace with the pond that feeds the waterfall, and a temple in ruins; east, a gun and its camp; south east, the plane that
fell; south, a swamp round a hollow tree.

The ground is a net of triangles over height (): every place of the map stands on it (zg). It is cut in the plan (feet: dug
from above, holes: what goes under), not brush by brush in space, that made ten pieces of each.
Plants of two kinds: lumps, that are solid like a hedge, and leaves, flat and with holes (MIST), that nobody touches: not the
players, nor the bullets. Logs, plants and bags are func_walls, one for each region: in the world, their slanted planes cut
the faces of all the rest. The client keeps 16384 KB for a map (hunk.py) and this one takes some 15600.
spots (): the feet of the player, settled on the compiled map; if the ground changes, look at them again.
"""
import sys
from scipy.spatial import Delaunay
from town import *                                                                # noqa: F401,F403

MIST = 0x40
T5 = dict(TEX, earth=('inland/da_mud', 1), rock=('julhelm/junglerock', 1), wet=('canyon/rock2', .8), mud=('inland/da_mud', 1), mud2=('inland/da_dirttomud', 1), jgrass=('cs/cstlgrass_hy1', 1), moss=('gimp/grass1_base1', 1), litter=('gimp/dirt2', .9), packed=('encampment/dirt2', 1), bed=('gimp/0598dirty', .8), slope=('afrowuk/afrow_muddy1', 1),
          duck=(C + 'v_wood_floor2', .75), trench=('afrowuk/afrow_trench', .6), logs=('afrowuk/afrow_trench', .6), logend=('dday2/ancient3', .5), log=('pegasus/bark2', 1), palmlog=('sandstorm/b_palmbark01', 1), dug=('afrowuk/afrow_trench', .6), dugfloor=('inland/da_dirttomud', 1), dugceil=(C + 'hill400_ceiling_04', .75), cave=('canyon/rock2', .8),
          bamw=('julhelm/bambwall2', 1), bamtop=('julhelm/bambwall3', .75), bamin=('julhelm/bambwall', .75), green=('hl/japanese/jpbamboo1', .5), stalk=('hl/japanese/jpbamboo1', .6), bamfloor=('over/bamboo1', .8), thatch=('out_hay1', .8), thatchin=('julhelm/bambwall2', .75), mat=('hl/japanese/jptatami', .4), rope=('lostcoast/rope', .5),
          bush=('perez/perez/jungle2', .95), bush2=('perez/perez/jungle4', .95), bush3=('gimp/leaves1', 1), canopy=('gimp/leaves6', 1.4), canopy2=('gimp/leaves7', 1.5), jungle=('perez/perez/jungle2', 1.3), jungle4=('perez/perez/jungle4', 1.1), trunk=('pegasus/bark2', 1.8), root=('pegasus/bark2', 1.8), palmtrunk=('wake/palm', .5),
          block=('faf/vine1', 1), blockin=('dodtex0/k_castle5b', .6), relief=('cshrine4q2/cshrine4q2/carving', .5), ivyl=('danger/castlewallsvinesleft', 1), ivyc=('danger/castlewallsvinescenter', 1), flagst=('sandstorm/b_stonewall03', .8), old=('dodtex0/k_castle5b', .5), cavevine=('gimp/snb_cave_vine', .6),
          skin=('navarone/plane2', 1), star=('navarone/plane1', 1), navy=('navarone/plane3', 1), skinin=('golgotha/mtlpanel', 1), gunmetal=('dday3/gen', 1), steel=('beach/lcpside2', 1), prop=('dday3/gen', 1),
          stream=('hl/kpur/water', 1.5), swampw=('hl/kpur/water', 2), fall=('omaha/ocean1', 1), ammo=('dday3/ammo_side', 1), tnt=('dday3/ammo_tnt', 1), radio=('dday3/gizmo_4', 1), camo=('faf/camo8', 1.2), tent=('faf/camo8', 1.2), sack=('gypsy/sandbag_tp', .5), map=('dday3/medic_wall_a', 1), flag=('over/japanflag2', 1),
          fern=('julhelm/{-0jungletop', 1), fern2=('julhelm/shrubbery_004', 1), fern3=('julhelm/shrubberyb_004', 1), agave=('wizardext/wgrass6', 1), reed=('julhelm/{jungle', 1), foam=('water1', 1), low=('perez2/plants5', 1), tall=('perez2/plants7', 1), palmtop=('julhelm/{fa_tree4', 1), vine=('perez2/plants6', 1), ivy=('julhelm/{hangingivy1', 1), top0=('julhelm/{-0jungletop', 1), top1=('julhelm/{-1jungletop', 1), top2=('julhelm/{-2jungletop', 1), leafy=('julhelm/{-2jungletop', 1), none=('extra/black', 1))
F5 = dict(FLAGS, foam=(MIST, T33 | FLOW, 0), stream=(32, WARP | T66, 0), swampw=(32, WARP | T66, 0), fall=(MIST, T66 | FLOW, 0), none=(MIST, NODRAW, 0)); F5.update({k: (MIST, T66, 0) for k in ('agave', 'reed', 'fern', 'fern2', 'fern3', 'low', 'tall', 'palmtop', 'vine', 'ivy', 'top0', 'top1', 'top2', 'leafy')})


KIND = {k: v for v, K in (('bags', ('sandbag',)), ('crown', ('canopy', 'canopy2')), ('log', ('iron', 'log', 'palmlog', 'stalk', 'trunk', 'root', 'palmtrunk')), ('leaf', ('palmtop', 'agave', 'reed', 'fern', 'fern2', 'fern3', 'low', 'tall', 'vine', 'ivy', 'leafy', 'top0', 'top1', 'top2', 'fall', 'foam')), ('lump', ('bush', 'bush2', 'bush3', 'rock'))) for k in K}


def zone(x, y, n): return '%d%d' % (min(max(int((x + 1000) * n // 2000), 0), n - 1), min(max(int((y + 1000) * n // 2000), 0), n - 1))


ZONES = dict(bags=2, crown=2, log=3, leaf=3, lump=4)


class Jungle(Town):
    apart, tag = False, None
    """The ground is cut in the plan, not in the space: each brush costs 12 sides and not ten pieces for each cut.
    feet: what is dug from above, convex pieces of the plan with their floor (a plane): the ground is the lowest of all.
    holes: what goes under the ground, the same with a floor and a ceiling."""
    def build(self):
        q = base(); t, d, w = pieces(q), boxes(q), floors(); print('ground: %d pieces, %d boxes, %d floors, %d sides' % (len(t), len(d), len(w), sum(map(cost, t + d + w))))
        self.brushes += [(b, True, None, 0) for b in t + d + w]
        for k in sorted(self.walls): self.ents.append(Entity([('classname', 'func_wall'), ('_part', k)], [x for x in (self.done(*y) for y in self.walls[k]) if x]))
        return super().build()

    def add(self, b, detail=True, surf=None):
        """Logs and plants go to func_walls, one for each region: their planes do not split the faces of all the rest. They give no shadow."""
        super().add(b, detail, surf); k = KIND.get(b.faces[0].tex)
        if k and not surf and not self.apart: c = (b.bounds()[0] + b.bounds()[1]) / 2; self.walls.setdefault(self.tag if self.tag and k == 'log' else k + zone(c[0], c[1], ZONES[k]), []).append(self.brushes.pop())
        return b

    @staticmethod
    def arch(u, w, z, h, rise=None, n=4): return Kit.arch(u, w, z, h, rise, n)

    @contextlib.contextmanager
    def loose(self, key):
        n = len(self.brushes); self.apart = True
        try: yield
        finally:
            self.apart = False; self.walls.setdefault(key, []).extend(self.brushes[n:]); del self.brushes[n:]

    def done(self, b, _, s, a):
        out = []
        for f in b.faces if b.valid(.3) else ():
            if len(b.face_polygon(f)) < 3: continue
            tex, scale = self.t(f.tex); c, fl, v = s or self.flags.get(f.tex, (0, 0, 0)); c |= 0 if s else DETAIL; g = Face(f.pts, tex, f.rest); bent = np.abs(g.n).max() < .99999
            if f.rest == REST and f.tex in self.rough and bent: g.rest = '0 0 0 %g %g' % (scale, scale)
            elif f.rest == REST: lay(g, scale, a)
            g = far(g) if bent else g; g.rest = ' '.join(g.rest.split()[:5] + [str(c), str(fl), str(v)]); out.append(g)
        return Brush(out) if len(out) > 3 else None


m = Jungle('ffa_jungle', 'Hill 47', T5, F5, seed=47); m.zb = -114; m.feet, m.holes, m.walls = [], [], {}
GROUND = {'mud', 'mud2', 'jgrass', 'moss', 'litter', 'packed', 'bed', 'slope', 'rock', 'earth', 'wet'}
m.rough = m.rough | GROUND | {'bush', 'bush2', 'bush3', 'canopy', 'canopy2', 'cave', 'thatch', 'log', 'palmlog', 'trunk', 'root', 'stalk', 'palmtrunk', 'iron', 'block', 'old', 'flagst'}; m.split = 1
HX, HY, TOP, TR, DUG = 110, 10, 172, 108, -24                                       # the hill: its middle, its top, the floor of the trenches and of the dugouts

# ---------------------------------------------------------------- the ground
STREAM = [(-330, 485, 1.6), (-430, 345, 1.4), (-515, 205, .8), (-462, 70, 1.35), (-500, -70, 1.4), (-402, -200, 1.4), (-408, -330, .85), (-520, -470, .85), (-480, -620, .7), (-620, -760, .8), (-560, -900, .9), (-600, -1050, 1.3)]     # x, y, slope of its banks
UP = [(-440, 1050), (-395, 860), (-340, 720), (-330, 560)]
PATHS = [[(-790, 330), (-770, 60), (-770, -180), (-745, -560)], [(-770, -70), (-610, -70), (-370, -62), (-230, -55)], [(-690, 150), (-620, 200), (-515, 205), (-350, 200), (-240, 250), (-150, 330)], [(-790, 330), (-850, 480), (-820, 650), (-640, 770), (-480, 780)], [(-480, 780), (-260, 800), (-60, 760), (120, 740), (300, 720)],
         [(-250, 700), (-130, 500), (20, 340)], [(-750, -400), (-600, -420), (-330, -360), (-150, -330)], [(-745, -560), (-600, -620), (-480, -620), (-400, -650), (-330, -694)], [(-330, -694), (-98, -794), (0, -740), (98, -794), (330, -690)], [(0, -740), (-90, -800), (-70, -930)], [(80, -350), (58, -420), (2, -626), (0, -740)], [(330, -690), (460, -640), (600, -540), (740, -470), (830, -330)],
         [(430, -215), (530, -330), (560, -440)], [(830, -330), (790, -160), (770, 20), (750, 220), (710, 420), (620, 500)], [(585, 30), (770, 30)], [(320, 320), (400, 430), (520, 500)], [(200, 880), (330, 940), (560, 960), (830, 890), (880, 640), (760, 430)], [(120, 740), (200, 880)],
         [(-480, -620), (-440, -660), (-420, -900), (-250, -910), (-70, -930), (250, -930), (560, -890), (800, -780), (890, -560), (830, -330)], [(-745, -560), (-820, -740), (-620, -800), (-420, -900)]]
CRATERS = [(330, -300, 60, 30), (640, 180, 70, 34), (450, 170, 56, 28), (350, -560, 64, 30), (180, 560, 60, 28), (-260, 330, 50, 24)]
KNOLLS = [(850, 330, 150, 60), (-190, -470, 150, 92), (590, -150, 130, 70), (260, 480, 130, 66), (400, -820, 140, 76), (-880, -900, 170, 90), (-930, 130, 110, 40), (120, 940, 150, 74), (-640, 440, 130, 80), (-608, 62, 105, 84), (-572, -238, 130, 98), (-338, 76, 105, 96), (-262, -262, 115, 104), (-365, -510, 115, 92), (-448, -775, 100, 84), (-755, -770, 110, 84), (200, -478, 120, 84), (-640, -505, 80, 60), (420, -240, 90, 50), (690, 300, 110, 74), (330, 610, 100, 60)]        # along the stream they make a gorge: it was an avenue where everybody saw everybody
FLATS = [(-785, -110, 190, 470, 4), (560, 745, 330, 250, 20), (580, -560, 260, 170, 0), (800, -20, 150, 170, 6), (20, 700, 120, 60, 40)]


def along(p, line):
    """(distance to a line of points, place along it: point + part)"""
    best = (9e9, 0)
    for i, (a, b) in enumerate(zip(line, line[1:])):
        ax, ay, dx, dy = a[0], a[1], b[0] - a[0], b[1] - a[1]; t = min(max(((p[0] - ax) * dx + (p[1] - ay) * dy) / (dx * dx + dy * dy), 0), 1); d = math.hypot(p[0] - ax - t * dx, p[1] - ay - t * dy)
        if d < best[0]: best = (d, i + t)
    return best


def hill_r(x, y): t = math.atan2(y - HY, x - HX); return math.hypot(x - HX, y - HY) / (1 + .07 * math.sin(2 * t + .6) + .05 * math.sin(3 * t + 1.2))


def height(x, y):
    n = 8 * math.sin(x / 150 + 1) * math.cos(y / 170) + 6 * math.sin((x + y) / 95); h = n
    for cx, cy, rx, ry, z in FLATS: w = min(max(1.9 - 1.0 * max(abs(x - cx) / rx, abs(y - cy) / ry) * 1.2, 0), 1); h = h * (1 - w) + z * w
    for cx, cy, r, z in KNOLLS: h = max(h, z * min(1, 1.45 * (1 - math.hypot(x - cx, y - cy) / r)) + n * .4)
    r = hill_r(x, y); h = max(h, TOP * min(1, 1 - (r - 250) / 215) + n * .5)
    # terrace to the north west: a cliff over the pool, a ramp to the village, a slope to the east
    f = float(np.interp(x, [-1000, -760, -640, -200], [230, 230, 60, 46])); g = 1 - max(0, (592 - y) / f, (x + 215) / 240); h = max(h, 104 * min(1, g) + n * .4)
    d, _ = along((x, y), [(-240, 660), (-120, 470), (10, 230)]); h = max(h, 108 * min(1, 1 - (d - 84) / 150) + n * .4)
    # swamp, and the island of the hollow tree
    d = math.hypot(x, y + 740); h = min(h, -42 + max(0, d - 235) * .42) if d < 500 else h; h = max(h, 6 - max(0, d - 112) * .75)
    h += max(0, 100 - (1000 - max(abs(x), abs(y)))) * .5
    for cx, cy, r, z in CRATERS: d = math.hypot(x - cx, y - cy) / r; h -= z * (1 - d * d) if d < 1 else 0
    d, t = along((x, y), STREAM); s = float(np.interp(t, range(len(STREAM)), [p[2] for p in STREAM])); h = min(h, -80 + max(0, d - 44) * s)
    d, t = along((x, y), UP); h = min(h, 76 + max(0, d - 32) * .75) if y > 540 else h
    return h


def net():
    """The points of the net: along what has an edge, then a grid that is not straight."""
    P = []
    def put(x, y, near=40):
        x, y = min(max(round(x), -1000), 1000), min(max(round(y), -1000), 1000)
        if all((x - a) ** 2 + (y - b) ** 2 >= near * near for a, b in P): P.append((x, y))
    for a in range(-1000, 1001, 125): [put(*q, 1) for q in ((a, -1000), (a, 1000), (-1000, a), (1000, a))]
    for line, off in ((STREAM, lambda s: (44, 44 + 82 / s)), (UP, lambda s: (32, 68))):
        for a, b in zip(line, line[1:]):
            L = math.hypot(b[0] - a[0], b[1] - a[1]); n = max(1, round(L / 112)); d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
            for k in range(n):
                s = a[2] + (b[2] - a[2]) * k / n if len(a) > 2 else 1; x, y = a[0] + d[0] * L * k / n, a[1] + d[1] * L * k / n
                for o in off(s): [put(x - d[1] * o * q, y + d[0] * o * q, 26) for q in (-1, 1)]
    for r, n, ph in ((250, 13, 0), (463, 18, .1)):
        for k in range(n): t = 2 * math.pi * k / n + ph; q = r * (1 + .07 * math.sin(2 * t + .6) + .05 * math.sin(3 * t + 1.2)); put(HX + q * math.cos(t), HY + q * math.sin(t), 36)
    for x in range(-640, -200, 70): put(x, 594, 30); put(x, 540, 30)
    for cx, cy, r, z in CRATERS:
        for q, n in ((1, 7), (.5, 4)): [put(cx + r * q * math.cos(6.283 * k / n + cx), cy + r * q * math.sin(6.283 * k / n + cx), 16) for k in range(n)]
    for r, n in ((112, 8), (176, 9), (236, 11), (345, 13)): [put(r * math.cos(6.283 * k / n + r), -740 + r * math.sin(6.283 * k / n + r), 34) for k in range(n)]
    g = random.Random(4); S = 150
    for i in range(14):
        for j in range(14): put(-1000 + (i + .5 + g.uniform(-.27, .27)) * S, -1000 + (j + .5 + (i % 2) * .4 - .2 + g.uniform(-.27, .27)) * S, 88)
    return P


NET = net(); NZ = [round(height(*p)) for p in NET]; TRI = Delaunay(np.array(NET, float))


def zg(x, y):
    """The ground at a place."""
    x, y = min(max(x, -999), 999), min(max(y, -999), 999); i = int(TRI.find_simplex([(x, y)])[0]); b = TRI.transform[i, :2] @ (np.array((x, y)) - TRI.transform[i, 2]); return float(np.dot((*b, 1 - b.sum()), [NZ[k] for k in TRI.simplices[i]]))


def low(x, y, r, n=8): return min([zg(x, y)] + [zg(x + r * math.cos(6.283 * k / n), y + r * math.sin(6.283 * k / n)) for k in range(n)])


def path_d(x, y): return min(along((x, y), p)[0] for p in PATHS)


TRENCH = [[(-85, 110), (50, 205), (225, 185), (325, 60), (285, -110), (120, -195), (-50, -150), (-115, -20), (-85, 110)], [(-115, -20), (-190, -62), (-280, -58)], [(225, 185), (300, 300), (330, 350)], [(285, -110), (400, -195), (450, -230)], [(120, -195), (84, -330), (76, -380)], [(50, 205), (30, 300), (-60, 430), (-110, 520)]]


def skin_of(x, y, z, n):
    d, _ = along((x, y), STREAM); r = hill_r(x, y); w = math.hypot(x, y + 740)
    if d < 60 and z < -40: return 'bed'
    if w < 330: return 'mud2'
    if n < .72: return 'rock'
    if r < 290: return 'mud'
    if path_d(x, y) < 46: return 'litter'
    if r < 440: return 'slope' if (int(x * 7 + y * 3) % 5) < 3 else 'jgrass'
    if abs(x + 785) < 170 and abs(y + 110) < 420: return 'packed'
    if math.hypot(x - 580, y + 560) < 170 or math.hypot(x - 800, y + 20) < 150: return 'mud2'
    return 'moss' if math.sin(x / 130) + math.cos(y / 110) > .75 else 'jgrass'


def ground(): m.box(-1000, -1000, -316, 1000, 1000, -110, 'black', detail=False)


def foot(poly, z, floor='duck', wall='trench', along_=None):
    """Digs down to a floor. along_: (x0, y0, z0, x1, y1, z1), a floor that slopes from one place to the other. In the frame."""
    P = [m.P(x, y, 0, False)[:2] for x, y in poly]; A = sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(len(P))); P = P if A > 0 else P[::-1]
    g = plane_of(z, along_)
    m.feet.append((P, g, floor, wall))


def half(P, f, s):
    """The part of a convex polygon where s * (f[0] x + f[1] y + f[2]) >= 0."""
    D = [s * (f[0] * x + f[1] * y + f[2]) for x, y in P]; out = []
    for i in range(len(P)):
        a, b, da, db = P[i - 1], P[i], D[i - 1], D[i]
        if (da > 1e-7) != (db > 1e-7) and abs(da - db) > 1e-9: t = da / (da - db); out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
        if db > 1e-7: out.append(b)
    keep = []
    for q in out:
        if not keep or math.dist(q, keep[-1]) > .02: keep.append(q)
    if len(keep) > 1 and math.dist(keep[0], keep[-1]) <= .02: keep.pop()
    return keep if len(keep) > 2 else []


def area(P): return sum(P[i - 1][0] * P[i][1] - P[i][0] * P[i - 1][1] for i in range(len(P))) / 2 if len(P) > 2 else 0


def line_of(a, b): n = math.dist(a, b); nx, ny = -(b[1] - a[1]) / n, (b[0] - a[0]) / n; return (nx, ny, -nx * a[0] - ny * a[1])       # > 0 to the left of a -> b


def joined(L):
    """Pieces of one plane put together while they stay convex."""
    L = [p for p in L]; again = True
    while again:
        again = False
        for i in range(len(L)):
            for j in range(i + 1, len(L)):
                P, Q = L[i], L[j]
                for u in range(len(P)):
                    a, b = P[u], P[(u + 1) % len(P)]; v = next((v for v in range(len(Q)) if math.dist(Q[v], b) < .03 and math.dist(Q[(v + 1) % len(Q)], a) < .03), None)
                    if v is None: continue
                    R = [P[(u + 1 + k) % len(P)] for k in range(len(P))][:-1] + [Q[(v + 1 + k) % len(Q)] for k in range(len(Q))][:-1]; out = []
                    for k in range(len(R)):
                        p, q, r = R[k - 1], R[k], R[(k + 1) % len(R)]; c = (q[0] - p[0]) * (r[1] - q[1]) - (q[1] - p[1]) * (r[0] - q[0]); w = c / max(math.dist(p, r), 1e-6)
                        if w < -.004: out = None; break
                        if w > .004: out.append(q)
                    if out and len(out) > 2: L[i] = out; del L[j]; again = True; break
                if again: break
            if again: break
    return L


SB = 100


def edges_of(P): return [line_of(P[i - 1], P[i]) for i in range(len(P))]


def deep(x, y): return min([zg(x, y)] + [g[0] * x + g[1] * y + g[2] for P, g, _, _ in m.feet if all(l[0] * x + l[1] * y + l[2] > -14 for l in edges_of(P))])


def plane_of(z, along_=None):
    """(a, b, c): a x + b y + c, level or from z0 at one place to z1 at another."""
    if not along_: return (0.0, 0.0, float(z))
    x0, y0, z0, x1, y1, z1 = along_; (x0, y0), (x1, y1) = m.P(x0, y0, 0, False)[:2], m.P(x1, y1, 0, False)[:2]; k = (z1 - z0) / ((x1 - x0) ** 2 + (y1 - y0) ** 2); g = (k * (x1 - x0), k * (y1 - y0)); return (*g, z0 - g[0] * x0 - g[1] * y0)


def hollow(poly, lo, hi, floor='dugfloor', wall='dug', ceil='dugceil'):
    """Air under a convex piece of the plan, between two planes (plane_of)."""
    P = [m.P(x, y, 0, False)[:2] for x, y in poly]; m.holes.append((P if area(P) > 0 else P[::-1], lo, hi, floor, wall, ceil))


def minus(f, g): return tuple(u - v for u, v in zip(f, g))


def parts(P, E):
    """(what is inside of the edges E, the pieces outside)"""
    rest = []
    for l in E:
        o = half(P, l, -1); P = half(P, l, 1)
        if area(o) > .5: rest.append(o)
        if not P: break
    return P if area(P) > .5 else [], rest


def prism_(P, top, bottom, t, tb, walls):
    """A brush over a convex polygon between two planes. walls: the texture of each side."""
    fs = []; c = P[0]
    for g, up, tex in ((top, 1, t), (bottom, -1, tb)):
        F = lambda x, y: g[0] * x + g[1] * y + g[2]; f = Face([(c[0], c[1] + 512, F(c[0], c[1] + 512)), (*c, F(*c)), (c[0] + 512, c[1], F(c[0] + 512, c[1]))], tex, REST); fs.append(f if f.n[2] * up > 0 else Face(f.pts[::-1], tex, REST))
    for i in range(len(P)): a, b = P[i - 1], P[i]; l = line_of(a, b); k = Face([(*a, 0), (*b, 0), (*b, 512)], walls[i], REST); fs.append(k if k.n @ (l[0], l[1], 0) < 0 else Face(k.pts[::-1], walls[i], REST))
    return Brush(fs)


def floors():
    """The floors of the holes: where two meet, the lowest."""
    out = []
    for i, (P, lo, _, t, _, _) in enumerate(m.holes):
        L = [P]
        for j, (Q, l2, *_) in enumerate(m.holes):
            if j == i: continue
            nxt = []
            for p in L:
                ins, rest = parts(p, edges_of(Q)); low_ = half(ins, minus(minus(lo, l2), (0, 0, .5)), 1) if ins else []
                if area(low_) < 2: nxt.append(p); continue
                o = half(ins, minus(minus(lo, l2), (0, 0, .5)), -1); nxt += rest + ([o] if area(o) > .5 else [])
            L = nxt
        out += [prism_(p, lo, (0, 0, m.zb), t, 'earth', [t] * len(p)) for p in joined(L)]
    return [b for b in out if b.valid()]


def base():
    """For each cell of the plan, how high its box of solid ground can go; over a hole there is none, the ground is solid down to it."""
    q = {}; flat = [edges_of(h[0]) for h in m.holes]
    for i in range(-1000 // SB, 1000 // SB):
        for j in range(-1000 // SB, 1000 // SB): S = [(i * SB + a, j * SB + b) for a in np.linspace(0, SB, 8) for b in np.linspace(0, SB, 8)]; q[i, j] = -112 if any(all(e[0] * x + e[1] * y + e[2] > -16 for e in E) for x, y in S for E in flat) else max(math.floor((min(deep(*p) for p in S) - 18) / 16) * 16, -112)
    return q


def boxes(q):
    """The cells put together in boxes."""
    left = {k: v for k, v in q.items() if v > -112}; out = []
    while left:
        i, j = min(left, key=lambda k: (-left[k], k)); v = left[i, j]; i1 = j1 = 1
        while left.get((i + i1, j)) == v: i1 += 1
        while all(left.get((i + a, j + j1)) == v for a in range(i1)): j1 += 1
        for a in range(i1):
            for b in range(j1): del left[i + a, j + b]
        out.append(hull_brush([(x, y, z) for x in (i * SB, (i + i1) * SB) for y in (j * SB, (j + j1) * SB) for z in (m.zb, v)], 'earth'))
    return out


def pieces(q):
    """The ground: every triangle of the net less what was dug, down to the box that is under it."""
    L = []
    for i, s in enumerate(TRI.simplices):
        p = [(NET[k][0], NET[k][1], NZ[k]) for k in s]; a, b, c = (np.array(v, float) for v in p); n = np.cross(b - a, c - a)
        if abs(n[2]) < 60: continue
        P = [v[:2] for v in p]; P = P if area(P) > 0 else P[::-1]; g = (-n[0] / n[2], -n[1] / n[2]); g = (*g, a[2] - g[0] * a[0] - g[1] * a[1]); x, y, z = (a + b + c) / 3
        L.append((P, g, skin_of(x, y, z, abs(n[2]) / np.linalg.norm(n)), i))
    for F, f, floor, _ in m.feet:
        X0, X1, Y0, Y1 = min(p[0] for p in F), max(p[0] for p in F), min(p[1] for p in F), max(p[1] for p in F); out = []; E = [line_of(F[i - 1], F[i]) for i in range(len(F))]
        for P, g, t, k in L:
            if max(p[0] for p in P) <= X0 or min(p[0] for p in P) >= X1 or max(p[1] for p in P) <= Y0 or min(p[1] for p in P) >= Y1: out.append((P, g, t, k)); continue
            ins, rest = P, []
            for l in E:
                o = half(ins, l, -1); ins = half(ins, l, 1)
                if area(o) > .5: rest.append(o)
                if not ins: break
            up = half(ins, tuple(u - v for u, v in zip(g, f)), 1) if ins else []
            if area(up) < 2: out.append((P, g, t, k)); continue
            low_ = half(ins, tuple(u - v for u, v in zip(g, f)), -1); out += [(o, g, t, k) for o in rest] + ([(low_, g, t, k)] if area(low_) > .5 else []) + [(up, f, floor, (f, floor))]
        L = out
    G = {}
    for P, g, t, k in L: G.setdefault(k, (g, t, []))[2].append(P)
    out = []
    for g, t, PP in G.values():
        for P in joined(PP):
            L = [(P, None, 'earth')]
            for H, lo, hi, _, _, ceil in m.holes:                                      # over a hole the ground ends at its ceiling
                nxt = []; E = edges_of(H)
                for p, z, tb in L:
                    ins, rest = parts(p, E); up = half(ins, minus(minus(g, lo), (0, 0, 3)), 1) if ins else []
                    if area(up) < 2: nxt.append((p, z, tb)); continue
                    dn = half(ins, minus(minus(g, lo), (0, 0, 3)), -1); nxt += [(o, z, tb) for o in rest] + ([(dn, z, tb)] if area(dn) > .5 else [])
                    if z is not None: old = half(up, minus(z, hi), 1); up = half(up, minus(z, hi), -1); nxt += [(old, z, tb)] if area(old) > .5 else []
                    if up: up = half(up, minus(minus(g, hi), (0, 0, 3)), 1)                # it opens where the ground is lower than its ceiling
                    if area(up) > .5: nxt.append((up, hi, ceil))
                L = nxt
            same = {}
            for p, z, tb in L: same.setdefault((z, tb), []).append(p)
            for (z, tb), Q in same.items():
                for p in joined(Q):
                    F = lambda x, y: g[0] * x + g[1] * y + g[2]; X = [v[0] for v in p]; Y = [v[1] for v in p]; W = []
                    if z is None: z_ = (0, 0, min(min(q[i, j] for i in range(int(min(X) // SB), int((max(X) - .01) // SB) + 1) for j in range(int(min(Y) // SB), int((max(Y) - .01) // SB) + 1)) - 2, min(F(*v) for v in p) - 8))
                    else: z_ = z
                    for i in range(len(p)):
                        a, b = p[i - 1], p[i]; l = line_of(a, b); x, y = (a[0] + b[0]) / 2 - l[0] * 2, (a[1] + b[1]) / 2 - l[1] * 2; w = 'wet' if along((x, y), STREAM)[0] < 160 else 'earth'
                        for H, lo, hi, _, wall, _ in m.holes if z is None else ():
                            if all(e[0] * x + e[1] * y + e[2] > 0 for e in edges_of(H)): w = wall
                        for F_, f, _, wall in m.feet:
                            if f[0] * x + f[1] * y + f[2] < F(x, y) - 2 and all(e[0] * x + e[1] * y + e[2] > 0 for e in edges_of(F_)): w = wall
                        W.append(w)
                    b = prism_(p, g, z_, t, tb, W)
                    if b.valid(): out.append(b)
    return out


# ---------------------------------------------------------------- what is dug
def dig(a, b, za, zb, w=80, h=88, floor='dugfloor', wall='dug', ceil='dugceil'):
    """A gallery from a to b, its floor from za to zb."""
    with m.frame(a[0], a[1], math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))): L = math.dist(a, b); hollow(rect(0, -w / 2, L, w / 2), plane_of(0, (0, 0, za, L, 0, zb)), plane_of(0, (0, 0, za + h, L, 0, zb + h)), floor, wall, ceil)


def room(x, y, r, z, h, n=8, ry=None, floor='dugfloor', wall='dug', ceil='dugceil'): hollow(ngon(x, y, r, n, None, ry), plane_of(z), plane_of(z + h), floor, wall, ceil)


def trenches():
    for i, line in enumerate(TRENCH):
        ring_ = line[0] == line[-1]; n = len(line) - 1; D = [math.atan2(b[1] - a[1], b[0] - a[0]) for a, b in zip(line, line[1:])]
        for k, ((ax, ay), (bx, by)) in enumerate(zip(line, line[1:])):
            L = math.dist((ax, ay), (bx, by)); w = (42, 40, 44, 41, 43, 40, 44, 42)[(i * 3 + k) % 8]; T = lambda u, v: abs(math.tan((u - v) / 2)) * w - 1                    # it runs on to the corner
            e0 = T(D[k], D[k - 1]) if k or ring_ else 0; e1 = T(D[(k + 1) % n], D[k]) if k < n - 1 or ring_ else 0
            with m.frame(ax, ay, math.degrees(D[k])): foot(rect(-e0, -w, L + e1, w), TR)
    # ways up to the top of the hill: steps cut in the wall
    for x, y, a, u in ((-98, 78, 4, 40), (-16, -160, 112, 41), (256, -10, 90, 34)):
        with m.frame(x, y, a): [foot(rect(u - 14 if not k else u + 16 * k, -26, u + 16 * (k + 1), 26), TR + 16 * (k + 1), 'duck', 'logs') for k in range(3)]
    # the bunker of logs is sunk in the top; two short trenches with steps go to it
    foot([(-8, -78), (18, -96), (202, -96), (228, -78), (228, 98), (202, 116), (18, 116), (-8, 98)], 132); foot(rect(-110, -10, -2, 58), TR); foot(rect(222, -44, 318, 24), TR)


def dugouts():
    room(120, 28, 104, DUG, 98, 8, 94); room(-75, -62, 76, DUG, 94, 7); room(8, 262, 88, DUG, 96, 8, 76); dig((-20, -52), (52, -12), DUG, DUG, 96); dig((100, 96), (40, 214), DUG, DUG, 90)
    # to the cave behind the waterfall
    dig((-40, 292), (-112, 400), DUG, -34, 92); dig((-104, 388), (-140, 510), -33, -46, 92, 92, 'bed', 'cave', 'cave'); room(-116, 402, 52, -34, 92, 7); dig((-140, 496), (-262, 640), -45, -68, 96, 104, 'bed', 'cave', 'cave'); room(-138, 508, 60, -46, 100, 7, None, 'bed', 'cave', 'cave')
    room(-318, 664, 96, -68, 122, 8, 82, 'bed', 'cave', 'cave'); hollow([(-392, 655), (-268, 655), (-254, 594), (-406, 594)], plane_of(-68), plane_of(0, (-330, 655, 28, -330, 594, 48)), 'bed', 'cave', 'cave')
    foot(ngon(-330, 486, 112, 10), -80, 'bed', 'rock')                                 # the pool: a well in the cliff
    # to the east, and to the stream
    dig((210, 26), (340, -8), DUG, DUG, 92); dig((328, -8), (470, 20), DUG, DUG, 92); room(336, -8, 50, DUG, 92, 7); dig((460, 18), (504, 23), DUG, -17, 90, 84)
    with m.frame(500, 22, 6): foot(rect(0, -42, 100, 42), 0, 'mud2', 'dug', (0, 0, -18, 92, 0, 8))
    dig((-120, -100), (-262, -196), DUG, -62, 92); dig((-254, -192), (-342, -214), -62, -72, 90, 90, 'bed', 'cave', 'cave'); room(-260, -196, 54, -64, 92, 7, None, 'bed', 'cave', 'cave')
    # stairs: from the hospital to the trench of the north east, from the big room to the one of the south
    hollow(rect(70, 253, 240, 319), plane_of(0, (68, 286, DUG, 242, 286, TR)), plane_of(0, (70, 286, 100, 240, 286, TR + 98)), 'dugfloor', 'dug', 'dugceil'); hollow(rect(87, -58, 153, -10), plane_of(DUG), plane_of(0, (120, -50, 100, 120, -158, 226)), 'dugfloor', 'dug', 'dugceil'); hollow(rect(87, -168, 153, -56), plane_of(0, (120, -56, DUG, 120, -164, TR)), plane_of(0, (120, -50, 100, 120, -158, 226)), 'dugfloor', 'dug', 'dugceil')
    foot(rect(226, 253, 300, 319), TR); foot(rect(87, -180, 153, -148), TR)


# ---------------------------------------------------------------- plants
def leaf(x, y, z, w, h, a=0, tex='fern', lean=0):
    """Leaves on a sheet nobody touches; lean: how far its top goes over."""
    with m.frame(x, y, a, z):
        b = m.hull([(u, v + (lean if q else 0), q) for u in (-w / 2, w / 2) for v in (-1, 1) for q in (0, h)], tex)
        for f in sorted(b.faces, key=lambda f: -poly_area(b.face_polygon(f)))[:2]: f.tex = tex; q = tex_size(m.t(tex)[0]); fit(f, b.face_polygon(f), (q[0] / 2, q[1] / 2) if q[0] > 200 and tex != 'palmtop' else q)


TALL, SHRUB = ('fern', 'leafy', 'top1'), ('fern2', 'fern3')


def ferns(x, y, r=70, n=3, seed=0, h=70):
    """Plants that one goes through: broad leaves, a round shrub, or agaves on the ground."""
    g = random.Random(seed * 13 + 5); a0 = g.choice((0, 90)); kind = g.choice((TALL, TALL, SHRUB))
    for k in range(n):
        px, py = x + g.uniform(-.25, .25) * r, y + g.uniform(-.25, .25) * r; w = r * g.uniform(1.7, 2.3); leaf(px, py, low(px, py, w * .25) - 5, w, w * (.66 if kind is TALL else .5) * h / 70, a0 + 90 * k, g.choice(kind))
    if seed % 3 == 0: px, py = x + g.uniform(-1, 1) * r, y + g.uniform(-1, 1) * r; leaf(px, py, zg(px, py) - 3, 40, 38, a0, 'agave')


def dome(x, y, z, r, h, tex, n=8, seed=0, ry=None, low_=False):
    g = random.Random(seed * 31 + 7); ph = math.pi / n; ox, oy = g.uniform(-.14, .14) * r, g.uniform(-.14, .14) * r; k = (ry or r) / r
    m.hull([(x + ox * max(0, t - .3) + r * q * math.cos(ph + 6.28318 * i / n), y + oy * max(0, t - .3) + k * r * q * math.sin(ph + 6.28318 * i / n), z + h * t) for q, t in (((1, 0), (.86, .58), (.36, 1)) if low_ else ((.92, 0), (1, .42), (.44, 1))) for i in range(n)], tex)


def bush(x, y, r=60, h=86, seed=0, leaves=True):
    """A thicket: lumps of leaves, as solid as a hedge, with loose leaves round it."""
    g = random.Random(seed * 17 + 3); a0 = g.uniform(0, 6.28)
    for k, (q, s, t) in enumerate(((.16, .8, 1), (1.02, .44, .62))[:1 if r < 48 else 2]):
        a = a0 + 2.5 * k; px, py = x + r * q * math.cos(a), y + r * q * math.sin(a); dome(px, py, low(px, py, r * s) - 8, r * s * g.uniform(.94, 1.06), h * t * g.uniform(.9, 1.08) + 8, g.choice(('bush', 'bush', 'bush2')), 6 if k else 8, g.randrange(9999), low_=k > 0)
    if leaves:
        k = g.randrange(4); px, py = x + (r * 1.12, 0, -r * 1.12, 0)[k], y + (0, r * 1.12, 0, -r * 1.12)[k]; t = g.choice(TALL + SHRUB); leaf(px, py, low(px, py, 30) - 4, r * 1.7, r * 1.7 * (.66 if t in TALL else .5), 90 - 90 * (k % 2), t)


def giant(x, y, seed=0, h=330, r=22, crown=True):
    """A tree of the jungle: roots like fins, its crown over everything, lianas."""
    g = random.Random(seed * 7 + 11); z = low(x, y, 40) - 6; ph = g.uniform(0, 6.28); lx, ly = 0, 0
    m.hull([(x + a, y + b, z) for a, b in ngon(0, 0, r, 8)] + [(x + a, y + b, z + h) for a, b in ngon(0, 0, r, 8)], 'trunk')
    for k in range(4):
        if k == seed % 5: continue
        c, s = ((1, 0), (0, 1), (-1, 0), (0, -1))[k]; l = r * g.uniform(2.1, 3.1); t = 5; hh = g.uniform(62, 110)
        e = min(z, zg(x + c * l, y + s * l) - 8); m.hull([(x - s * t * q, y + c * t * q, z + h_) for q in (-1, 1) for h_ in (0, hh)] + [(x + c * l - s * t * q, y + s * l + c * t * q, e) for q in (-1, 1)], 'root')
    if crown:
        m.box(x - 62, y - 62, z + h * .8 + 18, x + 62, y + 62, z + h * .8 + 26, 'nodraw')
        a = g.uniform(0, 6.28); q = g.uniform(138, 172); dome(x + 34 * math.cos(a), y + 34 * math.sin(a), z + h * .8, q, 74, g.choice(('canopy', 'canopy2', 'canopy')), 8, seed); dome(x - 30 * math.cos(a), y - 30 * math.sin(a), z + h * .8 + 74, q * .62, 60, g.choice(('canopy', 'canopy2')), 6, seed + 1, low_=True)
        for k in (0, 1): vine(x + (q * .7, -q * .5)[k], y + (q * .3, -q * .7)[k], z + h * .8 + 6, g.uniform(80, 150), 90 * k)
    return z


def vine(x, y, z, l, a=0): leaf(x, y, z - l, 26, l, a, 'vine')


def palm(x, y, seed=0):
    """Two kinds: the model of the client, 275 high (its origin has to be in the air: from inside the ground it is sent to nobody), and one of sheets round a trunk."""
    z = zg(x, y); g = random.Random(seed + 60)
    if seed % 3: m.model('models/mapmodels/julhelm/palmtree.md2', x, y, z + 1.6, seed * 77 % 360); m.clip(x - 8, y - 8, z - 8, x + 8, y + 8, z + 150); return
    s = g.uniform(220, 270); m.rod((x, y, z - 8), (x, y, z + s * .5), 7, 'trunk', 6, r2=6)
    for a in (0, 90): leaf(x, y, z - 6, s, s, a, 'palmtop')


def bamboo(x, y, seed=0, r=30, n=6, h=230):
    g = random.Random(seed * 3 + 2); z = low(x, y, r) - 6
    for k in range(n): a = 6.283 * k / n + g.uniform(-.2, .2); q = r * (.55 if k % 2 else 1); m.rod((x + q * math.cos(a), y + q * math.sin(a), z), (x + q * math.cos(a), y + q * math.sin(a), z + h * g.uniform(.62, 1.1)), g.uniform(4.4, 6.5), 'stalk', 4)
    for k in range(2): leaf(x + g.uniform(-r, r) * .6, y + g.uniform(-r, r) * .6, z + h * g.uniform(.42, .58), 130, 110, 90 * k, 'reed')
    m.prism([(x + a, y + b) for a, b in ngon(0, 0, r + 4, 6)], z, z + h * .8, 'clip', surf=(PLAYERCLIP, NODRAW, 0))


def boulder(x, y, r, h, seed=0, tex='rock'): dome(x, y, low(x, y, r) - 12, r, h + 12, tex, 8, seed, r * (.7 + (seed % 5) * .12))


def burnt(x, y, h, seed):
    g = random.Random(seed + 500); z = zg(x, y) - 8; t = (x + g.uniform(-16, 16), y + g.uniform(-16, 16), z + h); m.rod((x, y, z), t, 12, 'trunk', 5, r2=5)
    for k in range(2): a = g.uniform(0, 3) + 3.1 * k; q = np.array((x, y, z)) + (np.array(t) - (x, y, z)) * g.uniform(.5, .85); m.rod(tuple(q), tuple(q + np.array((math.cos(a), math.sin(a), g.uniform(.3, .9))) * h * .32), 4.6, 'trunk', 4, r2=1.8)


def stack(x, y, r, top, seed):
    """A needle of rock that comes out of the stream."""
    g = random.Random(seed + 40); z = low(x, y, r) - 10; h = top - z; dome(x, y, z, r, h * .62, 'rock', 8, seed); dome(x + g.uniform(-6, 6), y + g.uniform(-6, 6), z + h * .5, r * .74, h * .5, 'rock', 6, seed + 1); dome(x, y, top - 16, r * .9, 62, g.choice(('bush', 'bush2')), 8, seed + 2, low_=True); k = g.choice((0, 1)); leaf(x + (r * .8 if k else 0), y + (0 if k else r * .8), top - 92, r * 1.5, 90, 90 * k, 'ivy')


def stump(x, y, h=50, r=20, seed=0):
    z = low(x, y, r) - 6; g = random.Random(seed); m.hull([(x + a, y + b, z) for a, b in ngon(0, 0, r * 1.3, 7)] + [(x + a, y + b, z + h * g.uniform(.6, 1.15)) for a, b in ngon(0, 0, r * .8, 7)], 'trunk')


def bags(x0, y0, x1, y1, z=0, h=40, t=26, seed=0):
    """A parapet of sacks, long ones."""
    g = random.Random(seed); L = math.hypot(x1 - x0, y1 - y0); rows = max(1, round(h / 19)); hh = h / rows
    with m.frame(x0, y0, math.degrees(math.atan2(y1 - y0, x1 - x0))):
        for k in range(rows):
            w = t * (1 - .1 * k) / 2; u = 0 if k % 2 == 0 else -26; n = 52
            while u < L - 8:
                a, b = max(u, 0) + g.uniform(-1, 1), min(u + n, L) + g.uniform(-1, 1); u += n
                if b - a < 10: continue
                x, y, w_ = m.P((a + b) / 2, 0, z); e = zg(x, y) - 4 - w_; e = e if abs(e) < 45 else 0; j = g.uniform(-2, 2); z0, z1 = z + e + k * hh, z + e + (k + 1) * hh + 1.5;       # each on its ground
                m.hull([(p, s * w + j, q) for p in (a, b) for s in (-1, 1) for q in (z0,)] + [(p, s * w * .7 + j, z1) for p in (a + 4, b - 4) for s in (-1, 1)], 'sandbag')


# ---------------------------------------------------------------- the hill
def posts(a, b, z, off=40, h=74, step=170, tex='wood'):
    L = math.hypot(b[0] - a[0], b[1] - a[1]); d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L); n = (-d[1], d[0]); k = max(1, int(L // step))
    for i in range(1, k + 1):
        u = L * i / (k + 1)
        for s in (-1, 1): x, y = a[0] + d[0] * u + n[0] * s * off, a[1] + d[1] * u + n[1] * s * off; x, y = x - n[0] * s * 4, y - n[1] * s * 4; a_, b_ = x + n[0] * s * 14, y + n[1] * s * 14; m.rod((x, y, z - 4), (x, y, z + h), 5, tex, 4) if not any(all(e[0] * a_ + e[1] * b_ + e[2] > -6 for e in edges_of(F[0])) for F in m.feet) else None


def hilltop():
    g = random.Random(12)
    for i, line in enumerate(TRENCH):
        for a, b in zip(line, line[1:]): m.tag = 'posts'; posts(a, b, TR, 41, 66 if i in (0,) else 56)
    m.tag = None
    # roofs of logs over the trench: under them one goes from bay to bay without being seen from above
    for x, y, a, l in ((176, 191, -6.5, 100), (246, 160, -51, 82), (202, -152, 27, 104), (58, -179, 165, 84)):
        with m.loose('roofs'), m.frame(x, y, a):
            for k in range(int(l // 21)): u = -l / 2 + 21 * k + 10; m.rod((u, -72 - g.uniform(0, 10), TOP + 22), (u, 72 + g.uniform(0, 10), TOP + 22), 12.12, g.choice(('palmlog', 'log', 'palmlog')), 6)
            [m.rod((u, v, TR - 4), (u, v, TOP + 12), 6.5, 'log', 6) for u in (-l / 2 + 12, l / 2 - 12) for v in (-38, 38) if not any(all(e[0] * p[0] + e[1] * p[1] + e[2] > 0 for e in edges_of(F[0])) for p in (m.P(u, v * 1.42, 0, False),) for F in m.feet)]
    for x, y, a, l in ((176, 191, -6.5, 100), (246, 160, -51, 82), (202, -152, 27, 104), (58, -179, 165, 84)):
        with m.frame(x, y, a): m.hull([(u * l / 2 * q, v * 56 * q, z) for q, z in ((1, TOP + 31), (.72, TOP + 46)) for u in (-1, 1) for v in (-1, 1)], 'mud')
    # steps to fire from, against the side that looks out
    for x, y, a in ((92, 230, 173), (300, 146, 129), (322, -20, 77), (40, -200, 15), (-104, -96, -64), (-44, 162, 215)):
        with m.frame(x, y, a): m.box(-38, -8, TR, 38, 16, TR + 18, 'planks', 'duck'); m.box(-30, 6, TR + 18, 30, 26, TR + 34, 'ammo', 'duck')
    for i, (a, b, c, d) in enumerate(((330, 170, 374, 112), (378, 40, 366, -50), (-30, -232, 50, -244), (-128, -160, -160, -96), (-150, 96, -112, 158), (180, -240, 250, -190))): bags(a, b, c, d, zg((a + c) / 2, (b + d) / 2) - 5, 32, 26, seed=60 + i)
    bunker()
    # a hill that was shelled
    for x, y, h, s in ((190, 150, 130, 3), (56, 134, 170, 4), (400, 110, 160, 6), (-190, 120, 170, 8)): burnt(x, y, h, s)
    for x, y, s in ((-34, -44, 2), (370, 220, 3), (420, -110, 5), (0, -300, 7)): stump(x, y, 42 + s * 3, 16 + s, s)
    for x, y, a in ((380, 260, 20), (10, -330, 160)): z = zg(x, y); m.rod((x, y, z + 6), (x + 110 * math.cos(math.radians(a)), y + 110 * math.sin(math.radians(a)), zg(x + 110 * math.cos(math.radians(a)), y + 110 * math.sin(math.radians(a))) + 7), 10, 'trunk', 7, r2=7)
    for x, y in ((312, -60), (166, -190)): m.crate(x, y, TR, 30, g.uniform(-20, 20), 'ammo', 22)
    # wire on its stakes, on the slopes
    for a, b, c, d in ((180, -350, 290, -300), (440, -40, 450, 80)):
        n = 2; P = [(a + (c - a) * k / n, b + (d - b) * k / n) for k in range(n + 1)]
        for x, y in P: m.rod((x, y, zg(x, y) - 6), (x, y, zg(x, y) + 38), 2.4, 'iron', 4)
        for (x0, y0), (x1, y1) in zip(P, P[1:]): [m.beam((x0, y0, zg(x0, y0) + q), (x1, y1, zg(x1, y1) + r), 1.6, 1.6, 'iron') for q, r in ((14, 32), (32, 14))]


def logwall(a, b, z0, z1, gaps=(), r=13):
    """A wall of logs laid one on the other; gaps: (from, to, low, high) along it."""
    L = math.hypot(b[0] - a[0], b[1] - a[1]); d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L); n = max(1, round((z1 - z0) / (2 * r))); h = (z1 - z0) / n; g = random.Random(int(a[0] * 3 + b[1]))
    for k in range(n):
        lo, hi = z0 + k * h, z0 + (k + 1) * h; runs = [(-12, L + 12)]
        for u0, u1, q0, q1 in gaps:
            if q0 < hi - 1 and q1 > lo + 1: runs = [r_ for s, e in runs for r_ in ((s, min(e, u0)), (max(s, u1), e)) if r_[1] - r_[0] > 6]
        for s, e in runs: j = g.uniform(-3, 3); m.rod((a[0] + d[0] * (s + j), a[1] + d[1] * (s + j), (lo + hi) / 2), (a[0] + d[0] * (e + j * .5), a[1] + d[1] * (e + j * .5), (lo + hi) / 2), h * .5412, ('palmlog', 'log')[(k + int(s > 0)) % 2], 8)


def bunker():
    for k, f_ in (('bunker', bunker_logs), ('bunker-ends', bunker_ends), ('roofs', bunker_roof)):
        with m.loose(k): f_()
    bunker_rest()


X0, X1, Y0, Y1 = 14, 206, -74, 94


def bunker_logs():
    """Palm logs and earth; slits to four sides, doors to the two short trenches and one hole in its roof."""
    F, R = 132, 236
    slit = lambda c, w=78: (c - w / 2, c + w / 2, TOP + 8, TOP + 28)
    logwall((X0, Y0), (X1, Y0), F, R, [slit(56), slit(140)]); logwall((X0, Y1), (X1, Y1), F, R, [slit(100, 110)])


def bunker_ends():
    F, R = 132, 236; slit = lambda c, w=78: (c - w / 2, c + w / 2, TOP + 8, TOP + 28)
    logwall((X0, Y0), (X0, Y1), F, R, [(64, 132, F, F + 86), slit(28, 40)]); logwall((X1, Y0), (X1, Y1), F, R, [(30, 98, F, F + 86), slit(134, 44)])


def bunker_roof():
    R = 236
    for k in range(8):                                                                 # its roof; a shell opened it at the north east
        y = Y0 + 24 * k; hole = k in (5, 6); m.rod((X0 - 16 - (k * 7) % 9, y, R + 8), (X1 + 14 + (k * 5) % 11 if not hole else 128 - (k * 13) % 17, y, R + 8), 12.98, ('palmlog', 'log')[k % 2], 8)


def bunker_rest():
    F, R = 132, 236
    m.hull([(x, y, z) for x0, x1, y0, y1, z in ((0, 120, -84, 104, R + 12), (22, 104, -60, 80, R + 32)) for x in (x0, x1) for y in (y0, y1)], 'mud'); m.hull([(x, y, z) for x0, x1, y0, y1, z in ((118, 218, -84, 30, R + 12), (104, 196, -60, 14, R + 30)) for x in (x0, x1) for y in (y0, y1)], 'mud')
    bags(64, -92, 200, -92, TOP - 4, 28, 24, seed=71); bags(24, 112, 196, 112, TOP - 4, 28, 24, seed=72)
    m.mound(176, 66, 44, 40, 'mud', F, seed=6, bits=5); m.beam((150, 40, F + 6), (196, 70, F + 78), 12, 10, 'log'); m.rod((150, 88, F), (118, 30, F + 70), 7, 'palmlog', 6)
    # steps from the short trenches (108) to its floor (132), a gun, a table with the map
    for x0, x1, y in ((-24, -2, 24), (-2, 14, 24), (222, 244, -10), (206, 222, -10)): m.box(x0, y - 34, TR, x1, y + 34, F - (12 if (x0, x1) in ((-24, -2), (222, 244)) else 0), 'wood', 'duck')
    m.box(30, -66, F, 84, -44, F + 38, 'logs', 'duck'); m.model('models/mapmodels/faf/mg42.md2', 56, -54, F + 47, 270); m.box(90, 76, F, 150, 92, F + 36, 'logs', 'duck'); m.model('models/mapmodels/faf/mg42.md2', 116, 76, F + 45, 90); m.table(110, 14, F, 62, 36, 28, 12); m.crate(40, 66, F, 34, 14, 'ammo', 24); m.crate(44, 64, F + 24, 28, -8, 'tnt', 20)
    m.lamp(70, 10, R - 2, 120, (1, .8, .5), 12)


def below():
    """What there is in the dugouts, the tunnels and the cave."""
    L = lambda x, y, z, l=150, c=(1, .78, .48): m.lamp(x, y, z, l, c, 2)
    def frame(x, y, a, z, w=90, h=86):                                                 # posts and a lintel
        H = [q for q in m.holes if all(e[0] * x + e[1] * y + e[2] > 0 for e in edges_of(q[0]))]; at_ = lambda g: g[0] * x + g[1] * y + g[2]; z, h = (min(at_(q[1]) for q in H), max(at_(q[2]) for q in H) - min(at_(q[1]) for q in H)) if H else (z, h + 4)
        with m.frame(x, y, a, z): [m.rod((0, s * (w / 2 - 7), -8), (0, s * (w / 2 - 7), h - 4), 6, 'log', 6) for s in (-1, 1)]; m.rod((0, -w / 2 - 6, h + 2), (0, w / 2 + 6, h + 2), 6.5, 'palmlog', 6)
    for x, y, a, z in ((8, -36, 29, DUG), (70, 156, 117, DUG), (264, 12, -15, DUG), (412, 9, 11, DUG), (508, 23, 6, -12), (552, 28, 6, -3), (-80, 354, 124, -30), (-300, -204, 194, -64)): m.tag = 'frames'; frame(x, y, a, z)
    m.tag = None
    # the big room: pillars, table, radio, bunks
    for x, y in ((190, 66), (188, -14), (50, 58)): m.rod((x, y, DUG - 2), (x, y, DUG + 98), 8, 'palmlog', 8)
    m.beam((40, 78, DUG + 92), (204, 56, DUG + 92), 12, 12, 'log'); m.beam((36, 34, DUG + 92), (214, -12, DUG + 92), 12, 12, 'log')
    m.table(176, 92, DUG, 70, 40, 30, -10); m.box(150, 108, DUG + 30, 190, 120, DUG + 52, 'radio'); m.crate(36, 92, DUG, 32, 20, 'ammo', 26); m.crate(38, 92, DUG + 26, 26, 4, 'tnt', 20); m.chair(200, 78, DUG, 250); L(110, 50, DUG + 98, 190); L(196, 14, DUG + 96, 110)
    m.stairs(120, -54, DUG, TR, '-y', 62, run=10, rise=12, tread='duck', side='logs'); m.light(120, -110, 100, 70, (1, .8, .5))
    # ammunition
    for k in range(3): m.crate(-104 + k * 5, 0, DUG + k * 22, 36, k * 9, ('ammo', 'tnt', 'ammo')[k], 22)
    m.crate(-60, -116, DUG, 38, 14, 'ammo', 24); m.crate(-52, -112, DUG + 24, 30, -6, 'ammo', 22); m.barrel(-138, -40, DUG); L(-78, -56, DUG + 92, 130)
    # hospital
    m.bed(-40, 210, DUG, 90); m.crate(-66, 256, DUG, 30, 12, 'crate2', 26); m.crate(20, 326, DUG, 28, -10, 'ammo', 22); L(4, 262, DUG + 94, 160); m.rod((0, 268, DUG - 2), (0, 268, DUG + 95), 7, 'palmlog', 8)
    m.stairs(68, 286, DUG, TR, '+x', 62, run=15.8, rise=12, tread='duck', side='logs'); m.light(170, 286, 100, 70, (1, .8, .5))
    # tunnels
    for x, y, z in ((330, -6, DUG + 88), (440, 12, DUG + 84), (-116, 402, 56), (-262, -196, 27)): L(x, y, z, 105)
    m.crate(-150, 380, -36, 26, 10, 'crate2')
    # the cave: rocks, a boat of the smugglers turned over; the light comes green through the water
    boulder_at = lambda x, y, z, r, h, s: dome(x, y, z - 6, r, h, 'cave', 8, s)
    for i, (x, y, r, h) in enumerate(((-392, 690, 34, 60), (-296, 728, 40, 44), (-176, 540, 26, 36), (-250, 604, 22, 26), (-372, 610, 20, 30))): boulder_at(x, y, -68, r, h, i)
    canoe(-330, 700, -66, 14, over=True); m.light(-330, 610, 10, 150, (.62, .95, .8)); m.light(-300, 668, 20, 110, (.7, .95, .8)); m.light(-150, 512, 20, 90, (1, .8, .5)); m.crate(-262, 690, -68, 34, 24, 'ammo', 24); m.lamp(-150, 512, 50, 0, drop=6)
    m.light(-330, -210, -20, 90, (.8, .95, .8))


# ---------------------------------------------------------------- the stream
def canoe(x, y, z, a, over=False):
    with m.frame(x, y, a, z):
        q = -1 if over else 1; b = 26 if over else 0
        for s in (-1, 1): m.hull([(u, s * v, b + q * h) for u, v0, h0 in ((-46, 15, 0), (46, 15, 0), (-46, 21, 24), (46, 21, 24)) for v in (v0, v0 - 4) for h in (h0,)], 'log')
        m.box(-46, -14, b - (3 if over else 0), 46, 14, b + (0 if over else 3), 'log'); [m.hull([(s * u, v, b + q * h) for u, v, h in ((46, -21, 24), (46, 21, 24), (46, -13, 0), (46, 13, 0), (82, -3, 28), (82, 3, 28), (70, 0, 10))], 'log') for s in (-1, 1)]


def stream():
    W = -58
    m.box(-790, -1000, -86, -300, 236, W, 'stream'); m.box(-580, 236, -86, -212, 600, W, 'stream')       # wherever the ground is lower
    for (ax, ay), (bx, by) in zip(UP, UP[1:]):
        L = math.hypot(bx - ax, by - ay); d = ((bx - ax) / L, (by - ay) / L); e = 0 if by == 560 else 12; m.hull([(ax + d[0] * u - d[1] * v, ay + d[1] * u + d[0] * v, z) for u in (-12, L + e) for v in (-44, 44) for z in (70, 90)], 'stream')
    # the fall: sheets that run down
    for x0, x1, y, dy, t in ((-378, -282, 578, 8, 'fall'), (-374, -286, 566, 14, 'foam'), (-362, -300, 556, 18, 'foam')):
        b = m.hull([(x, y + v - (dy if z < 0 else 0), z) for x in (x0, x1) for v in (-1.5, 1.5) for z in (W - 4, 92)], t)
        for f in sorted(b.faces, key=lambda f: -poly_area(b.face_polygon(f)))[:2]: f.tex = t; f.set_std_vecs(np.array((0, 0, -1.0)) * .7, 0.0, np.array((1.0, 0, 0)) * 1.7, 0.0)
    m.box(-384, 548, 74, -276, 588, 77, 'wet')
    def beside(t, off): i = int(t); (ax, ay), (bx, by) = P[i], P[i + 1]; L = math.dist((ax, ay), (bx, by)); return ax + (bx - ax) * (t - i) - (by - ay) / L * off, ay + (by - ay) * (t - i) + (bx - ax) / L * off
    P = [q[:2] for q in STREAM]                                                        # rocks at the side of the bed: down the middle one walks, with 50 free
    for i, (x, y, r, h) in enumerate([(-398, 566, 26, 50), (-262, 560, 28, 44), (-420, 452, 30, 40), (-246, 430, 26, 34), (-300, 600, 18, 30)] + [(*beside(t, o), r, h) for t, o, r, h in ((1.4, 54, 26, 34), (2.6, -52, 24, 30), (4.4, 54, 26, 34), (5.6, -56, 28, 38), (6.5, 58, 28, 36), (7.4, -54, 26, 28), (8.4, 56, 30, 34), (9.6, -60, 34, 40))]): dome(x, y, -86, r, h, 'rock', 6, i + 40)
    for i, (x, y, r, h) in enumerate(((-404, 590, 40, 70), (-250, 598, 44, 60), (-470, 588, 46, 50), (-190, 596, 40, 46))): dome(x, y, zg(x, y) - 14, r, h + 12, 'rock', 6, i + 60)       # not down to the foot of the cliff: the cave is under them
    for i, (x, y, r, t) in enumerate(((-528, 348, 52, 170), (-392, 118, 50, 190), (-404, -4, 44, 150), (-484, -318, 48, 170), (-584, -545, 50, 150), (-650, -686, 50, 150), (-500, -860, 50, 140))): stack(x, y, r, t, i)
    # plank bridge
    zb = max(zg(-608, -70), zg(-374, -66)) + 4; a = math.degrees(math.atan2(8, 234))
    with m.frame(-492, -68, a, zb):
        g = random.Random(3)
        for k in range(11):
            if k == 7: continue
            u = -128 + 23.4 * k; m.box(u, -32 - g.uniform(0, 5), -4 + g.uniform(-.8, .8), u + 21.6, 32 + g.uniform(0, 5), 0 + g.uniform(-.8, .8), 'duck')
        for s in (-1, 1): m.rod((-140, s * 24, -7), (140, s * 24, -7), 4.4, 'log', 6); [m.rod((u, s * 34, -90 - zb if abs(u) < 80 else -20), (u, s * 34, 36), 4.8, 'log', 6) for u in (-122, -42, 42, 122)]; m.rod((-124, s * 35, 33), (124, s * 35, 31), 2.6, 'log', 5)
        for a, b in ((-140, -74), (74, 140)): m.clip(a, -40, -60 - zb, b, 40, -4)
    # the trunk that fell across: from the floor of the long house to the foot of the hill, high enough to go under it
    p, q = np.array((-598, -424, 8)), np.array((-246, -324, zg(-246, -324) - 14)); d = (q - p) / np.linalg.norm(q - p); s = np.array((-d[1], d[0], 0)); n = 8
    m.hull([tuple(e + s * math.cos(a_) * r + np.array((0, 0, 1)) * math.sin(a_) * r * .9) for e, r in ((p, 30), (q, 23)) for a_ in np.arange(n) * 2 * math.pi / n + math.pi / n], 'trunk')
    m.rod(tuple(q - d * 60), tuple(q - d * 20 + s * 60 + np.array((0, 0, 50))), 8, 'trunk', 5, r2=4); dome(-300, -270, zg(-300, -270) - 8, 46, 74, 'bush2', 8, 91); canoe(-592, 336, zg(-592, 336) + 3, 80)
    for x, y in ((-372, 420), (-590, -20), (-386, 0), (-470, -250), (-330, -330), (-440, -500)): ferns(x, y, 60, 2, int(x - y), 74)


# ---------------------------------------------------------------- the village
def hut(x, y, a, w, d, F, doors, stairs=(), roof=84, torn=False, z=None):
    """A hut of bamboo on stilts. doors: (side, middle, width, low, high) of its openings; stairs: (x, y, way) of the foot."""
    z = low(x, y, 60) if z is None else z; m.tag = 'hut%d' % (y // 100)
    with m.frame(x, y, a, z):
        for px in np.linspace(-w / 2 + 8, w / 2 - 8, 3 if w > 170 else 2):
            for py in (-d / 2 + 8, d / 2 - 8): m.rod((px, py, -24), (px, py, F - 8), 6, 'log', 6)
        for s in (-1, 1): m.rod((-w / 2 - 14, s * (d / 2 - 8), F - 13), (w / 2 + 14, s * (d / 2 - 8), F - 13), 5.4, 'log', 6)
        m.box(-w / 2 - 6, -d / 2 - 6, F - 8, w / 2 + 6, d / 2 + 6, F, 'log', 'bamfloor', 'bamw')
        S = {}
        for s, c, wd, lo, hi in doors: S.setdefault(s, []).append(('open', c, wd, F + lo, hi - lo))
        m.house(-w / 2, -d / 2, w / 2, d / 2, F, F + 94, S, tops={'e': [(0, F + 94), (d * .3, F + 90), (d * .42, F + 40), (d * .8, F + 30), (d, F + 88)]} if torn else {}, t=5, out='bamw', inn='bamin', detail=True, jamb='bamw')
        for px in (-w / 2 - 1, w / 2 + 1):
            for py in (-d / 2 - 1, d / 2 + 1): m.rod((px, py, F - 4), (px, py, F + 98), 4.4, 'stalk', 6)
        m.roof(-w / 2, -d / 2, w / 2, d / 2, F + 94, roof, 'x', 30, 9, holes=[(1, w * .55, w * .85, .25, .8)] if torn else [], tex='thatch', gable='bamw', gt=5, rafters=0, inner='thatchin')
        for px, py, way in stairs: m.stairs(px, py, 0 if F > 40 else -4, F, way, 56, run=13, rise=12, tread='bamfloor', side='log', solid=False)
    m.tag = None; return z


def village():
    F = 82
    # two huts joined by a walkway
    z1 = hut(-790, 205, 0, 190, 150, F, [('s', 0, 60, 0, 78), ('w', 10, 50, 34, 70), ('n', 40, 60, 0, 78), ('e', -20, 50, 34, 70)], [(40, 75 + 6 + 7 * 13, '-y')], z=4); hut(-815, -75, 0, 170, 160, F, [('n', 25, 60, 0, 78), ('e', 20, 60, 0, 78), ('w', -20, 50, 34, 70), ('s', 0, 54, 34, 70)], [(85 + 6 + 7 * 13, 20, '-x')], torn=True, z=4)
    m.tag = 'walkway'
    with m.frame(-790, 68, 0, 4):
        g = random.Random(8)
        for k in range(9):
            if k != 4: m.box(-28 - g.uniform(0, 4), -61 + k * 13.7, F - 4, 28 + g.uniform(0, 4), -61 + k * 13.7 + 12, F, 'bamfloor')
        for s in (-1, 1): m.rod((s * 24, -62, F - 9), (s * 24, 62, F - 9), 5, 'log', 6); m.rod((s * 31, -58, F + 34), (s * 31, 58, F + 32), 2.6, 'log', 5); [m.rod((s * 30, v, -20 if abs(v) < 40 else F - 12), (s * 31, v, F + 36), 4, 'log', 6) for v in (-56, 0, 56)]
    m.tag = None
    # a small one that fell on its knees, and the long house, low and open
    hut(-905, -248, 12, 150, 126, 30, [('e', 0, 60, 0, 76), ('s', 20, 50, 30, 70), ('n', -10, 60, 0, 76)], [(75 + 6 + 26, 0, '-x'), (-10, 65 + 6 + 26, '-y')], roof=70)
    with m.frame(-744, -420, -8, 4):
        w, d, F2 = 300, 170, 12; m.box(-w / 2, -d / 2, -14, w / 2, d / 2, F2, 'log', 'bamfloor')
        for px in np.linspace(-w / 2 + 8, w / 2 - 8, 4):
            for py in (-d / 2 + 8, d / 2 - 8): m.rod((px, py, F2), (px, py, F2 + 104), 7, 'palmlog', 7)
        m.wall((-w / 2, d / 2 - 4), (-w / 2, -d / 2 + 4), F2, F2 + 92, 5, 'bamw', 'bamin', [m.op(80, 64, F2, 78)], detail=True, jamb='bamw'); m.wall((w / 2 - 110, d / 2), (-w / 2 + 10, d / 2), F2, F2 + 46, 5, 'bamw', 'bamin', [m.op(100, 60, F2, 60)], detail=True, jamb='bamw')
        m.roof(-w / 2, -d / 2, w / 2, d / 2, F2 + 104, 96, 'x', 34, 9, holes=[(0, 180, 250, .3, .85)], tex='thatch', gable='bamw', gt=5, rafters=0, inner='thatchin', gops=([m.op(85, 40, F2 + 118, 36)], [m.op(85, 40, F2 + 118, 36)]))
        m.table(-60, 10, F2, 90, 40, 22, 4, 'planks'); m.box(-30, 40, F2, 60, 70, F2 + 2, 'mat'); m.box(-120, -60, F2, -60, -10, F2 + 2, 'mat'); m.barrel(110, 50, F2, 12, 30, 'bamw'); m.barrel(84, 62, F2, 11, 26, 'bamw'); m.lamp(0, 0, F2 + 150, 130, (1, .8, .5), 40)
    # inside the two huts
    with m.frame(-790, 205, 0, 4 + F): m.box(-80, -60, 0, -30, 20, 2, 'mat'); m.crate(-70, 56, 0, 30, 10, 'crate2', 26); m.barrel(76, -56, 0, 12, 28, 'bamw'); m.lamp(-20, 0, 120, 110, (1, .8, .5), 26); m.box(60, 20, 0, 84, 66, 24, 'bamw', 'mat')
    with m.frame(-815, -75, 0, 4 + F): m.box(-70, -20, 0, -30, 50, 2, 'mat'); m.table(-52, 50, 0, 50, 30, 22, 0, 'planks'); m.crate(56, -56, 0, 32, 14, 'ammo', 22); m.lamp(-10, 0, 120, 100, (1, .8, .5), 26); bags(-30, -68, 34, -68, 0, 26, 20, seed=5)
    # under them: rice, pots, a pen; the fire of the yard
    for x, y, s in ((-860, 160, 34), (-760, -110, 32), (-866, -120, 34)): m.crate(x, y, 4, s, s * 3, 'crate2', 28)
    for x, y, r, h in ((-738, 236, 13, 32), (-712, 222, 11, 26), (-846, -40, 13, 34), (-650, -210, 14, 34), (-676, -196, 11, 26), (-930, -200, 13, 32)): m.barrel(x, y, zg(x, y) - 2, r, h, 'bamw')
    z = zg(-700, 40); m.prism(ngon(-700, 40, 26, 7), z - 4, z + 5, 'old', 'black'); m.model('models/mapmodels/faf/fire.md2', -700, 40, z + 7); m.light(-700, 40, z + 30, 130, (1, .55, .22)); [m.rod((-700 + a * 22, 40 + b * 22, z), (-700, 40, z + 62), 2.4, 'log', 5) for a, b in ((1, 0), (-.5, .87), (-.5, -.87))]
    for i, (a, b, c, d) in enumerate(((-950, 60, -950, -160), (-900, 330, -806, 340), (-640, 120, -640, -10), (-640, -140, -640, -230), (-860, -520, -780, -560), (-965, -420, -900, -500))): bfence(a, b, c, d, i)
    bags(-690, -110, -690, -190, 2, 42, seed=80); bags(-640, 280, -700, 300, zg(-670, 290) - 5, 40, seed=81); cart_(-670, -250, 40)
    # a rack where fish dry
    with m.frame(-935, 20, 90, zg(-935, 20)): [m.rod((u, 0, -6), (u, 0, 70), 3, 'log', 5) for u in (-60, 0, 60)]; [m.rod((-66, 0, q), (66, 0, q), 2.2, 'stalk', 5) for q in (40, 66)]; [m.box(-52 + k * 22, -1, 38, -40 + k * 22, 1, 62, 'mat') for k in range(5) if k != 2]


def cart_(x, y, a):
    with m.frame(x, y, a, zg(x, y)): m.box(-46, -24, 26, 46, 24, 30, 'planks'); [m.box(-46, s * 24 - 2, 30, 46, s * 24 + 2, 46, 'planks') for s in (-1, 1)]; [m.rod((-6, s * 28 - 2, 25), (-6, s * 28 + 2, 25), 25, 'wood', 9) for s in (-1, 1)]; [m.beam((46, s * 14, 28), (104, s * 14, 5), 5, 5, 'wood') for s in (-1, 1)]; m.box(-40, -20, 30, 4, 20, 52, 'sack')


def bfence(a, b, c, d, seed=0, h=62):
    """Mats of bamboo between poles; one leans, one is gone."""
    g = random.Random(seed + 70); L = math.hypot(c - a, d - b); n = max(2, round(L / 62)); P = lambda t: (a + (c - a) * t, b + (d - b) * t); an = math.degrees(math.atan2(d - b, c - a)); gone = g.randrange(n)
    for k in range(n + 1): x, y = P(k / n); m.rod((x, y, zg(x, y) - 8), (x, y, zg(x, y) + h * g.uniform(1.0, 1.3)), 4.5, 'stalk', 6)
    for k in range(n):
        if k == gone: continue
        (x0, y0), (x1, y1) = P(k / n), P((k + 1) / n)
        with m.frame(x0, y0, an): u = L / n; t = g.uniform(-3, 3); m.hull([(q, v, z) for q, z0 in ((2, zg(x0, y0)), (u - 2, zg(x1, y1))) for v in (-1.5, 1.5) for z in (z0 + 2, z0 + h + (t if q > 2 else -t))], 'bamw')


# ---------------------------------------------------------------- the temple
def temple():
    Z = 20; o = dict(t=26, out='block', inn='blockin', jamb='old', detail=True)
    with m.frame(560, 750, -9, Z):
        # two steps all round, broken
        for q, z0, z1, t in ((0, -30, 14, 'old'), (26, 14, 28, 'old')): m.hull([(x, y, z) for z in (z0, z1) for x, y in ((-262 + q, -190 + q), (-240 + q, -212 + q), (240 - q, -212 + q), (262 - q, -190 + q), (262 - q, 170 - q), (232 - q, 212 - q), (-240 + q, 212 - q), (-262 + q, 190 - q))], t, 'flagst')
        F, H, T = 28, 160, 176
        # walls of the lower floor; the corner of the north east fell
        m.side((-190, -130), (190, -130), F, H, [('arch', 0, 92, F, 112), ('arch', -120, 40, F + 34, 66), ('arch', 120, 40, F + 34, 66)], **o)
        m.side((190, -130), (190, 130), F, H, [('arch', -50, 72, F, 104)], top=[(0, H), (150, H), (160, H - 40), (206, H - 58), (214, F + 24), (260, F + 10)], **o)
        m.side((190, 130), (-190, 130), F, H, [('arch', -126, 72, F, 104)], top=[(0, F + 10), (52, F + 26), (60, H - 66), (96, H - 40), (104, H), (380, H)], **o)
        m.side((-190, 130), (-190, -130), F, H, [('hole', 30, 100, F, 110, dict(seed=4)), ('arch', -70, 40, F + 34, 66)], **o)
        # inside: the cell of the idol, two rows of pillars
        m.part((-70, 104), (-70, -10), F, H, [('arch', 40, 66, F, 98)], t=18, tex='blockin', jamb='old'); m.part((-70, -10), (60, -10), F, H, [('arch', -8, 70, F, 104)], t=18, tex='relief', tex2='blockin', jamb='old')
        for x, y in ((-130, -70), (-44, -74), (44, -74), (130, -70), (120, 30), (-130, 10)): m.prism(ngon(x, y, 15, 8), F, H, 'old'); m.box(x - 20, y - 20, F, x + 20, y + 20, F + 10, 'old'); m.box(x - 20, y - 20, H - 12, x + 20, y + 20, H, 'old')
        # the floor above, with the hole over the altar and the corner open
        m.slab(-190, -130, 190, 130, T, 16, [(-20, 20, 70, 100), (112, 52, 190, 130)], 'flagst', 'blockin', 'old', detail=True); m.hull([(x, y, z) for x, y in ((112, 130), (112, 96), (150, 130)) for z in (T - 16, T)], 'old', 'flagst'); m.hull([(x, y, z) for x, y in ((190, 52), (150, 52), (190, 88)) for z in (T - 16, T)], 'old', 'flagst')
        # the heap of the fallen corner: the third way up
        m.hull([(x, y, z) for x, y, z in ((262, 210, 10), (150, 226, 10), (278, 120, 10), (100, 140, F), (196, 40, F), (128, 66, T - 6), (150, 60, T - 6), (118, 90, T - 6), (150, 96, T - 18), (180, 96, T - 40), (150, 124, T - 40))], 'rubble'); m.debris(214, 176, 70, 16, 20, (6, 16), ('old', 'block'), seed=9)
        for x, y, z, a, s in ((210, 150, 44, 20, 22), (160, 186, 40, 60, 20), (232, 100, 30, 35, 20), (176, 126, 92, 15, 18)):
            with m.frame(x, y, a, z): m.box(-s, -s * .6, -12, s, s * .6, s * .5, 'block')
        # stairs outside: to the west, and to the front with its side walls
        m.stairs(-216, -118, F, T, '+y', 62, run=15.5, rise=12.3, tread='flagst', side='block'); m.box(-248, 68, F - 14, -186, 132, T, 'block', 'flagst'); [m.box(-256, -70 + k * 46, F, -248, -40 + k * 46, F + 40 + k * 36, 'old') for k in range(4)]
        # the shrine above: four arches under a stepped roof
        S = dict(t=14, out='block', inn='blockin', jamb='old', detail=True); m.house(-74, -74, 44, 10, T, T + 104, {'s': [('arch', -15, 62, T, 88)], 'n': [('arch', -15, 62, T, 88)], 'w': [('arch', -32, 54, T, 84)], 'e': [('hole', -30, 62, T, 90, dict(seed=8))]}, **S)
        for k, (q, z) in enumerate(((0, 104), (20, 126), (40, 150))): m.hull([(x, y, T + z + h) for x0, x1, y0, y1, h in ((-84 + q, 54 - q, -84 + q, 20 - q, 0), (-78 + q, 48 - q, -78 + q, 14 - q, 22 if k < 2 else 38)) for x in (x0, x1) for y in (y0, y1)], 'old' if k % 2 else 'block')
        # broken parapets
        for a, b, sd in (((-190, -130), (-60, -130), 1), ((40, -130), (190, -130), 2), ((190, -130), (190, 20), 3), ((80, 130), (-60, 130), 4), ((-190, 40), (-190, -120), 5)): L = math.dist(a, b); m.wall(a, b, T, T + 40, 16, 'block', 'block', top=[(u, T + z) for u, z in jag(L, 16, 44, 60, sd)], detail=True, cap='old')
        # altar and idol, under the light of the hole
        m.bevel(-26, 40, F, 76, 96, F + 22, 'old', 4); m.bevel(0, 56, F + 22, 50, 92, F + 46, 'relief', 3); dome(25, 74, F + 46, 17, 34, 'old', 8, 3); m.prism(ngon(25, 74, 11, 8), F + 78, F + 98, 'old')
        m.light(25, 60, F + 126, 120, (.8, 1, .75)); m.light(-120, -90, F + 60, 70, (1, .75, .45)); m.light(120, -20, F + 100, 90, (.85, 1, .8)); m.light(-120, 90, F + 70, 80, (1, .75, .45)); m.light(-15, -30, T + 80, 60, (.9, 1, .8)); m.model('models/mapmodels/faf/fire.md2', -150, -98, F + 29); m.prism(ngon(-150, -98, 9, 6), F, F + 27, 'old')
        # ivy and roots over it
        for x, y, z, w, h, a, t in ((-150, -134, H - 76, 90, 92, 0, 'ivy'), (-40, -134, H - 40, 70, 60, 0, 'ivy'), (80, -134, H - 80, 100, 66, 0, 'fern'), (194, -20, H - 70, 100, 88, 90, 'ivy'), (-60, 134, H - 74, 130, 86, 0, 'reed'), (-120, 134, H - 40, 80, 60, 0, 'ivy'), (-15, -88, T + 56, 90, 70, 0, 'ivy')): leaf(x, y, z, w, h, a, t)
        for P in (((-60, 150, T + 40), (-80, 146, 90), (-120, 190, 10)), ((-60, 150, T + 40), (-30, 148, 80), (-20, 214, 8)), ((-60, 150, T + 40), (-120, 142, 120), (-196, 150, 60), (-236, 200, 10))): [m.rod(p, q, r, 'root', 6, r2=r * .8) for p, q, r in zip(P, P[1:], (13, 11, 9))]
        # columns that fell; the gate and what is left of its wall
        for x, y, a in ((-110, -262, 24), (150, -250, -50), (300, -60, 80)): z = zg(*m.P(x, y)[:2]) - Z; c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); m.rod((x - c * 50, y - s * 50, z + 13), (x + c * 50, y + s * 50, z + 14), 15, 'old', 8)
        for x in (-62, 62): z = zg(*m.P(x, -330)[:2]) - Z; m.box(x - 18, -348, z - 12, x + 18, -312, z + 118, 'block'); m.bevel(x - 24, -354, z + 118, x + 24, -306, z + 132, 'old', 5)
        z = zg(*m.P(0, -330)[:2]) - Z; m.hull([(x, y, z + h) for y in (-346, -314) for x, h in ((-86, 132), (86, 132), (-96, 150), (96, 150), (-60, 158), (60, 158))], 'relief', 'old')
        for a, b, sd in (((-300, -320), (-84, -330), 6), ((84, -330), (250, -320), 7), ((-320, 60), (-320, -200), 8), ((330, 40), (330, 230), 9)): m0 = zg(*m.P(*[(p + q) / 2 for p, q in zip(a, b)])[:2]) - Z; L = math.dist(a, b); m.wall(a, b, m0 - 24, m0 + 70, 18, 'block', 'block', top=[(u, m0 + z_) for u, z_ in jag(L, 14, 82, 74, sd)], detail=True, cap='old')
    giant(478, 928, 21, 360, 26); giant(842, 700, 22, 330)


# ---------------------------------------------------------------- the plane
def ring(u0, u1, ry, rz, zc, skip=(), y0=0, tex='skin', t=4, ry1=None, rz1=None, zc1=None, y1=0):
    """A piece of fuselage: eight plates between two rings; skip: the plates that are gone (0 = right, 2 = roof, 4 = left, 6 = belly)."""
    ry1, rz1, zc1 = ry1 or ry, rz1 or rz, zc if zc1 is None else zc1; A = [math.radians(45 * k + 22.5) for k in range(9)]
    for k in range(8):
        if (k + 1) % 8 in skip: continue
        P = lambda a, u, y_, z_, a0, b0, q: (u, y_ + (a0 - q) * math.cos(a) / math.cos(math.radians(22.5)), z_ + (b0 - q) * math.sin(a) / math.cos(math.radians(22.5)))
        n = m.hull([P(a, u, y_, z_, a0, b0, q) for a in (A[k], A[k + 1]) for u, y_, z_, a0, b0 in ((u0, y0, zc, ry, rz), (u1, y1, zc1, ry1, rz1)) for q in (0, t)], tex)
        mid = np.array(m.P((u0 + u1) / 2, (y0 + y1) / 2, (zc + zc1) / 2), float)
        for f in n.faces:
            c = n.face_polygon(f).mean(0); ax = np.array((math.cos(math.radians(m.a)), math.sin(math.radians(m.a)), 0)); r = c - mid; r = r - ax * (r @ ax)
            if f.n @ r < -.2 * np.linalg.norm(r): f.tex = 'skinin'


def plane():
    z = 2
    with m.frame(560, -560, 152, z):                                                  # its nose looks to the west north west
        ZC, RY, RZ = 50, 58, 54
        # the front half: plates between frames, doors gone on both sides
        for i, (a, b, sk) in enumerate(((30, 110, (4, 5)), (110, 200, ()), (200, 280, (0, 7)))): ring(a, b, RY, RZ, ZC, sk, tex='star' if i == 1 else 'skin')
        for s in (-1, 1): m.picture((155, s * (RY + .5), 0 if s < 0 else 180), 0, ZC - 21, 80, 42, 'star', 1.5)
        ring(280, 350, RY, RZ, ZC, (2, 6), ry1=40, rz1=36, zc1=44); m.box(36, -40, 1, 330, 40, 5, 'skinin'); m.hull([(280, y, h) for y in (-36, 36) for h in (0, 6)] + [(352, y, h) for y in (-24, 24) for h in (8, 14)], 'skinin')
        for u in (34, 110, 200, 278):
            for s in (-1, 1): m.beam((u, s * 54, 24), (u, s * 54, 76), 4, 4, 'gunmetal'); m.beam((u, s * 52, 76), (u, s * 24, 100), 4, 4, 'gunmetal')
        m.box(300, -30, 14, 312, -8, 52, 'gunmetal'); m.box(300, 8, 14, 312, 30, 40, 'gunmetal'); m.box(326, -30, 14, 334, 30, 44, 'gunmetal'); m.crate(120, 38, 5, 24, 12, 'ammo', 22); m.crate(180, -38, 5, 26, 10, 'crate2', 26); m.light(130, 0, 80, 110, (.85, 1, .85)); m.light(300, 0, 84, 70, (.85, 1, .85))
        # the tail, thrown aside, on the edge of its own furrow
        with m.frame(-96, 16, -24, 4):
            for a, b, sk, r0, r1 in ((-40, 30, (3,), 1, .97), (-110, -40, (0, 7), .97, .82), (-190, -110, (), .82, .5)): ring(b, a, RY * r1 if False else RY * r0, RZ * r0, ZC + (1 - r0) * 40, sk, ry1=RY * r1, rz1=RZ * r1, zc1=ZC + (1 - r1) * 40, tex='navy' if a == -110 else 'skin')
            m.box(-108, -34, 2, 26, 34, 6, 'skinin'); m.hull([(u, y, h) for y in (-3, 3) for u, h in ((-190, 84), (-120, 98), (-222, 190), (-186, 196))], 'skin'); m.hull([(u, s * y, h) for s in (-1, 1) for y, u0, u1 in ((20, -196, -130), (96, -190, -154)) for u in (u0, u1) for h in (72, 78)], 'skin'); m.light(-30, 0, 70, 90, (.85, 1, .85))
        # one wing is a ramp to its back; the other lies broken over a rock, with the engine
        m.hull([(u, y, h) for y, a, b, h0, h1 in ((52, 110, 232, 92, 104), (300, 140, 214, -6, 4)) for u in (a, b) for h in (h0, h1)], 'skin'); m.hull([(u, y, h) for y, h in ((190, 47), (244, 21), (190, 53), (244, 27)) for u in (118, 226)], 'star')
        m.hull([(u, y, h) for y, a, b, h0, h1 in ((-56, 120, 226, 60, 72), (-190, 132, 214, 70, 80)) for u in (a, b) for h in (h0, h1)], 'skin'); m.hull([(u, y, h) for y, a, b, h0, h1 in ((-214, 146, 220, 30, 40), (-330, 168, 214, -6, 2)) for u in (a, b) for h in (h0, h1)], 'skin')
        m.rod((196, -142, 58), (270, -146, 50), 30, 'gunmetal', 10, r2=27); m.rod((270, -146, 50), (284, -147, 48), 10, 'steel', 8); [m.hull([(276 + d, -146 + math.cos(a) * r - math.sin(a) * w, 49 + math.sin(a) * r + math.cos(a) * w) for d in (0, 4) for r, w in ((6, -5), (6, 5), (66, -7), (66, 7))], 'steel') for a in (.5, 2.6, 4.7)]
        m.rod((60, 190, 22), (130, 206, 26), 28, 'gunmetal', 10, r2=26); m.rod((130, 206, 26), (146, 210, 27), 9, 'steel', 8); [m.hull([(138 + d, 208 + math.cos(a) * r - math.sin(a) * w, 27 + math.sin(a) * r + math.cos(a) * w) for d in (0, 4) for r, w in ((6, -5), (6, 5), (58, -7), (58, 7))], 'steel') for a in (.2, 2.2)]
    for i, (x, y, r, h) in enumerate(((430, -640, 44, 58), (720, -600, 40, 50), (596, -782, 46, 56))): boulder(x, y, r, h, i + 20)
    for x, y, a, l in ((760, -640, 20, 130), (700, -420, 170, 120), (420, -480, 60, 110)): c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); m.rod((x, y, zg(x, y) + 9), (x + c * l, y + s * l, zg(x + c * l, y + s * l) + 10), 13, 'trunk', 7, r2=9)
    for x, y, s in ((780, -560, 3), (690, -470, 4), (470, -720, 5), (820, -650, 6)): stump(x, y, 60 + s * 5, 18, s)
    m.model('models/mapmodels/faf/fire.md2', 494, -466, zg(494, -466) + 3); m.light(494, -466, 30, 120, (1, .55, .22)); m.crate(630, -470, zg(630, -470) - 3, 34, 20, 'crate2', 30); m.crate(660, -480, zg(660, -480) - 3, 30, 50, 'ammo', 22)


# ---------------------------------------------------------------- the camp of the gun, the terrace, the swamp
def camp():
    x, y = 830, -40; z = zg(x, y)
    with m.frame(x, y, 168, z):                                                         # a gun against boats, in its ring of bags
        m.prism(ngon(0, 0, 46, 10), -8, 5, 'planks'); m.prism(ngon(0, 0, 20, 8), 5, 26, 'gunmetal'); [m.hull([(u, s * v, h) for v in (13, 19) for u, h in ((-26, 24), (18, 24), (10, 62), (-16, 62))], 'steel') for s in (-1, 1)]; m.rod((-30, 0, 50), (128, 0, 74), 8, 'gunmetal', 8, r2=5); m.rod((-44, 0, 48), (0, 0, 55), 12, 'steel', 8); m.hull([(u, v, h) for v in (-40, 40) for u, h in ((14, 30), (18, 30), (8, 88), (4, 88))], 'steel')
        for k in range(8):
            if k in (4, 7): continue
            a, b = 6.283 * k / 8 + .1, 6.283 * (k + 1) / 8 - .02; bags(92 * math.cos(a), 92 * math.sin(a), 92 * math.cos(b), 92 * math.sin(b), -5, 44, seed=90 + k)
        m.crate(-60, 40, 0, 32, 20, 'ammo', 24); m.crate(-62, 42, 24, 28, 4, 'ammo', 20)
    for x, y, a in ((880, 170, 100), (700, 130, 14)):                                    # tents of canvas over poles
        z = zg(x, y)
        with m.frame(x, y, a, z):
            for s in (-1, 1): m.hull([(u, s * v, h) for u in (-66, 66) for v, h in ((74, 22), (71, 20), (3, 102), (0, 100))], 'tent')
            for u in (-62, 62): m.rod((u, 0, -6), (u, 0, 104), 3, 'log', 5); [m.rod((u, s * 72, -6), (u, s * 72, 26), 2.6, 'log', 5) for s in (-1, 1)]
            m.bed(-34, 34, 0, 90); m.crate(30, 36, 0, 32, 10, 'crate2', 28); m.table(20, -34, 0, 56, 28, 28, 4); m.lamp(0, 0, 98, 100, (1, .8, .5), 8)
    bags(700, -70, 720, 0, zg(710, -30) - 4, 42, seed=101); bags(850, -196, 922, -208, zg(886, -202) - 4, 42, seed=102); bags(640, 60, 650, 0, zg(645, 30) - 4, 40, seed=103)
    for x, y, s, t in ((760, 90, 40, 'crate'), (800, 100, 34, 'crate2'), (742, 128, 30, 'ammo'), (930, 40, 40, 'crate'), (926, -130, 36, 'crate2')): m.crate(x, y, zg(x, y) - 3, s, s * 7 % 40, t)
    for x, y in ((900, -150), (878, -160), (950, 80)): m.barrel(x, y, zg(x, y) - 2)
    # a lookout on four palms, low: a ladder of bamboo goes up to it
    x, y = 905, 330; z = low(x, y, 40); m.rod((x, y, z), (x, y, z + 2), 2, 'log', 5)
    with m.frame(x, y, 10, z):
        [m.rod((a * 46, b * 46, -14), (a * 40, b * 40, 98), 7, 'palmtrunk', 6) for a in (-1, 1) for b in (-1, 1)]; m.box(-52, -52, 86, 52, 52, 94, 'log', 'bamfloor'); m.stairs(-52 - 13 * 8, 0, -4, 94, '+x', 52, run=13, rise=12.2, tread='bamfloor', side='log', solid=False)
        [m.box(*q, 94, *r, 124, 'bamw') for q, r in (((-52, -52), (52, -48)), ((-52, 48), (52, 52)), ((48, -48), (52, 48)))]; [m.rod((a * 50, b * 50, 94), (a * 50, b * 50, 176), 3.6, 'stalk', 5) for a in (-1, 1) for b in (-1, 1)]; m.hull([(a * 74, b * 74, 172) for a in (-1, 1) for b in (-1, 1)] + [(a * 8, b * 8, 216) for a in (-1, 1) for b in (-1, 1)], 'thatch')


def terrace():
    # a post of bags over the pool, planks over the brook, the stone with writing
    bags(-470, 640, -540, 622, zg(-505, 630) - 5, 40, seed=110); bags(-172, 652, -124, 616, zg(-148, 634) - 5, 40, seed=111)
    for k in range(8): m.box(-446 + k * 15, 762, 104, -433 + k * 15, 818, 108, 'duck')
    for y in (772, 808): m.rod((-456, y, 99), (-316, y, 99), 6, 'log', 6)
    x, y = -600, 880; z = low(x, y, 40)
    with m.frame(x, y, 28, z): m.bevel(-52, -40, -10, 52, 40, 14, 'old', 4); m.bevel(-34, -22, 14, 34, 22, 100, 'relief', 6); m.hull([(a * 46, b * 32, 100) for a in (-1, 1) for b in (-1, 1)] + [(a * 20, b * 10, 124) for a in (-1, 1) for b in (-1, 1)], 'old')
    m.crate(-560, 660, zg(-560, 660) - 3, 34, 20, 'ammo', 24); m.crate(-160, 680, zg(-160, 680) - 3, 38, 12); m.crate(-128, 700, zg(-128, 700) - 3, 30, 40, 'crate2')
    # a pit for a mortar on the way to the temple
    x, y = 60, 690; z = zg(x, y); bags(x - 70, y - 20, x - 30, y - 70, z - 5, 40, seed=112); bags(x + 10, y - 76, x + 66, y - 40, z - 5, 40, seed=113); m.prism(ngon(x, y, 20, 8), z - 4, z + 4, 'gunmetal'); m.rod((x, y + 8, z + 3), (x, y - 22, z + 58), 6, 'gunmetal', 8); m.crate(x + 44, y + 14, z - 2, 30, 24, 'ammo', 22)
    for i, (x, y, r, h) in enumerate(((-700, 610, 52, 80), (-930, 640, 60, 90), (-60, 850, 56, 84), (-250, 900, 50, 70), (240, 640, 54, 84), (170, 440, 46, 66), (-560, 520, 60, 70))): boulder(x, y, r, h, i + 70)


def swamp():
    m.tag = 'swamp'
    m.prism(ngon(0, -740, 330, 14), -60, -20, 'swampw')
    # the hollow tree: one goes in between its roots
    z = 0; g = random.Random(9); n = 9; gap = (0, 3, 6)
    for k in range(n):
        if k in gap: continue
        a = math.radians(k * 40 + 70); b = a + math.radians(40); A = [(math.cos(t) * q, -740 + math.sin(t) * q) for t in (a - .02, b + .02) for q in (78, 108)]; far_ = g.uniform(140, 176); t = (a + b) / 2
        m.hull([(x, y, z + h) for x, y in A for h in (-20, 150)], 'trunk'); m.hull([(math.cos(t + s * .10) * 92, -740 + math.sin(t + s * .10) * 92, h) for s in (-1, 1) for h in (-20, 120)] + [(math.cos(t + s * .05) * far_, -740 + math.sin(t + s * .05) * far_, h) for s in (-1, 1) for h in (-46, -8)] + [(math.cos(t) * far_ * .8, -740 + math.sin(t) * far_ * .8, 38)], 'root')
    m.hull([(x, y - 740, h) for r, h in ((106, 128), (92, 196), (62, 330)) for x, y in ngon(0, 0, r, 9)], 'trunk'); [m.hull([(math.cos(math.radians(k * 40 + 70 + q * 40)) * r, -740 + math.sin(math.radians(k * 40 + 70 + q * 40)) * r, h) for q in (-.05, .25) for r, h in ((78, 90), (108, 84), (78, 130), (108, 130))], 'trunk') for k in gap]
    for k in range(3): a = k * 2.094 + .5; p = (190 * math.cos(a), -740 + 190 * math.sin(a), 250 + 30 * k); m.rod((0, -740, 230), (p[0], p[1], p[2] + 10), 15, 'trunk', 5, r2=8); dome(*p, 118, 76, ('canopy', 'canopy2')[k % 2], 8, k + 300); vine(p[0], p[1] + 40, p[2] + 4, g.uniform(90, 170), 90 * (k % 2))
    dome(0, -740, 326, 150, 96, 'canopy', 8, 311); m.box(-88, -828, 346, 88, -652, 354, 'nodraw'); m.light(0, -740, 90, 100, (.8, 1, .7)); m.crate(48, -712, 4, 28, 20, 'ammo', 22)
    # boards over the water
    for (ax, ay), (bx, by) in (((-338, -694), (-104, -792)), ((104, -792), (338, -690)), ((-104, -812), (-78, -964)), ((2, -626), (58, -420))):
        L = math.hypot(bx - ax, by - ay); n = int(L // 30); q = max(0, zg(bx, by)); p = max(0, zg(ax, ay))
        with m.frame(ax, ay, math.degrees(math.atan2(by - ay, bx - ax))):
            for k in range(n):
                if g.random() > .07: h = p + (q - p) * k / n + 5; m.box(k * 30, -27 - g.uniform(0, 6), h - 4, k * 30 + 27.5, 27 + g.uniform(0, 6), h + g.uniform(-1, 1), 'duck')
            for s in (-1, 1): [m.rod((u, s * 30, -60), (u, s * 30, p + (q - p) * u / L + 18), 4.6, 'log', 6) for u in np.arange(14, L, 90)]
    m.tag = 'mangrove'
    for i, (x, y) in enumerate(((-190, -830), (200, -880))): roots(x, y, i)
    m.tag = None


def roots(x, y, seed):
    """A mangrove: a trunk that stands on its roots over the water."""
    g = random.Random(seed + 900); z = low(x, y, 30); m.rod((x, y, z + 58), (x + g.uniform(-20, 20), y + g.uniform(-20, 20), z + 220), 12, 'trunk', 6, r2=8)
    for k in range(4): a = k * 1.571 + .5 + g.uniform(-.2, .2); r = g.uniform(38, 56); m.rod((x, y, z + 82), (x + r * math.cos(a), y + r * math.sin(a), z - 8), 6.5, 'root', 4, r2=4)
    dome(x, y, z + 190, 84, 62, 'canopy', 8, seed + 77); dome(x + 50, y - 40, z + 170, 60, 44, 'canopy2', 8, seed + 78); m.prism([(x + a, y + b) for a, b in ngon(0, 0, 40, 6)], z - 4, z + 70, 'clip', surf=(PLAYERCLIP, NODRAW, 0))


# ---------------------------------------------------------------- what closes it, and the plants
EDGE = [(-985, -985), (-700, -952), (-420, -985), (-130, -950), (170, -985), (460, -952), (730, -985), (940, -940), (985, -700), (950, -430), (985, -150), (952, 130), (985, 400), (952, 660), (985, 850), (900, 950), (620, 985), (340, 952), (60, 985), (-220, 955), (-470, 985), (-720, 950), (-940, 960), (-985, 720), (-955, 460), (-985, 200), (-952, -80), (-985, -360), (-955, -650)]


def edges():
    g = random.Random(3)
    for k, (a, b) in enumerate(zip(EDGE, EDGE[1:] + EDGE[:1])):
        L = math.dist(a, b); an = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])); z = min(zg(*a), zg(*b)) - 60
        side = 'edge' + 'nesw'[int(np.argmax((a[1] + b[1], a[0] + b[0], -a[1] - b[1], -a[0] - b[0])))]
        with m.loose(side), m.frame(a[0], a[1], an):
            m.box(-8, -26, z, L + 8, 0, 250 + (k * 37) % 40, 'jungle' if k % 3 else 'jungle4'); base = max(zg(*a), zg(*b))
            t = 250 + (k * 37) % 40
        for u, w, h, q in ((.5, L * .96, 130, 8),):
          with m.loose('tops'): x, y = a[0] + (b[0] - a[0]) * u - math.sin(math.radians(an)) * q, a[1] + (b[1] - a[1]) * u + math.cos(math.radians(an)) * q; leaf(x, y, t - 40, w, h, an, ('top0', 'top1', 'top2')[(k + int(u * 4)) % 3])
        for u in (.24, .74) if k % 3 == 1 else (.5,):                                                            # lumps at its foot, some with a palm behind
            q = g.uniform(30, 52); x, y = a[0] + (b[0] - a[0]) * (u + g.uniform(-.08, .08)) - math.sin(math.radians(an)) * q, a[1] + (b[1] - a[1]) * u + math.cos(math.radians(an)) * q; s = L * g.uniform(.19, .25); dome(x, y, low(x, y, 20) - 14, s, s * g.uniform(1.0, 1.5), g.choice(('bush', 'bush2', 'bush')), 6, g.randrange(9999), low_=True)
        if k % 4 == 1: x, y = a[0] - math.sin(math.radians(an + 20)) * 44, a[1] + math.cos(math.radians(an + 20)) * 44; palm(x, y, k)
    m.sky(-1000, -1000, 1000, 1000, -320, 780)


BIG = [(-560, 300, 1), (-880, 420, 2), (-650, -706, 3), (-300, -500, 4), (330, 560, 5), (640, 330, 6), (560, -290, 7), (238, -462, 8), (920, -430, 9), (-120, 880, 10), (-620, 720, 11), (250, -560, 12), (-930, -660, 13), (720, -870, 14), (240, 800, 15), (520, 130, 16)]
SMALL = [(-690, 560, 1), (-60, 560, 2), (430, 330, 3), (640, -60, 4), (-240, -250, 5), (-390, -760, 6), (940, 560, 7), (420, -390, 8), (-880, 820, 9), (-330, 100, 10)]


def busy(x, y, r):
    """Whether something of the map is there: paths, water, trenches, houses."""
    if path_d(x, y) < 30 + r * .72 or along((x, y), STREAM)[0] < 78 + r or (y > 540 and along((x, y), UP)[0] < 60 + r): return True
    if min(along((x, y), t)[0] for t in TRENCH) < 78 + r or math.hypot(x - 110, y - 10) < 190: return True
    if abs(x + 790) < 175 + r * .5 and -580 - r < y < 420 + r: return True
    if abs(x - 560) < 300 + r and 440 - r < y < 985: return True
    if math.hypot(x, y + 740) < 330 + r * .4 or math.hypot((x - 570) / 1.35, y + 560) < 190 + r * .6 or math.hypot(x - 820, (y - 60) / 1.35) < 170 + r: return True
    if math.hypot(x - 570, y - 30) < 90 + r or math.hypot(x - 60, y - 690) < 90 + r or math.hypot(x - 905, y - 330) < 160 or math.hypot(x + 330, y - 486) < 150 + r: return True
    return max(abs(x), abs(y)) + r > 915


def plants():
    g = random.Random(21); used = []
    for x, y, r, h in ((-66, -566, 60, 100), (140, -580, 62, 104), (-560, 420, 60, 110), (-300, 380, 52, 90), (206, 812, 56, 100), (400, 560, 52, 96), (-240, 120, 54, 92), (480, -120, 50, 84), (700, -330, 56, 96), (-300, 34, 46, 130), (-226, -168, 44, 110), (-520, 640, 46, 90), (-430, 640, 40, 84), (-640, -300, 50, 120), (-690, 636, 50, 100), (-566, 716, 50, 92), (-170, 846, 54, 100), (-36, 690, 50, 96), (-176, 176, 46, 88), (-372, 890, 46, 90), (118, 372, 50, 96), (-66, 236, 46, 90), (252, 404, 54, 100)): bush(x, y, r, h, int(x + y)); used.append((x, y, r))        # where one sees far
    for x, y, s in BIG: giant(x, y, s, g.uniform(300, 370)); used.append((x, y, 70))
    for x, y, s in SMALL: palm(x, y, s + 50); used.append((x, y, 30))
    kinds = {}
    for i in range(6000):
        x, y = g.uniform(-930, 930), g.uniform(-930, 930); k = 'bush' if i < 2200 else g.choices(('bush', 'ferns', 'bamboo', 'boulder', 'palm'), (30, 26, 14, 14, 3))[0]; r = dict(bush=g.uniform(46, 78), ferns=44, bamboo=34, boulder=g.uniform(30, 52), palm=20)[k]
        if busy(x, y, r * 1.35 if k == 'bush' else r) or any(math.hypot(x - a, y - b) < r + c + 12 for a, b, c in used): continue
        used.append((x, y, r)); kinds[k] = kinds.get(k, 0) + 1; hill = hill_r(x, y) < 440
        if k == 'bush': bush(x, y, r * (.8 if hill else 1), g.uniform(74, 116) * (.72 if hill else 1), i)
        elif k == 'ferns': ferns(x, y, 60, 3, i, g.uniform(64, 96))
        elif k == 'bamboo': bamboo(x, y, i, 30, 6, g.uniform(190, 260))
        elif k == 'boulder': boulder(x, y, r, g.uniform(40, 84), i)
        else: palm(x, y, i)
    print('plants', kinds, len(used))
    # leaves that hang over the paths
    n = 0
    for P in PATHS:
        for a, b in zip(P, P[1:]):
            L = math.dist(a, b)
            for u in np.arange(60, L - 30, 200):
                s = g.choice((-1, 1)); q = g.uniform(44, 60); x, y = a[0] + (b[0] - a[0]) * u / L - (b[1] - a[1]) / L * s * q, a[1] + (b[1] - a[1]) * u / L + (b[0] - a[0]) / L * s * q
                if along((x, y), STREAM)[0] < 70 or min(along((x, y), t)[0] for t in TRENCH) < 74 or math.hypot(x - 560, y - 750) < 270 or abs(x + 790) < 150 and -500 < y < 300 or math.hypot(x, y + 740) < 240: continue
                ferns(x, y, 50, 1 + n % 2, n * 7 + 1, g.uniform(44, 74)); n += 1
    # models: palms of the client, grass on the flat places
    for i, (x, y) in enumerate(((-650, 330), (-930, 250), (-640, -300), (-900, -480), (-540, 850), (-300, 880), (330, 452), (900, 460), (940, -260), (250, -400), (880, -720))): palm(x, y, i)
    for i, (x, y) in enumerate(((-740, 700), (560, 480), (700, -700), (-820, -820), (180, 700))): m.model('models/mapmodels/julhelm/grasslt2.md2', x, y, zg(x, y) + 2, i * 70)
    for x, y, n_, v in ((-330, 520, 'faf/river2', .8), (-470, 150, 'faf/stream', .6), (-470, -300, 'faf/stream', .6), (0, -740, 'faf/frog', .5), (560, 900, 'faf/crickets1', .35), (800, 300, 'faf/crickets1', .35), (-850, 60, 'faf/crickets1', .3)): m.ent('target_speaker', origin=m.org(x, y, zg(x, y) + 60), noise=n_, volume=v, attenuation=1, spawnflags=1)


def spots():      # feet of the player; settled on the compiled map
    for x, y, a, z in ((-842, 299, 300, 4), (-669, -2, 180, -4), (-858, -399, 40, 38), (-720, -640, 60, 11), (-508, 860, 330, 104), (-789, 688, 320, 102), (-108, 780, 320, 70),
              (248, 869, 340, 45), (560, 504, 90, 16), (810, 756, 210, 48), (856, 560, 200, 20), (694, 400, 200, 39), (882, -30, 180, 66), (616, 54, 180, 40),
              (849, -318, 130, 0), (866, -630, 150, 17), (642, -866, 100, 9), (258, -640, 60, 55), (-300, -828, 60, 7), (-349, -588, 60, -1), (-160, -316, 30, 52),
              (-302, 365, 0, 14), (560, -220, 170, 40), (-60, -40, 0, -24), (110, 66, 180, -24), (-312, 670, 270, -40), (48, 21, 0, 132), (325, 60, 180, 108),
              (-38, -150, 60, 108), (-790, 190, 270, 86), (422, 772, 60, 196)): m.spot(x, y, a, z)


PARTS = [a[5:].split(',') for a in sys.argv if a.startswith('only=')]
for f in (ground, trenches, dugouts, hilltop, below, stream, village, temple, plane, camp, terrace, swamp, edges, plants, spots):
    m.meter = f.__name__ if 'cost' in sys.argv else None
    if not PARTS or f.__name__ in PARTS[0] + ['ground', 'trenches', 'dugouts', 'edges', 'spots']: f()
m.world += [('sky', 'crossing'), ('_sun_vector', '0.42 -0.5 -0.82'), ('_sun_light', '105'), ('_sun_color', '1 0.97 0.78'), ('_sun_ambient', '46'), ('_sun_diffuse', '70'), ('_ambient', '18')]
if __name__ == '__main__':
    e = m.build(); print(len(e[0].brushes), 'brushes', len(e), 'entities', len(TRI.simplices), 'triangles'); 'cost' in sys.argv or compile_map(e, sys.argv[1], m.name, light=('-bounce', '0', '-chop', '512') if 'quick' in sys.argv else ('-bounce', '2', '-chop', '320'), fast='fast' in sys.argv, dark='dark' in sys.argv)

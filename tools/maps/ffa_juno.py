"""ffa_juno, "Nan Beach": Bernieres at low tide, made for a free for all. The beach is the middle of the fight.

    python ffa_juno.py <folder> [fast] [dark] [cost] [only=ship,pier...]

From the sea to the north: the sand with its banks, runnels and craters, a landing ship stranded on it (tank deck, upper
deck, bridge), landing craft, tanks and a pier that goes out to the ship; the sea wall with a slipway, stairs, a breach and
two bunkers at its corners, joined by a passage that also goes to the cellar of the hotel; the promenade; five houses that
can be entered (hotel, two villas, a cafe, a ruin); a back street, a garage, a flak pit with a trench, and gardens.
"""
import sys
from scipy.interpolate import LinearNDInterpolator
from scipy.spatial import Delaunay
from town import *                                                                # noqa: F401,F403

B = 'blindados/'
T2 = dict(TEX, earth=('omaha/dirt1', 1), sand=('grim/sand', 1), ripple=('grim/sand2', 1), wet=('grim/sand2', 1), bed=('omaha/sand2', 1), shingle=('omaha/sandshingle', 1), rock=('dday/rockgrey', 2), grass=('inland/da_grass1', 1), soil=('omaha/grasspatch', 1), path=('beach/dirtx', 1), crater=('omaha/dirt1', 1),
          prom=('dday/sidewlk1', 1), road=('dday/street1', 1), wallc=('omaha/wall1a', 1), conc=('dday3/mr_cementfloor2', 1), conc2=('dday2/b15', 1.5), cdark=('beach/wallruff_darker', 1), bwall=('dday3/bunker_wall2', 1), bceil=('dday3/bunker_ceiling', 1), bfloor=('dday3/bunker_floor', .8), duck=('harbor/wood17', 1), pier=('harbor/wood9', 1), pile=('omaha/woodf', 1.4), iron=('dday3/rusty', 1), wood=('wood/wd_sr_m14', 1.25),
          steel=('beach/lcpside2', 1.5), hullp=('beach/lcpside2', 1.5), hulld=('harbor/metalboat', 1), deck=('axiscomplex/metalflr1c', .5), steelin=('dday/lcvp_intpanel', 1), gunmetal=('dday3/gen', 2.5), rust=('dday3/genroom', 1.5), stripes=('dday3/stripes', 1), panel=('dday3/panel_a', 1), radio=('dday3/gizmo_4', 1), ammo=('dday3/ammo_side', 1), tnt=('dday3/ammo_tnt', 1), locker=('dday3/locker', 1), num=('faf/boat05', 1), num2=('beach/lcpside1', 1), minen=('omaha/minen', .5),
          us=(B + 'metal4', 1), ustar=(B + 'metal4_usa', 1), ustrack=(B + 't34-85_tracks', 1), ushatch=(B + 'metal4_escorilha', .5), burnt=(B + 'metal2_impacto', 1), btrack=('caen/tracks', 1), de=(B + 'metal5_chamuscado', 1), decross=(B + 'metal5_ironcross', 1), detrack=(B + 'mk3_tracks', 1), sea=('omaha/ocean1', 1.5), pool=('omaha/ocean1', 1.5), deep=('omaha/ocean1', 1.5),
          house3=('dday/ohouse3', 1), white2=('toujane/pared1', .8), stripe1=('dday2/b11', .75), balloon=('beach/lcpside2', 4), far=('beach/barco1', 5), glassy=('dday2/window1', 1), signm=('dday3/bunker_sign4', 1), signp=('dday3/bunker_sign3', 1), cab1=('dday/woodweth', 1), cab2=('beach/sandyrockboard', 1), cab3=('harbor/wood17', 1), boat=('dday/dt_wall_scratch', .5), camo=('faf/camo8', 1.2), forest=('faf/tree2grassc1', 1.5), door1=('dday3/door1', 1))
F2 = dict(FLAGS, sea=(32, WARP | T66, 0), deep=(0, WARP, 0), pool=(32, WARP | T33, 0))
class Beach(Town):
    def hull(self, pts, tex, top=None, bottom=None, detail=True, surf=None):
        """Kit.hull; in turned frames, sides that are one plane but for the rounding stay one (qbsp3 chokes on the others)."""
        if abs((self.a + 45) % 90 - 45) < 1e-6: return super().hull(pts, tex, top, bottom, detail, surf)
        Q = np.unique(np.array([self.P(*p) for p in pts], float), axis=0); h = ConvexHull(Q); mid = Q[h.vertices].mean(0); faces = []; c, s = math.cos(math.radians(self.a)), math.sin(math.radians(self.a))
        for t in sorted(h.simplices, key=lambda t: -np.linalg.norm(np.cross(Q[t[1]] - Q[t[0]], Q[t[2]] - Q[t[0]]))):
            f = Face(Q[t], 'x', REST); f = f if f.n @ (mid - Q[t[0]]) < 0 else Face(Q[t][::-1], 'x', REST); n = f.n
            if any(n @ g.n > .99994 and np.abs(Q[t] @ g.n - g.d).max() < .2 for g in faces): continue
            f.tex = tex((c * n[0] + s * n[1], c * n[1] - s * n[0], n[2])) if callable(tex) else top if top and n[2] > .5 else bottom if bottom and n[2] < -.5 else tex; faces.append(f)
        return self.add(Brush(faces), detail, surf)

    def railing(self, x0, y0, x1, y1, z, h=34, tex='wood', post=92, broken=0, seed=0):
        """Kit.railing with its rails whole, beside the posts and not through them."""
        L = math.hypot(x1 - x0, y1 - y0); n = max(1, round(L / post)); d = ((x1 - x0) / L, (y1 - y0) / L); X = lambda u, v, q: (x0 + d[0] * u - d[1] * v, y0 + d[1] * u + d[0] * v, q)
        with self.loose():
            for k in range(n + 1): u = 2 + (L - 4) * k / n; self.beam(X(u, 0, z), X(u, 0, z + h), 4, 4, tex)
            for q in (h - 3, h * .5) if tex == 'wood' else (h - 3,): self.beam(X(0, 3.5, z + q), X(L, 3.5, z + q), 3, 4, tex)

    # furniture with fewer pieces than the one of the kit
    def table(self, x, y, z=0, w=64, d=36, h=30, angle=0, tex='planks', legs=True, tip=False):
        with self.loose(), self.frame(x, y, angle):
            if tip: self.box(-w / 2, -2, z, w / 2, 2, z + d, tex); self.box(-w / 2 + 6, 2, z + 5, w / 2 - 6, h - 2, z + 9, 'wood'); return
            self.box(-w / 2, -d / 2, z + h - 4, w / 2, d / 2, z + h, tex); [self.box(s * (w / 2 - 6) - 2, -d / 2 + 4, z, s * (w / 2 - 6) + 2, d / 2 - 4, z + h - 4, 'wood') for s in (-1, 1)]

    def lamp(self, x, y, z, light=170, color=(1, .82, .55), drop=30, shade=True, cord=None):
        with self.loose():
            if drop > 10: self.box(x - 1, y - 1, z - drop, x + 1, y + 1, z, 'iron')
            else: drop = 0
            self.box(x - 10, y - 10, z - drop - 6, x + 10, y + 10, z - drop, 'iron', bottom='bulb'); self.light(x, y, z - drop - 20, light * .75, color)

    def post(self, x, y, h=150, light=230, color=(1, .82, .55), z=0, lit=True):
        with self.loose():
            self.box(x - 6, y - 6, z, x + 6, y + 6, z + 16, 'iron'); self.box(x - 3, y - 3, z + 16, x + 3, y + 3, z + h, 'iron'); self.box(x - 7, y - 7, z + h, x + 7, y + 7, z + h + 20, 'bulb' if lit else 'darkglass')
            self.hull([(x + a * 12, y + b * 12, z + h + 20) for a in (-1, 1) for b in (-1, 1)] + [(x, y, z + h + 32)], 'iron')
        if lit and light: self.light(x, y, z + h - 8, light, color)

    def chimney(self, x, y, z0, z1, w=36, d=24, tex='brick'):
        self.box(x - w / 2, y - d / 2, z0, x + w / 2, y + d / 2, z1, tex); self.box(x - w / 2 - 4, y - d / 2 - 4, z1, x + w / 2 + 4, y + d / 2 + 4, z1 + 8, 'trim')

    def bed(self, x, y, z=0, angle=0, tex='sheet'):
        with self.loose(), self.frame(x, y, angle): self.box(-20, -40, z + 8, 20, 40, z + 22, tex); self.box(-21, 40, z, 21, 44, z + 40, 'wood'); self.box(-21, -44, z, 21, -40, z + 26, 'wood')

    # Thin things are kept out of the world, in func_walls: there qbsp3 cuts them (and what is round them) in thousands of faces.
    # One for each house, and on the sand and in the streets one for each square of CELL: the cover of the mod (p_cover.c) puts
    # nothing inside the box of a func_wall
    CELL = 480
    zone, away = None, False

    @contextlib.contextmanager
    def loose(self, on=True):
        old, self.away = self.away, on and self.zone
        try: yield
        finally: self.away = old

    def add(self, b, detail=True, surf=None):
        r = super().add(b, detail, surf)
        if self.away and not surf:
            c = b.verts().mean(0); k = (self.away,) if self.away not in ('beach', 'street', 'back') else (self.away, int(max(-2, min(1, c[0] // self.CELL))), int(max(-2, min(1, c[1] // self.CELL))))
            self.brushes.pop(); self.apart.setdefault(k, []).append((b, detail, surf, self.a))
        return r

    def build(self):
        out, keep = super().build(), (self.solids, self.cuts, self.brushes, self.spots, self.ents, self.owner)
        for zone, part in self.apart.items():
            self.solids, self.cuts, self.brushes, self.spots, self.ents, self.owner = [], [], part, [], [], {}; e = super().build()[0]
            for b in e.brushes:
                for f in b.faces: q = f.rest.split(); q[5] = str(int(q[5]) & ~DETAIL); f.rest = ' '.join(q)
            out.append(Entity([('classname', 'func_wall')], e.brushes))
        self.solids, self.cuts, self.brushes, self.spots, self.ents, self.owner = keep; return out


def _loose(f):
    def g(self, *a, **k):
        with self.loose(): return f(self, *a, **k)
    return g


for _n in 'beam rod boards window chair shelf lantern doorway barrel crate hedgehog fake picture'.split(): setattr(Beach, _n, _loose(getattr(Town, _n)))

m = Beach('ffa_juno', 'Nan Beach', T2, F2, seed=66); m.apart = {}; m.zb = -300
m.rough = m.rough | {'rock', 'sand', 'ripple', 'wet', 'bed', 'shingle', 'grass', 'earth', 'soil'}
TRN = 64                                                                          # depth of the trench: with 46 the bots took it for a jump, and it is one too high
P, F1, F2z, SEA, BF = 48, 192, 336, -148, -60                                     # promenade, first and second floor, water, floor of the bunkers
W, E, S, N = -1560, 1560, -2350, 1090; FAR, WIDE = -1100, 2900                                     # beyond FAR the sea hides what is under it
WALL = [(-1560, 60), (-760, 60), (-560, 160), (120, 160), (360, 60), (1560, 60)]   # the sea wall
SHIP = (170, -540, 102)
CRATERS = [(-300, -390, 92, 40), (-770, -330, 82, 38), (-520, -90, 86, 40), (-120, -110, 78, 36), (-900, -540, 74, 34), (770, -190, 88, 42), (400, -240, 70, 34), (800, -690, 82, 38), (-560, -560, 72, 34), (-90, -700, 70, 34)]


# ---------------------------------------------------------------- the sand
def sand_points():
    """The beach as rows of points that follow its banks and runnels, and the rings of the craters: [(x, y, z)]."""
    R = random.Random(11); out = []; w = lambda x: 46 * math.sin(x / 290 + .6) + 22 * math.sin(x / 120)
    # y, z, how much it winds: three banks that hide a man who stands behind them, with a runnel before each
    rows = [(230, -60, 0), (-6, -60, .0), (-130, -56, .5), (-200, -36, 1), (-290, -98, 1), (-370, -84, 1), (-450, -50, 1), (-548, -120, 1), (-615, -120, 1), (-700, -84, 1), (-792, -152, 1), (-862, -146, .6), (-960, -186, .2), (-1100, -250, 0)]
    for y, z, k in rows:
        n = 11 if -1000 < y < 0 else 8 if y > 0 else 6
        for i in range(n + 1):
            x = W + (E - W) * i / n if n < 11 else -1140 + 2280 * i / n; j = 0 if n < 11 and i in (0, n) else 26
            p = (x + R.uniform(-j, j), y + k * w(x) + (R.uniform(-9, 9) if k else 0), z + (R.uniform(-5, 5) if k else 0))
            if n == 11 and i in (0, n): p = (W if i == 0 else E, y, z)
            c, s = math.cos(math.radians(SHIP[2])), math.sin(math.radians(SHIP[2])); u, v = c * (p[0] - SHIP[0]) + s * (p[1] - SHIP[1]), c * (p[1] - SHIP[1]) - s * (p[0] - SHIP[0])
            if abs(v) < 170 and -400 < u < 480: p = (p[0], p[1], min(p[2], -86))                         # the ship lies on them
            if all(math.dist(p[:2], c[:2]) > c[2] * 1.28 for c in CRATERS): out.append(p)
    base = LinearNDInterpolator([q[:2] for q in out], [q[2] for q in out])
    for x, y, r, d in CRATERS:
        z = float(base(x, y)); out.append((x + 4, y - 6, z - d))
        for n, q, h in ((4, .42, -d * .86), (6, 1.0, 9)):
            for a in range(n): t = 2 * math.pi * a / n + R.uniform(-.2, .2); s = r * q * R.uniform(.88, 1.1); out.append((x + s * math.cos(t), y + s * math.sin(t), (z if q < 1 else float(base(x + s * math.cos(t), y + s * math.sin(t)))) + h + R.uniform(-3, 3)))
    return [(round(x), round(y), round(z)) for x, y, z in out]


SAND = sand_points(); SANDXY = [q[:2] for q in SAND]; _hz = LinearNDInterpolator(SANDXY, [q[2] for q in SAND])


def hz(x, y): return float(_hz(x, y))


def sand():
    """Every triangle a column of its own (detail, over one slab: the sand does not cut the map in rooms)."""
    m.box(W, FAR, -306, E, 240, -296, 'black', detail=False)
    for t in Delaunay(SANDXY).simplices:
        q = [SAND[i] for i in t]; z = sum(p[2] for p in q) / 3; y = sum(p[1] for p in q) / 3; inner = any(math.dist((sum(p[0] for p in q) / 3, y), c[:2]) < c[2] * .8 for c in CRATERS)
        if abs((q[1][0] - q[0][0]) * (q[2][1] - q[0][1]) - (q[2][0] - q[0][0]) * (q[1][1] - q[0][1])) < 40: continue
        tex = 'bed' if z < SEA - 8 else 'shingle' if y > -40 else 'ripple' if z < -80 or inner else 'sand'
        m.hull([(x, y_, h) for x, y_, z_ in q for h in (-298, z_)], 'wet', tex)
    m.box(W, FAR, -300, E, -640, SEA, 'sea', detail=False); m.prism([(W - 8, FAR), (E + 8, FAR), (WIDE + 12, S - 8), (-WIDE - 12, S - 8)], -322, SEA, 'black', 'deep', detail=False)
    # far away the sea is solid: a face for each side of the water is a lot of memory for the client (ref_gl gives 16 MB to a map)
    for x, y, r, d in CRATERS:
        if y > -600: z = hz(x + 4, y - 6) + 13; m.prism(ngon(x, y, r * .62, 8), z - 20, z, 'pool')     # rain and sea at the bottom of the holes


def fall(x0, y0, x1, y1): return [(x0 + (x1 - x0) * k / 8, y0 + (y1 - y0) * k / 8) for k in range(9)]


# ---------------------------------------------------------------- things of the beach
def loose(f):
    def g(*a, **k):
        with m.loose(): return f(*a, **k)
    return g


def ground_z(x, y): return hz(x, y) if y < 40 else P


def top(x, y, z, w=13):
    """Nobody stands on it (the routes of the bots went over the obstacles, and there they stayed)."""
    m.clip(x - w, y - w, z + 26, x + w, y + w, z + 150)


def hog(x, y, r=40, a=0, z=None):
    """Three beams that touch at the middle and do not cross (Kit.hedgehog: 100 faces each, this one 18)."""
    D = [np.array((math.cos(math.radians(k * 120)) * .816, math.sin(math.radians(k * 120)) * .816, .577)) for k in range(3)]
    with m.loose(), m.frame(x, y, a, (ground_z(x, y) - 4 if z is None else z) + r * .56):
        for k in range(3): o = np.cross(D[k], D[(k + 1) % 3]) * 7.1; m.beam(tuple(o - D[k] * r), tuple(o + D[k] * r), 7, 7, 'iron')
    top(x, y, ground_z(x, y) if z is None else z)


@loose
def stake(x, y, a=90, mine=True):
    """A post against the boats: a trunk that leans to the sea on two legs, a mine at its end."""
    z = ground_z(x, y); c, s = math.cos(math.radians(a)), math.sin(math.radians(a)); T = (x - c * 40, y - s * 40, z + 72)
    m.beam((x + c * 52, y + s * 52, z - 8), T, 10, 10, 'pile'); m.beam((x - c * 26, y - s * 26, z - 10), (x - c * 18, y - s * 18, z + 56), 8, 8, 'pile')
    if mine: m.prism(ngon(T[0], T[1], 11, 6), T[2] + 2, T[2] + 11, 'gunmetal')
    top(T[0], T[1], T[2] - 40, 9)


@loose
def gate(x, y, a=0, lean=.18):
    """A Belgian gate: a tall frame of iron on a sledge."""
    with m.frame(x, y, a, ground_z(x, y) - 4):
        for u in (-60, -20, 20, 60): m.beam((u, 0, 0), (u, 96 * lean, 96), 6, 6, 'iron')
        for z in (12, 52, 90): m.beam((-66, z * lean - 6.2, z), (66, z * lean - 6.2, z), 6, 6, 'iron')
        for u in (-40, 40): m.beam((u, 62, 2), (u, 4, 2), 7, 7, 'iron')


@loose
def groyne(pts, gaps=(), h=(26, 58), seed=0):
    """An old breakwater: posts and planks half under the sand, with holes to go through."""
    g = random.Random(seed); u = 0
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        L = math.dist((ax, ay), (bx, by)); n = round(L / 62); an = math.degrees(math.atan2(by - ay, bx - ax))
        for k in range(n):
            x, y = ax + (bx - ax) * k / n, ay + (by - ay) * k / n; x1, y1 = ax + (bx - ax) * (k + 1) / n, ay + (by - ay) * (k + 1) / n; z, z1 = hz(x, y), hz(x1, y1); H = g.uniform(*h)
            m.box(x - 6, y - 6, z - 10, x + 6, y + 6, z + H + g.uniform(4, 20), 'pile')
            if u not in gaps:
                for q in range(max(1, round(H / 17))):
                    if g.random() < .9: m.beam((x, y, z + 6 + q * 17), (x1, y1, z1 + 6 + q * 17 + g.uniform(-2, 2)), 5, 15, 'pile')
            u += 1


@loose
def lcvp(x, y, z, a, pitch=0, roll=0, ramp=True, num='num2'):
    """A landing craft for a platoon; its bow (where the ramp falls) looks to a."""
    with m.frame(x, y, a, z):
        up = lambda u, v=0: u * pitch + v * roll
        for s in (-1, 1):
            m.hull([(u, s * v, h + up(u, s * v)) for u, w0 in ((-120, 52), (110, 58)) for v, h in ((w0, 0), (w0 + 6, 0), (w0 + 4, 72), (w0 + 10, 72))], lambda n, s=s: 'steel' if n[1] * s < -.5 else 'hullp'); m.hull([(u, s * v, h + up(u, s * v)) for u in (-120, 110) for v in (54, 72) for h in (70, 77)], 'gunmetal')
            m.hull([(u, s * v, h + up(u, s * v)) for v in (58, 64) for u, h in ((110, 0), (110, 72), (152, 0), (152, 38))], 'hullp')
        m.hull([(u, v, h + up(u, v)) for u in (-126, 112) for v in (-60, 60) for h in (-6, 5)], 'gunmetal', 'steelin'); m.hull([(u, v, h + up(u, v)) for u, h in ((-134, 80), (-122, 80), (-126, 0), (-118, 0)) for v in (-60, 60)], 'hullp')
        if ramp: m.hull([(u, v, h) for v in (-54, 54) for u, h in ((112, up(112)), (112, 7 + up(112)), (200, -22 + up(150)), (200, -16 + up(150)))], 'steelin')
        m.hull([(u, v, h + up(u, v)) for u in (-118, -72) for v in (14, 54) for h in (0, 88)], 'hullp', bottom='black'); m.hull([(u, v, h + up(u, v)) for u in (-116, -70) for v in (-50, 10) for h in (4, 46)], 'gunmetal')
        m.rod((-94, 30, 88), (-94, 30, 150), 2, 'iron', 5)


@loose
def tank(x, y, z, a, turret=0, pitch=0, roll=0, look='us', gun=.06):
    """Some 190 long, 92 wide, 88 high; a: where its front looks, turret: turned from that. look: us, de, burnt."""
    m.hull([(x + math.cos(math.radians(a)) * u - math.sin(math.radians(a)) * v, y + math.sin(math.radians(a)) * u + math.cos(math.radians(a)) * v, z + h) for u in (-88, 88) for v in (-40, 40) for h in (64, 170)], 'clip', surf=(PLAYERCLIP, NODRAW, 0)); body, star, track = {'us': ('us', 'ustar', 'ustrack'), 'de': ('de', 'decross', 'detrack'), 'burnt': ('burnt', 'burnt', 'btrack')}[look]; up = lambda u, v, h: (u, v, h + u * pitch + v * roll)
    with m.frame(x, y, a, z):
        for s in (-1, 1):
            b = m.hull([up(u, s * v, h) for u, h in ((-80, 0), (-96, 14), (-94, 32), (-84, 38), (84, 38), (98, 28), (96, 18), (76, 0)) for v in (28, 46)], 'btrack'); m.fit_sides(b, track); m.hull([up(u, s * v, h) for u in (-96, 92) for v in (26, 48) for h in (38, 42)], body)
        m.hull([up(u, v, h) for u, h in ((-86, 12), (-92, 40), (92, 40), (100, 28), (84, 12)) for v in (-28, 28)], body); m.hull([up(u, v, h) for u, h, w in ((-96, 40, 46), (-92, 58, 40), (48, 58, 40), (94, 40, 46)) for v in (-w, w)], body)
        m.hull([up(u, v, h) for u in (-86, -44) for v in (-26, 26) for h in (58, 62)], 'iron'); m.hull([up(52 + a_, 22 + b, h) for a_, b in ngon(0, 0, 11, 8) for h in (50, 56)], body)
        c, s = math.cos(math.radians(turret)), math.sin(math.radians(turret)); T = lambda u, v, h: up(-2 + c * u - s * v, s * u + c * v, h)
        b = m.hull([T(u, v, 60) for u, v in ((-40, -20), (-40, 20), (-14, 34), (18, 32), (36, 16), (36, -16), (18, -32), (-14, -34))] + [T(u, v, 86) for u, v in ((-36, -16), (-36, 16), (-12, 25), (14, 23), (26, 11), (26, -11), (14, -23), (-12, -25))], body); m.hull([T(u, v, h) for u, h in ((30, 64), (46, 66), (46, 80), (30, 84)) for v in (-14, 14)], body)
        if star != body:
            for f in sorted((f for f in b.faces if abs(f.n[2]) < .5), key=lambda f: -poly_area(b.face_polygon(f)))[:2]: f.tex = star; fit(f, b.face_polygon(f), tex_size(m.t(star)[0]))
        m.rod(T(40, 0, 73), T(118, 0, 73 + 78 * gun), 4.2, body, 7); m.rod(T(112, 0, 73 + 72 * gun), T(124, 0, 73 + 84 * gun), 6, body, 7); m.prism([T(-12 + q, 10 + w, 0)[:2] for q, w in ngon(0, 0, 11, 8)], 84 + (-12) * pitch, 93 + (-12) * pitch, body, 'ushatch')


@loose
def cabin(x, y, z, a, tex='cab1', door=True, tilt=0):
    """A bathing hut, shut: with its door open the bots went in and did not find the way out. tilt: fallen on its back."""
    with m.frame(x, y, a, z):
        if tilt: m.hull([(u, v, h) for u in (-28, 28) for v, h in ((-30, 0), (62, 0), (62, 54), (-30, 58), (76, 28))], tex); m.box(-20, -34, 6, 20, -30, 50, 'wood'); return
        m.box(-30, -29, 0, 30, 29, 84, tex); m.box(-19, -32, 6, 19, -29, 80, 'wood'); m.box(-24, -44, 0, 24, -29, 5, 'planks')
        for s in (-1, 1): m.hull([(s * u, v, h) for v in (-36, 34) for u, h in ((36, 78), (36, 82), (0, 108), (0, 112))], 'slate')
        m.hull([(u, v, h) for v in (-29, 29) for u, h in ((-28, 84), (28, 84), (0, 106))], tex)


def beach():
    lcvp(-440, -716, hz(-440, -716) - 6, 82, .03, .05); lcvp(-840, -770, hz(-840, -770) + 2, 96, .05, -.06); lcvp(905, -400, hz(905, -400) - 2, 74, .06, -.04, num='num')
    tank(-640, -300, hz(-640, -300) - 6, 68, 34, .03, .05, 'burnt', -.05); tank(-190, -846, -186, 98, -24, .05, -.08, 'us'); tank(640 + 40, -330, hz(680, -330) - 4, 122, -36, -.05, .03, 'us', .1)
    for i, (x, y) in enumerate(((-770, -500), (-470, -440), (-390, -500), (-190, -470), (-20, -330), (-220, -600), (330, -420), (720, -480), (930, -620), (-180, -260), (880, -240))): hog(x, y, 42, 20 + i * 47)
    for i, (x, y) in enumerate(((-950, -820), (-700, -830), (-560, -800), (-330, -850), (-30, -800), (330, -880), (540, -800), (690, -830), (930, -800), (-60, -900))): stake(x, y, 78 + (i * 29) % 26)
    gate(-560, -350, 12); gate(-250, -720, -14); gate(700, -800, 8); gate(-880, -230, 30)
    groyne([(-452, 150), (-470, -60), (-480, -200)], (1, 4), seed=4); groyne([(-505, -420), (-520, -640)], (2,), seed=5); groyne([(-180, 60), (-210, -60), (-216, -210)], (2,), (22, 46), seed=6); groyne([(640, 60), (650, -110), (640, -240)], (1,), seed=7); groyne([(-960, -90), (-968, -300)], (), seed=9)
    for a, b, c, d, s in ((-760, -190, -680, -170, 1), (-380, -130, -330, -60, 2), (-60, -230, 20, -250, 3), (470, -120, 540, -90, 4), (770, -250, 840, -234, 5), (-330, -300, -250, -290, 6), (430, -420, 500, -440, 7), (760, -20, 840, -30, 9)): bags(a, b, c, d, hz((a + c) / 2, (b + d) / 2) - 4, 42, 28, seed=60 + s)
    for x, y, s, a, t in ((-420, -560, 42, 14, 'crate'), (-376, -574, 34, 40, 'crate2'), (-740, -560, 40, 24, 'crate'), (-300, -210, 38, 8, 'crate'), (-262, -196, 30, 50, 'ammo'), (470, -330, 42, 30, 'crate'), (512, -352, 34, 6, 'crate2'), (930, -640, 40, 70, 'crate'), (-60, -560, 40, 18, 'crate'), (-90, -520, 32, 60, 'crate2'), (-640, -60, 38, 12, 'crate'), (690, -120, 36, 33, 'ammo')): m.crate(x, y, hz(x, y) - 5, s, a, t, 26 if t == 'ammo' else None)
    for x, y, l in ((-730, -540, None), (-600, -190, 40), (-360, -640, 100), (440, -600, None), (462, -590, 20), (780, -400, 70), (-30, -180, None), (600, -40, 130)): m.barrel(x, y, hz(x, y) - 4, lying=l)
    cabin(-700, -40, hz(-700, -40) - 6, 200, 'cab2', tilt=1); cabin(-60, 40, hz(-60, 40) - 4, 165, 'cab3'); cabin(500, 10, hz(500, 10) - 6, 30, 'cab1', tilt=1); cabin(-330, -30 + 10, hz(-330, -20) - 4, 100, 'cab1')
    for x, y, r in ((-980, -700, 40), (-950, -640, 26), (960, -160, 34), (985, -700, 44), (940, -900, 36), (-1000, -880, 46)): m.rock(x, y, hz(x, y), r, 'rock', r * .8, seed=int(x * 7 + y) & 4095)
    with m.loose(): wires()
    # and farther the headlands, down to the sea: nobody sees where the sand ends
    g = random.Random(8)
    for s in (-1, 1):
        for y0, y1, h0, h1 in ((50, -230, 236, 226), (-190, -500, 222, 176), (-450, -780, 186, 128), (-730, -1050, 140, 70), (-1000, -1290, 84, -60)):
            a, b, c = g.uniform(1330, 1370), g.uniform(1400, 1440), g.uniform(1450, 1490); m.hull([(s * x, y, z) for y, h, k in ((y0, h0, 0), (y1, h1, 26)) for x, z in ((a + k, -298), (a + 30 + k, h * .3 - 60), (b + k, h * .8), (c, h), (1559, h + 20), (1559, -298))], 'rock', 'soil')
    m.clip(-1040, -1064, -300, 1040, -1040, 800); lcvp(1290, -720, -132, 86, .04, .05)


def wires():
    # wire: posts and strands, in short pieces with ways round them
    for a, b, c, d in ((-900, -360, -800, -380), (700, -50, 740, -110), (-380, -350, -400, -440)):
        L = math.dist((a, b), (c, d)); n = max(2, round(L / 66)); Q = [(a + (c - a) * k / n, b + (d - b) * k / n) for k in range(n + 1)]
        for x, y in Q: m.beam((x, y, hz(x, y) - 6), (x + 2, y, hz(x, y) + 40), 4, 4, 'iron')
        for p, q in zip(Q, Q[1:]):
            for h in (14, 34): m.beam((p[0], p[1] + 3.2, hz(*p) + h), (q[0], q[1] + 3.2, hz(*q) + h), 1.6, 1.6, 'iron')
    # what closes both sides: a mine field behind its fence, and the beach goes on
    for s in (-1, 1):
        m.zone = 'fence%d' % s; Q = [(s * (1012 + 5 * (k % 2)), 40 - k * 130) for k in range(8)]
        for x, y in Q: m.beam((x, y, hz(x, y) - 8), (x + 3, y, hz(x, y) + 58), 5, 5, 'wood')
        for p, q in zip(Q, Q[1:]):
            for h in (22, 48): m.beam((p[0] - s * 4, p[1], hz(*p) + h), (q[0] - s * 4, q[1], hz(*q) + h), 1.6, 1.6, 'iron')
        for y in (-60, -350, -640):
            with m.frame(s * 1008, y, 90 if s > 0 else -90): m.picture((0, 0, 180), 0, hz(s * 1008, y) + 26, 32, 32, 'minen', 2)
        xs = sorted((s * 1016, s * 1040)); m.clip(xs[0], -1100, -300, xs[1], 400, 800)
        hog(s * 1140, -330, 42, 20)
    m.zone = 'beach'


# ---------------------------------------------------------------- the landing ship
D1, D2, BR = -70, 80, 196                                # tank deck, upper deck, bridge
O = [(-345, -70), (-320, -104), (230, -108), (310, -74), (350, -34), (350, 34), (310, 74), (230, 108), (-320, 104), (-345, 70)]


def ship():
    with m.frame(SHIP[0], SHIP[1], SHIP[2]):
        m.hull([(u, v, D1 - 8) for u, v in O if abs(u) < 340 or u < 0] + [(330, s * 52, D1 - 8) for s in (-1, 1)] + [(u * .94, v * .78, -230) for u, v in O if u < 340], 'hulld'); m.prism([q for q in O if q[0] < 340] + [], D1 - 9, D1, 'deck')
        kw = dict(t=9, inn='steel', jamb='rust', detail=True)
        for i, (a, b) in enumerate(zip(O, O[1:] + O[:1])):
            L = math.dist(a, b); top = [(0, D2 + 34), (L, D2 + 34)]
            if i in (3, 4, 5): m.wall(a, b, 46, D2 + 34, out='hullp', **kw); continue                                          # over the bow doors
            ops = []
            if i == 1: ops = [m.hole(92, 84, D1 + 3, 98, 5), m.op(320, 68, D2 + 1, 60), m.hole(438, 40, D1 + 60, 34, 9)]        # starboard: a hole aft, the gangway, a small one
            if i == 7: ops = [m.hole(300, 128, D1 + 1, 112, 12), m.hole(140, 34, 0, 34, 8), m.op(470, 40, D2 + 14, 40)]
            m.wall(a, b, D1 - 12, D2 + 34, out='hullp', ops=ops, top=top, base=(40, 'hulld'), **kw)
            d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L); n = (d[1], -d[0])
            if i in (1, 7):                                                        # a rubbing strake and plates of another tone
                for u0, u1 in (((0, 48), (138, L)) if i == 1 else ((0, 230), (370, L))): m.hull([(a[0] + d[0] * u + n[0] * q, a[1] + d[1] * u + n[1] * q, z) for u in (u0, u1) for q, z in ((-2, 6), (7, 10), (7, 18), (-2, 22))], 'gunmetal')
        for a, b, f in ((O[2], O[3], 1), (O[7], O[6], -1)):                        # its number, at the bow
            fr = (a[0], a[1], math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))) if f > 0 else (b[0], b[1], math.degrees(math.atan2(a[1] - b[1], a[0] - b[0]))); m.picture(fr, 42, 24, 66, 33, 'num', 2)
        # bow doors, open, and the ramp
        for s in (-1, 1):
            m.hull([(u, s * v, z) for u, v in ((310, 76), (318, 82), (360, 118), (352, 124)) for z in (D1 - 6, 46)], lambda n: 'hullp'); m.hull([(u, s * v, z) for u, v in ((354, 120), (362, 114), (386, 160), (376, 162)) for z in (D1 + 4, 42)], 'hullp'); m.beam((330, s * 74, 38), (372, s * 118, 40), 4, 4, 'iron')
        zr = hz(*m.P(452, 0)[:2]); m.hull([(u, v, z) for v in (-58, 58) for u, z in ((300, D1), (300, D1 - 9), (452, zr + 2), (452, zr - 7))], 'gunmetal', 'steelin')
        for u in range(322, 450, 32): m.hull([(q, v, D1 + (zr - D1) * (q - 300) / 152 + z) for q in (u, u + 5) for v in (-54, 54) for z in (0, 2.5)], 'gunmetal')
        # the upper deck, with its hatch and its two companionways
        holes = [(58, -38, 150, 34), (-6, 50, 114, 99), (-256, -99, -136, -52)]
        m.slab(-320, -100, 230, 100, D2, 10, holes, 'deck', 'gunmetal', 'rust', detail=True); m.prism([(230, -100), (306, -68), (342, -30), (342, 30), (306, 68), (230, 100)], D2 - 10, D2, 'gunmetal', 'deck'); m.prism([(-337, -66), (-320, -96), (-320, 96), (-337, 66)], D2 - 10, D2, 'gunmetal', 'deck')
        for x0, y0, x1, y1 in holes[:1]:
            for r in ((x0 - 5, y0 - 5, x1 + 5, y0), (x0 - 5, y1, x1 + 5, y1 + 5), (x0 - 5, y0, x0, y1), (x1, y0, x1 + 5, y1)): m.box(r[0], r[1], D2, r[2], r[3], D2 + 9, 'rust')
        m.stairs(150, 74, D1, D2, '-x', 46, run=13, rise=12.5, tread='deck', side='rust', solid=False); m.stairs(-100, -75, D1, D2, '-x', 44, run=13, rise=12.5, tread='deck', side='rust', solid=False)
        m.railing(-6, 45, 114, 45, D2, 34, 'iron', 60); m.railing(-133, -98, -133, -50, D2, 34, 'iron', 60); m.railing(114, 50, 114, 98, D2, 34, 'iron', 60)
        # frames of the hull, beams, bulkheads with their openings to one side
        for u in range(-290, 230, 104):
            for s in (-1, 1):
                if (s > 0 and -90 < u < 160) or (s < 0 and -260 < u < -60): continue
                m.box(*sorted((u, u + 7)), 0, 0, 0, 0, 'rust') if False else m.hull([(q, s * v, z) for q in (u, u + 7) for v, z in ((97, D1), (89, D1), (89, D2 - 26), (78, D2 - 10), (97, D2 - 10))], 'rust')
        for u in range(-250, 230, 148): m.box(u, -98, D2 - 20, u + 7, 98, D2 - 10, 'rust') if not 40 < u < 160 and not -10 < u < 120 else None
        for u, y0, y1, o in ((44, -98, 51, (-60, 78)), (-118, -52, 98, (52, 78))): m.side((u, y0), (u, y1), D1, D2 - 10, [('open', o[0], o[1], D1, 100)], 7, 'steel', 'steel', jamb='stripes', detail=True)
        m.rod((-84, -88, 48), (220, -91, 48), 4, 'iron', 6); m.rod((-84, -82, 58), (220, -85, 58), 3, 'rust', 6)
        # what is left inside: ammunition, stretchers, a jeep without wheels
        for x, y, z, s, a, t in ((190, 60, D1, 40, 8, 'crate'), (196, 24, D1, 32, 30, 'crate2'), (190, 62, D1 + 40, 30, 24, 'ammo'), (14, 78, D1, 40, 4, 'crate'), (-322, -72, D1, 30, 3, 'crate2')): m.crate(x, y, z, s, a, t, 26 if t == 'ammo' else None)
        with m.frame(-240, 34, 186, D1): m.box(-54, -24, 12, 40, 24, 30, 'us'); m.box(40, -20, 12, 62, 20, 36, 'us'); m.box(-54, -24, 30, -48, 24, 44, 'us'); m.box(-14, -20, 30, 2, 20, 46, 'cloth'); m.beam((6, -22, 34), (10, 22, 64), 3, 3, 'iron'); [m.rod((x, s * 22, 12), (x, s * 32, 12), 12, 'black', 8) for x in (-34, 44) for s in (-1, 1)]
        for u, v, l, c in ((190, -10, 120, (1, .75, .5)), (0, -40, 110, (1, .45, .3)), (-190, 20, 130, (1, .75, .5)), (-290, -40, 90, (1, .45, .3))): m.lamp(u, v, D2 - 10, l, c, 6)
        # the house on the deck and the bridge
        d0, d1 = -270, -130; q = dict(t=8, out='hullp', inn='steel', jamb='rust', detail=True)
        m.house(d0, -48, d1, 60, D2, BR - 10, {'e': [('open', -22, 52, D2, 92), ('open', 34, 30, D2 + 44, 22)], 'w': [('open', 30, 52, D2, 92), ('open', -26, 30, D2 + 44, 22)], 'n': [('hole', -200, 66, D2 + 1, 92, dict(seed=17))], 's': [('open', -170, 30, D2 + 44, 22), ('open', -230, 30, D2 + 44, 22)]}, **q)
        m.slab(d0 - 6, -84, d1 + 6, 84, BR, 10, (), 'deck', 'gunmetal', 'rust', detail=True)
        for x in (d0 + 4, d1 - 4): [m.beam((x, s * 60, BR - 40), (x, s * 82, BR - 10), 5, 5, 'iron') for s in (-1, 1)]
        m.stairs(0, 30, D2, BR, '-x', 50, run=12.4, rise=11.6, tread='deck', side='rust', solid=False, rail='lr'); m.stairs(-302, -54, D2, BR, '+y', 48, run=11.2, rise=11.6, tread='deck', side='rust', solid=False); m.box(-334, 56, BR - 10, d0 - 6, 84, BR, 'rust', 'deck')
        for a, b, c, d in ((d0 - 6, -84, d1 + 6, -84), (d1 + 6, -84, d1 + 6, 2), (d1 + 6, 58, d1 + 6, 84), (d1 + 6, 84, -210, 84), (d0 - 6, -84, d0 - 6, 42)): L = math.dist((a, b), (c, d)); m.wall((a, b), (c, d), BR, BR + 34, 5, 'hullp', 'hullp', detail=True, cap='gunmetal', jamb='gunmetal')
        m.wall((-334, 84), (-334, 56), BR, BR + 34, 5, 'hullp', 'hullp', detail=True, jamb='gunmetal')
        m.box(-176, -14, BR, -160, 14, BR + 40, 'gunmetal', 'panel'); m.rod((-184, 0, BR + 36), (-180, 0, BR + 36), 12, 'wood', 8); m.prism(ngon(-200, -50, 9, 8), BR, BR + 42, 'gunmetal'); m.rod((-206, -50, BR + 50), (-190, -50, BR + 52), 12, 'steel', 8); m.rod((-236, 10, BR), (-236, 10, BR + 230), 6, 'gunmetal', 7, r2=3); m.beam((-236, -52, BR + 130), (-236, 72, BR + 130), 4, 4, 'gunmetal'); m.beam((-236, 10, BR + 220), (300, 0, D2 + 60), 1.5, 1.5, 'iron')
        m.model('models/objects/usaflag/tris.md2', -236, 10, BR + 160, 0) if False else None
        m.table(-236, 30, D2, 60, 34, 30, 90, 'planks'); m.bed(-190, -19, D2, 90); m.bed(-190, -19, D2 + 44, 90); m.box(-262, -40, D2, -246, -8, D2 + 70, 'radio'); m.lamp(-200, 10, BR - 10, 120, (1, .8, .55), 6)
        # guns in their tubs, bow and stern; winches, vents, rafts
        for u, v, r in ((284, 0, 46), (-300 - 4, 72 - 72, 0)):
            if not r: continue
            Q = ngon(u, v, r, 10); [m.wall(Q[k], Q[(k + 1) % 10], D2, D2 + 32, 5, 'hullp', 'steelin', detail=True, jamb='gunmetal') for k in range(10) if k not in (4, 5)]
            m.prism(ngon(u, v, 12, 8), D2, D2 + 30, 'gunmetal'); m.box(u - 10, v - 12, D2 + 30, u + 14, v + 12, D2 + 46, 'gunmetal'); m.rod((u + 10, v, D2 + 40), (u + 82, v, D2 + 58), 3, 'gunmetal', 6); m.hull([(u + a, v + s * b, D2 + z) for s in (-1, 1) for a, b, z in ((12, 24, 26), (16, 24, 26), (10, 20, 62), (14, 20, 62))], 'steel')
        for u, v in ((200, 70), (206, -72), (-60, -78)): m.prism(ngon(u, v, 9, 8), D2, D2 + 26, 'gunmetal'); m.hull([(u + a, v + b, D2 + 26) for a, b in ngon(0, 0, 9, 8)] + [(u + 14 + a * .2, v + b * 1.3, D2 + 40 + a) for a, b in ngon(0, 0, 11, 6)], 'gunmetal')
        m.crate(40, -76, D2, 38, 8); m.crate(170, 66, D2, 36, 20); bags(190, -40, 190, 40, D2, 38, 24, seed=81); bags(-104, -92, -40, -92, D2, 36, 24, seed=82); m.barrel(-290, 88, D2, lying=20)
        for u in (100, 150): m.rod((u, -92, D2 + 10), (u + 40, -92, D2 + 10), 9, 'camo', 7)
        m.model('models/fire/tris.md2', -214, 84, D2, 0) if False else None
        # sand that the sea has piled at the hole in its side
        z = hz(*m.P(-75, 150)[:2]); m.hull([(-75 + a * 1.0, 100 + b, h) for a, b, h in ((-90, 0, D1 - 2), (90, 0, D1 - 2), (-74, 110, z - 6), (74, 110, z - 6), (-120, 0, z - 40), (120, 0, z - 40))], 'wet'); z = hz(*m.P(-228, -160)[:2]); m.hull([(-228 + a, -100 - b, h) for a, b, h in ((-60, 0, D1), (60, 0, D1), (-50, 130, z - 8), (50, 130, z - 8), (-80, 0, z - 40), (80, 0, z - 40))], 'wet')


# ---------------------------------------------------------------- the pier
def pier():
    x0, x1, z = 520, 600, P; g = random.Random(3)
    for k in range(9):                                                             # y 60 .. -480
        y1 = 60 - k * 60; y0 = y1 - 60
        if k in (3,): continue
        m.box(x0, y0, z - 7, x1, y1, z, 'pile', 'pier')
    m.boards(x0, -180, x1, -180, z, '-y', 44, 5, 'pier', 4); m.boards(x0, -120, x1, -120, z, '-y', 40, 5, 'pier', 9) if False else m.boards(x0, -240, x1, -240, z, '+y', 34, 5, 'pier', 8)
    m.hull([(x, y, h) for x in (546, 586) for y, h in ((-112, z), (-112, z + 4), (-248, z + 3), (-248, z - 1))], 'planks'); m.hull([(x, y, h) for x in (522, 545) for y, h in ((-176, z - 2), (-172, z - 8), (-262, -88), (-258, -94))], 'pier')
    for y in (44, -60, -116, -244, -350, -462):
        for x in (x0 + 8, x1 - 8): m.rod((x, y, -170), (x, y, z + (40 if x < 560 or y in (44, -116, -244) else -6)), 7, 'pile', 6)
        m.box(x0 - 4, y + 8, z - 18, x1 + 4, y + 16, z - 7, 'pile'); m.beam((x0 + 4, y - 11, z - 16), (x1 - 4, y - 11, hz(560, min(y, 30)) + 4), 5, 6, 'pile')
    for a, b in ((52, -124), (-236, -470)): m.beam((x0 + 17, a, z + 34), (x0 + 17, b, z + 34), 4, 5, 'pile'); m.beam((x0 + 17, a, z + 18), (x0 + 17, b, z + 18), 3, 4, 'pile')

    # its head: a platform with a hut, a crane and stairs to the sand
    for a, b in ((-540, -480), (-600, -540), (-640, -600)): m.box(470, a, z - 7, 660, b, z, 'pile', 'pier')
    for x in (478, 566, 652):
        for y in (-488, -560, -632): m.rod((x, y, -200), (x, y, z + (38 if (x, y) not in ((652, -560), (478, -560), (566, -560)) else -6)), 8, 'pile', 6)
        m.box(x + 9, -640, z - 18, x + 16, -480, z - 7, 'pile')
    for a, b in (((470, -622), (660, -622)), ((642, -640), (642, -592)), ((488, -640), (488, -592))): m.beam((*a, z + 32), (*b, z + 32), 4, 5, 'pile'); m.beam((*a, z + 16), (*b, z + 16), 3, 4, 'pile')
    with m.frame(612, -512, 0): m.house(-38, -30, 34, 34, z, z + 92, {'w': [('open', 4, 46, z, 86)], 's': [('open', -4, 46, z, 86)], 'e': [('open', 2, 30, z + 40, 30)]}, t=5, out='cab1', inn='planks', jamb='wood', detail=True); [m.hull([(s * u, v, h) for v in (-38, 42) for u, h in ((44, z + 86), (44, z + 91), (0, z + 122), (0, z + 127))], 'slate') for s in (-1, 1)]; [m.hull([(u, v, h) for v in q for u, h in ((-38, z + 92), (34, z + 92), (-2, z + 118))], 'cab1') for q in ((-30, -25), (29, 34))]; m.lamp(0, 0, z + 92, 90, drop=8)
    m.beam((500, -610, z), (500, -610, z + 120), 10, 10, 'pile'); m.beam((500, -614, z + 112), (436, -664, z + 150), 7, 8, 'pile'); m.beam((500, -610, z + 50), (460, -644, z + 134), 5, 5, 'pile'); m.rod((438, -662, z + 146), (438, -662, z + 20), 1.5, 'iron', 4); m.crate(438, -662, z - 20, 40, 20)
    m.crate(540, -600, z, 40, 10); m.crate(582, -606, z, 32, 36, 'crate2'); m.crate(542, -598, z + 40, 28, 40); m.barrel(490, -500, z); bags(640, -600, 580, -602, z, 38, seed=71)
    zf = hz(820, -560); n = 13; m.stairs(660 + n * 12.4, -560, zf - 8, z, '-x', 56, run=12.4, rise=(z - zf + 8) / n, tread='pier', side='pile', solid=False, rail='l')
    # the gangway to the ship
    with m.frame(SHIP[0], SHIP[1], SHIP[2]): a, b = m.P(28, -106, D2), m.P(-28, -106, D2); c = m.P(0, -94, D2)
    m.hull([(p[0], p[1], D2 + d) for p in (a, b) for d in (1, -5)] + [(472, y, z + d) for y in (-576, -520) for d in (1, -5)], 'pile', 'pier')
    for p, y in ((a, -521), (b, -575)):
        for f in (.02, .5, .98): q = [p[0] + (472 - p[0]) * f, p[1] + (y - p[1]) * f, D2 + (z - D2) * f]; m.beam((*q[:2], q[2] - 4), (*q[:2], q[2] + 34), 4, 4, 'pile')
        m.beam((p[0], p[1], D2 + 32), (472, y, z + 32), 2.5, 2.5, 'wood')
    m.rod((380, -548, -170), (380, -548, 56), 8, 'pile', 6); m.box(374, -582, 48, 386, -514, 57, 'pile')


# ---------------------------------------------------------------- the sea wall
BW, BE = (-660, 110, math.degrees(math.atan2(100, 200))), (240, 110, math.degrees(math.atan2(-100, 240)))


def slit(x0, x1, y0, y1, z0, z1, flare=34, up=16, down=10):
    """An embrasure to -y: narrow inside (y1), wide outside (y0)."""
    m.carve([(x, y1 + 2, z) for x in (x0, x1) for z in (z0, z1)] + [(x, y0 - 2, z) for x in (x0 - flare, x1 + flare) for z in (z0 - down, z1 + up)], 'conc', 'conc', 'conc')


def ground():
    A, Bp, C_, D, Ee, F = WALL; Y = 372
    for q in ([A, Bp, (Bp[0], Y), (A[0], Y)], [Bp, C_, (C_[0], Y), (Bp[0], Y)], [C_, D, (D[0], Y), (C_[0], Y)], [D, Ee, (Ee[0], Y), (D[0], Y)], [Ee, F, (F[0], Y), (Ee[0], Y)]): m.ground(q, P, 'prom', side='wallc')
    m.ground(rect(W, Y, E, N), P, 'path', side='wallc'); m.ground(rect(-1000, 640, 1000, 770), P, 'street')
    m.ground(rect(-1000, 770, -500, 1000), P, 'grass'); m.ground(rect(200, 770, 1000, 1000), P, 'soil'); m.ground(rect(-1000, 372, -910, 640), P, 'grass'); m.ground(rect(880, 372, 1000, 640), P, 'grass'); m.ground(rect(-190, 770, 200, 1000), P, 'soil')
    # floors of the houses
    for r, t in (((-260, 372, 170, 640), 'tiles'), ((-250, 380, -98, 632), 'floor2'), ((-900, 390, -650, 620), 'floor2'), ((-560, 390, -330, 616), 'flag'), ((250, 390, 496, 600), 'tiles'), ((610, 384, 870, 616), 'floor'), ((-480, 790, -220, 966), 'conc')): m.ground(rect(*r), P, t)
    # bunkers: a block of concrete in each corner of the wall
    for (x, y, a), hw in ((BW, 128), (BE, 122)):
        with m.frame(x, y, a): m.ground([(-hw, -30), (hw, -30), (hw + 14, -4), (hw + 14, 150), (hw - 26, 186), (-hw + 26, 186), (-hw - 14, 150), (-hw - 14, -4)], 86, 'conc', side='conc')
    with m.frame(*BW): m.tunnel(-100, 0, 100, 156, BF, 62, 'bfloor', 'cdark', 'bceil'); slit(-52, 52, -30, 2, -24, 38, 36, 20, 8); m.carve([(x, y, z) for y in (100, 156) for x, a, b in ((-96, BF, 84), (-240, P, P + 130)) for z in (a, b)], 'conc', 'cdark')
    with m.frame(*BE):
        m.tunnel(-94, 0, 94, 150, BF, 58, 'bfloor', 'cdark', 'bceil'); m.carve([(x, y, z) for y in (96, 150) for x, a, b in ((90, BF, 80), (234, P, P + 130)) for z in (a, b)], 'conc', 'cdark')
        for a, b in ((-20, 12), (44, 76)): slit(a, b, -30, 2, -20, 12, 16, 10, 8)
        m.tunnel(-90, -34, -34, 4, BF, 40, 'bfloor', 'conc', 'conc')
    # the passage under the promenade, the ammunition, the way to the hotel
    m.tunnel(-640, 226, 250, 296, BF, 36, 'bfloor', 'bwall', 'bceil', arch=18); m.tunnel(-586, 292, -330, 430, BF, 34, 'bfloor', 'cdark', 'bceil'); m.tunnel(-60, 176, 10, 230, BF, 34, 'bfloor', 'cdark', 'bceil')
    m.carve([(x, y, z) for y in (312, 366) for x, a, b in ((-534, BF, 84), (-400, P, P + 130)) for z in (a, b)], 'conc', 'cdark')
    m.tunnel(-140, 292, -72, 350, BF, 34, 'flag', 'stone3', 'conc'); m.tunnel(-246, 344, -20, 520, BF, 34, 'flag', 'stone3', 'ceiling'); m.carve([(x, y, z) for y in (440, 504) for x, a, b in ((-26, BF, 36), (112, P, P + 112)) for z in (a, b)], 'flag', 'stone3')
    # the breach: wall, promenade and passage open to the sky
    m.carve([(x, y, z) for z, k in ((BF, 0), (62, 14)) for x, y in ((-300 - k, 140), (-182 + k, 140), (-176 + k, 238), (-206, 290 + k), (-268, 296 + k), (-306 - k, 236))], 'crater', 'chunk')
    # the pit of the flak gun, and the trench that goes from it to the garden
    m.carve([(x, y, z) for x, y in ngon(20, 886, 104, 8) for z in (P - TRN, P + 1)], 'duck', 'pile'); T = [(110, 900), (260, 860), (360, 930), (520, 880), (640, 930)]; w = 38
    for (ax, ay), (bx, by) in zip(T, T[1:]):
        L = math.dist((ax, ay), (bx, by)); d = ((bx - ax) / L, (by - ay) / L); n = (-d[1], d[0]); m.carve([(ax + d[0] * u + n[0] * s * (w + (z > P) * 6), ay + d[1] * u + n[1] * s * (w + (z > P) * 6), z) for u in (0, L) for s in (-1, 1) for z in (P - TRN, P + 1)], 'duck', 'pile')
    for x, y in T[1:-1]: m.carve([(a, b, z) for z, r in ((P - TRN, w * 1.08), (P + 1, w * 1.08 + 6)) for a, b in ngon(x, y, r, 6)], 'duck', 'pile')
    for x, y, a in ((20, 790, -90), (640, 930, 40), (-76, 900, 172)):
        with m.frame(x, y, a): m.carve([(u, s * 36, z) for s in (-1, 1) for u, z in ((-12, P - TRN), (-12, P + 1), (88, P + 1), (88, P))], 'soil', 'pile')
    for x, y, r, d, s in ((-760, 880, 72, 30, 5), (800, 870, 78, 32, 6), (-600, 704, 60, 26, 7), (-856, 274, 54, 24, 11), (770, 270, 78, 30, 12)):
        g = random.Random(s); A = [(math.pi * k / 3 + g.uniform(-.25, .25), r * g.uniform(.85, 1.12)) for k in range(6)]
        m.carve([(x + q * math.cos(a), y + q * math.sin(a), P + 1) for a, q in A] + [(x + q * .4 * math.cos(a), y + q * .4 * math.sin(a), P - d) for a, q in A], 'crater', 'crater', 'crater')
        for a, q in A: m.rock(x + q * 1.1 * math.cos(a + .4), y + q * 1.1 * math.sin(a + .4), P + 1, g.uniform(6, 13), 'crater', 7, seed=g.randrange(999), n=6)


def run(a, b, gaps, f):
    """Along a line, what is left between its gaps [(u0, u1)...]: f(point, point)."""
    L = math.dist(a, b); q = lambda u: (a[0] + (b[0] - a[0]) * u / L, a[1] + (b[1] - a[1]) * u / L); u = 0
    for g0, g1 in sorted(gaps) + [(L, L)]:
        if g0 - u > 12: f(q(u), q(min(g0, L)))
        u = max(u, g1)


def seawall():
    # parapet and foot; gaps: slipway, breach and its heap, stairs, pier, stairs of the east; the bunkers stand in the corners
    G = {0: [(610, 740), (764, 800)], 2: [(0, 26), (90, 262), (112, 392), (510, 654)], 4: [(0, 30), (156, 246), (338, 412)]}
    for i, (a, b) in enumerate(zip(WALL, WALL[1:])):
        if i % 2: continue
        an = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))
        def cap(p, q, an=an):
            with m.frame(p[0], p[1], an): L = math.dist(p, q); m.hull([(u, v, z) for u in (0, L) for v, z in ((-6, P - 6), (-6, P + 26), (-2, P + 30), (12, P + 30), (16, P + 26), (16, P - 2))], 'conc2')
        def foot(p, q, an=an):
            with m.frame(p[0], p[1], an):
                L = math.dist(p, q); m.hull([(u, v, z) for u in (0, L) for v, z in ((2, -120), (-26, -120), (-10, -14), (2, -4))], 'wallc')
                for u in range(70, int(L) - 20, 170): m.hull([(u + s * 9, v, z) for s in (-1, 1) for v, z in ((-46, -90), (-6, P - 8), (2, P - 8), (2, -90))], 'conc')
        run(a, b, G[i], cap); run(a, b, {0: [(600, 750)], 2: [(100, 390), (508, 656)], 4: [(300, 560)]}[i], foot)
    # bunkers: hoods, steps on the roof, camouflage
    for (x, y, a), hw, s0, s1 in ((BW, 128, -52, 52), (BE, 122, -24, 80)):
        with m.frame(x, y, a):
            m.hull([(u, v, z) for u in (-hw - 4, hw + 4) for v, z in ((-52, 60), (-52, 70), (-34, 92), (24, 98), (24, 86), (-28, 54))], 'conc'); m.hull([(u, v, z) for u in (-hw + 20, hw - 20) for v, z in ((30, 86), (44, 96), (120, 96), (140, 86))], 'conc'); bags(-hw + 10, 148, -hw + 90, 150, 86, 34, 24, seed=int(hw))
            for u0, u1 in ((-hw, s0 - 38), (s1 + 38, hw)): m.hull([(u, v, z) for u in (u0, u1) for v, z in ((-28, -90), (-46, -90), (-36, 40), (-28, 66))], 'conc') if hw > 125 else None
            for u in (-hw + 14, hw - 14): m.beam((u, -50, 74), (u * .92, -86, 40), 3, 3, 'iron')
    with m.frame(*BW): m.stairs(-242 + 146, 128, BF, P, '-x', 54, run=14.4, rise=10.8, tread='conc2', side='conc'); bags(150, 60, 160, 130, P, 46, seed=11); m.box(-30, 186, P, 30, 210, P + 26, 'conc'); m.box(-50, 150, P + 20, 50, 190, P + 38, 'conc') if False else None
    with m.frame(*BE): m.stairs(92, 123, BF, P, '+x', 52, run=14.2, rise=10.8, tread='conc2', side='conc'); m.box(-34, 184, P, 26, 208, P + 26, 'conc')
    # slipway: setts between two low walls, a boat on it
    x0, x1 = -946, -824; m.hull([(x, y, z) for x in (x0, x1) for y, z in ((62, P), (62, -120), (-170, -78), (-170, -120))], 'wallc', 'plaza')
    for x in (x0 - 12, x1): m.hull([(x + d, y, z) for d in (0, 12) for y, z in ((66, P + 14), (66, -120), (-150, -60), (-150, -120), (-130, -54))], 'conc2')
    with m.frame(-868, -30, 96, -12): rowboat(.52)
    # the heap of the breach (the way up) and what fell inside
    for q, z1 in (((-446, -308, -10), P + 2), ((-400, -326, -44), P - 14)): m.hull([(x, y, z) for x in q[:2] for y, z in ((q[2], -74), (150, z1), (176, z1), (176, -90))] + [(q[0] - 24, 120, -70), (q[1] + 16, 110, -70)], 'rubble')
    m.debris(-376, 60, 90, 14, -30, (5, 12)); m.debris(-236, 180, 60, 10, BF, (5, 13)); m.beam((-190, 170, 40), (-214, 110, -52), 14, 10, 'conc')
    for k in range(3): m.beam((-186, 176 + k * 24, 30), (-206 - k * 6, 176 + k * 24, 22), 1.6, 1.6, 'iron'); m.beam((-300, 170 + k * 26, 28), (-280 + k * 5, 172 + k * 26, 18), 1.6, 1.6, 'iron')
    m.box(-326, 306, P, -160, 328, P + 4, 'planks', 'duck')
    # the great stairs of the bay and those of the east, along the wall
    m.stairs(22, 26, BF, P, '+y', 118, run=15, rise=12, tread='conc2', side='conc')
    for s in (-1, 1): m.hull([(22 + s * u, y, z) for u in (60, 76) for y, z in ((18, -100), (18, BF + 26), (160, P + 28), (166, P + 28), (166, -100))], 'conc2'); m.prism(ngon(22 + s * 68, 14, 13, 8), -100, -14, 'conc2')
    m.box(700, -10, -110, 768, 62, P, 'wallc', 'conc2'); m.stairs(768 + 126, 26, BF, P, '-x', 66, run=14, rise=12, tread='conc2', side='wallc'); m.hull([(x, y, z) for y in (-14, -4) for x, z in ((700, P + 26), (768, P + 26), (900, BF + 26), (900, -110), (700, -110))], 'conc2')


@loose
def bags(x0, y0, x1, y1, z=0, h=40, t=28, seed=0):
    """A parapet of sandbags for less than Kit.sandbags: longer bags, their upper edges cut only in the top row."""
    g = random.Random(seed); L = math.hypot(x1 - x0, y1 - y0); rows = max(1, round(h / 15.5)); hh = h / rows
    with m.frame(x0, y0, math.degrees(math.atan2(y1 - y0, x1 - x0))):
        for k in range(rows):
            w = t * (1 - .1 * k) / 2; n = max(1, round(L / 62)); E_ = [0] + [L * (i + (.5 if k % 2 else 0)) / n for i in range(0 if k % 2 else 1, n)] + [L]
            for a, b in zip(E_, E_[1:]):
                j, q = g.uniform(-1.8, 1.8), g.uniform(-1, 1); top = [(p, s * (w - 4) + j, z + (k + 1) * hh + q) for p in (a + 3, b - 3) for s in (-1, 1)]
                m.hull([(p, s * w + j, z + k * hh) for p in (a, b) for s in (-1, 1)] + top, 'sandbag')


@loose
def rowboat(tilt=0):
    """A fishing boat, 150 long; tilt: how much it lies on its side."""
    R = [(-70, 20), (-20, 29), (30, 26), (62, 12), (76, 0)]; c, s = math.cos(tilt), math.sin(tilt); q = lambda u, v, z: (u, c * v - s * z, s * v + c * z)
    for (a, w), (b, v) in zip(R, R[1:]):
        for k in (-1, 1): m.hull([q(a, k * w, 34), q(a, k * (w - 4), 34), q(b, k * v, 34 + (b > 60) * 5), q(b, k * max(v - 4, 0), 34 + (b > 60) * 5), q(a, k * w * .55, 4), q(a, k * (w * .55 - 3), 6), q(b, k * v * .5, 4), q(b, k * max(v * .5 - 3, 0), 6)], 'boat')
    m.hull([q(a, k * w * .56, 4 + d) for a, w in R[:4] for k in (-1, 1) for d in (0, 4)], 'wood'); m.hull([q(-72, k * v, z) for k in (-1, 1) for v, z in ((20, 34), (11, 4))] + [q(-68, k * v, z) for k in (-1, 1) for v, z in ((20, 34), (11, 4))], 'wood')
    for u in (-34, 16): m.hull([q(u + d, k * 24, z) for d in (0, 10) for k in (-1, 1) for z in (24, 27)], 'wood')


def under():
    L = lambda x, y, z, l=130, c=(1, .84, .62): m.lamp(x, y, z, l * 1.3, c, 7)
    with m.frame(*BW):                                                             # the 50 mm gun of the west
        m.prism(ngon(0, 62, 40, 8), BF, BF + 10, 'conc', 'metal'); m.box(-16, 44, BF + 10, 16, 86, BF + 34, 'gunmetal'); [m.hull([(s * v, y, BF + z) for v in (14, 20) for y, z in ((38, 18), (88, 18), (74, 58), (50, 58))], 'steel') for s in (-1, 1)]; m.rod((0, 100, BF + 56), (0, -44, BF + 62), 7, 'gunmetal', 8, r2=5); m.hull([(v, y, BF + z) for v in (-40, 40) for y, z in ((28, 18), (33, 18), (40, 84), (35, 84))], 'steel')
        m.crate(76, 24, BF, 34, 6, 'ammo', 24); m.crate(74, 26, BF + 24, 30, 20, 'tnt', 22); m.barrel(-78, 26, BF); L(10, 120, 62)
    with m.frame(*BE):
        for x in (-4, 60): m.box(x - 18, 4, BF, x + 18, 26, BF + 34, 'conc'); m.rod((x, 26, BF + 46), (x, -30, BF + 48), 3, 'gunmetal', 6); m.box(x - 5, 20, BF + 38, x + 5, 44, BF + 50, 'gunmetal')
        m.crate(76, 70, BF, 32, 6, 'ammo', 24); m.chair(-60, 80, BF, 30); m.box(62, 58, BF + 24, 90, 74, BF + 42, 'radio'); L(0, 80, 58)
    m.rod((-560, 232, 14), (200, 232, 14), 4, 'iron', 6)
    for x in (-540, -400, -90, 60, 160): L(x, 262, 36, 105)
    for x in (-590, -330, -150, 120): m.box(x, 226, BF, x + 8, 236, 30, 'conc'); m.box(x, 286, BF, x + 8, 296, 30, 'conc')
    m.picture((-10, 296, 180), 22, -6, 60, 26, 'signp', 2); m.picture((-440, 296, 180), 70, -6, 60, 26, 'signm', 2)
    m.crate(-20, 190, BF, 38, 5, 'ammo', 26); m.crate(-22, 192, BF + 26, 30, 14, 'tnt', 24); m.bed(-10 + 0, 208 - 200, BF, 0) if False else None
    # ammunition: racks, and its stairs to the promenade
    for y in (396, 412): m.crate(-500 + (y - 396) * 5, 408, BF, 34, 4, 'ammo', 24); m.crate(-499 + (y - 396) * 5, 407, BF + 24, 32, 9, 'tnt', 22)
    m.stairs(-528, 339, BF, P, '+x', 52, run=13.4, rise=12, tread='conc2', side='conc'); m.railing(-470, 308, -404, 308, P, 34, 'iron'); m.crate(-360, 330, BF, 38, 9, 'ammo', 26); L(-440, 400, 34, 110)
    # cellar: wine, barrels, the stairs to the hotel
    m.stairs(-26, 472, BF, P, '+x', 62, run=14, rise=12, tread='stepstone', side='stone3')
    for y in (380, 440): m.shelf(-246, y, BF, 56, 18, 80, 90, 'dday/base_wine')
    m.barrel(-200, 500, BF, 15, 44); m.barrel(-168, 502, BF, 15, 44); m.barrel(-186, 498, BF + 44, 13, 34); m.table(-120, 430, BF, 60, 34, tip=True, angle=30); m.crate(-44, 372, BF, 34, 10); L(-150, 430, 34, 130)
    for x in (-160, -60): m.box(x - 8, 420, BF, x + 8, 436, 34, 'stone3') if x < -100 else None


# ---------------------------------------------------------------- the houses
def win(c, z, w=46, h=66, **k): return ('win', c, w, z + 36, h, k)
def dr(c, z, w=64, h=100, **k): return ('door', c, w, z, h, k)
def hol(c, z, w=100, h=108, s=1): return ('hole', c, w, z, h, dict(seed=s))


def hotel():
    x0, x1, y0, y1 = -260, 170, 372, 640; o = dict(out='white2', inn='paper', base=(28, 'trim')); AW = lambda c, z: ('arch', c, 58, z + 24, 86)
    m.house(x0, y0, x1, y1, P, F1 - 12, {'s': [AW(-212, P), AW(-140, P), dr(-46, P, 84, 108), win(36, P), hol(118, P, 96, 112, 21)], 'e': [win(440, P), hol(580, P, 96, 104, 4)], 'n': [dr(-64, P, leaf=80), win(-190, P, shutters=False), win(60, P, shutters=False)], 'w': [win(440, P), dr(556, P)]}, **o)
    m.house(x0, y0, x1, y1, F1 - 12, F2z - 10, {'s': [win(-214, F1), dr(-120, F1), win(-36, F1), win(40, F1), hol(122, F1, 90, 112, 33)], 'e': [('open', 482, 62, F1, 98), win(580, F1)], 'n': [win(-200, F1, shutters=False, panes=False), win(20, F1, shutters=False), hol(110, F1, 92, 104, 6)], 'w': [win(440, F1, shutters=False), win(560, F1, shutters=False, panes=False)]}, **{**o, 'base': None})
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, F1, 12, [(-192, 512, -74, 566), (76, 388, 154, 470)], 'floor', 'ceiling', 'wood')
    m.boards(76, 388, 78, 470, F1, '+x', 46, seed=6); m.boards(76, 470, 154, 472, F1, '-y', 40, seed=7); m.beam((90, 470, F1 - 12), (140, 398, P + 6), 9, 11, 'wood')
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, F2z, 12, [(-132, 572, -8, 624), (40, 388, 154, 440)], 'concrete', 'ceil2', 'wood', None)
    m.mound(124, 408, 50, 42, 'rubble', P, ry=30, seed=5, bits=4)
    m.stairs(-66, 539, P, F1, '-x', 52, run=14, rise=16, rail='r'); m.railing(-74, 567, -186, 567, F1, 34); m.railing(-72, 511, -72, 567, F1, 34)
    m.stairs(-188, 598, F1, F2z, '+x', 50, run=15, rise=12, solid=False); m.railing(-132, 570, -10, 570, F2z, 34); m.railing(-134, 570, -134, 624, F2z, 34)
    [m.box(-28, y, P, 92, y + 5, F1 - 12, 'wood', detail=True) for y in (435, 503)]; m.box(-31, 435, P, -28, 508, F1 - 12, 'wood', detail=True)
    m.part((-98, 388), (-98, 510), P, F1 - 12, [dr(476, P, leaf=80), ('hole', 416, 56, P + 40, 60, dict(seed=8))], tex='paper'); m.part((-244, 510), (-98, 510), F1, F2z - 12, [dr(-220, F1), hol(-140, F1, 74, 100, 15)], tex='paper2'); m.part((-60, 388), (-60, 500), F1, F2z - 12, [dr(462, F1)], tex='paper2')
    # balcony over the promenade, with its door
    m.box(-206, 312, F1 - 10, -34, 372, F1, 'trim', 'stepstone'); [m.hull([(x + a, 372, z) for a in (-5, 5) for z in (F1 - 46, F1 - 10)] + [(x + a, 320, F1 - 10) for a in (-5, 5)], 'trim') for x in (-196, -120, -44)]
    for a, b, c, d in ((-204, 314, -90, 314), (-204, 314, -204, 370), (-36, 314, -36, 370)): m.railing(a, b, c, d, F1, 36, 'iron', 24)
    bags(-198, 326, -130, 326, F1, 36, 22, seed=41)
    # roof: a parapet that the shells have bitten, a hut over the stairs, water tank
    for a, b, k in (((x0, y0), (x1 - 100, y0), 3), ((x1, y0 + 90), (x1, y1), 4), ((x1, y1), (x0, y1), 5), ((x0, y1), (x0, y0), 6)): L = math.dist(a, b); m.wall(a, b, F2z - 10, F2z + 40, 12, 'white2', 'concrete', top=[(u, F2z + z) for u, z in jag(L, 14, 40, 84, k, (40, 40 if k != 3 else 8))], detail=True, cap='trim')
    bags(-200, 410, -120, 410, F2z, 34, seed=42); m.chimney(-228, 560, F2z, F2z + 80); m.prism(ngon(-40, 460, 26, 8), F2z + 40, F2z + 86, 'steel'); [m.beam((-40 + a * 17, 460 + b * 17, F2z), (-40 + a * 17, 460 + b * 17, F2z + 40), 5, 5, 'wood') for a in (-1, 1) for b in (-1, 1)]; m.crate(60, 560, F2z, 40, 12); m.box(-244, 430, F2z, -236, 500, F2z + 60, 'planks') if False else None; pass
    # furniture
    with m.frame(62, 610, 0): m.box(0, -20, P, 88, 0, P + 42, 'planks', 'wood')
    m.shelf(106, 624, P + 0, 76, 14, 84, 0, 'dday/base_wine2'); m.table(-200, 430, P, 64, 40, tip=True, angle=20); m.table(-150, 420, P, 54, 40); m.chair(-150, 452, P, 0); m.table(-190, 590, P, 60, 38)
    m.bed(-140, 440, F1, 90); m.shelf(-244, 480, F1, 50, 16, 84, 90); m.shelf(10, 624, F1, 60, 16, 84, 0); m.debris(100, 520, 40, 9, F1)
    for x, y, z, l in ((-170, 440, F1 - 12, 140), (-40, 430, F1 - 12, 130), (60, 560, F1 - 12, 130), (-170, 440, F2z - 12, 120), (-20, 540, F2z - 12, 120), (-190, 560, F2z - 12, 100)): m.lamp(x, y, z, l)
    m.lantern((x0, y0, 0), 168, P + 92, 140); m.box(-170, y0 - 5, F1 + 100, 60, y0, F1 + 128, 'trim'); m.picture((x0, y0, 0), 208, F1 + 102, 100, 24, 'carentan/sign_dupasquet', 6)


def villa():
    """West: a villa with timbers, a bow window and stairs behind."""
    x0, x1, y0, y1 = -900, -650, 390, 620; o = dict(inn='paper2', base=(26, 'trim'))
    m.house(x0, y0, x1, y1, P, F1 - 12, {'s': [win(-856, P), dr(-780, P, leaf=80), ('open', -702, 76, P + 30, 80)], 'e': [win(450, P), dr(560, P)], 'n': [dr(-700, P, leaf=70), win(-800, P, shutters=False)], 'w': [win(450, P), hol(560, P, 84, 106, 9)]}, out='red', **o)
    m.house(x0, y0, x1, y1, F1 - 12, F2z - 6, {'s': [dr(-780, F1), win(-702, F1)], 'e': [hol(470, F1, 110, 112, 14), win(570, F1)], 'n': [dr(-724, F1), win(-840, F1, shutters=False)], 'w': [win(480, F1, shutters=False), win(570, F1, shutters=False)]}, out='house3', **{**o, 'base': None})
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, F1, 12, [(-884, 444, -836, 553)], 'floor2', 'ceiling', 'wood'); m.stairs(-860, 561, P, F1, '-y', 46, run=13, rise=16, rail='l'); m.railing(-834, 492, -834, 553, F1, 34); m.railing(-884, 555, -836, 555, F1, 34)
    m.part((-800, 500), (-666, 500), P, F1 - 12, [dr(-740, P)], tex='paper'); m.part((-770, 510), (-770, 604), F1, F2z - 6, [dr(556, F1, leaf=70)], tex='paper')
    m.roof(x0, y0, x1, y1, F2z - 6, 120, 'x', 14, 7, holes=[(0, 150, 226, .1, .8)], gable='house3', rafters=0, tex='slate', gops=(None, [m.op(115, 40, F2z + 24, 44)])); m.chimney(-830, 560, F2z + 40, F2z + 150)
    # bow window, balcony over it
    Q = [(-744, 390), (-730, 356), (-674, 356), (-660, 390)]
    for a, b in zip(Q, Q[1:]): L = math.dist(a, b); m.wall(a, b, P, P + 116, 8, 'red', 'paper2', [m.op(L / 2, min(L - 12, 40), P + 36, 60)], detail=True)
    m.prism(Q, P + 116, P + 124, 'trim'); m.box(-820, 340, F1 - 10, -650, 390, F1, 'trim', 'floor2'); m.railing(-818, 342, -652, 342, F1, 34, 'wood', 32); m.railing(-818, 342, -818, 388, F1, 34, 'wood', 32); m.railing(-652, 342, -652, 388, F1, 34, 'wood', 32); [m.beam((x, 344, P), (x, 344, F1 - 10), 8, 8, 'wood') for x in (-814, -756)]
    m.box(-760, 620, F1 - 10, -690, 676, F1, 'wood', 'planks'); m.stairs(-900 + 0, 650, P, F1, '+x', 46, run=11.7, rise=12, solid=False, rail='r'); [m.beam((x, 670, P), (x, 670, F1 - 10), 8, 8, 'wood') for x in (-756, -694)]; m.railing(-690, 624, -690, 674, F1, 34); m.railing(-760, 675, -692, 675, F1, 34)
    m.table(-740, 450, P, 64, 40); m.chair(-700, 460, P, 90); m.shelf(-790, 604, P, 60, 16, 84, 0); m.bed(-690, 580, P + 0, 0) if False else m.table(-690, 560, P, 50, 34, tip=True, angle=80); m.shelf(-820, 604, F1, 60, 16, 84, 0); pass
    for x, y, z in ((-760, 440, F1 - 12), (-740, 560, F1 - 12), (-760, 440, F2z - 8), (-710, 560, F2z - 8)): m.lamp(x, y, z, 130)


def ruin():
    x0, x1, y0, y1 = -560, -330, 390, 616; o = dict(out='warm', inn='stain'); T = lambda *q: [(u, P + z) for u, z in q]
    m.house(x0, y0, x1, y1, P, P + 270, {'s': [win(-520, P, shutters=False), hol(-410, P, 120, 116, 3)], 'e': [dr(470, P), win(570, P, shutters=False)], 'n': [win(-510, P, shutters=False), win(-510, F1, shutters=False, panes=False)], 'w': [hol(560, P, 90, 108, 7), win(450, P), win(450, F1)]},
            {'s': T((0, 250), (30, 244), (38, 190), (92, 170), (100, 122), (190, 128), (198, 70), (230, 60)), 'e': T((0, 60), (40, 84), (48, 130), (120, 126), (130, 104), (190, 110), (226, 160)), 'n': T((0, 160), (60, 150), (70, 128), (120, 170), (128, 226), (230, 270)), 'w': T((0, 270), (70, 262), (78, 230), (150, 236), (160, 256), (226, 250))}, **o)
    m.slab(x0 + 16, y0 + 16, -436, y1 - 16, F1, 12, [(-486, 406, -436, 470)], 'floor', 'ceiling', 'wood'); m.boards(-486, 406, -484, 470, F1, '+x', 30, seed=4)
    m.hull([(x, y, z) for x, k in ((-446, 0), (-392, 0), (-352, 1)) for y, z in ((424 + k * 40, P - 2), (424 + k * 40, P + 1), (598, F1 - 3 - k * 90), (598, P - 2))], 'rubble'); m.debris(-450, 480, 90, 14, P); m.beam((-430, 440, P + 4), (-540, 480, P + 126), 11, 12, 'wood'); m.chimney(-540, 604 - 12, F1, P + 300, 30, 22)
    m.table(-500, 440, P, 60, 36, tip=True, angle=30); m.shelf(-544, 500, F1, 50, 16, 80, 90); m.bed(-524, 560, F1, 0); m.crate(-480, 590, P, 34, 12)


def cafe():
    x0, x1, y0, y1 = 250, 496, 390, 600; o = dict(inn='plaster')
    m.house(x0, y0, x1, y1, P, F1 - 12, {'s': [('open', 298, 60, P + 30, 82), dr(372, P, 60, 104), ('open', 446, 62, P + 30, 82)], 'e': [dr(430, P)], 'n': [dr(300, P, leaf=80), win(400, P)], 'w': [win(430, P), dr(550, P)]}, out='ochre', **o)
    m.house(x0, y0, x1, y1, F1 - 12, F2z - 40, {'s': [win(300, F1), dr(372, F1), win(446, F1)], 'e': [win(440, F1), hol(550, F1, 80, 104, 24)], 'n': [win(300, F1, shutters=False), win(440, F1, shutters=False, panes=False)], 'w': [('open', 482, 62, F1, 92), win(420, F1, shutters=False)]}, out='ochre', **{**o, 'base': None})
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, F1, 12, [(432, 452, 480, 560)], 'floor', 'planks', 'wood'); m.stairs(456, 443, P, F1, '+y', 46, run=13, rise=16); m.railing(430, 452, 430, 540, F1, 34); m.railing(432, 450, 480, 450, F1, 34)
    m.roof(x0, y0, x1, y1, F2z - 40, 110, 'y', 14, 7, holes=[(1, 90, 170, .12, .9)], gable='ochre', rafters=0); m.chimney(290, 560, F2z, F2z + 120)
    m.part((266, 500), (430, 500), F1, F2z - 40, [dr(340, F1)], tex='paper'); m.box(282, 520, P, 380, 542, P + 42, 'planks', 'wood'); m.shelf(330, 584, P, 90, 16, 90, 0, 'dday/base_wine2'); m.shelf(410, 584, P, 60, 16, 90, 0, 'dday/base_wine')
    m.table(300, 450, P, 40, 40); m.chair(336, 440, P, 60, True); m.table(390, 450, P, 40, 40, tip=True, angle=30); m.bed(300, 560, F1, 90)
    # terrace: awning, tables and chairs on the promenade
    m.hull([(x, y, z) for x in (262, 484) for y, z in ((392, P + 128), (392, P + 132), (338, P + 108), (338, P + 104))], 'awn'); [m.beam((x, 340, P), (x, 340, P + 106), 4, 4, 'iron') for x in (266, 480)]
    m.table(290, 356, P, 36, 36); m.table(440, 350, P, 36, 36, tip=True, angle=50); m.chair(330, 350, P, 80)
    # planks from its window to the hotel, over the street
    m.hull([(x, y, z) for y in (456, 482) for x, z in ((158, F1), (158, F1 + 4), (264, F1 + 1), (264, F1 + 5))], 'planks'); m.hull([(x, y, z) for y in (484, 508) for x, z in ((156, F1 + 1), (156, F1 + 5), (266, F1 - 1), (266, F1 + 3))], 'duck'); m.railing(170, 454, 250, 454, F1, 32, 'wood', 40)
    for x, y, z in ((330, 440, F1 - 12), (330, 560, F1 - 12), (340, 440, F2z - 44), (330, 550, F2z - 44)): m.lamp(x, y, z, 130)


def house():
    """East: the house of the Queen's Own Rifles, two gables to the sea."""
    x0, x1, y0, y1 = 610, 870, 384, 616; o = dict(inn='paper'); c = 740
    m.house(x0, y0, x1, y1, P, F1 - 12, {'s': [win(650, P, 60), dr(720, P, leaf=80), hol(812, P, 100, 108, 40)], 'e': [win(460, P), dr(560, P)], 'n': [dr(820, P), win(680, P)], 'w': [dr(440, P, leaf=80), win(560, P)]}, out='brickb', **o)
    m.house(x0, y0, x1, y1, F1 - 12, F2z - 10, {'s': [win(650, F1, 60), win(720, F1), hol(806, F1, 90, 104, 41)], 'e': [win(450, F1, shutters=False), win(560, F1, shutters=False)], 'n': [win(660, F1, panes=False), dr(770, F1)], 'w': [win(440, F1), hol(550, F1, 90, 104, 42)]}, out='house3', **{**o, 'base': None})
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, F1, 12, [(626, 454, 674, 563), (760, 400, 854, 450)], 'floor2', 'ceiling', 'wood'); m.boards(760, 450, 854, 452, F1, '-y', 40, seed=9); m.stairs(650, 446, P, F1, '+y', 46, run=13, rise=16); m.railing(676, 454, 676, 545, F1, 34); m.railing(626, 452, 674, 452, F1, 34)
    m.part((c, 400), (c, 600), P, F1 - 12, [dr(440, P), hol(550, P, 80, 104, 43)], tex='paper2'); m.part((c + 10, 510), (854, 510), F1, F2z - 10, [dr(800, F1, leaf=80)], tex='paper2')
    for a, b, h in ((x0, c, (1, 30, 110, .5, 1.01)), (c, x1, (0, 0, 90, .1, .8))): m.roof(a, y0, b, y1, F2z - 10, 104, 'y', 8, 7, holes=[h], gable='house3', rafters=0, tex='roof', ends=(1, 1))
    m.box(734, 616, F1 - 10, 860, 672, F1, 'wood', 'planks'); m.stairs(734 - 144, 644, P, F1, '+x', 46, run=12, rise=12, solid=False, rail='r'); [m.beam((x, 668, P), (x, 668, F1 - 10), 8, 8, 'wood') for x in (740, 854)]; m.railing(736, 671, 858, 671, F1, 34); m.railing(859, 618, 859, 670, F1, 34)
    m.mound(806, 440, 60, 40, 'rubble', P, seed=44, bits=8); m.table(700, 550, P, 64, 40); m.shelf(790, 600, P, 60, 16, 84, 0); m.table(810, 540, P, 50, 34, tip=True, angle=-30); m.bed(700, 440, F1, 90); m.shelf(724, 550, F1, 60, 14, 84, -90) if False else None; m.bed(830, 560, F1, 0)
    for x, y, z in ((690, 500, F1 - 12), (800, 540, F1 - 12), (700, 470, F2z - 12), (800, 560, F2z - 12)): m.lamp(x, y, z, 130)


def garage():
    x0, x1, y0, y1 = -480, -220, 790, 966; H = P + 128; m.house(x0, y0, x1, y1, P, H, {'s': [('open', -400, 118, P, 112), win(-280, P, shutters=False)], 'e': [dr(900, P), win(830, P, shutters=False)], 'n': [win(-430, P, shutters=False), dr(-300, P)], 'w': [hol(880, P, 96, 104, 50)]}, out='red', inn='stain', t=14, detail=True)
    m.hull([(x, y, z) for x in (x0 - 10, x1 + 10) for y, z in ((y0 - 14, H + 30), (y0 - 14, H + 36), (y1 + 10, H), (y1 + 10, H + 6))], 'dday/crate2' if False else 'slate', bottom='planks'); m.wall((x0, y0), (x1, y0), H, H + 30, 14, 'red', 'stain', detail=True); [m.hull([(x + d, y, z) for d in (0, 14) for y, z in ((y0 + 14, H), (y1, H), (y0 + 14, H + 28))], 'red') for x in (x0, x1 - 14)]
    with m.frame(-390, 880, 82, P):                                                # a truck without its engine
        m.box(-84, -28, 24, 20, 28, 30, 'gunmetal'); [m.box(-84, s * 28 - 2, 30, 20, s * 28 + 2, 52, 'planks') for s in (-1, 1)]; m.box(24, -26, 20, 58, 26, 54, 'us'); m.hull([(u, v, z) for v in (-24, 24) for u, z in ((26, 54), (54, 54), (28, 80), (48, 80))], 'us'); m.box(58, -20, 22, 92, 20, 40, 'us'); [m.wheel((x, s * 30 - 5, 16), (x, s * 30 + 5, 16)) for x in (-62, -30, 78) for s in (-1, 1)]
    m.table(-260, 950, P, 70, 30); m.shelf(-250, 830, P, 60, 16, 84, -90, 'dday/base_table') if False else m.crate(-250, 826, P, 40, 6); m.barrel(-460, 940, P); m.barrel(-432, 944, P); m.barrel(-458, 914, P, lying=80); m.lamp(-300, 880, H + 6, 140, drop=14); m.lamp(-430, 830, H + 14, 120, drop=14)


# ---------------------------------------------------------------- streets and gardens
def far_window(f, u, z, w, h, tex='win', **k): m.picture(f, u, z, w, h, tex, 3)


def streets():
    # the promenade: huts, lamps, benches, sandbags, a truck, tank traps
    for x, y, a, t, k in ((-500, 200, 12, 'cab1', 0), (410, 240, 100, 'cab3', 0), (640, 210, 170, 'cab1', 0), (560, 300, 40, 'cab3', 0), (930, 200, -80, 'cab2', 0), (-160, 210, 160, 'cab2', 0)): cabin(x, y, P, a, t, tilt=k)
    for x, y in ((-700, 326), (-600, 300), (-150, 180), (180, 330), (470, 240)): m.post(x, y, 140, 130, (1, .85, .62), P, lit=x != -150)
    for a, b, c, d, s in ((-620, 330, -560, 352, 1), (100, 330, 160, 300, 3), (300, 250, 370, 230, 4), (500, 170, 600, 170, 5), (-960, 180, -900, 200, 7), (-450, 262, -390, 256, 8)): bags(a, b, c, d, P, 38, 28, seed=90 + s)
    for x, y, a in ((-780, 200, 10), (-740, 160 + 90, 50), (500, 90, 30)): hog(x, y, 42, a, P)
    for x, y, a in ((90, 220, 90), (-660, 340, 0)):
        with m.frame(x, y, a, P): m.box(-32, -8, 15, 32, 8, 19, 'wood'); m.box(-32, 8, 22, 32, 11, 38, 'wood'); [m.box(u - 2, -7, 0, u + 2, 10, 36, 'iron') for u in (-26, 26)]
    with m.frame(850, 250, 158, P):                                                # a truck on its side
        m.box(-88, -4, 0, 20, 4, 60, 'gunmetal'); m.box(-88, 4, 0, 16, 44, 4, 'planks'); m.box(-88, 4, 56, 16, 44, 60, 'planks'); m.box(24, -4, 2, 66, 50, 58, 'us'); m.box(66, 0, 8, 104, 34, 50, 'us'); [m.wheel((x, -16, z), (x, -6, z)) for x in (-62, -28, 84) for z in (2 + 15, 50)]
    # both ends of the promenade: rubble and dragon's teeth; the houses go on
    for s in (-1, 1):
        for i in range(4): x, y = s * 1024, 92 + i * 62; m.hull([(x + a * q, y + b * q, z) for q, z in ((24, P - 2), (9, P + 52)) for a in (-1, 1) for b in (-1, 1)], 'conc2')
        m.mound(s * 1050, 340, 90, 60, 'rubble', P, seed=70 + s, bits=8); m.beam((s * 1014, 80, P + 62), (s * 1016, 330, P + 58), 3, 3, 'iron')
        xs = sorted((s * 1000, s * 1040)); m.clip(xs[0], 40, P, xs[1], 400, 800)
        m.fake = far_window
        for k in range(2): x = s * (1010 + k * 280); a, b = sorted((x, x + s * 270)); m.facade((a, 372), (b, 372), P + 250 - k * 20, 80, 90, ('stain', 'brickb')[k], ('slate', 'roof')[k], ((P + 44, 60), (P + 176, 60)), 3 - k, 44, door=None if k else 1, seed=4 + k + s, zb=P)
    del m.fake
    # alleys: walls between the houses
    m.wall((-650, 470), (-560, 470), P, P + 80, 14, 'field', 'field', [m.op(46, 64, P - 2, 90)], top=[(0, P + 80), (90, P + 64)], detail=True, cap='trim'); m.wall((496, 560), (610, 560), P, P + 84, 14, 'field', 'field', [m.op(60, 70, P - 2, 100)], top=[(0, P + 84), (114, P + 70)], detail=True, cap='trim')
    m.crate(210, 610, P, 40, 14); m.crate(200, 420, P, 34, 30, 'crate2'); m.barrel(232, 580, P); m.crate(-300, 600, P, 40, 8); m.barrel(-290, 420, P); m.crate(550, 440, P, 42, 20); m.crate(-600, 590, P, 40, 30); bags(470, 640, 530, 632, P, 38, seed=31)
    # back street: barricades that break it
    tank(330, 706, P - 2, 196, 60, 0, .02, 'de', .04); bags(-130, 660, -130, 740, P, 44, seed=32); bags(130, 690, 130, 766, P, 44, seed=33); m.mound(-560, 660, 74, 44, 'rubble', P, seed=34, bits=8); m.crate(-880, 720, P, 44, 10); hog(-720, 700, 42, 14, P); m.mound(900, 690, 70, 40, 'rubble', P, seed=35, bits=8); m.table(-330, 700, P, 70, 40, tip=True, angle=60); m.crate(-296, 730, P, 38, 24)
    for x, y in ((-680, 760), (-200, 650), (400, 640)): m.post(x, y, 140, 140, (1, .85, .62), P)


def gardens():
    # north west: kitchen garden with a glasshouse
    x0, x1, y0, y1 = -960, -820, 800, 940
    for x in (x0, x1):
        for y in np.linspace(y0, y1, 4): m.box(x - 3, y - 3, P, x + 3, y + 3, P + 84, 'white'); m.beam((x, y, P + 82), ((x0 + x1) / 2, y, P + 122), 5, 5, 'white')
        for y in np.linspace(y0, y1, 4)[:-1]: m.box(x - 5, y + 3, P, x + 5, y + 44, P + 30, 'brickb') if not (x == x1 and 840 < y < 860) else None
        m.beam((x, y0, P + 82), (x, y1, P + 82), 5, 5, 'white')
    m.beam(((x0 + x1) / 2, y0, P + 122), ((x0 + x1) / 2, y1, P + 122), 5, 5, 'white'); m.box(-900, 820, P, -880, 920, P + 28, 'wood', 'earth'); m.box(-950, 920, P, -900, 940, P + 30, 'brickb') if False else None
    for k in range(3): m.hull([(x, y, z) for x in (-740 + 10, -560) for y, z in ((800 + k * 60 - 14, P - 2), (800 + k * 60 + 14, P - 2), (800 + k * 60, P + 12))], 'earth')
    for i, (a, b, c, d) in enumerate(((-960, 780, -860, 780), (-780, 780, -620, 782), (-540, 790, -520, 900), (-800, 960, -640, 965))): m.hedge(a, b, c, d, P, 70, 40, seed=40 + i)
    m.prism(ngon(-660, 930, 34, 10), P, P + 34, 'field', 'black'); [m.beam((-660 + s * 30, 930, P + 30), (-660 + s * 30, 930, P + 96), 6, 6, 'wood') for s in (-1, 1)]; m.rod((-696, 930, P + 88), (-624, 930, P + 88), 5, 'wood', 6); m.grown(-580, 850, 3, P + 6); m.grown(-980 + 10, 700 - 60, 1, P)
    # flak: the gun, its bags, its shells
    x, y, z = 20, 886, P - TRN; m.clip(x - 30, y - 30, z, x + 30, y + 30, z + 170); m.prism(ngon(x, y, 30, 8), z, z + 12, 'gunmetal'); m.box(x - 14, y - 14, z + 12, x + 14, y + 14, z + 50, 'gunmetal'); m.rod((x + 8, y + 26, z + 48), (x - 34, y - 110, z + 140), 6, 'gunmetal', 8, r2=4); m.hull([(x + a, y + b, z + c) for a in (-44, 44) for b, c in ((-30, 20), (-25, 20), (-14, 84), (-19, 84))], 'steel'); m.rod((x + 14, y + 46, z + 26), (x + 4, y + 14, z + 48), 9, 'steel', 7)
    for a0 in range(-60, 300, 40):
        if a0 in (-20, 140, 180, 260): continue
        a, b = math.radians(a0), math.radians(a0 + 34); bags(x + 122 * math.cos(a), y + 122 * math.sin(a), x + 122 * math.cos(b), y + 122 * math.sin(b), P, 30, 24, seed=100 + a0)
    m.crate(-16, 962, z, 32, 20, 'ammo', 24); m.crate(-14, 960, z + 24, 28, 34, 'ammo', 22); m.crate(80, 940, z, 30, 12, 'tnt', 22)
    # the trench: posts, bags, a roof over one of its bends
    T = [(110, 900), (260, 860), (360, 930), (520, 880), (640, 930)]
    for (ax, ay), (bx, by) in zip(T, T[1:]):
        L = math.dist((ax, ay), (bx, by)); d = ((bx - ax) / L, (by - ay) / L); n = (-d[1], d[0])
        with m.frame(ax, ay, math.degrees(math.atan2(by - ay, bx - ax))): m.box(L * .4, -38, P - TRN, L * .4 + 58, -16, P - TRN + 30, 'pile', 'duck')      # a step to shoot from, and to climb out
        for u in (L * .3, L * .84):
            for s in (-1, 1): p = (ax + d[0] * u + n[0] * s * 39, ay + d[1] * u + n[1] * s * 39); m.beam((*p, P - TRN - 2), (p[0] + n[0] * s * 4, p[1] + n[1] * s * 4, P + 10), 7, 7, 'wood')
    for x in range(330, 396, 13): m.rod((x, 872, P + 31), (x + 2, 990, P + 32), 6.5, 'pile', 6)
    [m.rod((318, y, P + 18), (408, y, P + 18), 7, 'pile', 6) for y in (880, 982)]
    bags(170, 830, 230, 820, P, 34, seed=51); bags(420, 860, 480, 836, P, 34, seed=52)
    # north east: orchard, hens' shed, walls with gaps
    for (a, b, c, d), k in (((430, 770, 560, 770), 1), ((640, 770, 760, 770), 2), ((840, 772, 1000, 772), 3), ((720, 830, 720, 940), 4), ((-180, 772, -60, 772), 5), ((200, 772, 200, 820), 6), ((900, 384, 1000, 384), 7), ((-1000, 384, -930, 384), 8)): L = math.dist((a, b), (c, d)); m.wall((a, b), (c, d), P - 2, P + 84, 14, 'field', 'field', top=[(u, P + z) for u, z in jag(L, 44, 84, 84, k, (74, 50))], detail=True, cap='trim')
    for x, y, k in ((660, 830, 1), (900, 940, 3), (860, 800, 1), (480, 970, 1), (940, 420, 3), (950, 590, 1), (-960, 430, 3), (-950, 560, 1)): m.grown(x, y, k, P)
    with m.frame(920, 860, -14, P): m.house(-50, -40, 50, 40, 0, 88, {'s': [('open', -14, 52, 0, 82)], 'w': [('open', 6, 50, 0, 82)]}, t=6, out='planks', inn='planks', jamb='wood', detail=True); m.hull([(u, v, z) for u in (-60, 60) for v, z in ((-50, 82), (-50, 88), (50, 100), (50, 106))], 'slate'); m.crate(26, 18, 0, 32, 10); m.lamp(0, 0, 88, 80, drop=6)
    m.crate(580, 830, P, 38, 15); m.barrel(610, 850, P); m.fence(740, 965, 860, 975, P, 56, seed=5)
    for i, (a, b, c, d) in enumerate(((-1000 + 24, 470, -976, 620), (976, 440, 976, 766))): m.hedge(a, b, c, d, P, 84, 44, seed=60 + i)


def fleet():
    for x, y, a, k in ((-950, -2050, 4, 1.2), (200, -2220, -6, 1.6), (1050, -1980, 10, 1.1), (-1900, -2180, 14, 1.4)):
        with m.frame(x, y, a, SEA):
            m.hull([(u * k, v * k, z * k) for u, v, z in ((-150, -20, 26), (-150, 20, 26), (120, 22, 30), (120, -22, 30), (172, 0, 40), (-140, 14, -10), (-140, -14, -10), (130, 12, -10), (130, -12, -10))], 'far'); m.box(-90 * k, -14 * k, 26 * k, 20 * k, 14 * k, 52 * k, 'far'); m.box(-30 * k, -11 * k, 52 * k, 10 * k, 11 * k, 78 * k, 'far'); m.rod((-50 * k, 0, 50 * k), (-54 * k, 0, 96 * k), 9 * k, 'far', 7); m.beam((0, 0, 70 * k), (-2, 0, 140 * k), 3, 3, 'far'); m.beam((90 * k, 0, 28 * k), (88 * k, 0, 90 * k), 3, 3, 'far')
    for x, y, z, tx, ty, tz in ((-820, -1800, 520, -980, -2050, -70), (430, -1950, 600, 230, -2220, -50), (1200, -1700, 480, 1070, -1980, -80)): balloon(x, y, z, 1.4); m.rod((x, y, z - 30), (tx, ty, tz), 1.2, 'iron', 4)


def edges():
    m.fake = far_window
    # houses that close the village
    R = [((-1000, 1000), (-760, 1000), 'warm', 'slate', 3), ((-760, 1000), (-500, 1000), 'brickb', 'roof', 3), ((-500, 1000), (-180, 1000), 'stain', 'slate', 4), ((-180, 1000), (60, 1000), 'red', 'slate', 3), ((60, 1000), (360, 1000), 'ochre', 'roof', 4), ((360, 1000), (560, 1000), 'warm', 'slate', 2), ((560, 1000), (800, 1000), 'red', 'roof', 3), ((800, 1000), (1000, 1000), 'stain', 'slate', 2)]
    for i, (a, b, t, r, c) in enumerate(R): h = P + 220 + (i * 37) % 60; m.facade(a, b, h, 70, 72, t, r, ((P + 40, 62), (P + 160, 60)), c, 42, door=i % c, seed=20 + i, zb=P)
    for i, (y0, y1, t, r) in enumerate(((372, 560, 'ochre', 'slate'), (560, 780, 'red', 'roof'), (780, 1000, 'stain', 'slate'))):
        for s in (-1, 1):
            a, b = ((s * 1000, y0), (s * 1000, y1)) if s < 0 else ((s * 1000, y1), (s * 1000, y0)); m.facade(a, b, P + 230 + (i * 41 + s * 9) % 50, 70, 72, t if s < 0 else ('warm', 'stain', 'brickb')[i], r, ((P + 40, 62), (P + 160, 60)), 2, 42, door=None if i == 0 else i % 2, seed=40 + i * 3 + s, zb=P)
    del m.fake
    # out at sea: ships and their balloons
    m.zone = 'sea'
    with m.loose(): fleet()
    m.zone = None
    for q in ((W - 16, FAR, W, N), (E, FAR, E + 16, N), (W - 16, N, E + 16, N + 16), (-WIDE - 40, S - 16, WIDE + 40, S)): m.box(q[0], q[1], -322, q[2], q[3], 1008, 'sky', detail=False)
    for s in (-1, 1): m.prism([(s * E, FAR + 24), (s * (E + 32), FAR + 24), (s * E, FAR), (s * WIDE, S - 8), (s * (WIDE + 32), S - 8)], -322, 1000, 'sky', detail=False)
    m.prism([(W - 16, N + 16), (E + 16, N + 16), (E + 16, FAR), (W - 16, FAR)], 1000, 1016, 'sky', detail=False); m.prism([(W - 40, FAR), (E + 40, FAR), (WIDE + 40, S - 16), (-WIDE - 40, S - 16)], 1000, 1016, 'sky', detail=False)



def m_ship(u, v):
    with m.frame(*SHIP): return m.P(u, v)[:2]


def balloon(x, y, z, s=1.0):
    """A barrage balloon."""
    R = [(-84, 8), (-60, 24), (-20, 34), (30, 32), (62, 20), (80, 4)]; m.hull([(x + u * s, y + r * s * math.cos(a), z + r * s * math.sin(a)) for u, r in R for a in np.arange(6) * math.pi / 3], 'balloon')
    for a in (90, 215, 325): c, q = math.cos(math.radians(a)), math.sin(math.radians(a)); m.hull([(x + u * s, y + (c * r - q * w) * s, z + (q * r + c * w) * s) for w in (-3, 3) for u, r in ((-44, 24), (-100, 14), (-104, 46), (-72, 52))], 'balloon')


def spots():
    for x, y, a in ((-890, -625, 60), (-820, -250, 20), (-590, -480, 70), (-630, -130, -60), (-400, -330, -100), (-300, -560, 80), (-100, -220, 200), (0, -820, 100), (400, -600, 60), (610, -430, 200), (840, -640, 130), (860, -110, -120), (560, -330, 200), (420, -10, 230)): m.spot(x, y, a, hz(x, y) + 20)
    with m.frame(*SHIP): m.spot(-300, -30, 0, D1 + 2); m.spot(-90, -20, 0, D2 + 2); m.spot(150, -50, 180, D1 + 6)
    for x, y, a, z in ((-660, 244, 20, BF), (300, 170, 200, BF), (-380, 400, 200, BF), (-200, 370, 60, BF), (-800, 440, -20, F1), (-470, 510, -40, F1), (-120, 598, 0, P), (96, 575, 200, F1), (310, 466, 60, F1), (762, 548, 200, P), (-960, 250, 0, P), (900, 340, 180, P), (-920, 690, 0, P), (-250, 910, 200, P), (-120, 960, -40, P), (520, 965, -60, P), (640, 720, 200, P), (470, 690, 120, P), (540, -510, 90, P)): m.spot(x, y, a, z + 1)


ZONE = dict(beach='beach', ship='ship', pier='pier', seawall='wall', under='wall', hotel='hotel', ruin='ruin', villa='villa', cafe='cafe', house='house', garage='back', streets='street', gardens='back')
PARTS = [a[5:].split(',') for a in sys.argv if a.startswith('only=')]
for f in (ground, sand, beach, ship, pier, seawall, under, hotel, villa, ruin, cafe, house, garage, streets, gardens, edges, spots):
    m.meter = f.__name__ if 'cost' in sys.argv else None; m.zone = ZONE.get(f.__name__)
    if not PARTS or f.__name__ in PARTS[0] + ['ground', 'sand', 'edges', 'spots']: f()
m.world += [('sky', 'sr'), ('_sun_vector', '-0.62 0.5 -0.6'), ('_sun_light', '105'), ('_sun_color', '1 0.93 0.82'), ('_sun_ambient', '42'), ('_sun_diffuse', '115'), ('_ambient', '20')]
if __name__ == '__main__':
    e = m.build(); print(len(m.apart), 'func_walls', sum(cost(b) for x in e[1:] for b in x.brushes), 'sides'); print('sides %d of 49152, the ground %d' % (sum(cost(b) for b in e[0].brushes), sum(cost(b) for b in e[0].brushes[:len(e[0].brushes) - len(m.brushes)]))); print(len(e[0].brushes), 'brushes', len(e), 'entities'); 'cost' in sys.argv or compile_map(e, sys.argv[1], m.name, fast='fast' in sys.argv, dark='dark' in sys.argv)

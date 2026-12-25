"""ffa_reactor, "Uranverein": the secret pile of the Uranium Club inside a mountain, made for a free for all.

    python ffa_reactor.py <folder> [fast] [dark] [cost] [only=hall,yard...]

In the middle a round hall with the reactor: a bowl of heavy water that glows and burns (contents slime: 10 of life a second to
the knee, 20 to the waist, and it is not deeper; three gaps of its rim have steps to get out, and the bots make no routes through it
because the water covers the middle of whoever stands there), cubes of uranium on chains, a
gallery half way up and four catwalks that meet over the core. Round it, clockwise from the north: turbine hall, valve chamber,
heavy water store with the control room over it, yard with the wagon and the penstocks, cooling tower, airlock and offices,
laboratory, workshop. Under it a ring of tunnels with nine ways up. Floors: tunnels -200, turbines -56, ground 0, terrace 64, gallery 160.
"""
import contextlib, sys
from town import *                                                                # noqa: F401,F403
from q2map import axis_face

T2 = dict(TEX,
          rock=('cerisy/rrock1_2', 2), crag=('cerisy/rrock1_2', 2), yard=('catacombs/ground2', 1.2), gravel=('gimp/0598dirty', .8), ballast=('gimp/gravel', .6), slope=('eviledick/dirt1', 1.2), rubble=('gimp/0598dirty', .8),
          conc=('dodtex2/m_concrete3', 1), iron=('dday3/rusty', .9), conc2=('dday3/mr_cementfloor2', 1), cdark=('afrowuk2/afrow_conc1', 1), cband=('swf/xconcrete_m03', .5), hallw=('afrowuk2/afrow_conc1', 1.25), hallf=('afrowuk2/afrow_floor12a', 1), cwall=('lostcoast/concretewall032b', .52), cyellow=('lostcoast/concretewall051a', .52), cfloor=('lostcoast/concretefloor038a', .6),
          plate=('dday3/tile8', 1), tread=('axiscomplex/metalflr1c', .75), rivet=('sof_1/3_metalrivet', 1), panelm=('metals/mt_pv_m13ag', 1), grate=('dday3/floor_grated', .5), rail=('altex/cement', 1), steel=('metals/mt_pv_m26', 1), beam=('axiscomplex/steelbeam', .75), corr=('dodtex2/metal_sding1', 1),
          core=('dday/0798water', 2), basin=('julhelm/water1', 1), cube=('altex/cement', .5), chain=('dday3/rusty', .3), lid=('sof_1/3_metalrivet', .5),
          hazard=('dday3/caution1', .5), stripes=('dday3/stripes', .75), brick=('carentan/brickwall_red_1', .5), tfloor=('payne/floortile29b', .75), pil=('lostcoast/concretewall032b', .5), arch=('dday3/bunker_ceiling', .75),
          labw=('ed3/smoedrtytile', .75), labf=('dday2/br_tiles', .75), labc=('dday2/white_wall', 1), whitet=('payne/tile41a', .75),
          paperw=('cf_mansion4q2/cf_m_panel01', 1), parq=('payne/tile28b', .6), offc=('dday2/white_wall', 1),
          mossb=('dday3/bunkwall2', 1), tunf=('dday3/bunker_floor', .8), tunc=('dday3/bunker_ceiling', 1), ctrlw=('dday3/bunker_wall2', 1.02), ctrlf=('hfx/confllrtile2', .6),
          shopw=('swf/xconcrete_m03', .59), 
          pipec=('dday3/pipe1', .7), pipes=('dday3/pipe2', .7), pipered=('ed3/afrow_metal_pipe1', 1), bigpipe=('jul2/spipe_02', .5), tank=('sof_1/3_metalrivet', 1), grey=('afrowuk/metal', 1), khaki=('blindados/metal4_tile1', 1), ochre=('blindados/metal5_tile', 1), cab=('aaron/machine_side', .5), wires=('e1u1/pipe1_1', .6),
          giz3=('dday3/gizmo_3', 1), giz4=('dday3/gizmo_4', 1), giz8=('dday3/gizmo_8', 1), pana=('dday3/panel_a', 1), console=('dday3/console', 1), vent=('dday3/console_vent', 1), ctr1=('inland/da_controls01', 1), ctr2=('inland/da_controls02', 1), mach1=('aaron/machine1', 1), mach2=('aaron/machine2', 1), pnp=('pn/panel', 1), redm=('pn/mainmachinepipes1', 1), bigb=('navarone/gen', 1), cpan=('rescale/controlpanel_c06', 1),
          tube=('karr/light2a', .5), lampw=('afrowuk/light2', .5), lampr=('axiscomplex/lampe2', .4), lampo=('axiscomplex/light_orange_lit', .4), lampa=('axiscomplex/lampe5', .5),
          sgef=('aaron/munition_sign', 1), srau=('aaron/verboten_sign', 1), sgen=('pn/pnelect', 1), swar=('pn/pnwarning', 1), smt=('rabid/mt_sign', 1), shq=('rabid/hq_sign', 1), sst=('rabid/st_sign', 1), sach=('dday/achtung', 1), skull=('29th_map/wall4', 1), sfeind=('aaron/feind_poster1', 1), plan=('pn/pnblue', 1), map=('dday3/medic_wall_a', 1), clock=('afrowuk2/afrow_wall_clock1', 1), balken=('faf/cross', 1),
          tools=('axiscomplex/tool02_256x256', 1), files=('props2/office_c02', .5), aid=('dday3/first_aidfront', 1), ammo=('dday3/ammo_side', 1), locker=('dday3/locker', 1), camo=('faf/camo8', 1.2), shaft=('dday/pipeshin', .5), drum=('axiscomplex/barrel', .5), wheel=('dday3/rusty', .4))
F2 = dict(FLAGS, core=(16, WARP | T66 | LIGHT, 110), basin=(32, WARP | T66, 0), tube=(0, LIGHT, 40), lampw=(0, LIGHT, 40), lampr=(0, LIGHT, 50), lampo=(0, LIGHT, 40), lampa=(0, LIGHT, 40))
m = Town('ffa_reactor', 'Uranverein', T2, F2, seed=44); m.zb = -300; m.split = 1
m.rough = m.rough | {'rock', 'crag', 'gravel', 'ballast', 'slope'}
FACE, SOUTH, NORTH, SIDE, TOPM = -560, -980, 920, 940, 520                        # the front of the mountain, the ends of the map, the height of the rock
G, TUN = 160, -200                                                                # the gallery and the tunnels
WHITE, WARM, RED, BLUE, GREEN = (1, .97, .88), (1, .78, .5), (1, .16, .1), (.35, .72, 1), (.9, 1, .93)
cs = lambda a: (math.cos(math.radians(a)), math.sin(math.radians(a)))


# ---------------------------------------------------------------- what is not part of the world
LOOSE, ZONE = {}, ['']


def finished(brushes):
    """Brushes as build() leaves them, for an entity."""
    out = []
    for b, d, s, a in brushes:
        faces = []
        if not b.valid(.3): continue
        for f in b.faces:
            if len(b.face_polygon(f)) < 3: continue
            tex, scale = m.t(f.tex); c, fl, v = s or m.flags.get(f.tex, (0, 0, 0)); g = Face(f.pts, tex, f.rest)
            if f.rest == REST: lay(g, scale, a)
            if np.abs(g.n).max() < .99999: g = far(g)
            g.rest = ' '.join(g.rest.split()[:5] + [str(c), str(fl), str(v)]); faces.append(g)
        if len(faces) > 3: out.append(Brush(faces))
    return out


@contextlib.contextmanager
def apart(name=None):
    """What is made inside goes to a func_wall, one for each name: its own little tree, so that pipes, railings and wheels do not cut
    the floors and each other to bits (the map has 48000 faces without this). It is as solid as the rest, but throws no shadow."""
    n = len(m.brushes); yield; LOOSE.setdefault(name or ZONE[0], []).extend(m.brushes[n:]); del m.brushes[n:]


def places(brushes, cell=300):
    """The loose things of a zone in heaps of what is together: each heap is an entity, and they do not cut one another."""
    heaps = {}
    for b in brushes: lo, hi = b[0].bounds(); heaps.setdefault((int((lo[0] + hi[0]) // (2 * cell)), int((lo[1] + hi[1]) // (2 * cell))), []).append(b)
    heaps = list(heaps.values()); mid = lambda h: np.mean([np.add(*b[0].bounds()) / 2 for b in h], 0)
    while len(heaps) > 1 and len(min(heaps, key=len)) < 8:                        # few of them: the game has room for 255 models, and uses 110
        h = min(heaps, key=len); heaps.remove(h); c = mid(h); min(heaps, key=lambda o: np.linalg.norm(mid(o) - c)).extend(h)
    return heaps


def loose(f):
    def g(*a, **k):
        with apart(): return f(*a, **k)
    return g


# ---------------------------------------------------------------- pieces
def arc(r0, r1, z0, z1, a0, a1, tex, top=None, bottom=None, x=0, y=0, **kw):
    """A piece of a ring, between two angles."""
    return m.prism([(x + r * cs(a)[0], y + r * cs(a)[1]) for r in (r0, r1) for a in (a0, a1)], z0, z1, tex, top, bottom, **kw)


def ring(r0, r1, z0, z1, tex, top=None, bottom=None, n=16, skip=(), only=None, x=0, y=0, **kw):
    """Its sides look to 0, 360 / n... ; skip: numbers of the sides that are not there."""
    for k in only if only is not None else range(n):
        if k not in skip: arc(r0, r1, z0, z1, 360 / n * (k - .5), 360 / n * (k + .5), tex, top, bottom, x, y, **kw)


@loose
def steps(x, y, d, z0, z1, w, run, rise, tread='tread', side='steel', rock=False):
    """Steps that do not share their insides (cheaper than Kit.stairs): plates with air under them, or wedges on a slope of rock."""
    n = int(round((z1 - z0) / rise)); rise = (z1 - z0) / n
    with m.frame(x, y, {'+x': 0, '+y': 90, '-x': 180, '-y': 270}[d], z0):
        for k in range(n):
            if rock: m.hull([(u, s * w / 2, z * rise) for s in (-1, 1) for u, z in ((k * run, k), (k * run, k + 1), ((k + 1) * run, k + 1))], side, tread)
            else: m.box(k * run - 1, -w / 2, (k + 1) * rise - 4, (k + 1) * run, w / 2, (k + 1) * rise, side, tread)


def flight(x, y, d, z0, z1, w=72, run=13.5, rise=12.5, h=106, wall='cdark', ceil='cdark', tread='conc2', side='conc', top=999):
    """Stairs through the rock from (x, y, z0) up to z1; returns their length. Who goes up needs 74 free over the step (56 and the 18 that
    the engine lifts them to try it) under their whole box: so the ceiling starts to rise 36 before the first step. top: its limit."""
    n = int(round((z1 - z0) / rise)); L = n * run; an = {'+x': 0, '+y': 90, '-x': 180, '-y': 270}[d]; k = (z1 - z0) / L; e = z0 + h + (L + 38) * k
    P = [(-36, z0), (0, z0), (L + 2, z1), (-36, z0 + h), (L + 2, min(e, top))] + ([((top - z0 - h) / k - 36, top)] if e > top else [])
    with m.frame(x, y, an): m.carve([(u, s * w / 2, z) for s in (-1, 1) for u, z in P], side, wall, ceil)
    steps(x, y, d, z0, z1, w - 2, run, rise, tread, side, True); return L


def line(pts, z0, z1, w=76, floor='tunf', wall='mossb', ceil='tunc', arch=20):
    """A passage through the rock along points, with the corners of its ceiling cut."""
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        L = math.hypot(bx - ax, by - ay); d = ((bx - ax) / L, (by - ay) / L); n = (-d[1], d[0])
        m.carve([(ax + d[0] * u + n[0] * s * q, ay + d[1] * u + n[1] * s * q, z) for u in (0, L) for s in (-1, 1) for q, z in ((w / 2, z0), (w / 2, z1 - arch), (w / 2 - arch, z1))], floor, wall, ceil)
    for x, y in pts[1:-1]: m.carve([(a, b, z) for r, z in ((w / 2 * 1.08, z0), (w / 2 * 1.08, z1 - arch), (w / 2 * 1.08 - arch, z1)) for a, b in ngon(x, y, r, 8)], floor, wall, ceil)


def room(x0, y0, x1, y1, z0, z1, floor, wall, ceil, cut=0, cove=0):
    """A room out of the rock: cut: its corners; cove: the edge of its ceiling."""
    P = lambda e: [(x0 + e, y0 + cut), (x0 + cut, y0 + e), (x1 - cut, y0 + e), (x1 - e, y0 + cut), (x1 - e, y1 - cut), (x1 - cut, y1 - e), (x0 + cut, y1 - e), (x0 + e, y1 - cut)] if cut else rect(x0 + e, y0 + e, x1 - e, y1 - e)
    m.carve([(x, y, z) for z, e in ((z0, 0), (z1 - cove, 0), (z1, cove)) for x, y in P(e)], floor, wall, ceil)


WALLS = dict(n=0, s=180, w=90, e=-90)


@loose
def pic(side, pos, c, z, w, h, tex, depth=2, frame=None):
    """A picture on the wall that is to the n, s, w or e: pos is where the wall is, c its middle along it."""
    return m.picture((c, pos, 0) if side == 'n' else (c, pos, 180) if side == 's' else (pos, c, WALLS[side]), 0, z, w, h, tex, depth, frame=frame)


@loose
def cabinet(x, y, z, angle, w, d, h, front, body='cab', b=3):
    """A cabinet whose back is at (x, y) and looks to -y of its frame."""
    with m.frame(x, y, angle):
        m.bevel(-w / 2, -d, z, w / 2, 0, z + h, body, b)
        if front: m.picture((0, -d, 0), 0, z + 8, w - 8, h - 14, front, 1)


@loose
def desk(x, y, z, angle, w, tex='console', d=30, lo=30, hi=42, body='plate'):
    """A console: its panel slopes to the one who sits at -y."""
    with m.frame(x, y, angle):
        b = m.hull([(u, v, h) for u in (-w / 2, w / 2) for v, h in ((-d + 6, z), (-d, z + lo - 4), (-d, z + lo), (-6, z + hi), (0, z + hi), (0, z))], body)
        for f in b.faces:
            if .3 < f.n[2] < .97: f.tex = tex; fit(f, b.face_polygon(f), tex_size(m.t(tex)[0]))


@loose
def tube(x, y, z, angle=0, L=60, light=150, color=WHITE, tex='tube', drop=0):
    """A lamp of tubes under a ceiling at z (drop: how much it hangs)."""
    with m.frame(x, y, angle):
        if drop: [m.box(u - 1, -1, z - drop, u + 1, 1, z, 'iron') for u in (-L * .35, L * .35)]
        m.hull([(u, v, h) for u, v, h in [(a * L / 2, b * 8, z - drop - 5) for a in (-1, 1) for b in (-1, 1)] + [(a * (L / 2 - 4), b * 4, z - drop) for a in (-1, 1) for b in (-1, 1)]], 'iron', bottom=tex)
    if light: m.light(x, y, z - drop - 18, light, color)


@loose
def alarm(side, pos, c, z, light=130, tex='lampr', color=RED, w=26):
    """A lamp in its cage, on a wall."""
    f = (c, pos, 0) if side == 'n' else (c, pos, 180) if side == 's' else (pos, c, WALLS[side])
    with m.frame(*f):
        m.box(-w / 2 - 3, -4, z - 9, w / 2 + 3, 0, z + 9, 'iron'); m.box(-w / 2, -9, z - 6, w / 2, -4, z + 6, tex)
        if light: m.light(0, -22, z, light, color)


def pillar(x, y, z0, z1, r=12, tex='conc'):
    """A column with its base and its head."""
    m.prism(ngon(x, y, r, 8), z0 + 9, z1 - 22, tex); m.box(x - r - 5, y - r - 5, z0, x + r + 5, y + r + 5, z0 + 9, tex); m.hull([(x + a * q, y + b * q, z) for a in (-1, 1) for b in (-1, 1) for q, z in ((r, z1 - 22), (r * 2, z1))], tex)


@loose
def gate(x, y, angle, w, h, z=0, t=10, tex='conc', out=8, sign=None, haz=False):
    """The frame of an opening on the face of a wall that looks to -y of its frame."""
    with m.frame(x, y, angle):
        for s in (-1, 1): m.hull([(s * u, v, q) for u, v in ((w / 2, 2), (w / 2, -out), (w / 2 + t, -out), (w / 2 + t + 5, 2)) for q in (z, z + h)], tex)
        m.hull([(s * u, v, q) for s in (-1, 1) for u, v, q in ((w / 2 + t + 5, 2, z + h), (w / 2 + t, -out - 2, z + h), (w / 2 + t + 5, 2, z + h + t + 4), (w / 2 + t - 4, -out - 2, z + h + t))], tex)
        if haz: m.box(-w / 2 - t, -out - 3, z + h + 1, w / 2 + t, -out - 1, z + h + t - 1, 'stripes')
        if sign: m.picture((0, 2, 0), 0, z + h + t + 8, sign[1], sign[2], sign[0], 2, frame='iron')


@loose
def fence(pts, z, h=36, gone=(), post=64, tex='rail', mid=False):
    """A railing of tubes along points; gone: numbers of its spans that are missing. Nothing in it goes through another thing."""
    k = 0
    for i, (a, b) in enumerate(zip(pts, pts[1:])):
        L = math.dist(a, b); n = max(1, round(L / post)); P = [(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(n + 1)]; d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
        for q in P[1 if i else 0:]: m.beam((*q, z), (*q, z + h - 3.2), 3.6, 3.6, tex)
        run = []
        for i in range(n + 1):                                                     # the rail in one piece while there is no gap
            if i < n and k + i not in gone: run = run or [i]; mid and m.beam((P[i][0] + d[0] * 1.8, P[i][1] + d[1] * 1.8, z + h * .5), (P[i + 1][0] - d[0] * 1.8, P[i + 1][1] - d[1] * 1.8, z + h * .5), 2.6, 2.6, tex); continue
            if run: u, v = P[run[0]], P[i]; m.beam((u[0] - d[0] * 1.6, u[1] - d[1] * 1.6, z + h - 1.6), (v[0] + d[0] * 1.6, v[1] + d[1] * 1.6, z + h - 1.6), 3.2, 3.2, tex); run = []
        k += n


@loose
def pipe(pts, r, tex='pipes', n=0, joint=0, jt='rivet'):
    """A pipe along points, with a wider ring at the corners (and every `joint`)."""
    n = n or (6 if r < 13 else 8)
    for i, (a, b) in enumerate(zip(pts, pts[1:])):
        m.rod(a, b, r, tex, n); A, B = np.array(a, float), np.array(b, float); L = np.linalg.norm(B - A); d = (B - A) / L
        if i < len(pts) - 2: m.rod(tuple(B - d * r * 1.1), tuple(B + d * r * .3), r * 1.18, jt, n)
        for u in np.arange(joint, L - joint * .4, joint) if joint else (): m.rod(tuple(A + d * (u - 3)), tuple(A + d * (u + 3)), r * 1.2, jt, n)


@loose
def valve(x, y, z, r=13, axis='x', tex='lampr'):
    """A hand wheel."""
    v = dict(x=(1, 0, 0), y=(0, 1, 0), z=(0, 0, 1))[axis]; c = np.array((x, y, z), float); v = np.array(v, float); m.rod(tuple(c - v * 9), tuple(c + v * 2), 2.4, 'iron', 6); m.rod(tuple(c), tuple(c + v * 3), r, 'pipered', 8)


@loose
def ribs(x0, y0, x1, y1, z0, z1, every=110, t=9, tex='conc', arch=20):
    """Frames round a passage that goes along its long side."""
    along = x1 - x0 >= y1 - y0; L = (x1 - x0) if along else (y1 - y0); n = max(1, round(L / every))
    for k in range(n):
        u = L * (k + .5) / n
        with (m.frame(x0 + u, (y0 + y1) / 2, 0) if along else m.frame((x0 + x1) / 2, y0 + u, 90)):
            w = ((y1 - y0) if along else (x1 - x0)) / 2
            for s in (-1, 1): m.box(-t / 2, min(s * w, s * (w - 5)), z0, t / 2, max(s * w, s * (w - 5)), z1 - arch, tex); m.hull([(a, s * v, z) for a in (-t / 2, t / 2) for v, z in ((w, z1 - arch), (w - 5, z1 - arch), (w - arch, z1), (w - arch, z1 - 6))], tex)
            m.box(-t / 2, -w + arch, z1 - 5, t / 2, w - arch, z1, tex)


def grid(x0, y0, x1, y1, z, bars='x', t=5, gap=17):
    """A grate of real bars over a hole: bullets go through."""
    n = int(((y1 - y0) if bars == 'x' else (x1 - x0)) // gap)
    for k in range(n):
        if bars == 'x': c = y0 + (y1 - y0) * (k + .5) / n; m.box(x0, c - t / 2, z - 6, x1, c + t / 2, z, 'iron')
        else: c = x0 + (x1 - x0) * (k + .5) / n; m.box(c - t / 2, y0, z - 6, c + t / 2, y1, z, 'iron')
    for s in (.33, .67):
        if bars == 'x': c = x0 + (x1 - x0) * s; m.box(c - 3, y0, z - 11, c + 3, y1, z - 6, 'iron')
        else: c = y0 + (y1 - y0) * s; m.box(x0, c - 3, z - 11, x1, c + 3, z - 6, 'iron')


@loose
def drum(x, y, z=0, lying=None, tex='drum'):
    m.barrel(x, y, z, 13, 38, tex, lying)


def crag(x0, x1, y, z0, z1, s=-1, deep=34, seed=1, step=88, back=-2):
    """Rock that comes out of a cliff along x; the cliff is at y and the open air to s. back: where it starts (over 0 where the
    sky is behind: rock inside a brush of sky leaves holes)."""
    g = random.Random(seed); n = max(1, round((x1 - x0) / step))
    for k in range(n):
        a, b = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n; d, e = g.uniform(.5, 1) * deep, g.uniform(.1, .5) * deep; h = z0 + (z1 - z0) * g.uniform(.72, 1.05); mid = z0 + (h - z0) * g.uniform(.35, .6)
        m.hull([(a - 6, y + s * back, z0), (b + 6, y + s * back, z0), (a + 6, y + s * d, z0), (b - 4, y + s * d * .8, z0), (a - 4, y + s * d * .9, mid), (b + 4, y + s * d * 1.1, mid), (a + g.uniform(8, 26), y + s * e, h), (b - g.uniform(8, 26), y + s * e, h), (a, y + s * back, h), (b, y + s * back, h)], 'crag')


def crags(x, y0, y1, z0, z1, s, deep=34, seed=1, step=88, back=6):
    """The same along y."""
    with m.frame(x, 0, 90): crag(y0, y1, 0, z0, z1, -s, deep, seed, step, back)


def sound(x, y, z, noise, volume=.6, attenuation=3): m.ent('target_speaker', origin=m.org(x, y, z), noise=noise, volume=volume, attenuation=attenuation, spawnflags=1)


_light = m.light
m.light = lambda x, y, z, value, color=(1, .85, .6), **k: _light(x, y, z, value * (1.0 if color is BLUE else 1.3 if color is RED else dict(lab=.95, airlock=1.0, offices=1.1).get(ZONE[0], 1.5)), color, **k)
def chair(x, y, z=0, angle=0, fallen=False):
    with m.frame(x, y, angle):
        if fallen: m.box(-8, -8, z, 8, -5, z + 17, 'wood'); m.box(-8, -5, z + 14, 8, 14, z + 17, 'wood'); return
        m.box(-8, -8, z + 15, 8, 8, z + 18, 'wood'); m.box(-8, 6, z + 18, 8, 8, z + 38, 'wood'); m.box(-7, -7, z, -5, 7, z + 15, 'wood'); m.box(5, -7, z, 7, 7, z + 15, 'wood')


m.chair, _rod, bar = chair, m.rod, loose(m.beam)
for n in ('rod', 'chair', 'table', 'sandbags', 'lantern', 'post', 'bed', 'lamp', 'shelf', 'crate', 'mound', 'rock'): setattr(m, n, loose(getattr(m, n)))


# ---------------------------------------------------------------- the rock and what is cut out of it
def ground():
    m.ground(rect(-SIDE, FACE, SIDE, NORTH), TOPM, 'rock', side='rock'); m.ground(rect(-SIDE, SOUTH, SIDE, FACE), 0, 'yard', side='conc')
    m.ground(rect(-SIDE, SOUTH, -330, FACE), -48, 'gravel', side='conc'); m.ground(rect(430, SOUTH, SIDE, FACE), 64, 'gravel', side='conc')
    X, Y = [-430, -326], [SOUTH, -880, -760, -650, FACE]; O = [0, 26, -14, 20, -10]                         # the slope down to the tower
    for (y0, a), (y1, b) in zip(zip(Y, O), list(zip(Y, O))[1:]):
        for t in (((X[0] - a, y0, -48), (X[1], y0, 2), (X[1], y1, 2)), ((X[0] - a, y0, -48), (X[1], y1, 2), (X[0] - b, y1, -48))): m.solids.append((hull_brush(list(t) + [(x, y, -50) for x, y, _ in t], lambda n: 'slope' if n[2] > .3 else 'conc'), 0))
    m.solids.append((hull_brush([(x, y, z) for y in (-640, FACE) for x, z in ((250, -1), (430, -1), (430, 64))], lambda n: 'slope' if n[2] > .3 else 'conc'), 0))      # the ramp to the terrace
    holes_hall(); holes_tunnels(); holes_north(); holes_east(); holes_west(); holes_south()


def holes_hall():
    P = ngon(0, 0, 408, 16); m.carve([(x, y, z) for x, y in P for z in (0, 300)] + [(x, y, 430) for x, y in ngon(0, 0, 236, 16)], 'hallf', 'hallw', 'arch')
    m.carve([(x, y, z) for x, y in ngon(0, 0, 146, 16) for z in (1, -26)] + [(x, y, -46) for x, y in ngon(0, 0, 104, 16)], 'plate', 'panelm', 'panelm')      # the bowl
    # doors: at the floor and at the gallery
    m.tunnel(-134, 374, 134, 484, 0, 122, 'hallf', 'cband', 'cdark', arch=26); m.tunnel(-504, -58, -374, 108, 0, 120, 'hallf', 'cband', 'cdark', arch=24); m.tunnel(374, -118, 504, 118, 0, 120, 'hallf', 'cband', 'cdark', arch=24)
    line([(0, -390), (0, FACE - 2)], 0, 132, 128, 'hallf', 'cdark', 'cdark', 26)
    m.tunnel(-142, 372, 142, 484, G, 276, 'cfloor', 'cband', 'cdark', arch=30); m.tunnel(-504, -86, -376, 74, G, 276, 'cfloor', 'cband', 'cdark', arch=26); m.tunnel(-88, -434, 88, -380, G, 266, 'cfloor', 'cband', 'cdark', arch=22)
    for a in (45, 0, 180, 225):                                                    # grates between the floor and the ring of tunnels
        with m.frame(0, 0, a): m.carve([(x, y, z) for x in (290, 342) for y in (-44, 44) for z in (-96, 1)], 'conc2', 'conc2')
    for a in (315, 135):                                                           # two stairs down from the hall
        with m.frame(314 * cs(a)[0], 314 * cs(a)[1], a - 90): flight(-108, 0, '+x', TUN, 0, 66)


def holes_tunnels():
    z0, z1 = TUN, -94
    for k in range(8):
        a = 45 * k; q = math.cos(math.radians(22.5)); P = lambda r, e=0: [(r * cs(a + s * 22.6)[0] / q, r * cs(a + s * 22.6)[1] / q) for s in (-1, 1)]
        m.carve([(x, y, z) for r, z in ((252, z0), (252, z1 - 18), (270, z1), (346, z0), (346, z1 - 18), (328, z1)) for x, y in P(r)], 'tunf', 'mossb', 'tunc')
    room(-230, 356, 230, 562, -216, -74, 'tunf', 'mossb', 'tunc', 46, 26); m.tunnel(-52, 340, 52, 362, TUN, -98, 'tunf', 'mossb', 'tunc')
    flight(0, 560, '+y', -216, -56, 60, run=13.5, rise=12.3)
    line([(-226, 470), (-442, 470)], TUN, -96, 60); flight(-440, 470, '-x', TUN, 0, 60)
    line([(226, 470), (536, 470)], TUN, -96, 64); m.carve([(x, y, z) for x in (506, 566) for y in (440, 502) for z in (TUN, -96)], 'tunf', 'mossb', 'tunc'); flight(536, 500, '+y', TUN, -56, 60, run=13.5, rise=12)
    line([(340, 0), (672, 0)], TUN, -96, 72); flight(636, 34, '+y', TUN, 0, 68)
    line([(-340, 0), (-662, 0)], TUN, -96, 72); flight(-626, -34, '-y', TUN, 0, 68)
    line([(-216, -216), (-430, -430), (-660, -430), (-660, -642)], TUN, -96, 72); m.carve([(x, y, z) for x in (-696, -624) for y in (-480, -392) for z in (TUN, -96)], 'tunf', 'mossb', 'tunc')
    flight(-660, -640, '-y', TUN, -48, 66, rise=11.7)
    line([(216, -216), (370, -370), (370, -690), (404, -690)], TUN, -96, 72); L = flight(402, -690, '+x', TUN, -68, 66, run=13, rise=12, top=48); m.tunnel(402 + L - 2, -723, 588, -657, -68, 36, 'tunf', 'cdark', 'cdark'); flight(586, -690, '+x', -68, 64, 66, run=13, rise=12)


def holes_north():
    m.carve([(x, y, z) for x in (-420, 420) for y, z in ((480, 0), (480, 214), (546, 288), (690, 320), (834, 288), (900, 214), (900, 0))], 'tfloor', 'brick', 'arch')
    m.carve([(x, y, z) for x, y in [(-396, 620), (-366, 590), (366, 590), (396, 620), (396, 860), (372, 884), (-372, 884), (-396, 860)] for z in (-56, 1)], 'tread', 'cyellow', 'cyellow')
    # valve chamber
    m.carve([(x, y, z) for x in (504, 884) for y, z in ((604, -56), (604, 190), (650, 250), (740, 274), (830, 250), (884, 190), (884, -56))], 'conc2', 'cyellow', 'cdark'); m.carve([(x, y, z) for x in (392, 508) for y, z in ((634, -56), (866, -56), (634, 96), (866, 96), (664, 146), (836, 146))], 'tread', 'cyellow', 'cyellow')
    m.carve([(x, y, z) for x in (752, 860) for y, a in ((326, 0), (380, 0), (560, -56), (608, -56)) for z in (a, 116)], 'conc2', 'cband', 'cdark')
    # gallery corridors: to the control room and to the laboratory
    m.tunnel(560, 196, 632, 606, G, 268, 'cfloor', 'cband', 'cdark'); m.tunnel(416, 490, 564, 560, G, 268, 'cfloor', 'cband', 'cdark')
    m.tunnel(-586, 326, -512, 560, G, 268, 'cfloor', 'cband', 'cdark'); m.tunnel(-588, 490, -416, 560, G, 268, 'cfloor', 'cband', 'cdark')
    # workshop
    m.carve([(x, y, z) for x, y, z in [(x, y, z) for x, y in ((-904, 470), (-864, 430), (-588, 430), (-588, 880), (-864, 880), (-904, 840)) for z in (0, 120)] + [(x, y, 196) for x in (-790, -702) for y in (430, 880)]], 'cfloor', 'shopw', 'arch')
    m.tunnel(-592, 518, -416, 586, 0, 110, 'cfloor', 'cband', 'cdark'); m.tunnel(-852, 326, -780, 434, 0, 108, 'cfloor', 'cband', 'cdark')


def holes_east():
    room(500, -262, 704, 332, 0, 132, 'cfloor', 'cwall', 'arch', 0, 0); m.carve([(x, y, z) for y in (-262, 332) for x, z in ((700, 0), (700, 214), (742, 270), (862, 270), (904, 214), (904, 0))], 'cfloor', 'cwall', 'arch')
    # control room, with its three windows to the hall
    m.carve([(x, y, z) for x, y in ((359, -240), (424, -84), (424, 84), (359, 240), (650, 204), (690, 164), (690, -164), (650, -204)) for z in (G, 290)], 'ctrlf', 'ctrlw', 'ctrlw')
    for a, u, w, z, h in ((0, 0, 128, 196, 72), (-22.5, 0, 112, 196, 72), (22.5, 0, 62, G, 104)):
        with m.frame(0, 0, a): m.carve([(x, u + s * w / 2, q) for x in (392, 440) for s in (-1, 1) for q in (z, z + h)], 'conc', 'conc')
    m.tunnel(686, -38, 706, 38, G, 264, 'ctrlf', 'ctrlw', 'ctrlw'); m.tunnel(686, 58, 706, 150, 196, 264, 'conc', 'ctrlw', 'ctrlw'); m.tunnel(686, -150, 706, -58, 196, 264, 'conc', 'ctrlw', 'ctrlw'); m.tunnel(560, -222, 632, -196, G, 268, 'ctrlf', 'ctrlw', 'ctrlw')
    # guard room of the east, half way up, and its stairs
    room(520, -482, 864, -332, 64, 196, 'cfloor', 'cyellow', 'cdark', 0, 24); flight(596, -334, '+y', 64, 160, 70, run=14, rise=12, wall='ctrlw', top=268); flight(816, -258, '-y', 0, 64, 72, run=15, rise=12.8, wall='cband', top=164)
    m.tunnel(772, FACE - 2, 858, -478, 64, 172, 'cfloor', 'cband', 'cdark'); flight(522, -449, '-x', 64, 160, 66, run=14, rise=12, wall='cband', top=266); m.tunnel(276, -482, 412, -416, G, 266, 'cfloor', 'cband', 'cdark')


def holes_west():
    # laboratory: low, then tall
    room(-904, -62, -500, 114, 0, 132, 'labf', 'labw', 'labc', 0, 14); m.carve([(x, y, z) for x, y, z in [(x, y, z) for x, y in ((-904, 108), (-500, 108), (-500, 330), (-864, 330), (-904, 290)) for z in (0, 240)] + [(x, y, 286) for x in (-850, -554) for y in (108, 284)]], 'labf', 'labw', 'labc')
    # airlock and changing room; the offices over it
    room(-904, -472, -500, -104, 0, 132, 'whitet', 'labw', 'labc', 30, 0); m.tunnel(-760, -108, -690, -58, 0, 106, 'labf', 'labw', 'labc'); m.tunnel(-890, -108, -776, -58, 40, 106, 'labc', 'labw', 'labc'); m.tunnel(-802, FACE - 2, -728, -468, 0, 106, 'cfloor', 'cband', 'cdark')
    room(-904, -482, -500, 80, G, 290, 'parq', 'paperw', 'offc', 0, 16); m.tunnel(-602, 76, -532, 112, G, 264, 'parq', 'paperw', 'offc')
    flight(-868, -452, '+y', 0, 160, 66, run=13.5, rise=12.3, wall='labw', h=130)
    for x, w in ((-590, 74), (-700, 74), (-812, 74)): m.carve([(x + s * q, y, z) for s in (-1, 1) for y, q, z0, z1 in ((-480, w / 2, 198, 262), (FACE - 2, w / 2 + 12, 190, 272)) for z in (z0, z1)], 'conc', 'conc')


def holes_south():
    # the guard room over the gate: three slits to the yard, and a way out to the west
    m.carve([(x, y, z) for x, y in ((-200, -500), (-170, -530), (170, -530), (200, -500), (200, -430), (-200, -430)) for z in (G, 268)], 'cfloor', 'cyellow', 'cdark'); m.tunnel(196, -500, 282, -428, G, 264, 'cfloor', 'cyellow', 'cdark'); m.tunnel(-300, -500, -196, -434, G, 264, 'cfloor', 'cyellow', 'cdark'); m.tunnel(-300, FACE - 2, -232, -496, G, 264, 'cfloor', 'cyellow', 'cdark')
    for x in (-126, 0, 126): m.carve([(x + s * q, y, z) for s in (-1, 1) for y, q, z0, z1 in ((-528, 30, 200, 232), (FACE - 2, 50, 188, 248)) for z in (z0, z1)], 'conc', 'conc')
    # basin of the cooling tower
    m.carve([(x, y, z) for x, y in ngon(-660, -790, 134, 12) for z in (-68, -46)], 'conc2', 'conc2')


# ---------------------------------------------------------------- the hall of the reactor
def hall():
    # rim of the bowl, with three gaps and the stairs that come out of it
    gaps = (2, 7, 12); rim(gaps); loose(ring)(160, 176, 0, 1.5, 'hazard')
    for k in gaps:
        with apart(), m.frame(0, 0, 22.5 * k):
            for r0, r1, z in ((139, 146, -12), (112, 139, -26), (96, 112, -36)): m.box(r0, -27, -48, r1, 27, z, 'plate', 'tread')      # all under 24 of water but the edge
            for s in (-1, 1): m.box(143, s * 30 - 3, 0, 163, s * 30 + 3, 48, 'rivet')
    m.prism(ngon(0, 0, 146, 16), -46, -1, 'core')
    # cubes on their chains, from a lid that hangs from the crane
    with apart('core'): core()
    m.prism(ngon(0, 0, 45, 8), -46, 228, 'clip', surf=(PLAYERCLIP, NODRAW, 0)); crane(); machines(); gallery()
    # ribs of concrete on the wall and over the dome
    for k in range(16):
        a = 11.25 + 22.5 * k
        with m.frame(0, 0, a):
            m.hull([(x, y, z) for z in (G + 12, 300) for x, y in ((410, -13), (410, 13), (394, -9), (394, 9))], 'conc'); m.beam((402, 0, 296), (234, 0, 425), 18, 14, 'rivet' if k % 2 else 'conc')
            if k % 4 != 0 and k not in (1, 2): m.hull([(x, y, z) for z in (0, G - 14) for x, y in ((410, -15), (410, 15), (396, -10), (396, 10))], 'conc')
    ring(214, 240, 416, 432, 'rivet'); m.prism(ngon(0, 0, 60, 8), 412, 432, 'steel', bottom='vent')
    for k in range(4): m.beam((56 * cs(90 * k + 45)[0], 56 * cs(90 * k + 45)[1], 424), (226 * cs(90 * k + 45)[0], 226 * cs(90 * k + 45)[1], 424), 12, 12, 'beam')
    # light: the core, lamps under the gallery, lamps on the dome
    for a in (0, 90, 180, 270): m.light(96 * cs(a + 45)[0], 96 * cs(a + 45)[1], 8, 215, BLUE)
    m.light(0, 0, 130, 190, BLUE); m.light(0, 0, 300, 150, BLUE)
    for k in range(8):
        a = 22.5 + 45 * k; x, y = cs(a)
        with m.frame(0, 0, a): m.box(352, -20, G - 17, 362, 20, G - 12, 'iron', bottom='lampw')
        m.light(340 * x, 340 * y, G - 36, 160, WHITE); m.light(310 * x, 310 * y, 316, 170, (.82, .92, 1))
        with m.frame(0, 0, a): m.hull([(q, v, z) for v in (-22, 22) for q, z in ((372, 316), (378, 322), (366, 330), (360, 324))], 'iron', bottom='lampw')
    for x, y, z, l in ((-440, 70, 118, 0), (-440, -20, 118, 0), (440, 0, 120, 0), (440, 84, 120, 90), (440, -84, 120, 90), (92, 430, 122, 90), (-92, 430, 122, 90), (0, 430, 122, 90), (0, 430, 276, 0), (100, 430, 276, 0), (-100, 430, 276, 0)): tube(x, y, z, l, 50, 95, WHITE)
    # signs and doors
    with m.frame(0, 0, 180): gate(0, 400, 0, 128, 132, 0, 11, 'conc', 8, None, True)
    for a, u, z, t, w, h in ((22.5, -30, 50, 'sst', 66, 22), (247.5, 46, 50, 'srau', 60, 30), (157.5, 30, 44, 'swar', 44, 44)):
        with m.frame(0, 0, a - 90): m.picture((0, 400, 0), u, z, w, h, t, 2, frame='iron')
    for x, y, z0, z1 in ((-50, 430, G, 276), (50, 430, G, 276), (-450, -6, G, 276), (0, -412, G, 266), (-50, 430, 0, 122), (50, 430, 0, 122), (-446, 25, 0, 120), (446, -40, 0, 120), (446, 40, 0, 120)): pillar(x, y, z0, z1)
    for y in (392, 480): fence([(-140, y), (-66, y)], G, 36); fence([(66, y), (140, y)], G, 36)
    with m.frame(0, 0, 22.5 - 90): gate(0, 400, 0, 62, 104, G, 9, 'panelm', 6)
    for a, t, w, h in ((67.5, 'skull', 44, 44), (247.5, 'balken', 40, 40), (157.5, 'sach', 72, 20), (112.5, 'clock', 34, 34), (202.5, 'sfeind', 44, 56)):
        with m.frame(0, 0, a - 90): m.picture((0, 400, 0), 0, G + 44, w, h, t, 2, frame='iron')
    for a in (45, 225, 337.5):                                                    # switchboards under the gallery
        with m.frame(0, 0, a - 90): [cabinet(u, 398, 0, 0, 50, 22, 92, t) for u, t in ((-52, 'giz4'), (0, 'giz3'), (52, 'pana'))]
    for a in (45, 0, 180, 225):
        with m.frame(0, 0, a): grid(290, -44, 342, 44, 0, 'x'); [m.box(x0, y0, 0, x1, y1, 1.5, 'stripes') for x0, y0, x1, y1 in ((284, -50, 290, 50), (342, -50, 348, 50), (290, -50, 342, -44), (290, 44, 342, 50))]
    for a in (315, 135):                                                           # railings round the stairs down
        with m.frame(314 * cs(a)[0], 314 * cs(a)[1], a - 90): fence([(92, -36), (-46, -36), (-46, 36), (92, 36)], 0, 34)
    sound(0, 0, 60, 'world/comp_hum1.wav', .9, 2); sound(0, 0, 200, 'world/lashum1.wav', .4, 3)


@loose
def rim(gaps):
    """The edge of the bowl: 40 high, more than what is jumped, so one gets in by a gap, or from above."""
    for k in range(16):
        if k in gaps: continue
        a0, a1 = 22.5 * (k - .5), 22.5 * (k + .5); m.hull([(r * cs(a)[0], r * cs(a)[1], z) for a in (a0, a1) for r, z in ((146, 0), (146, 40), (161, 22), (161, 0))], lambda n: 'stripes' if .3 < n[2] < .97 else 'rivet')


def core():
    """Cubes of uranium on their chains, from a lid that hangs from the crane."""
    m.prism(ngon(0, 0, 46, 8), 228, 238, 'lid'); m.prism(ngon(0, 0, 30, 8), 238, 252, 'steel'); g = random.Random(9)
    for r, n in ((10, 2), (33, 6)):
        for k in range(n):
            x, y = r * cs(360 * k / n + r)[0], r * cs(360 * k / n + r)[1]; top = 228
            for z in (58, 32, 6, -18, -40)[(1 if k % 2 else 0):]: z += g.uniform(-3, 3); m.box(x - .8, y - .8, z + 11, x + .8, y + .8, top, 'chain'); m.box(x - 5.5, y - 5.5, z, x + 5.5, y + 5.5, z + 11, 'cube'); top = z


@loose
def crane():
    """The bridge of the crane: two girders from wall to wall, its rail round the hall and the trolley over the core."""
    ring(378, 398, 296, 306, 'steel', skip=())
    with m.frame(0, 0, 12):
        for s in (-1, 1):
            m.box(-384, s * 34 - 7, 306, 384, s * 34 + 7, 311, 'ochre'); m.box(-384, s * 34 - 7, 334, 384, s * 34 + 7, 339, 'ochre'); m.box(-384, s * 34 - 2, 311, 384, s * 34 + 2, 334, 'ochre')
            m.box(-388 if s < 0 else 372, -52, 306, -372 if s < 0 else 388, 52, 326, 'ochre')
        m.box(-40, -46, 339, 40, 46, 346, 'steel'); m.bevel(-30, -30, 346, 24, 26, 376, 'ochre', 4); m.rod((-20, -36, 356), (-20, 36, 356), 13, 'khaki', 8); m.box(26, -14, 346, 40, 14, 370, 'cab')
        for a in (-12, 12): m.rod((a, 0, 252), (a, 0, 348), 1.6, 'chain', 4)
        m.box(-18, -10, 252, 18, 10, 262, 'ochre'); m.box(150, -30, 262, 206, 30, 306, 'ochre'); m.box(150, -31, 280, 206, 31, 300, 'darkglass')                # its cabin


@loose
def machines():
    """What stands round the bowl: pumps and heat exchangers with pipes over the heads."""
    for k in range(8):
        with m.frame(0, 0, 45 * k):
            if k % 2:                                                              # an exchanger: a tall boiler on a plinth, with its pipe to the bowl
                m.hull([(x, y, z) for z, e in ((0, 0), (10, 0), (16, 5)) for x in (212 + e, 266 - e) for y in (-34 + e, 34 - e)], 'conc'); m.prism(ngon(240, 0, 25, 8), 16, 96, 'bigpipe', 'rivet')
                m.hull([(x, y, 96) for x, y in ngon(240, 0, 25, 8)] + [(x, y, 110) for x, y in ngon(240, 0, 11, 8)], 'rivet'); [m.prism(ngon(240, 0, 28, 8), z, z + 5, 'rivet') for z in (30, 78)]
                pipe([(240, 0, 108), (240, 0, 128), (172, 0, 128), (152, 0, 96), (152, 0, 28)], 7, 'pipec'); m.box(208, -20, 16, 217, 20, 60, 'cab'); m.picture((208, 0, -90), 0, 22, 34, 34, 'cpan', 1); valve(240, 30, 60, 11, 'y')
                for s in (-1, 1): m.rod((240, s * 25, 40), (240, s * 40, 40), 6, 'pipes', 6); m.rod((240, s * 40, 46), (240, s * 40, 0), 6, 'pipes', 6)
            else:                                                                  # a pump: motor lying on its bed, switches at its back
                m.bevel(210, -46, 0, 264, 46, 14, 'conc', 4); m.rod((238, -42, 40), (238, 8, 40), 23, 'grey', 8); m.rod((238, 8, 40), (238, 18, 40), 27, 'rivet', 8); m.rod((238, 18, 38), (238, 42, 38), 17, 'pipered', 8); [m.box(219, y, 14, 257, y + 8, 28, 'steel') for y in (-34, -6, 26)]
                pipe([(238, 32, 50), (238, 32, 84), (150, 32, 84), (150, 32, 26)], 7, 'pipes')
    ring(284, 288, 0, 1.2, 'stripes')


def gallery():
    # the floor of the gallery, its edge, brackets and columns
    ring(332, 408, G - 6, G, 'grate', 'grate', 'grate'); ring(328, 336, G - 13, G + 3, 'steel')
    for k in range(16):
        a = 11.25 + 22.5 * k; x, y = cs(a)
        with m.frame(0, 0, a): m.hull([(q, v, z) for v in (-4, 4) for q, z in ((408, G - 6), (334, G - 6), (334, G - 14), (408, G - 52))], 'beam')
        if k in (0, 1, 4, 7, 8, 9, 12, 15): m.box(339 * x - 6, 339 * y - 6, 0, 339 * x + 6, 339 * y + 6, G - 13, 'beam'); m.box(339 * x - 11, 339 * y - 11, 0, 339 * x + 11, 339 * y + 11, 8, 'rivet')
    V = [(331 * cs(11.25 + 22.5 * k)[0], 331 * cs(11.25 + 22.5 * k)[1]) for k in range(16)]
    arms = (22.5, 112.5, 202.5, 292.5)
    for k in range(16):                                                            # railing: open at the catwalks and at the two stairs, broken in two places
        a = 22.5 * (k + 1)
        if a in arms or a in (67.5, 247.5): continue
        if a in (157.5, 315): continue                                             # torn off: a way to jump
        fence([V[k], V[(k + 1) % 16]], G, 36, post=140, mid=True)
    for a in (67.5, 247.5):                                                        # two stairs from the floor
        with m.frame(0, 0, a - 90): steps(-100, 300, '+x', 0, G, 56, 13, 12.3); m.box(69, 272, G - 8, 108, 340, G, 'steel', 'tread')
        with m.frame(0, 0, a - 90): bar((-96, 273, 6), (72, 273, G - 6), 4, 12, 'steel'); bar((-96, 327, 6), (72, 327, G - 6), 4, 12, 'steel'); bar((-92, 273, 46), (74, 273, G + 34), 3, 3, 'rail'); [bar((-92 + 13 * i, 273, 12.3 * i + 12), (-92 + 13 * i, 273, 12.3 * i + 46), 3, 3, 'rail') for i in (0, 4, 8, 12)]; fence([(74, 273), (107, 273), (107, 318)], G, 36)
    # catwalks to the middle
    for a in arms:
        with m.frame(0, 0, a):
            m.box(96, -29, G - 6, 336, 29, G, 'steel', 'grate', 'grate'); [m.box(96, s * 29 - 3, G - 14, 336, s * 29 + 3, G + 3, 'beam') for s in (-1, 1)]
            [m.beam((332, s * 24, G - 60), (262, s * 24, G - 12), 6, 6, 'beam') for s in (-1, 1)]
            for s in (-1, 1): fence([(328, s * 29), (108, s * 29)], G, 36, gone=((3,) if (a in (22.5, 202.5)) == (s > 0) else (2,)), post=55, mid=True)
    # the platform over the core
    ring(54, 108, G - 6, G, 'steel', 'grate', 'grate', 8); ring(50, 56, G - 12, G + 4, 'rivet', None, None, 8)
    P = lambda r, a: (r * cs(a)[0], r * cs(a)[1])
    fence([P(57, 22.5 + 45 * k) for k in range(9)], G, 36, post=60, mid=True)
    for a in (67.5, 157.5, 247.5, 337.5): fence([P(105, a - 24), P(105, a - 1)], G, 36, post=60); a in (67.5, 247.5) and fence([P(105, a - 1), P(105, a + 24)], G, 36, post=60)
    with m.frame(0, 0, 67.5): cabinet(94, 0, G, 90, 46, 14, 40, 'giz8', 'plate')


# ---------------------------------------------------------------- under the ground
def tunnels():
    for k in range(8):
        a = 45 * k; q = math.cos(math.radians(22.5))
        with m.frame(0, 0, a + 22.5): m.hull([(x, y, z) for y in (-6, 6) for x, z in ((378, TUN), (366, TUN), (366, -118), (344, -98), (378, -94))], 'conc'); m.hull([(x, y, z) for y in (-6, 6) for x, z in ((268, TUN), (281, TUN), (281, -118), (300, -98), (268, -94))], 'conc'); m.box(292, -6, -101, 352, 6, -94, 'conc')
        with m.frame(0, 0, a): m.rod((258, -100, -118), (258, 100, -118), 6, 'pipec', 6); m.rod((258, -100, -134), (258, 100, -134), 4, 'pipes', 6); m.box(342, -90, -130, 346, 90, -112, 'wires')
        if a not in (45, 0, 180, 225): x, y = 300 * cs(a)[0], 300 * cs(a)[1]; m.light(x, y, -120, 95, (.9, .85, .7))
        with m.frame(0, 0, a - 90): alarm('n', 346, 62 if k % 2 else -62, -140, 105)
    for a in (45, 0, 180, 225): m.light(316 * cs(a)[0], 316 * cs(a)[1], -60, 60, WHITE)
    # pumps
    for x in (-150, 150):
        m.bevel(x - 44, 400, -216, x + 44, 520, -202, 'conc', 4); m.rod((x, 410, -170), (x, 464, -170), 27, 'grey', 10); m.rod((x, 464, -170), (x, 474, -170), 31, 'rivet', 10); m.rod((x, 474, -172), (x, 510, -172), 20, 'pipered', 8); [m.box(x - 24, y, -202, x + 24, y + 9, -184, 'steel') for y in (418, 446, 488)]
        pipe([(x, 492, -160), (x, 492, -108), (x, 564, -108)], 12, 'bigpipe'); valve(x, 478, -124, 13, 'y')
    pipe([(-226, 392, -100), (226, 392, -100)], 9, 'pipec', joint=90); pipe([(-226, 372, -112), (226, 372, -112)], 6, 'pipes', joint=120)
    cabinet(-60, 560, -216, 0, 44, 16, 84, 'mach2') ; cabinet(-108 + 4, 560, -216, 0, 40, 16, 84, 'giz3'); pic('e', 230, 470 - 62, -170, 50, 25, 'smt'); drum(200, 380, -216) ; drum(-200, 530, -216); drum(-176, 540, -216, lying=20)
    for x in (-150, 0, 150): tube(x, 440, -74, 0, 60, 120, (1, .84, .6))
    alarm('w', -230, 420, -120); alarm('e', 230, 510, -120); m.box(-52, 356, -100, 52, 362, -92, 'stripes')
    # the passages: ribs, lamps, pipes
    for x0, y0, x1, y1 in ((-440, 440, -240, 500), (240, 438, 500, 502), (350, -36, 590, 36), (-590, -36, -350, 36)): ribs(x0, y0, x1, y1, TUN, -96, 104, 10, 'conc', 20)
    for x, y, s, p, c in ((-340, 470, 'n', 500, -340), (380, 470, 's', 438, 380), (450, 0, 'n', 36, 450), (566, 0, 's', -36, 566), (-450, 0, 's', -36, -450), (-560, 0, 'n', 36, -560)): alarm(s, p, c, -138, 110)
    for x, y in ((-300, -300), (-390, -390), (290, -290)): m.light(x, y, -120, 90, RED); m.box(x - 8, y - 8, -100, x + 8, y + 8, -94, 'iron', bottom='lampr')
    alarm('n', -394, -560, -138, 110); alarm('w', -696, -470, -138, 100); alarm('e', 406, -480, -138, 110); alarm('w', 334, -600, -138, 110); alarm('e', -624, -560, -138, 80)
    for a, b in (((-230, -258), (-420, -448)), ((258, -230), (398, -368))): m.rod((*a, -116), (*b, -116), 5, 'pipec', 6)
    for x, y in ((560, 480), (-560, 10), (-660, -420), (380, -620)): m.light(x, y, -120, 70, (.9, .8, .6))
    m.rod((398, -376, -116), (398, -650, -116), 5, 'pipec', 6); drum(-440, -410, TUN); drum(-468, -404, TUN, tex='ochre');
    # lamps on the stairs
    for x, y, z, c in ((0, 640, -60, WARM), (-500, 470, -60, WHITE), (536, 580, -80, WHITE), (636, 140, -20, WHITE), (-626, -140, -20, GREEN), (480, -690, -60, WHITE), (640, -690, 60, WHITE), (-660, -700, -70, WHITE)): m.light(x, y, z, 80, c)
    for a in (315, 135): m.light(314 * cs(a)[0], 314 * cs(a)[1], -50, 80, WHITE)
    sound(0, 300, -150, 'world/drip_amb.wav', .5, 3); sound(0, 460, -150, 'world/mach2.wav', .6, 3); sound(-300, -300, -150, 'world/drip_amb.wav', .5, 3)


# ---------------------------------------------------------------- north: turbines, valves, workshop
def generator(x, y, s):
    """A turbine and its generator on one shaft along x: s which end has the turbine."""
    z = -56; c = z + 86
    with m.frame(x, y, 0 if s > 0 else 180):
        m.hull([(u, v, q) for q, e in ((z, 0), (z + 16, 0), (z + 22, 6)) for u in (-124 + e, 124 - e) for v in (-64 + e, 64 - e)], 'conc'); m.box(-126, -66, z, 126, 66, z + 3, 'stripes')
        m.rod((-92, 0, c), (-2, 0, c), 62, 'ochre', 12); [m.rod((a, 0, c), (a + 8, 0, c), 67, 'rivet', 12) for a in (-94, -50, -8)]; m.hull([(q, r * v, c + r * w) for q, r in ((-106, 40), (-94, 58)) for v, w in ngon(0, 0, 1, 12)], 'khaki'); m.box(-92, -64, z + 22, -4, 64, c - 26, 'steel')
        m.rod((-124, 0, c), (-104, 0, c), 20, 'grey', 8); m.box(-60, -20, c + 58, -30, 20, c + 74, 'cab')                                   # exciter, box of the cables
        wheel = []                                                                 # the shaft and its flywheel turn
        for b in ([(-2, 34, 9, 8), (10, 18, 34, 10)]):
            before = len(m.brushes); _rod((b[0], 0, c), (b[1], 0, c), b[2], 'shaft' if b[2] < 20 else 'pipered', b[3], detail=True); wheel += m.brushes[before:]; del m.brushes[before:]
        before = len(m.brushes); [m.box(8, -3, c + q - 4, 20, 3, c + q + 4, 'white') for q in (-28, 28)]; wheel += m.brushes[before:]; del m.brushes[before:]
        m.turning(wheel, m.P(14, 0, c), 220); m.clip(-4, -62, z + 20, 38, 62, c + 60)            # nobody gets caught by the flywheel
        m.rod((36, 0, c - 6), (92, 0, c - 6), 48, 'khaki', 10); m.rod((34, 0, c - 6), (40, 0, c - 6), 54, 'rivet', 10); m.rod((88, 0, c - 6), (94, 0, c - 6), 54, 'rivet', 10); m.box(38, -46, z + 22, 90, 46, c - 40, 'steel'); valve(66, -52, c + 6, 12, 'y'); m.box(100, -34, z + 20, 114, 34, z + 70, 'cab'); m.picture((114, 0, 90), 0, z + 26, 50, 38, 'ctr2', 1)


def turbines():
    generator(-190, 774, -1); generator(190, 774, 1)
    # water to the turbines, from the valves behind the wall
    pipe([(506, 830, 112), (256, 830, 112), (256, 790, 70)], 27, 'pipered', joint=130); pipe([(-256, 900, 120), (-256, 840, 120), (-256, 795, 70)], 20, 'bigpipe')
    # gallery of the south side, on columns, with the stairs to the pit
    m.box(-420, 480, G - 6, 420, 572, G, 'steel', 'grate', 'grate'); m.box(-420, 566, G - 14, 420, 574, G + 3, 'beam')
    for x in (-400, -280, -150, -72, 72, 150, 280, 400): m.box(x - 6, 560, 0, x + 6, 572, G - 13, 'beam'); m.box(x - 10, 556, 0, x + 10, 576, 7, 'rivet'); m.hull([(x + a, y, z) for a in (-3, 3) for y, z in ((482, G - 6), (560, G - 6), (560, G - 14), (482, G - 46))], 'beam')
    steps(-324, 621, '+x', -56, G, 56, 13, 12); m.box(-92, 572, G - 8, -34, 650, G, 'steel', 'tread'); [bar((-322, 621 + s * 27, -50), (-92, 621 + s * 27, G - 6), 4, 13, 'steel') for s in (-1, 1)]; bar((-318, 648, 0), (-90, 648, G + 34), 3, 3, 'rail'); [bar((-318 + 13 * i, 648, -44 + 12 * i), (-318 + 13 * i, 648, -10 + 12 * i), 3, 3, 'rail') for i in (0, 4, 8, 12, 16)]
    m.beam((-40, 644, -56), (-40, 644, G - 8), 10, 10, 'beam'); m.beam((-88, 644, -56), (-88, 644, G - 8), 10, 10, 'beam') ; fence([(-90, 650), (-34, 650), (-34, 574)], G, 36)
    fence([(-416, 572), (-94, 572)], G, 36, gone=(1,), post=80, mid=True); fence([(-34, 572), (416, 572)], G, 36, gone=(4,), post=80, mid=True)
    for x0, x1 in ((-366, -330), (-200, 144), (236, 366)): fence([(x0, 592), (x1, 592)], 0, 34, gone=(1,) if x1 == 144 else ())
    m.stairs(190, 660, -56, 0, '-y', 84, run=14, rise=11.2, tread='tread', side='conc'); m.box(-420, 586, -1, 420, 592, 1.4, 'stripes')
    fence([(-33, 594), (-33, 728)], -56, 34); fence([(33, 594), (33, 728)], -56, 34)
    # ribs of the vault on pilasters of concrete
    for x in (-352, -176, 0, 176, 352):
        for s in (-1, 1): Y = lambda v: 690 + s * v; m.hull([(x + a, Y(v), z) for a in (-14, 14) for v, z in ((212, 0), (212, 214), (198, 0), (198, 206))], 'pil'); m.hull([(x + a, Y(v), z) for a in (-11, 11) for v, z in ((210, 214), (196, 206), (138, 276), (144, 288))], 'pil'); m.hull([(x + a, Y(v), z) for a in (-11, 11) for v, z in ((144, 288), (138, 275), (0, 306), (0, 320))], 'pil')
    m.clip(-420, 880, 0, 420, 900, 120)                                              # the ledge behind the machines: nobody's
    # north wall: the switchboard and its pipes
    pic('n', 900, 0, 30, 176, 128, 'bigb', 6, 'iron'); cabinet(-120, 900, 0, 0, 64, 15, 100, 'redm'); cabinet(120, 900, 0, 0, 64, 15, 100, 'redm'); pic('n', 900, -300, 60, 90, 90, 'pnp', 4, 'iron'); pic('n', 900, 300, 60, 90, 90, 'ctr1', 4, 'iron')
    for z, r, t in ((180, 9, 'pipec'), (200, 6, 'pipes')): pipe([(-420, 888, z), (420, 888, z)], r, t, joint=140)
    pic('s', 480, 196, 50, 56, 56, 'swar', 2, 'iron'); pic('s', 480, -204, 46, 78, 39, 'sgef', 2, 'iron'); pic('s', 480, 290, 40, 46, 58, 'sfeind', 2, 'iron')
    # doors, things of the floor
    gate(-420, 552, 90, 68, 110, 0, 10, 'conc', 8, ('smt', 66, 22)); gate(-420, 525, 90, 70, 108, G, 9, 'panelm', 6); gate(420, 525, -90, 70, 108, G, 9, 'panelm', 6)
    m.crate(330, 510, 0, 40, 10, 'crate2'); m.crate(376, 506, 0, 34, -8, 'crate2'); drum(-386, 496) ; drum(-360, 500); m.table(-230, 498, 0, 80, 32, 32); m.crate(360, 860, -56, 38, 14, 'crate2'); drum(-370, 860, -56); drum(-344, 868, -56); drum(-366, 836, -56, lying=80); m.crate(376, 640, -56, 30, 0)
    # warm light
    for x in (-264, -88, 88, 264):
        m.box(x - 1, 689, 270, x + 1, 691, 316, 'iron'); m.hull([(x + a, 690 + b, 270) for a in (-8, 8) for b in (-8, 8)] + [(x + a, 690 + b, 256) for a in (-26, 26) for b in (-26, 26)], 'khaki', bottom='lampo'); m.light(x, 690, 236, 215, WARM)
        tube(x, 522, G - 6, 0, 60, 115, WARM, 'lampa'); alarm('n', 900, x + (30 if x > 0 else -30), 160, 80, 'lampo', WARM)
    m.light(-190, 840, -10, 70, WARM); m.light(190, 840, -10, 70, WARM); sound(-190, 765, 40, 'world/turbine1.wav', .8, 2); sound(190, 765, 40, 'world/turbine1.wav', .8, 2)


def valves():
    """The chamber where the penstocks come in: red pipes over the heads, that can be walked on from the balcony."""
    for y, dx in ((650, 0), (740, 0), (830, 0)):
        pipe([(884, y, 112), (504, y, 112)], 27, 'pipered', 8, joint=190)
        for x in (600, 760) if y != 650 else (760,): m.hull([(x + a, y + b, z) for a in (-10, 10) for b, z in ((-22, -56), (22, -56), (-27, 100), (27, 100))], 'conc')
        m.rod((680, y, 138), (680, y, 160), 7, 'grey', 8); valve(680, y, 164, 17, 'z')
    for x in (694, 884 - 12): m.hull([(x + a, y, z) for a in (-9, 9) for y, z in ((604, 190), (616, 184), (740, 262), (740, 274))], 'conc'); m.hull([(x + a, y, z) for a in (-9, 9) for y, z in ((884, 190), (872, 184), (740, 262), (740, 274))], 'conc')
    # balcony of the corridor over it, open to jump on the pipes
    m.box(560, 600, G - 10, 690, 640, G, 'steel', 'tread'); fence([(560, 640), (640, 640)], G, 36); fence([(690, 602), (690, 640)], G, 36); [m.hull([(x + a, y, z) for a in (-4, 4) for y, z in ((604, G - 10), (640, G - 10), (640, G - 16), (604, G - 50))], 'beam') for x in (568, 684)]
    cabinet(884, 700, -56, -90, 64, 20, 96, 'ctr1'); cabinet(884, 786, -56, -90, 50, 20, 96, 'giz3'); pic('n', 884, 600, -6, 96, 72, 'plan', 3, 'iron'); pic('n', 884, 760, 0, 72, 24, 'smt', 2, 'iron'); m.crate(530, 850, -56, 40, 10, 'crate2'); m.crate(572, 856, -56, 34, -14, 'crate2'); drum(840, 850, -56); drum(866, 838, -56); drum(720, 624, -56, lying=10)
    m.light(450, 700, 120, 130, WARM); m.light(450, 800, 70, 110, WARM); m.light(560, 820, 10, 90, (1, .9, .7))
    for x, y in ((600, 700), (780, 780), (700, 860)): tube(x, y, 262 if y != 860 else 206, 0, 60, 150, (1, .9, .7))
    m.light(620, 640, 40, 90, (1, .9, .7)); m.light(800, 690, 20, 100, (1, .9, .7)); alarm('s', 604, 730, 40, 90, 'lampo', WARM); alarm('e', 884, 640, 30, 90, 'lampo', WARM); gate(806, 604, 180, 108, 116, -56, 10, 'conc', 8)
    fence([(568, 606), (568, 660)], -56, 34); sound(700, 740, 60, 'world/water1.wav', .7, 3)
    # the two corridors of the gallery, and the ramp to the store
    ribs(560, 250, 632, 480, G, 268, 100, 9, 'conc', 1)
    for y in (270, 390, 520): tube(596, y, 268, 90, 60, 110, WHITE)
    tube(816, 400, 108, 90, 60, 110, WHITE); tube(816, 530, 108, 90, 60, 100, (1, .9, .7)); pic('e', 632, 440, G + 34, 48, 60, 'sfeind', 2); pic('w', 560, 330, G + 50, 66, 22, 'shq', 2); pipe([(852, 330, 98), (852, 600, 98)], 6, 'pipes', joint=90)


def workshop():
    """Where the uranium was cast and cut: furnace, lathe, benches."""
    for y in (520, 656, 792):
        for s, x in ((1, -588), (-1, -904)): m.hull([(q, y + a, z) for a in (-8, 8) for q, z in ((x, 0), (x - s * 12, 0), (x - s * 12, 112), (x, 122))], 'conc')
        m.beam((-592, y, 118), (-704, y, 190), 10, 12, 'beam'); m.beam((-900, y, 118), (-788, y, 190), 10, 12, 'beam'); m.beam((-592, y, 122), (-900, y, 122), 8, 10, 'beam'); m.box(-749, y - 4, 124, -743, y + 4, 194, 'beam')
    # furnace in the corner, with its chimney and its mouth lit
    m.prism(ngon(-846, 822, 50, 8), 0, 84, 'brick', 'rivet'); m.hull([(x, y, 84) for x, y in ngon(-846, 822, 50, 8)] + [(x, y, 118) for x, y in ngon(-846, 822, 20, 8)], 'rivet'); m.rod((-846, 822, 112), (-846, 822, 190), 14, 'bigpipe', 8); m.picture((-846 + 35, 822 - 35, 45), 0, 22, 34, 26, 'lampo', 2, frame='iron'); m.light(-790, 770, 34, 130, (1, .5, .2))
    # lathe, press, benches with tools
    m.bevel(-764, 640, 0, -728, 760, 34, 'steel', 3); m.box(-762, 642, 34, -730, 670, 62, 'cab'); m.rod((-746, 670, 50), (-746, 730, 50), 7, 'cube', 8); m.box(-758, 730, 34, -734, 748, 58, 'cab'); m.rod((-746, 668, 50), (-746, 676, 50), 14, 'grey', 8)
    m.bevel(-660, 620, 0, -616, 664, 40, 'steel', 3); m.box(-656, 644, 40, -620, 662, 100, 'khaki'); m.box(-656, 618, 84, -620, 662, 104, 'khaki'); m.rod((-638, 630, 58), (-638, 630, 84), 6, 'grey', 8)
    m.table(-880, 640, 0, 120, 34, 34, 90); m.table(-880, 530, 0, 70, 34, 34, 90); pic('w', -904, 640, 48, 104, 60, 'tools', 2); pic('n', 880, -690, 50, 90, 60, 'tools', 2, 'wood'); m.table(-690, 860, 0, 110, 34, 34); [m.box(x, 852, 34, x + 10, 862, 44, 'cube') for x in (-730, -716, -702, -660)]; [m.box(x, 853, 44, x + 10, 863, 54, 'cube') for x in (-724, -709)]
    m.crate(-616, 850, 0, 42, 8, 'crate2'); m.crate(-620, 806, 0, 34, -12, 'crate2'); m.crate(-614, 848, 42, 30, 24, 'crate2'); drum(-868, 470); drum(-842, 460); cabinet(-690, 430, 0, 180, 60, 18, 88, 'mach2'); cabinet(-752, 430, 0, 180, 54, 18, 88, 'giz4')
    for x, y in ((-746, 560), (-746, 700), (-670, 780), (-850, 700)): m.lamp(x, y, 120 if y != 780 else 130, 0, WHITE, 8); m.light(x, y, 96, 135, (1, .88, .68))
    gate(-588, 552, -90, 68, 110, 0, 10, 'conc', 8, ('sgen', 50, 24)); gate(-816, 430, 180, 72, 108, 0, 10, 'conc', 8); fence([(-590, 502), (-652, 502)], 0, 34)
    # corridors
    ribs(-580, 518, -424, 586, 0, 110, 80, 9, 'conc', 1); tube(-500, 552, 110, 0, 60, 110, (1, .88, .68)); tube(-500, 525, 268, 0, 60, 105, WHITE); tube(-549, 420, 268, 90, 60, 105, WHITE); pic('n', 560, -480, G + 40, 40, 56, 'sfeind', 2); m.crate(-560, 540, G, 34, 12, 'crate2'); tube(-816, 380, 108, 90, 60, 100, GREEN)


# ---------------------------------------------------------------- east: heavy water, control room
def store():
    for y in (-145, 20, 185):                                                      # tanks of heavy water
        m.prism(ngon(826, y, 62, 12), 0, 12, 'conc'); m.prism(ngon(826, y, 54, 12), 12, 150, 'tank', 'plate'); [m.prism(ngon(826, y, 57, 12), z, z + 6, 'steel') for z in (40, 104)]; m.prism(ngon(826, y, 57, 12), 146, 154, 'steel', 'tread')
        m.picture((826 - 54, y, -90), 0, 62, 38, 38, 'skull' if y != 20 else 'swar', 2, frame='iron'); pipe([(826, y, 154), (826, y, 196), (904, y, 196)], 8, 'pipes')
    pipe([(884, -258, 60), (884, 326, 60)], 9, 'pipec', joint=120); [m.rod((884, y, 60), (866, y, 30), 6, 'pipes', 6) for y in (-145, 20, 185)]
    # catwalk from the control room over the tanks, and its stairs
    m.box(704, -60, G - 8, 778, 214, G, 'steel', 'grate', 'grate'); m.box(772, -60, G - 13, 780, 214, G + 3, 'beam'); m.box(778, -20, G - 8, 800, 60, G - 1, 'steel', 'tread'); m.box(778, 145, G - 8, 800, 225, G - 1, 'steel', 'tread')
    fence([(778, 62), (778, 143)], G, 36); fence([(778, 214), (706, 214)], G, 36); fence([(778, -22), (778, -60), (756, -60)], G, 36); steps(730, -229, '+y', 0, G, 52, 13, 12.3); [bar((730 + s * 25, -227, 4), (730 + s * 25, -60, G - 6), 4, 13, 'steel') for s in (-1, 1)]; bar((756, -225, 48), (756, -60, G + 34), 3, 3, 'rail'); [bar((756, -225 + 13 * i, 12.3 * i + 10), (756, -225 + 13 * i, 12.3 * i + 48), 3, 3, 'rail') for i in (0, 4, 8, 12)]
    for y in (-60, 78, 214): m.box(768, y - 5, 0, 778, y + 5, G - 13, 'beam')
    # low part: columns with their heads, racks of drums
    for y in (-200, -100, 100, 200, 290): m.prism(ngon(686, y, 12, 8), 0, 112, 'conc'); m.hull([(686 + a * r, y + b * r, z) for a in (-1, 1) for b in (-1, 1) for r, z in ((10, 104), (20, 132))], 'conc')
    for y0 in (-250, -168):                                                        # a rack: two shelves of drums, lying
        for x in (512, 584): [m.box(x - 3, y, 0, x + 3, y + 5, 96, 'iron') for y in (y0, y0 + 64)]
        for z in (8, 56): m.box(508, y0, z, 588, y0 + 5, z + 5, 'iron'); m.box(508, y0 + 62, z, 588, y0 + 67, z + 5, 'iron'); [drum(x, y0 + 34, z + 4, lying=90) for x in (528, 556) if (x, z, y0) != (556, 56, -168)]
    for x, y, l in ((520, 146, None), (548, 152, None), (520, 300, None), (548, 306, None), (524, 270, 80), (690, 262, None)): drum(x, y, 0, l)
    m.crate(664, -210, 0, 44, 10, 'crate2'); m.crate(660, -166, 0, 36, -8, 'crate2'); m.crate(666, -208, 44, 32, 30, 'crate2'); m.crate(880, 90, 0, 36, 0, 'crate2'); m.crate(876, -90, 0, 40, 8, 'crate2'); m.crate(740, 296, 0, 42, 14)
    pic('s', -262, 600, 60, 72, 24, 'sst', 2, 'iron'); pic('w', 500, 220, 54, 72, 36, 'srau', 2, 'iron'); pic('n', 332, 610, 50, 64, 64, 'swar', 2, 'iron'); fence([(600, 246), (600, 98), (672, 98), (672, 246)], 0, 34)
    gate(806, 332, 0, 108, 116, 0, 10, 'conc', 8); gate(816, -262, 180, 72, 104, 0, 10, 'conc', 8, ('shq', 66, 22)); gate(704, 0, 90, 76, 104, G, 9, 'panelm', 6)
    for x, y in ((560, -80), (560, 60), (640, 290), (640, -120), (560, 200)): tube(x, y, 132, 90, 60, 135, (.85, .95, 1))
    for y in (-170, 40, 240): m.box(801, y - 1, 236, 803, y + 1, 270, 'iron'); m.hull([(802 + a, y + b, 236) for a in (-6, 6) for b in (-6, 6)] + [(802 + a, y + b, 224) for a in (-20, 20) for b in (-20, 20)], 'grey', bottom='lampw'); m.light(780, y, 206, 170, (.85, .95, 1))
    m.light(730, -120, 60, 80, (.85, .95, 1)); m.light(740, 150, 70, 80, (.85, .95, 1)); sound(820, 0, 100, 'world/comp_hum2.wav', .5, 3)


def control():
    """The control room: what is left of its windows looks into the hall."""
    for a, w in ((0, 128), (-22.5, 112)):
        with m.frame(0, 0, a - 90):
            m.box(-w / 2 - 6, 396, 190, w / 2 + 6, 438 if a else 430, 196, 'steel'); n = 3 if a == 0 else 2
            for k in range(1, n + (a == 0)): u = -w / 2 + w * k / (n + (a == 0)); m.box(u - 2.5, 408, 196, u + 2.5, 414, 268 if k != 2 else 226, 'iron')
            m.box(-w / 2, 408, 262, w / 2, 414, 268, 'iron'); g = random.Random(int(w))
            for k in range(7):                                                     # splinters still in the frame
                u = g.uniform(-w / 2 + 6, w / 2 - 6); h = g.uniform(6, 22); up = k % 2; z = 196 if not up else 262; m.hull([(u + q, 410 + v, z + (h if j else 0) * (-1 if up else 1)) for q, j in ((-7, 0), (7, 0), (g.uniform(-3, 3), 1)) for v in (0, 1)], 'glass')
    with m.frame(0, 0, 0): desk(466, 0, G, 90, 130, 'console', 30); [desk(452 + 8, y, G, 90 - s * 26, 74, t, 28) for y, s, t in ((-110, 1, 'giz8'), )]
    m.chair(506, 14, G, 90); m.chair(500, -96, G, 60, True)
    cabinet(450, 206 + 6, G, 0 + 6, 62, 20, 98, 'giz4'); cabinet(514, 206, G, 6, 60, 20, 98, 'giz3'); cabinet(520, -212, G, 180 - 6, 62, 20, 98, 'ctr1'); cabinet(456, -218, G, 174, 60, 20, 98, 'mach1'); desk(684, 104, G, -90, 84, 'console', 24); desk(684, -104, G, -90, 84, 'giz8', 24)
    m.table(610, 20, G, 96, 50, 30, 8, 'planks'); m.box(590, 8, G + 30, 622, 34, G + 31, 'plan'); m.chair(612, 58, G, 0); m.chair(560, 10, G, 110)
    for x, y, a in ((480, 0, 90), (600, 110, 0), (600, -110, 0)): tube(x, y, 290, a, 64, 140, (.92, 1, .9), drop=10)
    m.light(440, 0, 210, 70, BLUE); alarm('e', 690, 60, 262, 60) ; gate(596, 204, 0, 72, 108, G, 9, 'panelm', 6); gate(596, -204, 180, 72, 108, G, 9, 'panelm', 6); gate(690, 0, -90, 76, 104, G, 9, 'panelm', 6); sound(560, 0, 220, 'world/comp_hum3.wav', .5, 3)
    # guard room of the east, at the level of the terrace
    m.table(690, -456, 64, 90, 36, 30, 0); m.chair(620, -462, 64, 200, True); [m.box(530 + k * 30, -482, 64, 558 + k * 30, -466, 140, 'locker') for k in range(4)]; m.crate(740, -356, 64, 40, 6, 'crate2'); m.crate(702, -352, 64, 32, -12, 'crate2'); pic('s', -482, 706, 110, 60, 60, 'map', 2, 'wood'); pic('n', -332, 690, 116, 50, 56, 'sfeind', 2, 'wood')
    for x in (600, 780): tube(x, -406, 196, 0, 60, 145, (1, .9, .7), drop=8)
    gate(816, -482, 180, 86, 108, 64, 10, 'conc', 6); gate(596, -332, 0, 70, 104, 64, 10, 'conc', 6); gate(816, -332, 0, 72, 104, 64, 10, 'conc', 6); gate(520, -449, 90, 66, 104, 64, 10, 'conc', 6); tube(340, -449, 266, 0, 60, 110, WHITE); m.light(470, -440, 190, 80, WHITE); m.light(596, -260, 220, 70, WHITE); m.light(816, -290, 80, 70, WHITE); m.light(815, -520, 130, 90, (.9, .95, 1)); pic('n', -416, 340, G + 40, 72, 24, 'shq', 2)


# ---------------------------------------------------------------- west: laboratory, airlock, offices
@loose
def tray(x, y, z, a=0, n=4):
    """Glass of a laboratory on a bench."""
    g = random.Random(int(x * 3 + y))
    with m.frame(x, y, a):
        for k in range(n):
            u = -n * 7 + k * 14; h = g.uniform(6, 16); r = g.uniform(2.5, 5); m.hull([(p, q, z) for p, q in ngon(u, 0, r, 6)] + [(p, q, z + h) for p, q in ngon(u, 0, r * .45, 6)], 'glass')
        m.box(-n * 7 - 4, 7, z, -n * 7 - 1, 9, z + 26, 'iron'); m.box(-n * 7 - 4, 0, z + 20, n * 6, 2, z + 22, 'iron')


def lab():
    # benches in the low part
    for x, y in ((-800, 22), (-660, 40)):
        m.box(x - 52, y - 17, 0, x + 52, y + 17, 33, 'plate'); m.box(x - 55, y - 20, 33, x + 55, y + 20, 37, 'whitet'); tray(x - 20, y, 37, 0, 3); m.box(x + 24, y - 9, 37, x + 46, y + 9, 56, 'cab')
    m.chair(-800, 58, 0, 0); m.chair(-690, 4, 0, 160, True); [cabinet(-904, y, 0, 90, 56, 22, 92, t) for y, t in ((-26, 'files'), (32, 'mach2'))]; cabinet(-590, -62, 0, 180, 56, 20, 92, 'ctr1'); cabinet(-650, -62, 0, 180, 56, 20, 92, 'files')
    # line of columns between the low part and the tall one
    for x in (-840, -740, -640): m.box(x - 9, 104, 0, x + 9, 118, 132, 'labc'); m.hull([(x + a, y, z) for y in (104, 118) for a, z in ((-9, 112), (9, 112), (-26, 134), (26, 134))], 'labc')
    # the magnet of the cyclotron: a yoke of steel and two poles, the thing of the tall part
    with m.frame(-770, 214, 12):
        m.bevel(-84, -40, 0, 84, 40, 10, 'conc', 3); [m.bevel(s * 68 - 17, -34, 10, s * 68 + 17, 34, 132, 'khaki', 4) for s in (-1, 1)]; m.bevel(-85, -34, 104, 85, 34, 138, 'khaki', 6); m.box(-51, -34, 10, 51, 34, 32, 'khaki')
        m.prism(ngon(0, 0, 32, 12), 32, 54, 'pipered'); m.prism(ngon(0, 0, 32, 12), 82, 104, 'pipered'); m.prism(ngon(0, 0, 25, 12), 54, 82, 'grey'); m.rod((0, -24, 68), (0, -56, 68), 5, 'pipec', 6); m.box(-12, -70, 60, 12, -54, 76, 'cab'); m.box(-14, -72, 0, 14, -52, 60, 'steel')
        m.picture((0, -34, 0), 0, 112, 70, 18, 'giz8', 1)
    # centrifuges against the north wall, under the stairs of the mezzanine
    for k in range(5): x = -880 + 4 + k * 0; m.prism(ngon(-884, 128 + k * 30, 11, 8), 0, 6, 'conc'); m.prism(ngon(-884, 128 + k * 30, 9, 8), 6, 74, 'grey', 'rivet'); m.rod((-884, 128 + k * 30, 74), (-884, 128 + k * 30, 90), 2.5, 'pipec', 6)
    m.rod((-884, 124, 88), (-884, 252, 88), 3, 'pipec', 6)
    # mezzanine: the way of the gallery through the laboratory
    m.box(-612, 108, G - 12, -500, 330, G, 'conc', 'labf', 'labc'); m.box(-616, 108, G - 16, -608, 268, G + 3, 'steel'); fence([(-612, 110), (-612, 268)], G, 36, gone=(1,)); steps(-794, 300, '+x', 0, G, 56, 14, 12.3); [bar((-792, 300 + s * 27, 4), (-612, 300 + s * 27, G - 6), 4, 13, 'steel') for s in (-1, 1)]; bar((-788, 273, 48), (-612, 273, G + 34), 3, 3, 'rail'); [bar((-788 + 14 * i, 273, 12.3 * i + 10), (-788 + 14 * i, 273, 12.3 * i + 48), 3, 3, 'rail') for i in (0, 4, 8, 12)]
    for y in (130, 256): m.box(-611, y - 6, 0, -599, y + 6, G - 12, 'steel')
    m.box(-560, 150, 0, -520, 250, 34, 'plate'); m.box(-563, 147, 34, -517, 253, 38, 'whitet'); tray(-540, 175, 38, 90, 3); m.box(-552, 214, 38, -528, 240, 62, 'cab'); m.crate(-540, 296, 0, 36, 10, 'crate2'); m.crate(-522, 128, G, 32, -10, 'crate2')
    pic('e', -500, 200, 52, 104, 70, 'plan', 2, 'wood'); pic('w', -904, 200, 120, 60, 60, 'swar', 2, 'iron'); pic('n', 330, -690, 190, 60, 60, 'clock', 2) ; pic('e', -500, 300, 60, 40, 50, 'aid', 3)
    gate(-816, 330, 0, 72, 108, 0, 10, 'labc', 8, ('smt', 66, 22)); gate(-725, -62, 180, 70, 106, 0, 10, 'labc', 8); gate(-549, 330, 0, 74, 108, G, 9, 'labc', 6)
    for x, y in ((-820, 20), (-700, 30), (-570, 30)): tube(x, y, 132, 0, 64, 140, GREEN)
    for x, y in ((-820, 170), (-690, 200)): tube(x, y, 286, 90, 64, 190, GREEN, drop=24)
    tube(-556, 200, G - 12, 90, 60, 120, GREEN); tube(-556, 190, 286, 90, 60, 110, GREEN, drop=10); sound(-770, 210, 90, 'world/l_hum1.wav', .5, 3)


def airlock():
    """Changing room of the west: lockers, showers, and the stairs from the tunnels and to the offices."""
    for k in range(5): m.box(-690 + k * 32, -472, 0, -660 + k * 32, -456, 78, 'locker')
    for y in (-420, -350, -280): m.box(-560, y - 3, 0, -500, y + 3, 84, 'whitet'); m.rod((-502, y + 32, 96), (-524, y + 32, 92), 2, 'pipes', 6); m.prism(ngon(-526, y + 32, 6, 6), 84, 91, 'pipes')
    m.rod((-504, -420, 98), (-504, -240, 98), 3, 'pipec', 6); m.box(-760, -330, 0, -724, -240, 16, 'wood', 'planks'); m.box(-700, -420, 14, -610, -396, 18, 'planks'); [m.box(x, -416, 0, x + 6, -400, 14, 'iron') for x in (-694, -622)]
    fence([(-662, -108), (-662, -244)], 0, 34); fence([(-590, -108), (-590, -244)], 0, 34)
    pic('e', -500, -180, 50, 46, 57, 'aid', 4); pic('s', -472, -600 + 50, 60, 40, 50, 'sfeind', 2); gate(-725, -104, 0, 70, 106, 0, 10, 'labc', 6); gate(-765, -472, 180, 74, 106, 0, 10, 'conc', 6)
    for x, y in ((-720, -200), (-720, -380), (-560, -320), (-540, -160)): tube(x, y, 132, 90 if x == -720 else 0, 60, 130, GREEN)
    m.light(-868, -380, 90, 80, GREEN); m.light(-765, -516, 70, 90, (.9, .95, 1))


def offices():
    # a wall with a door and a broken window parts the archive from the big office
    m.wall((-904, -92), (-500, -92), G, 290, 12, 'paperw', 'paperw', [m.op(94, 74, G, 104), m.op(230, 90, G + 38, 60), m.op(352, 62, G, 104)], detail=True, cap='wood')
    for u in (230,): m.box(-904 + u - 50, -96, G + 34, -904 + u + 50, -76, G + 39, 'wood')
    # archive: shelves in rows
    for x in (-870, -790, -710): m.box(x - 11, 0, G, x + 11, 66, G + 92, 'wood'); m.picture((x - 11, 33, -90), 0, G + 4, 62, 84, 'files', 1); m.picture((x + 11, 33, 90), 0, G + 4, 62, 84, 'files', 1)
    m.table(-640, -50, G, 70, 34, 30, 4); m.chair(-640, -20, G, 10); m.crate(-520, 56, G, 30, 10, 'crate2')
    # the big office: desk, map, safe, carpet; its windows look over the yard
    m.table(-660, -300, G, 110, 48, 31, -8, 'planks'); m.chair(-650, -262, G, 0); m.chair(-690, -350, G, 200); m.box(-524, -240, G, -500, -200, G + 56, 'cab'); m.picture((-524, -220, -90), 0, G + 8, 32, 42, 'mach2', 1); m.table(-560, -400, G, 90, 40, 30, 90, tip=True); cabinet(-500, -330, G, -90, 60, 20, 84, 'files')
    pic('e', -500, -150, G + 40, 84, 64, 'map', 2, 'wood'); pic('w', -904, -160, G + 44, 80, 62, 'plan', 2, 'wood'); pic('w', -904, -20, G + 60, 36, 36, 'clock', 2)
    m.railing(-834, -440, -834, -240, G, 34); m.railing(-900, -444, -836, -444, G, 34)
    for x, w in ((-590, 74), (-700, 74), (-812, 74)):
        with m.frame(x, -482): m.box(-w / 2 - 4, 0, 192, w / 2 + 4, 6, 198, 'wood'); m.box(-w / 2 - 6, -1, 262, w / 2 + 6, 4, 270, 'wood'); m.box(-2, -4, 198, 2, 0, 262, 'wood'); m.box(-w / 2, -4, 228, w / 2 if x != -700 else 0, 0, 232, 'wood')
        m.light(x, -520, 230, 70, (.9, .95, 1)); m.light(x, -450, 236, 60, (.9, .95, 1))
    for x, y, l in ((-660, -300, 150), (-800, -190, 130), (-560, -170, 110)): m.lamp(x, y, 290, l, (1, .82, .56), 18)
    for x, y in ((-830, -30), (-660, 10), (-560, 30)): m.lamp(x, y, 290, 125, (1, .82, .56), 14)
    gate(-500, -6, -90, 160, 116, G, 9, 'wood', 4)


# ---------------------------------------------------------------- south: the yard
def tower(x, y, z):
    """The cooling tower: legs, and a shell that narrows and opens again. Its stairs go down to the tunnels."""
    n = 12; H = [(26, 154), (130, 134), (240, 118), (340, 126)]; V = lambda r, k: (r * cs(360 * (k + .5) / n)[0], r * cs(360 * (k + .5) / n)[1])
    with m.frame(x, y, 7):                                                         # turned: its points are not rounded, and each side stays flat
      for k in range(n):
          for (h0, r0), (h1, r1) in zip(H, H[1:]): m.hull([(*V(r - t, q), h) for h, r in ((h0, r0), (h1, r1)) for q in (k, k + 1) for t in (0, 11)], lambda a: 'conc' if a[2] < .8 else 'conc2')
          m.hull([(*V(r, q), h) for q in (k, k + 1) for h, r in ((340, 111), (340, 132), (350, 111), (350, 132))], 'conc2'); m.hull([(*V(r, q), h) for q in (k, k + 1) for h, r in ((18, 138), (18, 160), (28, 138), (28, 158))], 'conc2')
          a, b = V(168, k), V(149, k + (.5 if k % 2 else -.5)); m.beam((*a, z - 4), (*b, 20), 13, 13, 'conc')
    # the basin: water up to the ankles, an island where the stairs come out, pipes with sprinklers
    y0, y1 = -817, -652; m.prism(ngon(x, y, 134, 12), -68, -57, 'basin'); whole = m.brushes.pop()
    m.brushes += [(b, *whole[1:]) for b in subtract(whole[0], hull_brush([(x + a, b, c) for a in (-37, 37) for b in (y0, y1 + 40) for c in (-90, -40)], 'basin'))]
    for s in (-1, 1): m.box(x + s * 37 - 4, y0 + 4, -70, x + s * 37 + 4, y1 + 2, -34, 'conc', 'stripes')
    m.box(x - 41, y1 - 2, -70, x + 41, y1 + 8, -34, 'conc', 'stripes'); m.bevel(x - 62, -892, -70, x + 62, y0 + 2, -48, 'conc', 4, 'conc2'); m.box(x + 58, -874, -52, x + 128, -834, -47, 'steel', 'grate'); m.box(x - 128, -874, -52, x - 58, -834, -47, 'steel', 'grate')
    m.rod((x, -854, -50), (x, -854, 64), 11, 'bigpipe', 8); m.prism(ngon(x, -854, 17, 8), 58, 66, 'rivet')
    for a in range(0, 360, 60): pipe([(x, -854, 60), (x + 92 * cs(a)[0], -854 + 92 * cs(a)[1], 60)], 4, 'pipes', 6)
    m.light(x, y, 150, 120, (.9, .96, 1)); sound(x, y, 0, 'world/water1.wav', .6, 3)


def wagon(x, y, z, a=0):
    """A goods wagon on the rails, its two doors open: one can go through it."""
    with m.frame(x, y, a, z):
        m.box(-46, -98, 26, 46, 98, 38, 'steel', 'planks'); m.box(-30, -108, 24, 30, 108, 34, 'beam')
        for s in (-1, 1):
            for v0, v1 in ((-98, -34), (34, 98)):
                b = m.box(min(s * 46, s * 42), v0, 38, max(s * 46, s * 42), v1, 116, 'corr')
            for v in (-98, -34, 34, 98): m.box(min(s * 48, s * 41), v - 3, 34, max(s * 48, s * 41), v + 3, 118, 'beam')
            m.box(min(s * 46, s * 51), 38, 40, max(s * 46, s * 51), 100, 112, 'rivet'); m.box(min(s * 48, s * 41), -98, 114, max(s * 48, s * 41), 98, 119, 'beam')
            m.box(-46, s * 98 - 2, 38, 46, s * 98 + 2, 116, 'corr'); [m.rod((s * 26 - 4, v, 14), (s * 26 + 4, v, 14), 14, 'wheel', 10) for v in (-72, -44, 44, 72)]; [m.box(min(s * 18, s * 14), v - 34, 12, max(s * 18, s * 14), v + 34, 24, 'iron') for v in (-58, 58)]; m.rod((s * 24, 106, 28), (s * 24, 116, 28), 6, 'iron', 6); m.rod((s * 24, -106, 28), (s * 24, -116, 28), 6, 'iron', 6)
        m.hull([(u, v, h) for v in (-104, 104) for u, h in ((-50, 117), (50, 117), (-34, 130), (34, 130), (0, 135))], 'steel', bottom='planks'); m.picture((-46, -66, -90), 0, 62, 30, 30, 'balken', 1); m.picture((46, 66 - 132, 90), 0, 62, 30, 30, 'balken', 1)
        drum(-24, 76, 38); drum(4, 80, 38); drum(28, 74, 38); m.crate(-20, -76, 38, 32, 6, 'crate2'); m.crate(20, -78, 38, 28, -9, 'crate2')


def yard():
    g = random.Random(3)
    # the line: from the closed portal of the south into the mountain
    for s in (-1, 1): m.box(s * 26 - 2, SOUTH, 2, s * 26 + 2, -412, 6, 'shaft')
    for k in range(18): y = -966 + k * 31.5; m.box(-42, y - 6, -1, 42, y + 6, 2.5, 'wood')
    m.hull([(x, y, z) for y in (SOUTH, FACE + 8) for x, z in ((-58, -1), (58, -1), (-48, 1.2), (48, 1.2))], 'ballast'); wagon(0, -742, 0)
    m.box(-90, SOUTH, 0, 90, -964, 170, 'conc'); m.box(-62, -966, 0, 62, -960, 128, 'rivet'); [m.box(min(s * 62, s * 78), -970, 0, max(s * 62, s * 78), -950, 140, 'conc') for s in (-1, 1)]; m.box(-86, -970, 128, 86, -946, 152, 'conc'); m.picture((0, -960, 180), 0, 60, 84, 26, 'sach', 2); m.box(-64, -962, 0, 64, -956, 12, 'hazard')
    # platform beside the wagon
    m.bevel(60, -880, 0, 168, -690, 40, 'conc', 3, 'conc2'); m.box(58, -880, 32, 62, -690, 40, 'stripes'); m.stairs(114, -690 + 42, 0, 40, '-y', 90, run=14, rise=13.3, tread='conc2', side='conc') ; m.stairs(168 + 42, -745, 0, 40, '-x', 70, run=14, rise=13.3, tread='conc2', side='conc')
    for y in (-866, -785, -704): m.box(150, y - 5, 40, 160, y + 5, 150, 'beam'); m.beam((155, y, 144), (66, y, 156), 6, 8, 'beam'); m.beam((155, y, 104), (110, y, 148), 5, 5, 'beam')
    m.hull([(x, y, z) for y in (-882, -686) for x, z in ((52, 158), (52, 162), (176, 142), (176, 146))], 'corr'); m.crate(124, -840, 40, 40, 8, 'crate2'); m.crate(88, -846, 40, 32, -10, 'crate2'); m.crate(120, -842, 80, 30, 30, 'crate2'); [drum(x, y, 40) for x, y in ((146, -716), (142, -768))]; drum(134, -816, 40, lying=30); m.lamp(110, -750, 146, 0, WHITE, 8); m.light(110, -750, 120, 90, (1, .9, .7))
    # the gate: its frame, a leaf open, the eagle's place empty, lamps
    m.hull([(x, y, z) for x in (-150, -64) for y, z in ((FACE + 4, 0), (FACE - 40, 0), (FACE - 28, 150), (FACE + 4, 170))], 'conc'); m.hull([(x, y, z) for x in (64, 150) for y, z in ((FACE + 4, 0), (FACE - 40, 0), (FACE - 28, 150), (FACE + 4, 170))], 'conc'); m.hull([(x, y, z) for x in (-150, 150) for y, z in ((FACE + 4, 134), (FACE - 32, 134), (FACE - 40, 146), (FACE - 36, 164), (FACE + 4, 180))], 'conc'); m.box(-64, FACE - 34, 128, 64, FACE - 28, 136, 'stripes')
    with m.frame(-70, FACE - 42, 248): m.bevel(0, -5, 4, 122, 5, 126, 'rivet', 2); [m.box(0, -8, z, 118, 8, z + 8, 'steel') for z in (24, 96)]
    for s in (-1, 1): m.picture((s * 108, FACE - 33, 0), 0, 76, 60, 30, 'sgef' if s < 0 else 'srau', 4)
    alarm('n', FACE - 38, 0, 156, 120, 'lampo', WARM, 34); tube(0, -470, 132, 90, 60, 120, WHITE)
    for y in (-440, -500): m.box(-64, y - 5, 0, -56, y + 5, 112, 'rivet'); m.box(56, y - 5, 0, 64, y + 5, 112, 'rivet'); m.box(-42, y - 5, 124, 42, y + 5, 132, 'rivet')
    # concrete round the slits, and the stairs from the guard room down along the rock
    m.hull([(x, y, z) for x in (-212, 212) for y, z in ((FACE + 4, 250), (FACE - 22, 252), (FACE - 26, 262), (FACE + 4, 284))], 'conc')
    for x0, x1 in ((-212, -178), (-74, -52), (52, 74), (178, 212)): m.hull([(x, y, z) for x in (x0, x1) for y, z in ((FACE + 4, 178), (FACE - 14, 178), (FACE - 14, 254), (FACE + 4, 254))], 'conc')
    m.box(-306, FACE - 64, -48, -226, FACE + 2, G, 'conc', 'conc2'); L = m.stairs(-306 - 17 * 14, FACE - 32, -48, G, '+x', 62, run=14, rise=12.2, tread='conc2', side='conc'); fence([(-228, FACE - 62), (-304, FACE - 62)], G, 36); bar((-306, FACE - 62, G + 36), (-306 - 17 * 14 + 10, FACE - 62, -4), 3, 3, 'rail'); [bar((-306 - 14 * i, FACE - 62, G - 12.2 * i - 4), (-306 - 14 * i, FACE - 62, G - 12.2 * i + 36), 3, 3, 'rail') for i in (3, 7, 11, 15)]; gate(-266, FACE, 0, 68, 104, G, 10, 'conc', 8)
    m.light(-266, -520, 236, 80, (.9, .95, 1)); m.light(-120, -480, 236, 100, WHITE); m.light(110, -480, 236, 100, WHITE); m.lamp(-100, -474, 268, 0, WHITE, 8); m.lamp(100, -474, 268, 0, WHITE, 8); m.crate(-184, -452, G, 34, 10, 'ammo', 24); m.crate(172, -456, G, 34, -14, 'ammo', 24); m.table(0, -450, G, 70, 30, 30); m.chair(30, -478, G, 90, True); [m.box(x - 26, -530, G, x + 26, -516, G + 18, 'conc') for x in (-126, 126)]
    # doors of the airlock (steps down) and of the east guard room
    m.box(-830, FACE - 26, -48, -700, FACE + 2, 0, 'conc', 'conc2'); [m.box(-830 - 0, FACE - 26 - 16 * k, -48, -700, FACE - 10 - 16 * k, -12 * k, 'conc', 'conc2') for k in (1, 2, 3)]; gate(-765, FACE, 0, 74, 106, 0, 12, 'conc', 10, ('swar', 40, 40), True); m.lantern((-765, FACE, 0), 66, 110, 90, (1, .9, .7)); gate(815, FACE, 0, 86, 108, 64, 12, 'conc', 10, ('shq', 66, 22)); m.lantern((815, FACE, 0), 74, 170, 90, (1, .9, .7))
    valvehouse(); lookout(); tower(-660, -790, -48)
    # cover on the open ground
    m.sandbags(-250, -700, -160, -690, 0, 42, seed=1); m.sandbags(-160, -690, -140, -640, 0, 42, seed=2)
    m.crate(-120, -920, 0, 46, 10, 'crate2'); m.crate(-172, -926, 0, 38, 32, 'crate2'); m.crate(-116, -922, 46, 32, -20, 'crate2'); [m.rod((250, -676 - 26 * k, 13), (386, -676 - 26 * k, 13), 12, 'bigpipe', 8) for k in range(3)]; [m.rod((254, -689 - 26 * k, 34), (390, -689 - 26 * k, 34), 12, 'bigpipe', 8) for k in range(2)]
    truck(-240, -836, 0, 68)
    [drum(x, y, -48) for x, y in ((-880, -610), (-854, -602), (-500, -930), (-474, -940), (-486, -906))]; m.crate(-850, -920, -48, 48, 14, 'crate2'); m.crate(-800, -940, -48, 40, -12, 'crate2'); m.mound(-440, -640, 60, 34, 'rubble', -48, seed=8, bits=0)
    for x, y, z in ((-420, -760, -34), (220, -620, 0), (470, -870, 64)): m.post(x, y, 150, 130, (1, .92, .75), z)
    sound(-200, -780, 120, 'world/wind2.wav', .5, 2); sound(620, -850, 160, 'world/wind2.wav', .5, 2)


def truck(x, y, z, a):
    """An Opel Blitz that will not go anywhere."""
    with m.frame(x, y, a, z):
        m.box(-92, -32, 28, 22, 32, 34, 'steel', 'planks'); [m.box(-92, s * 32 - 2, 34, 18, s * 32 + 2, 56, 'planks') for s in (-1, 1)]; m.box(-94, -32, 34, -90, 32, 56, 'planks')
        for u in (-84, -36, 12): m.beam((u, -31, 54), (u, -28, 92), 4, 4, 'iron'); m.beam((u, 31, 54), (u, 28, 92), 4, 4, 'iron')
        m.hull([(u, s * v, h) for u in (-88, 16) for s in (-1, 1) for v, h in ((32, 70), (30, 92), (14, 104))], 'camo')
        m.box(24, -30, 24, 66, 30, 58, 'khaki'); m.hull([(u, s * v, h) for s in (-1, 1) for u, v, h in ((24, 29, 58), (66, 29, 58), (24, 26, 88), (56, 26, 88))], 'khaki'); m.hull([(u, s * v, h) for s in (-1, 1) for u, v, h in ((66, 22, 26), (110, 16, 26), (66, 22, 60), (108, 15, 54))], 'khaki'); m.box(108, -14, 28, 112, 14, 52, 'grate'); m.box(108, -34, 20, 116, 34, 28, 'steel')
        for u in (-66, 84):
            for s in (-1, 1): m.wheel((u, s * 32 - 6, 17), (u, s * 32 + 6, 17))


def valvehouse():
    """On the terrace: the house of the valves over the stairs of the tunnels, and the three penstocks that come down the mountain."""
    x0, y0, x1, y1, z0, z1 = 564, -812, 806, -636, 64, 176
    m.house(x0, y0, x1, y1, z0, z1, {'w': [('open', -768, 60, z0, 98), ('open', -690, 54, z0 + 42, 34)], 's': [('open', 640, 64, z0, 98), ('hole', 750, 76, z0 + 26, 64, dict(seed=4))], 'n': [('open', 762, 58, z0, 98), ('open', 680, 50, z0 + 42, 34)], 'e': []}, t=14, out='brick', inn='cyellow', base=(18, 'conc'))
    m.box(x0 - 10, y0 - 10, z1, x1 + 6, y1 + 10, z1 + 12, 'conc', 'conc2', detail=False); m.box(x0 - 4, y0 - 4, z1 + 12, x1, y1 + 4, z1 + 18, 'conc2')
    fence([(580, -655), (724, -655)], z0, 34); fence([(580, -725), (724, -725)], z0, 34)
    for y in (-664, -716, -784):
        pipe([(790, y, 104), (838, y, 128), (944, y, 360)], 21, 'pipered', 8, joint=120)
        for x, h in ((842, 122), (900, 250)): m.hull([(x + a, y + b, z) for a in (-12, 12) for b, z in ((-28, h - 70), (28, h - 70), (-26, h), (26, h))], 'conc')
    m.rod((780, -784, 104), (690, -784, 104), 17, 'pipered', 10); m.rod((690, -784, 104), (690, -784, 60), 17, 'pipered', 10); valve(740, -762, 104, 14, 'y')
    for x, y in ((650, -745), (740, -745)): m.lamp(x, y, z1, 120, (1, .88, .66), 8)
    # the slope that carries the pipes
    m.hull([(x, y, z) for y in (-820, -630) for x, z in ((826, 60), (944, 60), (944, 330), (846, 96))], 'crag'); g = random.Random(12)
    for k in range(7): m.rock(850 + g.uniform(0, 60), g.choice((-836, -620, -748, -690)), 80 + k * 22, g.uniform(16, 34), 'crag', 22, seed=k + 60)
    # what stands on the terrace
    m.hull([(x, y, z) for x in (424, 436) for y in (SOUTH, -640) for z in (-2, 66)], 'conc', 'conc2'); fence([(431, -644), (431, -760)], 66, 34); fence([(431, -930), (431, SOUTH + 6)], 66, 34)
    m.stairs(430 - 70, -810, 0, 64, '+x', 80, run=14, rise=12.8, tread='conc2', side='conc')
    m.crate(480, -700, 64, 46, 10, 'crate2'); m.crate(486, -652, 64, 38, -14, 'crate2'); m.crate(480, -702, 110, 32, 24, 'crate2'); m.sandbags(576, -872, 662, -882, 64, 42, seed=11); [drum(x, y, 64) for x, y in ((540, -600), (514, -594), (900, -580), (874, -590))]
    m.mound(780, -930, 70, 40, 'rubble', 64, seed=21, bits=0)


def lookout():
    """The watch tower between the yard and the terrace: stairs from the terrace, and others down to the platform of the wagon."""
    x0, y0, x1, y1, z = 262, -968, 384, -846, 150
    for x in (x0 + 8, x1 - 8):
        for y in (y0 + 8, y1 - 8): m.beam((x, y, 0), (x, y, z - 8), 12, 12, 'wood'); m.beam((x, y, z), (x, y, z + 100), 9, 9, 'wood')
    for y in (y0 + 8, y1 - 8): m.beam((x0 + 8, y, 10), (x1 - 8, y, z - 14), 6, 8, 'wood'); m.beam((x1 - 8, y, 10), (x0 + 8, y, z - 14), 6, 8, 'wood')
    m.box(x0, y0, z - 10, x1, y1, z, 'wood', 'planks', 'planks')
    for a, b in (((x0, y0), (x1, y0)), ((x0, y1), (x1, y1)), ((x0, y0), (x0, -940)), ((x0, -880), (x0, y1)), ((x1, y0), (x1, -938)), ((x1, -876), (x1, y1))): xs, ys = sorted((a[0], b[0])), sorted((a[1], b[1])); m.box(xs[0] - 2, ys[0] - 2, z, xs[1] + 2, ys[1] + 2, z + 40, 'planks')
    m.hull([(x, y, h) for x, y, h in [(a, b, z + 98) for a in (x0 - 16, x1 + 16) for b in (y0 - 6, y1 + 16)] + [(323, -907, z + 136)]], 'corr', bottom='planks'); m.lamp(323, -907, z + 98, 90, (1, .88, .66), 8)
    steps(384 + 91, -907, '-x', 64, z, 58, 13, 12.3, 'planks', 'wood'); steps(262 - 9 * 12, -910, '+x', 40, z, 56, 12, 12.2, 'planks', 'wood'); m.box(100, -940, 0, 170, -878, 40, 'conc', 'conc2')


def cliffs():
    """What closes the yard: the face of the mountain and the walls of the gorge."""
    crag(-930, -845, FACE, -48, 330, -1, 30, 1); crag(-650, -600, FACE, -48, 176, -1, 18, 2, 60); crag(-560, -310, FACE, 292, 450, -1, 36, 3); crag(-930, -500, FACE, 290, 470, -1, 44, 4, 140); crag(-215, 215, FACE, 292, 480, -1, 40, 5, 140); crag(160, 420, FACE, 0, 210, -1, 10, 6, 70); crag(220, 760, FACE, 190, 460, -1, 44, 7, 132); crag(430, 590, FACE, 64, 230, -1, 24, 8, 80); crag(880, 940, FACE, 64, 420, -1, 30, 9); crag(750, 940, FACE, 210, 480, -1, 44, 10, 92)
    # south, east and west
    def side(x0, x1, z0, seed):
        crag(x0, x1, SOUTH, z0, 330, 1, 46, seed, 124, 6)
    side(-940, -338, -50, 21); side(-338, -88, -7, 23); side(88, 270, -7, 26); side(380, 940, 64, 29)
    for s, z0, sd in ((1, -48, 40), (-1, 64, 50)): crags(-s * SIDE, SOUTH, FACE, z0, 390, s, 46, sd, 124)


def edges():
    for a in ((-SIDE - 16, SOUTH - 16, -310, -SIDE, FACE, 716), (SIDE, SOUTH - 16, -310, SIDE + 16, FACE, 716), (-SIDE, SOUTH - 16, -310, SIDE, SOUTH, 716), (-SIDE - 16, FACE, TOPM - 4, SIDE + 16, FACE + 16, 716), (-SIDE, SOUTH, 700, SIDE, FACE, 716)): m.box(*a, 'sky', detail=False)
    m.box(-SIDE - 16, SOUTH - 16, -316, SIDE + 16, FACE, -296, 'black', detail=False)
    g = random.Random(77)                                                          # solid rock behind the crags, with an uneven top
    def bank(a, b, n, put):
        h = [250 + g.uniform(-60, 60) for _ in range(n + 1)]; u = [a + (b - a) * k / n for k in range(n + 1)]
        for k in range(n): m.hull([put(q, e, z) for q, t in ((u[k], h[k]), (u[k + 1], h[k + 1])) for e in (0, 1) for z in (-60, t)], 'rock', detail=False)
    for s in (-1, 1): bank(SOUTH, FACE, 5, lambda q, e, z: (s * (SIDE if e else 912), q, z))
    bank(-912, 912, 11, lambda q, e, z: (q, SOUTH + 26 * e, z))


def spots():
    for x, y, a, z in (
            (-560, 60, 180, 0), (-745, 78, -90, 0), (-650, 140, 90, 0), (-720, -440, 90, 0), (-540, -390, 180, 0),                                          # laboratory, airlock
            (-610, -450, 90, G), (-860, -120, -60, G), (-560, 40, 180, G), (-820, 520, 45, 0), (-640, 730, 200, 0),                                         # offices, workshop
            (-380, 740, -60, -56), (356, 720, 180, -56), (-390, 510, 0, G), (264, 526, 200, G), (850, 640, 150, -56), (560, 780, -40, -56),                 # turbines, valves
            (590, 290, -90, 0), (640, -60, 90, 0), (628, 162, 200, G), (560, -380, 0, 64), (840, -390, 220, 64),                                            # store, control room, guard room
            (70, 510, 200, -216), (-660, -540, 90, TUN), (370, -520, 90, TUN), (-560, 0, 0, TUN),                                                           # tunnels
            (-860, -680, -45, -48), (-460, -830, 170, -48), (-290, -650, 45, 0), (240, -850, 90, 0), (520, -905, 60, 64), (850, -900, 160, 64), (330, -870, 200, 150)): m.spot(x, y, a, z)      # yard


def dig():
    """Cuts the holes out of the rock here, and not in build(): first the box round each hole, with straight cuts, and only what is
    inside that box along its slanted sides (x and y before z: so a floor only reaches as far as its room, and keeps its texture). A mountain in one piece cut the other way takes 29000 of the 49152 sides of a map.
"""
    pieces = m.solids
    for cut in sorted((c for c, _ in m.cuts), key=lambda c: -float(np.prod(c.bounds()[1] - c.bounds()[0]))):     # the big ones first: half the pieces
        lo, hi = cut.bounds(); t = {}
        for f in cut.faces:
            k = int(np.argmax(np.abs(f.n)))
            if abs(f.n[k]) > .99999: t[k, f.n[k] > 0] = f.tex
        box = Brush([axis_face(k, 1 if up else -1, (hi if up else lo)[k], t.get((k, up), cut.faces[0].tex)) for k, up in ((0, False), (0, True), (1, False), (1, True), (2, False), (2, True))]); slanted = any(np.abs(f.n).max() < .99999 for f in cut.faces); out = []
        for b, a in pieces:
            blo, bhi = b.bounds()
            if np.any(bhi <= lo + .1) or np.any(blo >= hi - .1): out.append((b, a)); continue
            out += [(c, a) for c in subtract(b, box)]
            if slanted:
                core = Brush(b.faces + box.faces).cleaned()
                if core is not None: out += [(c, a) for c in subtract(core, cut)]
        pieces = out
    for cut in sorted((c for c, _ in m.cuts), key=lambda c: float(np.prod(c.bounds()[1] - c.bounds()[0]))):      # a wall in line with the one of another room took its texture
        lo, hi = cut.bounds()
        for f in cut.faces:
            k = int(np.argmax(np.abs(f.n))); o = [i for i in range(3) if i != k]
            if abs(f.n[k]) < .99999: continue
            at_, out = (hi if f.n[k] > 0 else lo)[k], []
            for b, a in pieces:
                blo, bhi = b.bounds()
                if abs((blo if f.n[k] > 0 else bhi)[k] - at_) > .05 or any(bhi[i] <= lo[i] + 1 or blo[i] >= hi[i] - 1 for i in o): out.append((b, a)); continue
                mine = [g for g in b.faces if g.n @ f.n < -.99999]
                if not mine or mine[0].tex == f.tex: out.append((b, a)); continue
                l, h = lo.copy(), hi.copy(); l[k], h[k] = blo[k] - 8, bhi[k] + 8
                box = Brush([axis_face(i, s, (h if s > 0 else l)[i], b.faces[0].tex) for i in o for s in (-1, 1)] + [axis_face(k, s, (h if s > 0 else l)[k], b.faces[0].tex) for s in (-1, 1)])
                out += [(c, a) for c in subtract(b, box)]; q = Brush([g.copy() for g in b.faces] + box.faces).cleaned()
                if q is None: continue
                for g in q.faces:
                    if g.n @ f.n < -.99999: g.tex = f.tex
                out.append((q, a))
            pieces = out
    m.solids, m.cuts = pieces, []; print('rock: %d pieces, %d sides' % (len(pieces), sum(cost(b) for b, _ in pieces)))


PARTS = [a[5:].split(',') for a in sys.argv if a.startswith('only=')]
for f in (ground, hall, tunnels, turbines, valves, workshop, store, control, lab, airlock, offices, yard, cliffs, edges, spots):
    m.meter = f.__name__ if 'cost' in sys.argv else None; ZONE[0] = f.__name__
    if not PARTS or f.__name__ in PARTS[0] + ['ground', 'edges', 'spots']: f()
m.world += [('sky', 'mount'), ('_sun_vector', '-0.42 0.6 -0.78'), ('_sun_light', '85'), ('_sun_color', '1 0.95 0.86'), ('_sun_ambient', '34'), ('_sun_diffuse', '60'), ('_ambient', '10')]
if __name__ == '__main__':
    dig(); [m.ent('func_wall', brushes=finished(h)) for k, b in LOOSE.items() for h in places(b)]; print('apart: ' + '  '.join('%s %d' % (k, len(b)) for k, b in LOOSE.items())); e = m.build(); print(len(e[0].brushes), 'brushes', len(e), 'entities'); 'cost' in sys.argv or compile_map(e, sys.argv[1], m.name, fast='fast' in sys.argv, dark='dark' in sys.argv)

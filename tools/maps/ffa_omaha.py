"""ffa_omaha, "Strongpoint 62": a beach with its bunkers, made for a free for all.

    python ffa_omaha.py <folder> [fast] [dark]

From the sea to the north: the beach with two landing craft, the sea wall with two breaches, a road, and the bluff. In the
bluff two casemates and a machine gun bunker joined by a gallery with rooms behind; on top, trenches that turn all the
time, an observation post, a mortar pit and a farm in ruins. Two ravines and three stairs go from below to the top.
"""
import sys
from town import *                                                                # noqa: F401,F403

T2 = dict(TEX, earth=('dday/mount1', 1.6), sand=('beach/sandyx', 1), wetsand=('beach/sandytorockx', 1), rock=('dday/mount1', 1.6), grass=('beach/sandygrassx', 1), path=('beach/sandpathx', 1), road=('beach/dirtx', 1.2), crater=('inland/da_dirttomud', 1), conc=('dday3/mr_cementfloor2', 1), conc2=('dday2/b15', 1.5),
          cdark=('beach/wallruff_darker', 1), bwall=('dday3/blue_wallz', 1), bceil=('dday3/bunker_ceiling', 1), bfloor=('dday3/bunker_floor', .8), wallx=('beach/seawallx', 1), duck=(C + 'v_wood_floor2', .75), trench=('dday/boards', 1), steel=('beach/lcpside2', 1), steelin=('dday/lcvp_intpanel', 1), gunmetal=('dday3/gen', 1),
          stripes=('dday3/stripes', 1), locker=('dday3/locker', 1), radio=('dday3/gizmo_4', 1), panel=('dday3/panel_a', 1), gen=('dday3/gizmo_3', 1), tnt=('dday3/ammo_tnt', 1), ammo=('dday3/ammo_side', 1), map=('dday3/medic_wall_a', 1), wtile=('dday2/br_tiles', .75), ocean=('dday/0798water', 2), forest=('faf/tree2grassc1', 1.5), camo=('faf/camo8', 1.2), tent=('dday/bedsheet', 1), signm=('dday3/bunker_sign4', 1), signp=('dday3/bunker_sign3', 1), signd=('dday3/bunker_sign5', 1))
F2 = dict(FLAGS, ocean=(32, WARP | T66, 0))
m = Town('ffa_omaha', 'Strongpoint 62', T2, F2, seed=62); m.zb = -260
m.rough = m.rough | {'rock', 'sand', 'wetsand', 'grass', 'earth'}
TOP, TR = 160, 92                                                                 # the top of the bluff, the floor of the trenches
FACE = -380                                                                       # the front of the bluff


def terr(pts, tex, side='rock'):
    """Ground with a top that slopes: (x, y, z) of its corners (three, or four in a plane)."""
    new = hull_brush([p for p in pts] + [(x, y, m.zb) for x, y, _ in pts], lambda n: tex if n[2] > .3 else side); m.solids.append((new, 0))


def ground():
    R = m.r
    # beach: from the water up to the wall, in waves
    X = [-1000, -740, -480, -220, 40, 300, 560, 800, 1000]; Y = [-1000, -860, -700, -520]; H = {-1000: -190, -860: -118, -700: -76, -520: -40}; Z = {(x, y): H[y] + (R.uniform(-9, 9) if y in (-860, -700) else 0) for x in X for y in Y}
    for x0, x1 in zip(X, X[1:]):
        for y0, y1 in zip(Y, Y[1:]):
            t = 'wetsand' if y0 < -900 else 'sand'; q = [(x, y, Z[x, y]) for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]; terr([q[0], q[1], q[2]], t); terr([q[0], q[2], q[3]], t)
    m.ground(rect(-1000, -520, 1000, FACE), 0, 'road'); m.ground(rect(-1000, FACE, 1000, 1000), TOP, 'grass')
    # paths on top
    m.ground([(-40, 540), (60, 540), (120, 760), (-60, 760)], TOP, 'path'); m.ground(rect(-820, 540, -440, 860), TOP, 'road'); m.ground(rect(420, 600, 800, 860), TOP, 'road')
    # the two ravines: ramps from the road to the top
    for s in (-1, 1):
        xs = sorted((s * 960, s * 800)); m.carve([(x, y, z) for x in xs for y, z in ((FACE - 4, 0), (FACE - 4, 400), (40, TOP), (40, 400))], 'path', 'rock')
    # stairs cut in the rock, in the middle of the front
    m.carve([(x, y, z) for x in (196, 268) for y, z in ((FACE - 4, 0), (FACE - 4, 400), (-190, TOP), (-190, 400))], 'rock', 'rock')
    casemates(); gallery(); trenches()
    # craters
    for x, y, r, d, z, s in ((-620, -640, 74, 32, -56, 1), (120, -780, 84, 34, -92, 2), (640, -620, 80, 34, -50, 3), (-120, -600, 60, 26, -50, 4)): m.crater(x, y, r, d + 14, 'sand', z + 12, seed=s, rim=False)
    for x, y, r, d, s in ((-640, 120, 80, 34, 5), (560, 170, 76, 32, 6), (60, 180, 70, 30, 7), (720, 520, 64, 28, 8), (-330, 640, 74, 30, 9)): m.crater(x, y, r, d, 'crater', TOP, seed=s)


def slit(x0, x1, y0, y1, z0, z1, deep, flare=34, up=20):
    """An embrasure in a wall that looks south: narrow inside (y1), wide outside (y0)."""
    m.carve([(x, y1 + 2, z) for x in (x0, x1) for z in (z0, z1)] + [(x, y0 - 2, z) for x in (x0 - flare, x1 + flare) for z in (z0 - 12, z1 + up)], 'conc', 'conc', 'conc')


def casemates():
    # west: the gun; its hall, 18 lower than the gallery? no: level. Hood of concrete outside (front ())
    m.tunnel(-620, -324, -300, -130, 0, 132, 'bfloor', 'cdark', 'bceil'); slit(-530, -390, FACE, -324, 34, 100, 56, 40, 26); m.tunnel(-500, -132, -424, -98, 0, 104, 'bfloor', 'cdark', 'cdark')
    m.tunnel(-300, -250, -256, -186, 0, 100, 'bfloor', 'cdark', 'cdark')                                     # a side door to the ammunition
    m.tunnel(-256, -300, -150, -130, 0, 112, 'bfloor', 'cdark', 'bceil'); m.tunnel(-236, -132, -166, -98, 0, 100, 'bfloor', 'cdark', 'cdark')
    # middle: machine guns to three sides
    m.tunnel(-60, -324, 130, -160, 0, 116, 'bfloor', 'cdark', 'bceil'); m.tunnel(0, -162, 72, -98, 0, 100, 'bfloor', 'cdark', 'cdark')
    for a, b in ((-40, 0), (18, 58), (76, 112)): slit(a, b, FACE, -324, 40, 70, 56, 14, 12)
    m.carve([(x, y, z) for x in (-104, -58) for y in (-262, -198) for z in (0, 98)], 'bfloor', 'cdark'); m.tunnel(-152, -262, -100, -198, 0, 98, 'bfloor', 'cdark', 'cdark')      # to the ammunition: a way through the front rooms
    # east: a bomb opened its roof
    m.tunnel(380, -324, 660, -130, 0, 132, 'bfloor', 'cdark', 'bceil'); slit(450, 580, FACE, -324, 34, 100, 56, 40, 26); m.tunnel(440, -132, 520, -98, 0, 104, 'bfloor', 'cdark', 'cdark')
    m.carve([(x, y, 162) for x, y in ngon(600, -210, 112, 8)] + [(x, y, 120) for x, y in ngon(590, -215, 72, 8)], 'crater', 'conc')
    # doors to the road, one in each casemate
    for x0, x1 in ((-292, -228), (310, 374)):
        m.tunnel(x0, FACE - 2, x1, -296, 0, 104, 'bfloor', 'cdark', 'cdark')
    m.tunnel(-300, -324, -228, -296, 0, 104, 'bfloor', 'cdark', 'cdark'); m.tunnel(310, -300, 384, -230, 0, 104, 'bfloor', 'cdark', 'cdark')


def gallery():
    # the long gallery, from ravine to ravine
    m.tunnel(-804, -100, 804, -20, 0, 108, 'bfloor', 'bwall', 'bceil', arch=22)
    for s in (-1, 1): xs = sorted((s * 724, s * 796)); m.tunnel(xs[0], FACE - 2, xs[1], -96, 0, 104, 'bfloor', 'cdark', 'cdark')      # its ends turn south, to the road
    # rooms to the north: barracks, store, command post, generator
    for x0, x1, y1, d in ((-560, -300, 210, (-470, -400)), (-220, 20, 170, (-140, -70)), (110, 370, 210, (150, 220)), (450, 690, 170, (560, 630))):
        m.tunnel(x0, 16, x1, y1, 0, 112, 'bfloor' if x0 != 110 else 'floor2', 'bwall', 'bceil'); m.tunnel(d[0], -24, d[1], 20, 0, 100, 'bfloor', 'cdark', 'cdark')
    for x0, x1, y0, y1 in ((-304, -216, 60, 130), (16, 114, 70, 140), (366, 454, 40, 110)): m.tunnel(x0, y0, x1, y1, 0, 100, 'bfloor', 'cdark', 'cdark')      # and from room to room
    # stairs up to the trenches: from the barracks and from the command post
    for x0, x1 in ((-540, -472), (290, 358)): m.carve([(x, y, z) for x in (x0, x1) for y, a, b in ((206, 0, 104), (330, TR, TOP + 40)) for z in (a, b)], 'bfloor', 'cdark'); m.carve([(x, y, z) for x in (x0, x1) for y in (322, 366) for z in (TR, TOP + 60)], 'duck', 'trench')


SEG = [[(-880, 330), (-560, 330), (-430, 460), (-230, 460), (-100, 330), (150, 330), (280, 460), (520, 460), (650, 330), (880, 330)], [(-230, 460), (-230, 700)], [(280, 460), (280, 640), (180, 740)], [(520, 460), (520, 620)], [(-506, 366), (-506, 330)], [(324, 366), (324, 416)]]


def trenches():
    w = 80
    for line in SEG:
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            L = math.hypot(bx - ax, by - ay); d = ((bx - ax) / L, (by - ay) / L); n = (-d[1], d[0])
            m.carve([(ax + d[0] * u + n[0] * s * (w / 2 + (6 if z > TR else 0)), ay + d[1] * u + n[1] * s * (w / 2 + (6 if z > TR else 0)), z) for u in (0, L) for s in (-1, 1) for z in (TR, TOP + 1)], 'duck', 'trench')
        for x, y in line[1:-1]: m.carve([(a, b, z) for z, r in ((TR, w / 2 * 1.08), (TOP + 1, w / 2 * 1.08 + 6)) for a, b in ngon(x, y, r, 8)], 'duck', 'trench')
    # ways out: ramps at both ends, and at the ends of the branches
    for x, y, dx, dy in ((-880, 330, -1, 0), (880, 330, 1, 0), (-230, 700, 0, 1), (520, 620, 0, 1)):
        m.carve([(x + dx * u + dy * s * 40, y + dy * u + dx * s * 40, z) for s in (-1, 1) for u, z in ((-2, TR), (-2, TOP + 1), (118, TOP + 1), (118, TOP))], 'path', 'trench')
    # the mortar pit, and the dugout under the western branch
    m.carve([(x, y, z) for x, y in ngon(150, 770, 92, 8) for z in (TR, TOP + 1)], 'duck', 'trench')


def lcvp(x, y, z, a, pitch=0):
    """A landing craft, its ramp down."""
    with m.frame(x, y, a, z):
        up = lambda u: u * pitch
        for s in (-1, 1):
            m.hull([(u, s * v, h + up(u)) for u, v0 in ((-120, 58), (110, 58)) for v in (v0, v0 + 6) for h in (0, 70)], lambda n, s=s: 'steelin' if n[1] * s < -.5 else 'steel'); m.hull([(u, s * v, h + up(u)) for u in (-120, 110) for v in (54, 70) for h in (70, 76)], 'gunmetal')
            m.hull([(110, s * 58, up(110)), (110, s * 64, up(110)), (110, s * 58, 70 + up(110)), (110, s * 64, 70 + up(110)), (150, s * 58, up(150)), (150, s * 64, up(150)), (150, s * 58, 40 + up(150)), (150, s * 64, 40 + up(150))], 'steel')
        m.hull([(u, v, h + up(u)) for u in (-126, 112) for v in (-60, 60) for h in (-4, 5)], 'gunmetal', 'steelin'); m.hull([(-126, v, h + up(-126)) for v in (-64, 64) for h in (0, 78)] + [(-118, v, h + up(-118)) for v in (-64, 64) for h in (0, 78)], 'steel')
        m.hull([(u, v, h) for v in (-54, 54) for u, h in ((112, 0 + up(112)), (112, 7 + up(112)), (196, -16 + up(150)), (196, -10 + up(150)))], 'steelin'); m.box(-118, 20, up(-100), -70, 54, 96 + up(-100), 'steel'); m.box(-112, 8, up(-90) + 5, -84, 20, 60 + up(-90), 'gunmetal')


def front():
    """The face of the bluff, its concrete and the sea wall."""
    g = random.Random(5)
    # rock that comes out of the face where there is no concrete
    for x0, x1 in ((-716, -688), (-200, -120), (150, 194), (270, 304)):
        n = max(1, round((x1 - x0) / 52))
        for k in range(n):
            a, b = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n; d, e = g.uniform(14, 34), g.uniform(4, 14); h = TOP - g.uniform(4, 24)
            m.hull([(a - 4, FACE + 2, 0), (b + 4, FACE + 2, 0), (a, FACE - d, 0), (b, FACE - d * .8, 0), (a, FACE - d * .8, h * .5), (b, FACE - d, h * .55), (a + 6, FACE - e, h), (b - 6, FACE - e, h), (a, FACE + 2, h), (b, FACE + 2, h)], 'rock')
    # hoods of the casemates: a stepped frame round the opening and a slab over it
    for a, b, s0, s1 in ((-680, -310, -530, -390), (380, 700, 450, 580)):
        for x0, x1 in ((a, s0 - 44), (s1 + 44, b)): m.hull([(x, y, z) for x in (x0, x1) for y, z in ((FACE + 2, 0), (FACE + 2, 168), (FACE - 26, 0), (FACE - 16, 150))], 'conc')
        m.box(s0 - 44, FACE - 22, 0, s1 + 44, FACE + 2, 20, 'conc'); m.hull([(x, y, z) for x in (a - 6, b + 6) for y, z in ((FACE - 34, 132), (FACE - 34, 146), (FACE - 20, 164), (FACE + 40, 176), (FACE + 40, 150), (FACE + 2, 128))], 'conc')
        for i, h in ((0, 26), (1, 12)): m.box(s0 - 44 + i * 14, FACE - 22 + i * 8, 20, s1 + 44 - i * 14, FACE - 14 + i * 8, 20 + h * .5, 'conc')
    m.hull([(x, y, z) for x in (-112, 146) for y, z in ((FACE - 30, 84), (FACE - 30, 104), (FACE + 10, 124), (FACE + 10, 84))], 'conc'); m.hull([(x, y, z) for x in (-108, 142) for y, z in ((FACE - 14, 0), (FACE - 8, 26), (FACE + 2, 26), (FACE + 2, 0))], 'conc')
    # doors on the road
    for x0, x1 in ((-292, -228), (310, 374), (-796, -724), (724, 796)):
        for a, b in ((x0 - 10, x0), (x1, x1 + 10)): m.box(a, FACE - 12, 0, b, FACE + 2, 112, 'conc')
        m.box(x0 - 14, FACE - 18, 104, x1 + 14, FACE + 2, 120, 'conc')
    # sea wall: concrete with a step, two breaches with their rubble and one stair
    runs = [(-1000, -600), (-470, -60), (20, 420), (560, 1000)]
    for a, b in runs:
        m.hull([(x, y, z) for x in (a, b) for y, z in ((-540, -80), (-526, 22), (-508, 22), (-508, -80))], 'conc', 'conc2'); m.hull([(x, y, z) for x in (a, b) for y, z in ((-534, 18), (-534, 28), (-500, 28), (-500, 18))], 'conc2')
        for x in range(int(a) + 60, int(b) - 30, 150): m.hull([(x + s * 9, y, z) for s in (-1, 1) for y, z in ((-562, -70), (-530, 10), (-526, -70))], 'conc')
    m.hull([(x, y, z) for x in (-604, -466) for y, z in ((-660, -76), (-512, 2), (-500, -80))], 'rubble'); m.hull([(x, y, z) for x in (416, 564) for y, z in ((-650, -78), (-512, 2), (-500, -80))], 'rubble'); m.debris(-535, -590, 80, 20, -34); m.debris(490, -580, 80, 20, -32)
    m.stairs(-20, -600, -56, 0, '+y', 72, run=16, rise=11.2, tread='conc2', side='conc')
    for x in (-604, -466, 416, 564): m.rock(x, -520, 4, 26, 'conc', 20, seed=int(x) + 900)


def beach():
    lcvp(-330, -790, -92, 84, .05); lcvp(400, -810, -96, 100, -.04)
    for i, (x, y) in enumerate(((-820, -700), (-690, -780), (-540, -760), (-420, -640), (-190, -720), (-40, -690), (60, -640), (230, -700), (330, -620), (540, -760), (700, -720), (820, -640), (-900, -600), (900, -800))): m.hedgehog(x, y, beach_z(y) - 4, 40, 20 + i * 37)
    for i, (x, y) in enumerate(((-600, -830), (-100, -820), (250, -850), (620, -840), (820, -840), (-820, -850))):                    # posts against boats
        z = beach_z(y); m.beam((x, y, z - 10), (x + 6, y + 46, z + 76), 10, 10, 'wood'); m.beam((x, y + 60, z - 10), (x + 6, y + 40, z + 70), 8, 8, 'wood')
    m.sandbags(-240, -590, -150, -600, -54, 40, seed=1); m.sandbags(640, -560, 730, -570, -48, 40, seed=2); m.crate(-440, -560, -46, 38, 12); m.crate(-400, -566, -46, 32, 40, 'crate2'); m.barrel(300, -560, -46); m.barrel(326, -552, -46, lying=60); m.crate(160, -556, -46, 36, 20); m.table(60, -560, -46, 70, 40, tip=True, angle=10)
    # water, and what holds people in
    m.box(-1000, -1000, -200, 1000, -846, -112, 'ocean', detail=True); m.clip(-1000, -996, -200, 1000, -960, 700)
    for s in (-1, 1):                                                              # cliffs that close the beach
        for k, (y0, y1) in enumerate(((-1000, -860), (-880, -740), (-760, -620), (-640, -500), (-520, -372))): m.hull([(s * (1002 - e * d), y, z) for e, z in ((0, -200), (1, -200), (.7, 60), (.25, 210 + k * 16), (0, 210 + k * 16)) for y, d in ((y0, 60 + (k * 37) % 30), (y1, 74 - (k * 23) % 28))], 'rock')


def beach_z(y): return float(np.interp(y, [-1000, -860, -700, -520], [-190, -118, -76, -40]))


def road():
    m.sandbags(-700, -470, -610, -450, 0, 42, seed=3); m.sandbags(700, -460, 790, -470, 0, 42, seed=4); m.crate(180, -480, 0, 42, 8); m.crate(140, -486, 0, 34, 30, 'crate2'); m.crate(176, -478, 42, 28, 20); m.barrel(-200, -410); m.barrel(-172, -420); m.barrel(660, -420, lying=70)
    m.hedgehog(-900, -440, 0, 42, 10); m.hedgehog(-840, -470, 0, 42, 60); m.hedgehog(870, -450, 0, 42, 35); m.sandbags(-110, -470, 10, -462, 0, 40, seed=5)
    # a truck burnt on the road
    with m.frame(560, -446, 12):
        m.box(-88, -30, 26, 20, 30, 32, 'gunmetal'); [m.box(-88, s * 30 - 2, 32, 16, s * 30 + 2, 56, 'planks') for s in (-1, 1)]; m.box(24, -28, 22, 70, 28, 60, 'steel'); m.box(28, -26, 60, 60, 26, 84, 'steel'); m.box(70, -20, 24, 104, 20, 54, 'steel')
        for x in (-66, -34, 86):
            for s in (-1, 1): m.wheel((x, s * 31 - 5, 17), (x, s * 31 + 5, 17))
    for x, y in ((-560, -500), (120, -500), (760, -500)): m.post(x, y, 130, 150, (1, .85, .6))
    m.stairs(232, FACE - 2, 0, TOP, '+y', 72, run=14.4, rise=12.3, tread='conc2', side='conc')


def inside():
    B = lambda x, y, z=108, l=130, c=(1, .86, .66): m.lamp(x, y, z, l * 1.45, c, 8)
    # the gun of the west, broken the one of the east
    for x, y, a, el in ((-460, -258, 0, 0), (514, -262, 14, -.12)):
        with m.frame(x, y, a):
            m.prism(ngon(0, 20, 44, 8), 0, 12, 'conc', 'metal'); m.box(-22, 0, 12, 22, 56, 34, 'gunmetal'); [m.hull([(s * v, y_, z) for v in (18, 26) for y_, z in ((0, 20), (60, 20), (44, 66), (10, 66))], 'steel') for s in (-1, 1)]
            m.rod((0, 64, 58 - el * 60), (0, -70, 62 + el * 130), 11, 'gunmetal', 8, r2=8); m.rod((0, 78, 57 - el * 70), (0, 40, 58 - el * 30), 16, 'steel', 8); m.hull([(v, y_, z) for v in (-46, 46) for y_, z in ((-8, 20), (-2, 20), (6, 92), (0, 92))], 'steel')
    for x, y in ((-590, -160), (-590, -190), (-330, -300), (630, -300), (410, -160)): m.crate(x, y, 0, 34, m.r.uniform(-9, 9), 'ammo', 24)
    m.crate(-590, -175, 24, 32, 10, 'tnt', 22); m.barrel(-332, -160); B(-460, -190, 132, 150); B(-210, -210, 112, 120); B(40, -220, 116, 120)
    # ammunition
    for k in range(3): m.crate(-240 + k * 4, -286 + k * 1, k * 24, 40, 3 * k, 'tnt' if k % 2 else 'ammo', 24)
    m.crate(-170, -280, 0, 36, 5, 'ammo', 26); m.crate(-168, -278, 26, 34, -8, 'ammo', 24)
    # guns of the middle bunker, on tables of concrete
    for x in (-20, 38, 94): m.box(x - 18, -324, 0, x + 18, -300, 38, 'conc'); m.rod((x, -300, 48), (x, -352, 50), 3, 'gunmetal', 6); m.box(x - 5, -304, 42, x + 5, -284, 52, 'gunmetal')
    m.crate(108, -180, 0, 32, 6, 'ammo', 24); m.chair(-30, -200, 0, 30); m.table(100, -210, 0, 40, 30, 28)
    # fallen roof of the east
    m.mound(598, -212, 104, 112, 'rubble', 0, ry=100, flat=.24, seed=21, bits=26)
    m.beam((610, -300, 60), (560, -170, 150), 16, 10, 'conc'); m.beam((680, -210, 130), (620, -200, 80), 14, 10, 'conc')
    with m.frame(598, -212, 40): m.hull([(x, s * 38, z) for s in (-1, 1) for x, z in ((-20, 0), (-20, 108), (112, 162), (112, 100), (60, 0))], 'rubble')
    # gallery: pipes, lamps, signs
    m.rod((-790, -92, 82), (790, -92, 82), 4, 'iron', 6); [m.box(x, -100, 74, x + 6, -86, 90, 'iron') for x in range(-740, 760, 210)]
    for x in (-690, -560, -330, -110, 90, 300, 480, 700): B(x, -60, 108, 105)
    for x, t in ((-360, 'signm'), (240, 'signp'), (-640, 'signd')): m.picture((x + 40, -20, 180), 40, 62, 60, 26, t, 2)
    for x, a in ((-250, 12), (420, -8)): m.crate(x, -36, 0, 30, a)
    # barracks
    for y in (60, 150): m.bed(-330, y, 0, 90); m.bed(-330, y, 52, 90); [m.box(-376 + a, y + b, 0, -372 + a, y + b + 4, 100, 'wood') for a in (0, 84) for b in (-24, 20)]
    for k in range(3): m.box(-468 + k * 34, 194, 0, -438 + k * 34, 210, 76, 'locker')
    m.table(-430, 90, 0, 70, 40, angle=4); m.chair(-430, 124, 0, 0); m.chair(-480, 84, 0, 90, True); B(-430, 110, 112, 140)
    # store
    for x, y, s in ((-190, 140, 44), (-150, 146, 34), (-20, 40, 40), (-10, 150, 38)): m.crate(x, y, 0, s, m.r.uniform(-9, 9), m.r.choice(('crate', 'crate2')))
    m.crate(-188, 140, 44, 30, 20); m.shelf(-90, 170, 0, 90, 18, 84, 0); B(-100, 90, 112, 130)
    # command post: map, radio, table with papers
    m.box(206, 196, 0, 280, 210, 92, 'radio'); m.box(110, 150, 0, 126, 206, 70, 'panel'); m.table(230, 110, 0, 96, 50, angle=-6, tex='planks'); m.chair(230, 74, 0, 180); m.shelf(150, 210, 0, 60, 16, 84, 0); B(230, 110, 112, 150)
    # generator
    m.box(520, 60, 0, 620, 120, 58, 'gunmetal'); m.box(530, 58, 10, 610, 62, 50, 'gen'); m.rod((570, 90, 58), (570, 90, 112), 9, 'iron', 8); m.box(674, 60, 0, 690, 140, 84, 'radio'); m.barrel(478, 146); m.barrel(504, 150); B(500, 40, 112, 120); m.light(560, 140, 80, 60, (1, .4, .25))
    # stairs to the trenches
    for x in (-506, 324): m.stairs(x, 212, 0, TR, '+y', 66, run=13.4, rise=11.5, tread='conc2', side='conc'); m.light(x, 260, 96, 80, (1, .85, .65))
    # light of the day in the hall of the gun
    m.light(-460, -300, 80, 90, (.9, .95, 1)); m.light(510, -300, 80, 80, (.9, .95, 1)); m.light(594, -212, 140, 120, (.9, .95, 1))


def top():
    # the edge of the trenches: posts, bags on the side of the sea
    for i, (x0, y0, x1, y1) in enumerate(((-800, 284, -690, 284), (-600, 284, -540, 300), (-400, 412, -270, 412), (-60, 284, 60, 284), (330, 412, 480, 412), (690, 284, 820, 284))): m.sandbags(x0, y0, x1, y1, TOP, 28, 24, seed=20 + i)
    for line in SEG[:4]:
        for (ax, ay), (bx, by) in zip(line, line[1:]):
            L = math.hypot(bx - ax, by - ay); d = ((bx - ax) / L, (by - ay) / L); n = (-d[1], d[0])
            for k in range(1, int(L // 110) + 1):
                u = L * k / (int(L // 110) + 1)
                for s in (-1, 1): x, y = ax + d[0] * u + n[0] * s * 40, ay + d[1] * u + n[1] * s * 40; m.beam((x, y, TR - 2), (x + n[0] * s * 5, y + n[1] * s * 5, TOP + 12), 7, 7, 'wood')
    for x, y, a in ((-330, 460, 0), (30, 330, 0), (400, 460, 0)):                # planks to cross over
        with m.frame(x, y, a): m.box(-20, -54, TOP, 20, 54, TOP + 5, 'duck')
    for x, y in ((-700, 356), (-160, 420), (220, 400), (600, 400), (780, 304)): m.crate(x, y, TR, 30, m.r.uniform(-20, 20), 'ammo', 22)
    # observation post: two floors of concrete
    x0, x1, y0, y1 = -80, 120, 560, 740; U = 300; W = dict(t=22, out='conc', inn='conc2')
    m.house(x0, y0, x1, y1, TOP, U, {'s': [('open', 20, 72, TOP, 100)], 'n': [('open', -30, 68, TOP, 100)], 'w': [('open', 650, 90, TOP + 44, 22)], 'e': [('open', 640, 70, TOP, 100)]}, **W); m.house(x0, y0, x1, y1, U, U + 104, {'s': [('open', 20, 150, U + 38, 26)], 'w': [('open', 650, 120, U + 38, 26)], 'e': [('open', 650, 120, U + 38, 26)], 'n': [('open', -30, 68, U, 98)]}, **W)
    m.slab(x0 + 22, y0 + 22, x1 - 22, y1 - 22, U, 14, [(-58, 582, 60, 640)], 'conc2', 'conc2', 'conc'); m.hull([(x, y, z) for x, y, z in [(a, b, U + 104) for a in (x0 - 16, x1 + 16) for b in (y0 - 24, y1 + 10)] + [(a, b, U + 122) for a in (x0, x1) for b in (y0 - 6, y1)]], 'conc', bottom='conc2')
    m.stairs(82, 611, TOP, U, '-x', 54, run=12, rise=14, tread='conc2', side='conc', solid=False); m.box(-30 - 44, y1, U - 12, -30 + 44, y1 + 74, U, 'planks', 'duck'); m.stairs(-30, 740 + 74 + 132, TOP, U, '-y', 60, run=12.2, rise=12.7, solid=False, rail='lr')
    m.lamp(60, 690, U - 14, 110, drop=10); m.lamp(20, 680, U + 104, 110, drop=10); m.table(80, 700, U, 50, 34, 30); m.crate(-40, 700, TOP, 36, 10); m.sandbags(-150, 520, -90, 560, TOP, 40, seed=31); m.sandbags(140, 560, 190, 610, TOP, 40, seed=32)
    # mortar in its pit
    m.prism(ngon(150, 780, 20, 8), TR, TR + 5, 'gunmetal'); m.rod((150, 784, TR + 4), (150, 756, TR + 56), 6, 'gunmetal', 8); m.crate(205, 800, TR, 30, 30, 'ammo', 22)
    # farm in ruins (north west)
    kw = dict(t=16, base=(20, 'trim')); f = lambda c, z=TOP + 36, h=62: ('win', c, 44, z, h, dict(shutters=False))
    m.side((-800, 580), (-480, 580), TOP, TOP + 250, [f(-740), ('door', -650, 64, TOP, 98), f(-550)], top=[(u, TOP + z) for u, z in [(0, 250), (40, 240), (46, 170), (150, 150), (160, 104), (240, 96), (250, 150), (320, 140)]], out='stone', inn='plaster', **kw)
    m.side((-480, 580), (-480, 820), TOP, TOP + 170, [('hole', 660, 96, TOP, 110, dict(seed=5)), f(770)], top=[(u, TOP + z) for u, z in [(0, 140), (60, 120), (70, 60), (140, 54), (150, 120), (240, 130)]], out='stone', inn='plaster', **kw)
    m.side((-480, 820), (-800, 820), TOP, TOP + 250, [('door', -560, 64, TOP, 98), f(-700), f(-740, TOP + 170)], top=[(u, TOP + z) for u, z in [(0, 130), (90, 120), (100, 160), (190, 170), (200, 230), (320, 250)]], out='stone', inn='plaster', **kw)
    m.side((-800, 820), (-800, 580), TOP, TOP + 250, [f(700), f(700, TOP + 170)], out='stone', inn='plaster', top=[(u, TOP + z) for u, z in [(0, 250), (120, 340), (240, 250)]], **kw)
    m.slab(-784, 596, -650, 804, TOP + 140, 12, [(-712, 640, -650, 804)], 'floor', 'ceiling', 'wood', 'y'); m.boards(-650, 596, -648, 640, TOP + 140, '+x', 50, seed=3); m.stairs(-682, 772, TOP, TOP + 140, '-y', 56, run=12.6, rise=12.7, solid=False, rail='l'); m.mound(-560, 640, 70, 40, 'rubble', TOP, seed=35, bits=18); m.table(-560, 750, TOP, 60, 36); m.bed(-760, 640, TOP + 140, 0); m.lamp(-740, 700, TOP + 128, 110); m.debris(-600, 700, 120, 24, TOP); m.beam((-630, 600, TOP + 130), (-520, 700, TOP + 6), 10, 12, 'wood')
    # tents and crates (north east)
    for x, y, a in ((560, 760, 8), (720, 700, -20)):
        with m.frame(x, y, a, TOP):
            for s in (-1, 1): m.hull([(u, s * v, z) for u in (-60, 60) for v, z in ((62, 0), (59, 0), (4, 92), (0, 92))], 'camo')
            for u in (-56, 56): m.box(u - 2, -2, 0, u + 2, 2, 90, 'wood')
        m.crate(x + 10, y + 34, TOP, 30, a, 'crate2')
    m.crate(620, 640, TOP, 44, 12); m.crate(662, 630, TOP, 36, 30); m.crate(622, 642, TOP + 44, 30, 40, 'crate2'); m.barrel(820, 780, TOP); m.barrel(846, 770, TOP); m.barrel(834, 800, TOP); m.lamp(560, 760, TOP + 84, 90, drop=8)
    # hedges, trees
    for i, (a, b, c, d) in enumerate(((-400, 860, -260, 860), (300, 880, 460, 870), (-900, 440, -900, 560), (900, 430, 900, 560), (-130, 60, -20, 90), (330, 40, 440, 20), (-420, 40, -300, 80), (-420, 530, -290, 530), (-130, 860, -130, 760), (260, 560, 420, 560), (-640, 420, -560, 540), (700, 400, 800, 500), (-700, -40, -560, -40), (560, -40, 700, 0))): m.hedge(a, b, c, d, TOP, 70, 44, seed=40 + i)
    for x, y, k in ((-880, 760, 1), (380, 780, 3), (900, 640, 1), (-420, 740, 3), (740, 60, 3), (-740, 60, 1), (440, 920, 1)): m.grown(x, y, k, TOP)
    m.tree(-20, 200 - 120, TOP, 200, 12, 3); m.sandbags(-560, -290, -420, -300, TOP + 10, 34, seed=51); m.sandbags(-60, -290, 90, -296, TOP, 34, seed=52); m.sandbags(400, -290, 470, -296, TOP + 10, 34, seed=53); m.crate(-250, -200, TOP, 40, 10); m.crate(-210, -190, TOP, 34, 40, 'crate2'); m.sandbags(-300, -60, -220, -40, TOP, 40, seed=54); m.mound(330, -120, 70, 36, 'crater', TOP, seed=55, bits=10); m.crate(700, -120, TOP, 40, 6); m.crate(-700, -160, TOP, 42, 16); m.barrel(-664, -170, TOP)
    # shelters of concrete, and walls of the fields
    for x, y, a in ((-60, -110, 0), (-520, -130, 20), (560, 250, -12)):
        with m.frame(x, y, a, TOP):
            m.house(-90, -60, 90, 60, 0, 92, {'s': [('open', 40, 68, 0, 80)], 'n': [('open', -40, 68, 0, 80)], 'w': [('open', 0, 60, 44, 18)]}, t=16, out='conc', inn='conc2', detail=True); m.hull([(u, v, z) for u, v, z in [(a_ * 104, b_ * 74, 92) for a_ in (-1, 1) for b_ in (-1, 1)] + [(a_ * 84, b_ * 54, 112) for a_ in (-1, 1) for b_ in (-1, 1)]], 'conc', 'grass'); m.lamp(0, 0, 92, 90, drop=6); m.crate(-56, 30, 0, 32, 8, 'ammo', 24)
    for (a, b, c, d), k in (((-280, -330, -280, -120), 1), ((180, -120, 180, 20), 2), ((-700, 0, -700, 240), 3), ((400, 80, 400, 270), 4), ((-60, 130, 60, 130), 5), ((-360, 560, -360, 640), 6)): L = math.dist((a, b), (c, d)); m.wall((a, b), (c, d), TOP - 2, TOP + 70, 14, 'field', 'field', top=[(u, TOP + z) for u, z in jag(L, 40, 74, 40, k, (56, 40))], detail=True, cap='trim')
    # wire on posts along the edge of the bluff
    for x0, x1 in ((-690, -130), (290, 690)):
        for k in range(int((x1 - x0) // 70)): u = x0 + k * 70; m.beam((u, -344, TOP - 4), (u + 2, -346, TOP + 38), 4, 4, 'iron')
        for z in (16, 34): m.beam((x0, -345, TOP + z), (x1 - 40, -345, TOP + z), 2, 2, 'iron')


def edges():
    # the wood that closes the top, over a bank
    for (x0, y0, x1, y1) in ((-1000, 984, 1000, 984), (984, 40, 984, 984), (-984, 40, -984, 984)):
        L = max(abs(x1 - x0), abs(y1 - y0)); n = round(L / 250)
        for k in range(n):
            a, b = (k / n, (k + 1) / n); p, q = (x0 + (x1 - x0) * a, y0 + (y1 - y0) * a), (x0 + (x1 - x0) * b, y0 + (y1 - y0) * b)
            h = 190 + (k * 53) % 46
            if y0 == y1: m.box(p[0], 972, TOP, q[0], 1000, TOP + h, 'forest', detail=False); m.hull([(u, y, z) for u in (p[0], q[0]) for y, z in ((930, TOP - 2), (974, TOP - 2), (974, TOP + 34 + (k * 17) % 14))], 'bank')
            else: s = 1 if x0 > 0 else -1; xs = sorted((s * 972, s * 1000)); m.box(xs[0], p[1], TOP, xs[1], q[1], TOP + h, 'forest', detail=False); m.hull([(s * x, y, z) for y in (p[1], q[1]) for x, z in ((936, TOP - 2), (974, TOP - 2), (974, TOP + 30 + (k * 17) % 14))], 'bank')
    for s in (-1, 1): xs = sorted((s * 960, s * 1000)); m.box(xs[0], FACE, 0, xs[1], 60, 330, 'rock', detail=False); m.hull([(s * x, y, z) for x, y, z in ((962, FACE - 20, 0), (962, 60, TOP), (930, -300, 40), (936, -60, 110), (962, -200, 300), (962, 20, 300))], 'rock')
    m.sky(-1000, -1000, 1000, 1000, -270, 900); m.box(-1016, -1016, -286, 1016, 1016, -256, 'black', detail=False)


def spots():
    for x, y, a, z in ((-860, -560, 40, -44), (-310, -556, 60, -46), (170, -620, 90, -58), (780, -760, 120, -92), (-560, -680, 60, -66), (-800, -430, 0, 0), (780, -430, 180, 0), (60, -430, 90, 0), (-540, -170, -90, 0), (-500, 110, -90, 0), (200, 40, 90, 0), (660, 40, 150, 0), (640, -60, 180, 0), (-640, -60, 0, 0), (-880, 200, -60, TOP), (880, 200, -120, TOP), (-300, 200, -90, TOP), (460, -40, -90, TOP), (-60, 480, -90, TOP), (60, 890, -90, TOP), (-610, 700, -90, TOP), (-900, 880, -45, TOP), (820, 880, -130, TOP), (640, 560, -90, TOP), (-230, 560, -90, TR), (420, 460, 180, TR), (240, 820, -120, TOP), (-700, -260, 60, TOP), (700, 700 - 760, 90, TOP)): m.spot(x, y, a, z)


PARTS = [a[5:].split(',') for a in sys.argv if a.startswith('only=')]
for f in (ground, front, beach, road, inside, top, edges, spots):
    m.meter = f.__name__ if 'cost' in sys.argv else None
    if not PARTS or f.__name__ in PARTS[0] + ['ground', 'edges', 'spots']: f()
m.world += [('sky', 'wake'), ('_sun_vector', '-0.5 0.62 -0.75'), ('_sun_light', '95'), ('_sun_color', '1 0.95 0.86'), ('_sun_ambient', '40'), ('_sun_diffuse', '70'), ('_ambient', '20')]
if __name__ == '__main__':
    e = m.build(); print(len(e[0].brushes), 'brushes', len(e), 'entities'); 'cost' in sys.argv or compile_map(e, sys.argv[1], m.name, fast='fast' in sys.argv, dark='dark' in sys.argv)

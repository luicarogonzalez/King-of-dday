"""ffa_bocage, "The Hedgerows": a farm between hedges, made for a free for all.

    python ffa_bocage.py <folder> [fast] [dark]

The farm (house of two floors, barn with its loft, stable) stands inside a ring: a sunken lane between banks. Outside the
ring, small fields closed by hedgerows with gaps: the orchard, the glider that fell, the hay, the gun by the stream. To the
east the stream, with three ways over it, the mill and its wheel, and a chapel.
"""
import sys
from town import *                                                                # noqa: F401,F403

T3 = dict(TEX, earth=('inland/da_dirttomud', 1), bank=('dday/grass1', .9), grass=('beach/sandygrassx', 1), meadow=('inland/da_grass1', 1), lane=('inland/da_dirt', 1), mudx=('inland/da_mud', 1), yard=('cherbourg/5_slabdrk', .8), stonew=('dday/rockwal2', .7), ivy=('faf/mosswall', 1), stream=('beach/ocean', 1.5), bed=('inland/rocks24', 1),
          canvas=('dday/bedsheet', 1), stripes=('faf/glider2', 1), roundel=('faf/jdtrkhd', 1), hay=('inland/deadgrass12', .8), thatch=('inland/deadgrass12', .6), forest=('faf/tree2grassc1', 1.5), gunmetal=('dday3/gen', 1), white=('dday2/white_wall', 1), millw=('dday/mossywood', .8), hide=('dday/wood1', .6))
F3 = dict(FLAGS, stream=(32, WARP | T66, 0))
m = Town('ffa_bocage', 'The Hedgerows', T3, F3, seed=7); m.zb = -220; m.rough = m.rough | {'grass', 'meadow', 'lane', 'mudx', 'bed', 'hay', 'thatch', 'earth'}
LANE, Z1, CEL = -54, 132, -156
RING = [(-960, -470), (-620, -470), (-420, -500), (60, -500), (300, -470), (410, -330), (410, 260), (300, 470), (-60, 540), (-460, 520), (-640, 440), (-960, 440)]
EAST = [(410, 40), (560, 40)]


def cut_lane(pts, w=104, z=LANE, slope=34, tex='lane'):
    """A sunken lane: flat below, its banks lean back."""
    for (ax, ay), (bx, by) in zip(pts, pts[1:]):
        L = math.hypot(bx - ax, by - ay); d = ((bx - ax) / L, (by - ay) / L); n = (-d[1], d[0])
        m.carve([(ax + d[0] * u + n[0] * s * v, ay + d[1] * u + n[1] * s * v, q) for u in (0, L) for s in (-1, 1) for v, q in ((w / 2, z), (w / 2 + slope, 1))], tex, 'bank')
    for x, y in pts[1:-1]: m.carve([(a, b, q) for q, r in ((z, w / 2), (1, w / 2 + slope)) for a, b in ngon(x, y, r * 1.06, 12)], tex, 'bank')


def way_out(x, y, a, w=96, run=150, z=LANE):
    """A ramp from the lane up to the ground, going to angle a."""
    with m.frame(x, y, a): m.carve([(u, s * w / 2, q) for s in (-1, 1) for u, q in ((0, z), (0, 2), (run, 2), (run, 0))], 'lane', 'bank')


def ground():
    m.ground(rect(-960, -960, 960, 960), 0, 'grass'); m.ground(rect(-960, -400, -560, 370), 0, 'meadow'); m.ground(rect(-960, -960, -300, -560), 0, 'dirt'); m.ground([(-500, 620), (300, 620), (560, 420), (560, 960), (-500, 960)], 0, 'meadow')
    m.ground(rect(-240, -240, 330, 180), 0, 'yard'); m.ground(rect(-500, -210, -240, 170), 0, 'lane'); m.ground(rect(-224, 194, 150, 392), 0, 'floor2'); m.ground(rect(-224, 194, -40, 392), 0, 'tiles'); m.ground(rect(-160, -390, 250, -240), 0, 'straw'); m.ground(rect(-466, -190, -264, 146), 0, 'straw')
    cut_lane(RING); cut_lane(EAST)
    # out of the lane, to the yard and to the fields
    for x, y, a in ((370, -60, 180), (-300, -470, 90), (150, 500, -90), (-520, 480, -90), (-760, -430, 90), (-160, -540, -90), (450, 200, 0), (40, 560, 90), (-760, 480, 90), (240, -510, -90), (-300, 560, 90)): way_out(x, y, a)
    # the stream, with a ford to the north and to the south
    Y = [-960, -620, -300, 60, 420, 960]; X = [660, 640, 612, 612, 640, 672]
    for (y0, y1), (a, b) in zip(zip(Y, Y[1:]), zip(X, X[1:])): m.carve([(x + s * v, y, q) for x, y in ((a, y0), (b, y1)) for s in (-1, 1) for v, q in ((44, -70), (96, 1))], 'bed', 'bank')
    for y in (-470, 560): m.carve([(x, yy, q) for yy in (y - 60, y + 60) for x, q in ((470, 1), (590, -58), (690, -58), (810, 1))], 'bed', 'bank')
    # foxholes and craters
    for x, y, r, d, s in ((-760, -760, 66, 30, 1), (-420, -800, 60, 28, 2), (820, 330, 64, 28, 3), (-800, 160, 60, 28, 4), (-240, 840, 62, 28, 5), (470, 700, 60, 28, 6), (100, -740, 70, 32, 7)): m.crater(x, y, r, d, seed=s)
    for x, y, a in ((925, -470, 0), (780, -700, 30), (-620, -640, 0), (-700, -20, 0)):
        with m.frame(x, y, a): m.carve([(u, v, q) for u in (-34, 34) for v in (-34, 34) for q in (-36, 1)], 'mudx', 'earth')
    # cellar: from the kitchen to the barn
    m.tunnel(-200, 210, -60, 380, CEL, CEL + 112, 'flag', 'stonew', 'ceiling'); m.carve([(x, y, q) for y in (322, 384) for x, a, b in ((-100, CEL, CEL + 108), (100, -14, 112)) for q in (a, b)], 'flag', 'stonew')
    m.tunnel(-400, 250, -196, 318, CEL, CEL + 92, 'sewerfloor', 'stonew', 'stonew', arch=22); m.tunnel(-400, 100, -332, 316, CEL, CEL + 92, 'sewerfloor', 'stonew', 'stonew'); m.carve([(x, y, q) for x in (-400, -332) for y, a, b in ((110, CEL, CEL + 96), (-90, -14, 112)) for q in (a, b)], 'flag', 'stonew')


def farmhouse():
    x0, x1, y0, y1, Z2 = -240, 160, 180, 408, 264; W = lambda c, z=36, h=60, **k: ('win', c, 44, z, h, k); o = dict(out='stonew', inn='paper', base=(24, 'trim'))
    m.house(x0, y0, x1, y1, 0, Z1 - 12, {'s': [W(-190), ('door', -80, 66, 0, 98, dict(leaf=90)), W(20), ('door', 110, 64, 0, 98)], 'n': [('door', -10, 64, 0, 98, dict(leaf=90)), W(-150), W(100)], 'e': [W(290)], 'w': [('hole', 300, 100, 0, 106, dict(seed=3))]}, **o)
    m.house(x0, y0, x1, y1, Z1 - 12, Z2, {'s': [W(-190, Z1 + 34), W(-80, Z1 + 34), W(20, Z1 + 34), W(110, Z1 + 34)], 'n': [W(-150, Z1 + 34), W(100, Z1 + 34), W(-30, Z1 + 34)], 'e': [('door', 340, 64, Z1, 96)], 'w': [W(300, Z1 + 34)]}, tops={'w': [(0, Z2), (228, Z2)]}, **o)
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, Z1, 12, [(-8, 196, 112, 250)], 'floor', 'ceiling', 'wood', 'y'); m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, Z2, 12, [(-200, 230, -110, 330)], 'planks', 'ceil2', 'wood', 'y')
    m.stairs(-62, 223, 0, Z1, '+x', 54, run=14.5, rise=12, rail='l', solid=False); m.railing(-8, 251, 110, 251, Z1, 34); m.railing(-9, 198, -9, 250, Z1, 34)
    m.part((-40, 392), (-40, 196), 0, Z1 - 12, [('door', 300, 64, 0, 98)], tex='paper'); m.part((-40, 392), (-40, 196), Z1, Z2 - 12, [('door', 350, 64, Z1, 96), ('hole', 240, 60, Z1 + 20, 80, dict(seed=6))], tex='paper2')
    m.roof(x0, y0, x1, y1, Z2, 120, 'x', 14, 7, holes=[(0, 40, 130, .2, .9), (1, 250, 330, .4, 1.01)], tex='thatch', gable='stonew', rafters=0, gops=(None, [m.op(114, 40, Z2 + 34, 46)])); m.chimney(-216, 230, Z2 + 20, Z2 + 170, tex='stonew'); m.chimney(140, 300, Z2 + 20, Z2 + 160, tex='stonew')
    # outside stairs to the door of the east side
    m.box(161, 300, Z1 - 12, 222, 384, Z1, 'stonew', 'stepstone'); m.stairs(192, 300 - 160, 0, Z1, '+y', 60, run=14.5, rise=12, side='stonew', tread='stepstone'); m.railing(221, 302, 221, 382, Z1, 34); m.railing(162, 383, 220, 383, Z1, 34); m.box(164, 300, 0, 220, 382, Z1 - 12, 'stonew')
    # cellar stairs
    m.stairs(-94, 353, CEL, 0, '+x', 60, run=13.6, rise=12, tread='step', side='stonew'); m.railing(-28, 319, 80, 319, 0, 34)
    m.lamp(-130, 290, CEL + 112, 130); m.shelf(-130, 380, CEL, 90, 18, 84, 0, 'dday/base_wine'); m.barrel(-180, 226, CEL); m.barrel(-150, 226, CEL); m.lamp(-290, 284, CEL + 92, 100, drop=6); m.lamp(-366, 200, CEL + 92, 100, drop=6)
    # furniture
    m.table(-130, 260, 0, 90, 44); m.chair(-130, 296, 0, 0); m.chair(-190, 262, 0, 90); m.box(-222, 340, 0, -190, 390, 90, 'red', 'trim'); m.box(-190, 350, 8, -188, 380, 40, 'black'); m.light(-176, 364, 30, 70, (1, .5, .2)); m.shelf(-110, 392, 0, 60, 16, 84, 0)
    m.bed(-190, 360, Z1, 0); m.shelf(-100, 392, Z1, 60, 16, 84, 0); m.table(-120, 220, Z1, 50, 32); m.shelf(20, 392, Z1, 60, 16, 84, 0); m.table(60, 300, Z1, 60, 34, tip=True, angle=80)
    for x, y, z, l in ((-130, 280, Z1 - 12, 140), (60, 290, Z1 - 12, 140), (-130, 300, Z2 - 12, 110), (50, 310, Z2 - 12, 120)): m.lamp(x, y, z, l)
    m.lantern((x0, y0, 0), 210, 96, 150)


def barn():
    x0, x1, y0, y1, H = -480, -250, -206, 160, 190
    m.house(x0, y0, x1, y1, 0, H, {'e': [('open', -20, 130, 0, 130), ('door', 110, 64, 0, 98)], 'w': [('open', -80, 110, 0, 124), ('open', 90, 50, 130, 44)], 's': [('win', -370, 44, 40, 54), ('open', -340, 60, 138, 50)], 'n': [('door', -290, 64, 0, 98, dict(leaf=90))]}, t=18, out='field', inn='stonew', base=None)
    m.roof(x0, y0, x1, y1, H, 140, 'y', 16, 7, holes=[(0, 60, 140, .15, .8), (1, 230, 300, .5, 1.01)], tex='roof2', gable='field', gt=16, rafters=90, gops=([m.op(115, 50, H + 30, 60)], [m.op(115, 50, H + 30, 60)]))
    m.slab(x0 + 18, y0 + 18, x1 - 18, y1 - 18, 124, 10, [(-462, -120, -312, 40), (-462, 40, -404, 142)], 'floor2', 'planks', 'wood', 'x'); m.boards(-462, -120, -268, -118, 124, '+y', 34, seed=9); [m.box(x - 5, y - 5, 0, x + 5, y + 5, 114, 'wood') for x in (-400, -330) for y in (-122, 42)]
    m.stairs(-433, 10, 0, 124, '+y', 54, run=11, rise=12.4, solid=False); m.railing(-403, 44, -403, 92, 124, 34); m.railing(-311, -118, -311, 38, 124, 34)
    m.beam((-450, -110, 190), (-280, -110, 190), 10, 12, 'wood')
    for x, y, z, s in ((-300, -170, 0, 42), (-346, -174, 0, 40), (-320, -172, 38, 40), (-300, -170, 124, 42), (-430, -168, 124, 42), (-290, 90, 124, 40), (-440, -150, 0, 44)): bale(x, y, z, s)
    m.table(-286, 80, 0, 60, 30, 36, 90); m.light(-366, -40, 150, 150, (1, .86, .62)); m.lamp(-330, 100, 114, 120); m.lamp(-360, -160, 114, 110)
    # stairs of the cellar, inside the barn
    m.stairs(-366, 104, CEL, 0, '-y', 62, run=13.4, rise=12, tread='step', side='stonew'); [m.railing(x, -78, x, 42, 0, 34) for x in (-402, -330)]; m.railing(-402, 44, -330, 44, 0, 34)


def bale(x, y, z, s):
    with m.frame(x, y, m.r.choice((0, 0, 8, -10, 90))): m.box(-s * .7, -s * .5, z, s * .7, s * .5, z + s * .9, 'hay')


def stable():
    x0, x1, y0, y1, H = -170, 256, -400, -236, 116
    m.house(x0, y0, x1, y1, 0, H, {'n': [('open', -100, 76, 0, 98), ('open', 40, 76, 0, 98), ('open', 180, 76, 0, 98)], 's': [('win', -110, 44, 40, 48), ('door', 60, 64, 0, 96, dict(leaf=90)), ('win', 190, 44, 40, 48)], 'e': [('hole', -318, 96, 0, 104, dict(seed=8))], 'w': [('door', -310, 64, 0, 96)]}, t=16, out='stone', inn='stonew', base=None)
    for x in (-30, 112): m.part((x, y0 + 16), (x, y1 - 16), 0, 70, [('open', -290, 70, 0, 100)], t=8, tex='planks')
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, H, 8, [(-30, -384, 112, -252)], 'planks', 'planks', 'wood', 'y'); m.roof(x0, y0, x1, y1, H, 86, 'x', 14, 7, holes=[(0, 160, 270, .1, .95), (1, 190, 260, .3, 1.01)], gable='stone', rafters=100)
    bale(-140, -360, 0, 38); bale(90, -270, 0, 36); m.crate(226, -372, 0, 36, 8); m.barrel(140, -372); m.mound(40, -330, 60, 26, 'hay', 0, seed=4, bits=2); [m.lamp(x, -318, H - 8, 110, drop=8) for x in (-100, 180)]
    m.box(-150, -384, 0, -60, -366, 26, 'planks')


def yard():
    # wall of the yard with its gate
    m.wall((330, -240), (330, 180), 0, 104, 18, 'ivy', 'ivy', [m.op(180, 116, 0, 200)], top=[(0, 60), (40, 100), (110, 104), (250, 104), (330, 88), (350, 50), (420, 44)], detail=True, cap='trim'); [m.box(322, y - 14, 0, 356, y + 14, 122, 'stonew', 'trim') for y in (-132, 12)]; [m.bevel(318, y - 18, 122, 360, y + 18, 130, 'trim', 3) for y in (-132, 12)]
    m.wall((-240, -240), (-170, -240), 0, 96, 14, 'ivy', 'ivy', detail=True, cap='trim'); m.wall((-240, 160), (-240, 182), 0, 110, 14, 'stonew', 'stonew', detail=True)
    # well, trough, heap, cart
    m.prism(ngon(110, -40, 36, 8), 0, 34, 'stonew', 'trim'); m.prism(ngon(110, -40, 25, 8), 33, 35, 'black'); [m.beam((110 + a * 32, -40, 30), (110 + a * 32, -40, 108), 7, 7, 'wood') for a in (-1, 1)]; m.beam((70, -40, 98), (150, -40, 98), 6, 6, 'wood'); m.hull([(110 + a * 46, -40 + b * 32, 108) for a in (-1, 1) for b in (-1, 1)] + [(110 + a * 46, -40, 134) for a in (-1, 1)], 'roof2')
    m.mound(-180, 110, 58, 34, 'mudx', 0, seed=11, bits=3); m.sandbags(200, 60, 280, 90, 0, 42, seed=1); m.sandbags(-60, -110, 20, -130, 0, 42, seed=2); m.crate(-200, -200, 0, 40, 10); m.crate(-160, -206, 0, 34, 40, 'crate2'); m.barrel(300, 150); m.barrel(272, 158); m.crate(290, -200, 0, 42, 14)
    cart(-110, 60, 24); cart(-700, -700, 100); m.grown(250, 130, 4)
    m.post(300, 30, 140, 170)


def cart(x, y, a, z=0):
    with m.frame(x, y, a, z): m.box(-46, -24, 28, 46, 24, 32, 'planks'); [m.box(-46, s * 24 - 2, 32, 46, s * 24 + 2, 50, 'planks') for s in (-1, 1)]; [m.rod((-6, s * 28 - 2, 26), (-6, s * 28 + 2, 26), 26, 'wood', 10) for s in (-1, 1)]; m.beam((46, -14, 30), (100, -14, 6), 5, 5, 'wood'); m.beam((46, 14, 30), (100, 14, 6), 5, 5, 'wood'); m.box(-40, -20, 32, 6, 20, 54, 'hay')


def hedges():
    """On both banks of the lane, with gaps where a way goes out; then round the fields."""
    H = [((-960, -400), (-820, -400)), ((-690, -400), (-440, -430)), ((-230, -432), (240, -430)), ((340, -340), (340, -250)), ((336, 190), (300, 380)), ((90, 432), (-100, 450)), ((-250, 446), (-440, 440)), ((-590, 374), (-960, 370)),            # inner side
         ((-960, -540), (-640, -540)), ((-600, -544), (-420, -574)), ((-400, -574), (-230, -574)), ((-90, -574), (60, -574)), ((330, -556), (450, -420)), ((486, -400), (486, -120)), ((484, -90), (484, -10)), ((484, 270), (380, 500)), ((330, 544), (110, 600)), ((-30, 612), (-220, 606)), ((-380, 596), (-480, 590)), ((-520, 580), (-690, 512)), ((-830, 510), (-960, 510)),
         # fields
         ((-560, -390), (-560, -230)), ((-560, -100), (-560, 130)), ((-560, 240), (-560, 360)), ((-300, -640), (-300, -780)), ((-300, -880), (-300, -960)), ((-960, 20), (-840, 20)), ((-720, 60), (-600, 60)), ((-500, 640), (-500, 760)), ((-500, 860), (-500, 960)), ((300, 640), (300, 780)), ((300, 880), (300, 960)), ((300, -640), (300, -760)), ((300, -860), (300, -960)), ((760, 200), (960, 200)), ((716, -420), (800, -420)), ((460, -640), (560, -660))]
    for i, ((a, b), (c, d)) in enumerate(H): m.hedge(a, b, c, d, 0, 78, 46, seed=60 + i, step=84, bank=26)
    for x, y, k in ((-700, -340, 1), (-420, 380, 3), (-560, -600, 3), (230, -600, 1), (430, 560, 1), (-120, 660, 3), (-900, 580, 1), (540, -260, 3), (520, 330, 3), (860, -330, 1), (740, 500, 3), (-250, -900, 3), (880, 880, 1)): m.grown(x, y, k)


def fields():
    # orchard, to the west
    for i, (x, y) in enumerate(((-880, 300), (-740, 290), (-640, 200), (-880, 120), (-740, 150), (-880, -120), (-760, -180), (-640, -280), (-880, -300))): m.grown(x, y, 4 if i % 3 else 2)
    m.crate(-810, 230, 0, 30, 20); m.crate(-660, -160, 0, 30, 50); m.sandbags(-740, -60, -660, -66, 0, 40, seed=5); m.beam((-700, 290, 2), (-722, 290, 110), 4, 4, 'wood'); m.fence(-600, -200, -600, -110, 0, 54, seed=3)
    # the glider
    with m.frame(-60, 780, 18):
        def rib(u, w=36, h=78): [m.box(u - 2, s * w - 2, 4, u + 2, s * w + 2, h, 'gunmetal') for s in (-1, 1)]; m.box(u - 2, -w, h - 4, u + 2, w, h, 'gunmetal')
        for u0, u1 in ((-150, -30), (20, 130)):
            m.box(u0, -36, 2, u1, 36, 7, 'planks'); [m.box(u0, s * 38 - 2, 7, u1, s * 38 + 2, 74, 'canvas') for s in ((-1, 1) if u0 < 0 else (1,))]; m.hull([(u, v, z) for u in (u0, u1) for v, z in ((-40, 74), (40, 74), (-30, 84), (30, 84))], 'canvas'); [rib(u) for u in np.linspace(u0 + 4, u1 - 4, 3)]
        m.box(20, -40, 7, 60, -36, 74, 'canvas'); m.hull([(-150, v, z) for v in (-40, 40) for z in (6, 84)] + [(-330, v, z) for v in (-9, 9) for z in (34, 74)], 'canvas'); m.hull([(-320, -3, 60), (-320, 3, 60), (-270, -3, 66), (-270, 3, 66), (-340, -2, 150), (-340, 2, 150), (-306, -2, 150), (-306, 2, 150)], 'canvas'); m.box(-334, -90, 70, -290, 90, 75, 'canvas')
        m.hull([(u, v, z) for v, z in ((36, 80), (300, 96), (36, 90), (300, 102)) for u in (20, 100)], 'canvas'); m.hull([(u, v, z) for v, z in ((-36, 80), (-210, 6), (-36, 90), (-210, 14)) for u in (20, 100)], 'canvas'); m.hull([(u, v, z) for v, z in ((130, 85.5), (190, 89.2), (130, 98), (190, 101)) for u in (19, 101)], 'stripes')
        for s in (-1, 1): m.hull([(130, s * 36, z) for z in (6, 78)] + [(130, s * 32, z) for z in (6, 78)] + [(180, s * 70, z) for z in (10, 70)] + [(180, s * 66, z) for z in (10, 70)], 'canvas')
        m.picture((-150, -38, 0), 60, 22, 40, 40, 'roundel', 1); m.crate(-60, 0, 7, 28, 10, 'crate2'); m.crate(90, 16, 7, 26, 30)
    m.crate(180, 700, 0, 36, 20, 'crate2'); m.crate(150, 860, 0, 40, 50); m.sandbags(-260, 700, -190, 680, 0, 40, seed=7); m.mound(-400, 800, 60, 32, 'mudx', 0, seed=13, bits=2)
    # hay, to the south; dead cows
    for x, y, r in ((-860, -640, 56), (-560, -860, 60), (-420, -680, 48), (60, -860, 60), (200, -700, 0), (520, -800, 54)):
        if r: m.hull([(x + a, y + b, 0) for a, b in ngon(0, 0, r, 9)] + [(x + a, y + b, r * .9) for a, b in ngon(0, 0, r * .96, 9)] + [(x + a, y + b, r * 1.9) for a, b in ngon(0, 0, r * .25, 9)], 'hay')
    m.table(-60, -640, 0, 64, 36, tip=True, angle=15); m.sandbags(-140, -790, -60, -800, 0, 42, seed=8); m.sandbags(180, -790, 230, -740, 0, 42, seed=9); m.crate(-840, -860, 0, 40, 6); m.crate(-800, -850, 0, 34, 30, 'crate2'); m.fence(-560, -700, -420, -760, 0, 54, seed=4)
    # gun by the stream
    with m.frame(850, -590, 200):
        [m.rod((0, s * 30 - 4, 24), (0, s * 30 + 4, 24), 24, 'gunmetal', 10) for s in (-1, 1)]; m.rod((-14, 0, 40), (120, 0, 48), 5, 'gunmetal', 8, r2=3.6); m.hull([(x, y, z) for x, z in ((8, 14), (12, 14), (2, 66), (-2, 66)) for y in (-44, 44)], 'gunmetal'); m.beam((-10, -10, 30), (-110, -34, 4), 7, 7, 'gunmetal'); m.beam((-10, 10, 30), (-110, 34, 4), 7, 7, 'gunmetal')
    m.sandbags(760, -640, 760, -540, 0, 42, seed=10); m.crate(910, -640, 0, 36, 8, 'crate2'); m.crate(908, -642, 36, 28, 30); m.crate(900, -540, 0, 34, 50); m.crate(740, -860, 0, 40, 10)


def mill():
    x0, x1, y0, y1, Z2 = 716, 900, -260, -60, 248; W = lambda c, z=36, h=58, **k: ('win', c, 42, z, h, k); o = dict(t=18, out='stonew', inn='plaster', base=None)
    m.house(x0, y0, x1, y1, 0, Z1 - 12, {'n': [('door', 850, 64, 0, 98, dict(leaf=90)), W(770)], 's': [('door', 862, 64, 0, 98)]}, **o); m.house(x0, y0, x1, y1, Z1 - 12, Z2, {'n': [W(810, Z1 + 34)], 's': [('door', 850, 64, Z1, 96)], 'e': [('hole', -190, 90, Z1, 100, dict(seed=5))], 'w': [W(-110, Z1 + 34), W(-200, Z1 + 34)]}, **o)
    m.slab(x0 + 18, y0 + 18, x1 - 18, y1 - 18, Z1, 12, [(734, -210, 791, -122)], 'floor', 'ceiling', 'wood', 'x'); m.stairs(762, -226, 0, Z1, '+y', 54, run=10.4, rise=13.2, solid=False); m.railing(792, -210, 792, -126, Z1, 34)
    m.roof(x0, y0, x1, y1, Z2, 120, 'y', 14, 7, holes=[(1, 60, 130, .1, 1.01)], tex='slate', gable='stonew', gt=14, rafters=70); m.lamp(840, -160, Z1 - 12, 130); m.light(810, -160, Z2 - 10, 120, (1, .86, .62))
    m.box(816, -330, Z1 - 10, 884, -261, Z1, 'wood', 'floor'); m.stairs(850, -330 - 165, 0, Z1, '+y', 60, run=15, rise=12, rail='l', solid=False)
    m.prism(ngon(850, -120, 34, 10), 0, 22, 'stonew'); m.prism(ngon(850, -120, 31, 10), 23, 38, 'stonew'); m.rod((850, -120, 38), (850, -120, Z1 - 12), 5, 'wood', 6); bale(860, -100, Z1, 34)
    # the wheel turns
    b0 = len(m.brushes); cx, cy, cz, R = 690, -160, 4, 74
    for k in range(8):
        a = 2 * math.pi * k / 8; b = a + 2 * math.pi / 8; p = lambda t, r: (cy + r * math.cos(t), cz + r * math.sin(t))
        for s in (-14, 14): m.beam((cx + s, *p(a, 6)), (cx + s, *p(a, R)), 4, 6, 'millw'); m.hull([(cx + s + d, *p(t, r)) for d in (-2, 2) for t in (a, b) for r in (R - 12, R)], 'millw')
        m.hull([(cx + d, *p(a + e, r)) for d in (-14, 14) for e, r in ((-.02, R - 20), (.02, R - 20), (-.02, R + 6), (.02, R + 6))], 'millw')
    m.rod((cx - 18, cy, cz), (cx + 18, cy, cz), 7, 'millw', 8); w = m.brushes[b0:]; del m.brushes[b0:]; m.turning(w, (cx, cy, cz)); m.rod((cx + 16, cy, cz), (x0 + 2, cy, cz), 5, 'iron', 6)


def bridges():
    # stone, where the lane crosses
    x0, x1 = 516, 716
    for y in (-14, 82): m.wall((x0, y), (x1, y), -2, 38, 12, 'stonew', 'stonew', detail=True, cap='trim')
    m.box(540, -16, -20, 690, 96, 0, 'stonew', 'yard'); [m.hull([(x, y, z) for y in (-14, 94) for x, z in ((a, -72), (b, -72), (a + s * 0, -18), (b + s * 34, -18))], 'stonew') for a, b, s in ((548, 560, 1), (664, 676, -1))]
    # planks to the south
    m.box(560, -330, -6, 720, -286, 0, 'wood', 'floor'); m.railing(562, -286, 718, -286, 0, 34); [m.box(x, y - 4, -72, x + 8, y + 4, 34, 'wood') for x in (586, 676) for y in (-326, -290)]
    m.box(560, 300, -6, 716, 340, 0, 'wood', 'floor'); m.railing(562, 340, 714, 340, 0, 34, broken=.4)
    # the water
    Y = [-960, -620, -300, 60, 420, 960]; X = [660, 640, 612, 612, 640, 672]
    for (y0, y1), (a, b) in zip(zip(Y, Y[1:]), zip(X, X[1:])): m.hull([(x + s * 78, y, z) for x, y in ((a, y0), (b, y1)) for s in (-1, 1) for z in (-72, -48)], 'stream')


def chapel():
    with m.frame(820, 660, -16):
        W = lambda c: ('arch', c, 34, 46, 84); o = dict(t=18, out='block', inn='stonew', base=(22, 'trim'))
        m.house(-80, -150, 80, 150, 0, 170, {'s': [('arch', 0, 70, 0, 120)], 'e': [W(-70), ('hole', 50, 100, 0, 112, dict(seed=7))], 'w': [W(-70), W(20), ('door', 100, 64, 0, 98)]}, tops={'e': [(0, 170), (150, 166), (160, 130), (240, 120), (250, 168), (300, 170)]}, **o); m.roof(-80, -150, 80, 150, 170, 110, 'y', 10, 7, holes=[(1, 40, 170, .1, 1.01)], tex='slate', gable='block', gt=16, rafters=100, gops=(None, [m.arch(80, 34, 190, 50)])); m.box(-3, -148, 286, 3, -142, 326, 'trim'); m.box(-12, -148, 306, 12, -142, 312, 'trim')
        for y in (-70, -20, 30):
            for s in (-1, 1): m.box(s * 36 - 22, y - 5, 0, s * 36 + 22, y + 5, 18, 'wood'); m.box(s * 36 - 22, y - 8, 0, s * 36 + 22, y - 5, 36, 'wood')
        m.box(-30, 96, 0, 30, 118, 40, 'trim'); m.light(0, 100, 80, 120, (1, .72, .4)); m.light(0, -60, 110, 90, (.85, .92, 1)); m.mound(50, 50, 50, 26, 'rubble', 0, seed=15, bits=10)
    for i, (x, y) in enumerate(((700, 860), (760, 880), (820, 870), (900, 480), (850, 460))): m.bevel(x - 13, y - 28, 0, x + 13, y + 28, 5, 'tomb', 2); m.box(x - 12, y + 24, 0, x + 12, y + 31, 36, 'tomb')


def edges():
    X = 960
    for (x0, y0, x1, y1) in ((-X, X, X, X), (X, -X, X, X), (-X, -X, X, -X), (-X, -X, -X, X)):
        L = max(abs(x1 - x0), abs(y1 - y0)); n = 8
        for k in range(n):
            p, q = [(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t) for t in (k / n, (k + 1) / n)]; h = 170 + (k * 53) % 50; s = 1 if (x0 + y0 > 0 and (x0 == x1 == X or y0 == y1 == X)) else -1; w = sorted((s * (X - 14), s * (X + 16)))
            if y0 == y1: m.box(p[0], w[0], LANE - 20, q[0], w[1], h, 'forest', detail=False); m.hull([(u, s * v, z) for u in (p[0], q[0]) for v, z in ((X - 56, -3), (X - 12, -3), (X - 12, 34 + (k * 17) % 16))], 'bank')
            else: m.box(w[0], p[1], LANE - 20, w[1], q[1], h, 'forest', detail=False); m.hull([(s * v, u, z) for u in (p[1], q[1]) for v, z in ((X - 56, -3), (X - 12, -3), (X - 12, 34 + (k * 17) % 16))], 'bank') if not (s < 0 and (p[1] < -470 < q[1] or p[1] < 440 < q[1])) else None
    m.sky(-X, -X, X, X, -230, 760); m.box(-X - 16, -X - 16, -246, X + 16, X + 16, -214, 'black', detail=False)


def spots():
    for x, y, a, z in ((-880, 220, -40, 0), (-640, -120, 180, 0), (-860, -340, 40, 0), (-900, -560 - 160, 20, 0), (-480, -900, 60, 0), (-200, -660, 60, 0), (420, -880, 110, 0), (140, -660, 100, 0), (900, -860, 130, 0), (900, -480, 170, 0), (890, -30, 180, 0), (880, 380, 200, 0), (500, 860, -110, 0), (480, 880, -110, 0), (230, 860, -140, 0), (-420, 690, -30, 0), (-440, 900, -60, 0), (-620, 620, -40, 0), (-880, 880, -45, 0), (90, 300, 180, Z1), (-180, 280, 0, Z1), (-380, -170, 90, 124), (860, -190, 180, Z1), (-170, 300, 0, CEL), (220, -300, 180, 0), (-300, -60, 180, 0), (260, 40, -120, 0), (-860, 440, 0, LANE), (-860, -470, 0, LANE), (410, -200, 90, LANE)): m.spot(x, y, a, z)


PARTS = [a[5:].split(',') for a in sys.argv if a.startswith('only=')]
for f in (ground, farmhouse, barn, stable, yard, hedges, fields, mill, bridges, chapel, edges, spots):
    m.meter = f.__name__ if 'cost' in sys.argv else None
    if not PARTS or f.__name__ in PARTS[0] + ['ground', 'edges', 'spots']: f()
m.world += [('sky', 'Munf1'), ('_sun_vector', '0.55 0.6 -0.7'), ('_sun_light', '100'), ('_sun_color', '1 0.94 0.8'), ('_sun_ambient', '38'), ('_sun_diffuse', '64'), ('_ambient', '15')]
if __name__ == '__main__':
    e = m.build(); print(len(e[0].brushes), 'brushes', len(e), 'entities'); 'cost' in sys.argv or compile_map(e, sys.argv[1], m.name, fast='fast' in sys.argv, dark='dark' in sys.argv)

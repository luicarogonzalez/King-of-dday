"""ffa_stcroix, "Sainte-Croix": a Norman village after the shelling, made for a free for all.

    python ffa_stcroix.py <folder> [fast] [dark]

A square with a crater that falls into the sewers; round it the church (gallery, bell tower, crypt), the hotel, the
bakery and the shop (joined upstairs), and a block in ruins. Every house has two ways in or more, upstairs and
downstairs, and behind the houses a ring of yards and streets where people come in.
"""
import sys
from town import *                                                                # noqa: F401,F403

m = Town('ffa_stcroix', 'Sainte-Croix', TEX, FLAGS, seed=44)
Z1, Z2 = 144, 288                                                                 # upper floors
SEW = -176


def ground():
    m.zb = -256; m.ground(rect(-1080, -1080, 1080, 1080), 0, 'street')
    m.ground([(-336, -288), (336, -288), (368, -256), (368, 288), (300, 352), (-336, 352), (-368, 320), (-368, -256)], 0, 'plaza')
    m.ground(rect(-768, 272, -176, 1010), 0, 'grass'); m.ground(rect(176, 420, 1010, 1010), 0, 'dirt'); m.ground(rect(688, -330, 1010, 420), 0, 'grass')
    m.ground(rect(-1010, -330, -768, 1010), 0, 'dirt'); m.ground(rect(-352, -720, 352, -336), 0, 'gravel')
    # the floors of the houses
    m.ground(rect(-752, -208, -384, 240), 0, 'floor2'); m.ground(rect(-752, -208, -384, -58), 0, 'tiles'); m.ground(rect(384, 64, 672, 304), 0, 'tiles'); m.ground(rect(384, -288, 672, -48), 0, 'floor2'); m.ground(rect(-154, 380, 154, 940), 0, 'flag'); m.ground(rect(-336, 360, -192, 504), 0, 'flag'); m.ground(rect(574, -726, 786, -494), 0, 'dirt'); m.ground(rect(144, -704, 336, -352), 0, 'floor2')
    with m.frame(470, 640, -28): m.ground(rect(-136, -86, 136, 86), 0, 'floor2')
    with m.frame(-640, -560, 38): m.ground(rect(-106, -86, 106, 86), 0, 'floor')
    # pavements
    for r in ((-368 - 0, -288, -368 + 26, 320), (342, -300, 368, 320), (-352, -336, 352, -312)): m.bevel(r[0], r[1], 0, r[2], r[3], 7, 'curb', 2, 'walk')
    m.bevel(-1000, -1000, 0, 1000, -968, 7, 'curb', 2, 'walk'); m.bevel(-352, -752, 0, 352, -720, 7, 'curb', 2, 'walk')
    # under the square: a round chamber, open to the sky where a bomb fell
    m.carve([(x, y, z) for x, y in ngon(0, 0, 176, 8) for z in (SEW, -64)] + [(x, y, -34) for x, y in ngon(0, 0, 120, 8)], 'sewerfloor', 'sewer', 'sewer')
    m.crater(40, 24, 118, 64, 'crater', seed=3); m.carve([(x, y, 2) for x, y in ngon(48, 28, 78, 7)] + [(x, y, -66) for x, y in ngon(44, 26, 74, 7)], 'crater', 'crater')
    with m.frame(30, 24, 45): m.carve([(x, s * 38, z) for s in (-1, 1) for x, z in ((10, SEW + 58), (10, 3), (206, 3), (206, 0))], 'crater', 'crater')
    # tunnels: to the crypt (north), to the hotel (west), to the bakery (east), to the ruins (south)
    m.tunnel(-40, 150, 40, 500, SEW, SEW + 96, arch=24); m.tunnel(-600, -40, -150, 40, SEW, SEW + 96, arch=24); m.tunnel(150, -40, 560, 40, SEW, SEW + 96, arch=24); m.tunnel(-40, -470, 40, -150, SEW, SEW + 96, arch=24)
    # side pockets of the long ones
    m.tunnel(-330, 36, -250, 84, SEW, SEW + 80); m.tunnel(270, -84, 350, -36, SEW, SEW + 80)
    # crypt under the church
    m.tunnel(-128, 490, 128, 720, SEW, SEW + 116, 'flag', 'stone3', 'stone3', arch=30); m.carve([(x, y, z) for x in (-36, 36) for y, a, b in ((690, SEW, SEW + 100), (900, -10, 112)) for z in (a, b)], 'flag', 'stone3')
    # cellar of the hotel and its stairs
    m.tunnel(-752, -208, -590, 60, SEW, SEW + 112, 'flag', 'stone3', 'ceiling'); m.carve([(x, y, z) for y in (-122, -66) for x, a, b in ((-650, SEW, SEW + 110), (-452, -14, 112)) for z in (a, b)], 'flag', 'stone3')
    # cellar of the bakery
    m.tunnel(540, -60, 672, 262, SEW, SEW + 112, 'flag', 'brick', 'ceiling'); m.tunnel(664, 196, 752, 262, SEW, SEW + 104, 'flag', 'brick'); m.carve([(x, y, z) for x in (700, 752) for y, a, b in ((250, SEW, SEW + 104), (452, -14, 112)) for z in (a, b)], 'flag', 'brick')
    # the way out of the ruins: a cellar without its ceiling
    m.carve([(x, y, z) for x, y in rect(-96, -620, 96, -440) for z in (SEW, 2)], 'flag', 'stone3')


def under():
    # crypt
    for x in (-64, 64):
        for y in (556, 644): m.prism(ngon(x, y, 13, 8), SEW, SEW + 96, 'stone'); m.bevel(x - 19, y - 19, SEW, x + 19, y + 19, SEW + 12, 'trim', 4); m.hull([(x + a, y + b, SEW + 88) for a in (-13, 13) for b in (-13, 13)] + [(x + a, y + b, SEW + 104) for a in (-24, 24) for b in (-24, 24)], 'trim')
    for y in (560, 650):
        for s in (-1, 1): m.bevel(s * 112 - 15, y - 34, SEW, s * 112 + 15, y + 34, SEW + 30, 'tomb', 4); m.bevel(s * 112 - 9, y - 26, SEW + 30, s * 112 + 9, y + 26, SEW + 38, 'trim', 5)
    m.stairs(0, 706, SEW, 0, '+y', 72, run=13.2, rise=12.571, tread='stepstone', side='stone3'); m.light(0, 600, SEW + 70, 150, (1, .72, .4)); m.light(0, 780, -60, 90, (1, .8, .55))
    for x, y in ((-112, 512), (112, 700)): candles(x, y, SEW)
    # chamber: the heap that fell in, to walk up to the square
    m.mound(30, 24, 168, 62, 'rubble', SEW, ry=150, flat=.36, seed=2, bits=26, layers=1)
    with m.frame(30, 24, 45): m.hull([(x, s * 40, z) for s in (-1, 1) for x, a in ((0, SEW + 58), (206, 2)) for z in (SEW - 2, a)], 'rubble')
    for a in range(0, 360, 45):
        with m.frame(0, 0, a + 22.5): m.bevel(150, -9, SEW, 166, 9, -56, 'stone3', 3)
    # channels with water in the four tunnels: a strip of wet stone and pipes
    for x0, y0, x1, y1 in ((-590, 33, -160, 40), (160, 33, 540, 40), (33, 160, 40, 490), (-40, -440, -33, -160)): m.box(x0, y0, SEW + 58, x1, y1, SEW + 66, 'iron')
    for x, y, c in ((-300, 0, (1, .72, .42)), (-500, 0, (1, .72, .42)), (310, 0, (1, .72, .42)), (480, 0, (1, .72, .42)), (0, 330, (1, .72, .42)), (0, -330, (1, .72, .42))): m.lamp(x, y, SEW + 96, 105, c, 8)
    m.light(-110, -60, SEW + 70, 70, (.8, .85, 1))
    m.crate(-290, 66, SEW, 30, 8); m.barrel(310, -66, SEW); m.barrel(336, -70, SEW)
    # cellar of the hotel: wine
    for y in (-170, -100): m.shelf(-600, y, SEW, 60, 20, 84, -90, 'dday/base_wine')
    m.stairs(-640, -94, SEW, 0, '+x', 56, run=13, rise=12.571, tread='step', side='stone3'); m.railing(-586, -125, -462, -125, 0, 34, 'wood'); m.railing(-587, -125, -587, -66, 0, 34, 'wood'); m.lamp(-660, -90, SEW + 112, 130); m.barrel(-732, -186, SEW, 15, 44); m.barrel(-700, -190, SEW, 15, 44); m.crate(-650, 30, SEW, 36, 12); m.crate(-655, 28, SEW + 36, 26, 30)
    # of the bakery
    m.stairs(726, 266, SEW, 0, '+y', 52, run=13.2, rise=12.571, tread='stepstone', side='brick')
    for x in (698, 754): m.railing(x, 332, x, 446, 0, 34, 'wood')
    m.railing(698, 330, 754, 330, 0, 34, 'wood')
    m.lamp(600, 60, SEW + 112, 130); m.crate(560, 176, SEW, 36, 5); m.crate(562, 140, SEW, 30, 20); m.barrel(560, -40, SEW); m.shelf(672, 60, SEW, 90, 20, 80, -90, 'dday/base_wine2')


def candles(x, y, z):
    for a, b, h in ((0, 0, 10), (5, 3, 7), (-4, 4, 8)): m.rod((x + a, y + b, z), (x + a, y + b, z + h), 1.5, 'white', 5)
    m.light(x, y, z + 18, 60, (1, .62, .28))


def church():
    x0, x1, y0, y1, H = -176, 176, 368, 864, 300
    west = [('hole', 660, 118, 0, 132, dict(seed=5)), ('arch', 560, 44, 110, 130), ('arch', 780, 44, 110, 130)]; east = [('arch', 470, 44, 110, 130), ('arch', 570, 44, 110, 130), ('door', 700, 64, 0, 104, dict(leaf=70)), ('arch', 800, 44, 110, 130)]
    kw = dict(t=22, out='block', inn='stone3', base=(30, 'trim'))
    m.side((x0, y0), (x1, y0), 0, H, [('arch', 0, 96, 0, 150), ('arch', 0, 64, Z1 + 42, 96)], cap='brick', **kw)
    m.side((x1, y0), (x1, y1), 0, H, east, top=[(0, H), (150, H), (168, H - 34), (230, H - 44), (246, H - 96), (330, H - 108), (346, H - 66), (420, H - 50), (440, H), (496, H)], **kw)
    m.side((x0, y1), (x0, y0), 0, H, west, top=[(0, H), (90, H), (100, H - 60), (180, H - 90), (196, H - 150), (268, H - 138), (284, H - 70), (330, H - 40), (345, H), (496, H)], **kw)
    # front gable with its cross, and the round stairs of the door
    m.wall((x0, y0), (x1, y0), H, H + 170, 22, 'block', 'stone3', [m.arch(176, 40, H + 40, 60)], top=[(0, H), (176, H + 170), (352, H)]); m.box(-4, y0 + 6, H + 166, 4, y0 + 14, H + 216, 'trim'); m.box(-16, y0 + 6, H + 190, 16, y0 + 14, H + 198, 'trim')
    for k, r in enumerate((92, 78, 64)): m.prism([(p[0], p[1]) for p in [(-r, y0), (-r, y0 - r * .32), (-r * .6, y0 - r * .5), (r * .6, y0 - r * .5), (r, y0 - r * .32), (r, y0)]], 0, 6 + k * 6, 'trim', 'stepstone') if k < 1 else None
    # apse: three sides, windows of colour
    A = [(x1, y1), (96, 950), (-96, 950), (x0, y1)]
    for i, (a, b) in enumerate(zip(A, A[1:])):
        L = math.dist(a, b); m.wall(a, b, 0, H, 22, 'block', 'stone3', [m.arch(L / 2, 46, 96, 150)], base=(30, 'trim'))
    m.prism(A[:1] + A[1:3] + A[3:], H, H + 16, 'planks', detail=False); m.hull([(x * 1.08, y0_, H + 16) for x, y0_ in ((x1, y1), (x0, y1), (96, 962), (-96, 962))] + [(-60, y1, H + 130), (60, y1, H + 130)], lambda n: 'slate' if n[2] > .2 else 'block')
    # the arch of the choir
    m.wall((x1, y1 - 12), (x0, y1 - 12), 0, H + 100, 18, 'stone3', 'stone3', [m.arch(176, 220, 0, 250)], top=[(0, H), (176, H + 100), (352, H)], detail=True)
    # floor: the choir is two steps up, round the stairs of the crypt
    for a, b, h in ((830, 928, 10), (844, 928, 20)):
        for r in ((-150, a, -36, b), (36, a, 150, b), (-36, 904 if h < 20 else 916, 36, b)): m.box(r[0], r[1], 0, r[2], r[3], h, 'stone3', 'flag')
    m.bevel(-44, 912, 20, 44, 938, 58, 'trim', 3); m.box(-3, 926, 58, 3, 930, 96, 'wood'); m.box(-13, 926, 80, 13, 930, 85, 'wood'); candles(-32, 922, 58); candles(32, 922, 58)
    for s in (-36, 36): m.railing(s, 720, s, 900, 0, 34, 'iron', 36)
    # columns, two of them broken, and what they carried
    for i, y in enumerate((470, 566, 662, 758)):
        for s in (-1, 1):
            x = s * 104; low = {(1, -1): 84, (2, -1): 40, (2, 1): 120}.get((i, s)); h = low or H - 26; m.prism(ngon(x, y, 15, 8), 0, h, 'stone3'); m.bevel(x - 22, y - 22, 0, x + 22, y + 22, 18, 'trim', 5)
            if not low:
                m.hull([(x + a, y + b, h - 18) for a in (-13, 13) for b in (-13, 13)] + [(x + a, y + b, h) for a in (-24, 24) for b in (-24, 24)], 'trim'); m.box(min(x, s * 156), y - 8, h, max(x, s * 156), y + 8, H, 'stone3'); m.beam((x, y, H - 8), (x * .35, y, H + 72), 12, 14, 'wood')
    for y in (470, 758): m.beam((-104, y, H + 4), (104, y, H + 4), 14, 14, 'wood')
    # roof: whole over the gallery and the choir, open in the middle
    m.roof(x0, y0, x1, y1, H, 160, 'y', 12, 8, tex='slate', holes=[(0, 120, 400, -.2, 1.01), (1, 160, 330, .15, 1.01), (1, 330, 400, .5, 1.01)], ends=(0, 0), rafters=110)
    # benches, heaps
    for i, y in enumerate((516, 552, 588, 700, 736)):
        for s in (-1, 1):
            if (i, s) in ((1, -1), (3, -1), (2, 1)): continue
            with m.frame(s * 52, y, m.r.uniform(-5, 5)): m.box(-34, -6, 15, 34, 6, 18, 'wood'); m.box(-34, 6, 0, 34, 9, 36, 'wood'); m.box(-34, -6, 0, -31, 9, 24, 'wood'); m.box(31, -6, 0, 34, 9, 24, 'wood')
    m.mound(-112, 656, 104, 62, 'rubble', 0, seed=8, bits=22); m.mound(70, 610, 62, 34, 'rubble', 0, seed=9, bits=12); m.debris(0, 640, 130, 24, 0); m.beam((-70, 600, 6), (30, 690, 88), 13, 13, 'wood'); m.beam((90, 640, 4), (-6, 742, 34), 12, 12, 'wood')
    # gallery over the door: from the tower
    m.slab(-154, 390, 154, 484, Z1, 12, (), 'floor', 'planks', 'wood', 'x'); m.railing(-154, 482, 60, 482, Z1, 36, 'wood', 38)
    for x in (-60, 60): m.beam((x, 478, 0), (x, 478, Z1 - 12), 10, 10, 'wood')
    with m.frame(118, 430, 0, Z1): m.box(-30, -24, 0, 30, 10, 34, 'wood'); m.box(-30, -34, 0, 30, -24, 96, 'planks'); [m.rod((-26 + k * 7.4, -22, 36), (-26 + k * 7.4, -22, 70 + 18 * abs(math.sin(k))), 2.6, 'metal', 6) for k in range(8)]
    # light
    m.lamp(0, 430, Z1 - 12, 110, drop=16); m.light(0, 560, 200, 130, (.8, .88, 1)); m.light(0, 900, 150, 170, (1, .75, .45)); m.light(0, 440, 260, 90, (1, .85, .6))


def tower():
    x0, x1, y0, y1 = -352, -176, 344, 520; T = 336; H = 470; cx, cy = -264, 432
    door_n = ('door', 432, 64, Z1, 96, dict(leaf=None))
    m.house(x0, y0, x1, y1, 0, T, {'e': [('door', 440, 64, 0, 96, dict(leaf=None)), door_n], 'w': [('win', 432, 28, 90, 50, dict(shutters=False, panes=False))], 's': [('win', cx, 28, 90, 54, dict(shutters=False, panes=False)), ('win', cx, 28, 226, 54, dict(shutters=False, panes=False))], 'n': [('door', cx, 64, 0, 100, dict(leaf=80)), ('win', cx, 28, 250, 50, dict(shutters=False, panes=False))]}, t=16, out='block', inn='stone3', base=(34, 'trim'))
    m.house(x0, y0, x1, y1, T, H, {k: [('arch', c, 64, T + 34, 84)] for k, c in (('e', cy), ('w', cy), ('s', cx), ('n', cx))}, t=16, out='block', inn='stone3', detail=True, tops={'n': [(0, H), (40, H), (48, H - 36), (120, H - 44), (128, H), (176, H)]})
    for z in (T - 6, H - 8): [m.box(*r, 'trim') for r in ((x0 - 6, y0 - 6, z, x1 + 6, y0, z + 10), (x0 - 6, y1, z, x1 + 6, y1 + 6, z + 10), (x0 - 6, y0, z, x0, y1, z + 10), (x1, y0, z, x1 + 6, y1, z + 10))]
    k = m.spiral(cx, cy, 144, 0, T, 48, 12, 12, start=3)
    q = 72; H4 = [(cx - q, cy - q, cx + q, cy - q + 48), (cx + q - 48, cy - q, cx + q, cy + q), (cx - q, cy + q - 48, cx + q, cy + q), (cx - q, cy - q, cx - q + 48, cy + q)]
    m.slab(cx - q, cy - q, cx + q, cy + q, T, 12, [H4[(k - 1) % 4], H4[(k - 2) % 4]], 'floor', 'planks', 'wood')          # open over the last two flights
    for a in (-1, 1): m.beam((x0 + 8, cy + a * 20, H - 6), (x1 - 8, cy + a * 20, H - 6), 10, 12, 'wood')
    m.hull([(cx + a, cy + b, H - 62) for a, b in ngon(0, 0, 26, 8)] + [(cx + a, cy + b, H - 48) for a, b in ngon(0, 0, 19, 8)] + [(cx + a, cy + b, H - 16) for a, b in ngon(0, 0, 11, 8)], 'iron'); m.hull([(cx + a * 98, cy + b * 98, H) for a in (-1, 1) for b in (-1, 1)] + [(cx, cy, H + 150)], lambda n: 'slate' if n[2] > .1 else 'planks'); m.beam((cx, cy, H + 140), (cx, cy, H + 186), 4, 4, 'iron'); m.beam((cx - 12, cy, H + 170), (cx + 12, cy, H + 170), 4, 4, 'iron')
    m.light(cx, cy, 90, 90, (1, .8, .55)); m.light(cx, cy, 240, 90, (1, .8, .55)); m.light(cx + 20, cy, H - 30, 90, (1, .85, .6))


def hotel():
    x0, x1, y0, y1 = -768, -368, -224, 256; o = dict(out='stone2', inn='paper', base=(26, 'trim'))
    W = lambda c, z=36, h=66, **k: ('win', c, 46, z, h, k)
    m.house(x0, y0, x1, y1, 0, Z1 - 12, {'e': [W(-150), W(-90), ('door', 16, 64, 0, 100, dict(leaf=85)), W(120), W(190)], 'w': [('door', 16, 64, 0, 100, dict(leaf=95)), W(-140), W(190)], 'n': [('door', -590, 64, 0, 100, dict(leaf=100)), W(-470)], 's': [('hole', -440, 104, 0, 112, dict(seed=21)), W(-660)]}, **o)
    m.house(x0, y0, x1, y1, Z1 - 12, Z2, {'e': [W(-150, Z1 + 36), W(-80, Z1 + 36), ('door', 16, 64, Z1, 96, dict(leaf=100)), W(120, Z1 + 36), W(190, Z1 + 36)], 'w': [W(-140, Z1 + 36), W(16, Z1 + 36), W(190, Z1 + 36)], 'n': [W(-640, Z1 + 36), W(-470, Z1 + 36)], 's': [('hole', -520, 120, Z1, 116, dict(seed=33)), W(-680, Z1 + 36)]}, **o)
    # upper floor: the well of the stairs, and a corner that fell down
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, Z1, 12, [(-700, 28, -580, 84), (-470, -208, -384, -110)], 'floor', 'ceiling', 'wood', 'x')
    m.boards(-470, -110, -384, -108, Z1, '-y', 44, seed=6); m.beam((-460, -112, Z1 - 16), (-452, -190, 4), 8, 10, 'wood'); m.mound(-424, -170, 78, 50, 'rubble', 0, seed=5, bits=16)
    m.slab(x0 + 16, y0 + 16, x1 - 16, y1 - 16, Z2, 12, [(-600, 60, -470, 180)], 'planks', 'ceil2', 'wood', 'y')
    m.stairs(-522, 56, 0, Z1, '-x', 54, run=15, rise=12, rail='r'); m.railing(-580, 25, -698, 25, Z1, 34); m.railing(-580, 87, -698, 87, Z1, 34); m.railing(-578, 25, -578, 87, Z1, 34)
    # rooms below: dining room to the north, kitchen to the south
    m.part((-384, 98), (-752, 98), 0, Z1 - 12, [('door', -430, 64, 0, 98), ('hole', -600, 90, 0, 104, dict(seed=3))], tex='paper'); m.part((-752, -62), (-384, -62), 0, Z1 - 12, [('door', -700, 64, 0, 98, dict(leaf=80)), ('door', -424, 64, 0, 98)], tex='paper')
    # above: two rooms and a corridor
    m.part((-384, 98), (-752, 98), Z1, Z2 - 12, [('door', -500, 64, Z1, 96, dict(leaf=80)), ('door', -690, 64, Z1, 96)], tex='paper2'); m.part((-752, -62), (-384, -62), Z1, Z2 - 12, [('door', -680, 64, Z1, 96, dict(leaf=70)), ('hole', -510, 96, Z1, 104, dict(seed=13))], tex='paper2')
    m.roof(x0, y0, x1, y1, Z2, 130, 'y', 14, 7, holes=[(1, 210, 370, .1, .95), (0, 60, 150, .4, 1.01)], gable='stone2', rafters=0, gops=(None, [m.op(200, 40, Z2 + 34, 50)]))
    m.chimney(-700, 150, Z2 + 10, Z2 + 170); m.chimney(-470, -180, Z2 + 10, Z2 + 150)
    # balcony over the door
    m.box(-368, -50, Z1 - 10, -316, 82, Z1, 'trim', 'stepstone'); [m.hull([(-368, y + a, z) for a in (-5, 5) for z in (Z1 - 44, Z1 - 10)] + [(-324, y + a, Z1 - 10) for a in (-5, 5)], 'trim') for y in (-40, 16, 72)]; m.railing(-318, -48, -318, 80, Z1, 36, 'iron', 26); m.railing(-368, -48, -318, -48, Z1, 36, 'iron', 26); m.railing(-368, 80, -318, 80, Z1, 36, 'iron', 26)
    m.picture((-368, -224, 90), 60, 112, 88, 26, 'carentan/sign_dupasquet', 3)
    # furniture
    with m.frame(-446, 76, 0): m.box(-50, -8, 0, 40, 10, 42, 'planks', 'wood')
    m.shelf(-752, 150, 0, 70, 16, 90, 90, 'books'); m.table(-520, 150, 0, 70, 40, tip=True, angle=20); m.table(-450, 180, 0, 60, 40); m.chair(-450, 212, 0, 0); m.chair(-486, 170, 0, 80, True); m.table(-690, 160, 0, 60, 38)
    m.table(-560, -176, 0, 90, 36, 34); m.shelf(-752, -160, 0, 60, 16, 84, 90, 'dday/base_wine'); m.crate(-520, -196, 0, 28, 10)
    m.bed(-728, 196, Z1, 90); m.shelf(-420, 240, Z1, 60, 16, 84, 0); m.table(-560, 214, Z1, 50, 30); m.bed(-730, -170, Z1, 90); m.shelf(-650, -208, Z1, 56, 16, 84, 180); m.debris(-440, -90, 40, 8, Z1)
    for x, y, z, l in ((-470, 16, Z1 - 12, 140), (-560, 180, Z1 - 12, 130), (-620, -140, Z1 - 12, 120), (-660, 60, Z2 - 12, 120), (-450, 10, Z2 - 12, 110), (-560, 200, Z2 - 12, 90), (-650, -140, Z2 - 12, 110)): m.lamp(x, y, z, l)
    m.lantern((-368, -224, 90), 190, 92, 150)


def east():
    x0, x1, A, B, D, E = 368, 688, 320, 64, -48, -304; W = lambda c, z=36, h=66, **k: ('win', c, 46, z, h, k); o = dict(t=16, inn='paper', base=(26, 'trim'))
    # bakery (north), passage, shop (south). Below:
    m.house(x0, B, x1, A, 0, Z1 - 12, {'w': [('open', 252, 92, 26, 76), ('door', 160, 64, 0, 100, dict(leaf=100)), W(98)], 'e': [('door', 110, 64, 0, 98, dict(leaf=None)), W(270)], 'n': [('hole', 470, 90, 0, 106, dict(seed=41))], 's': [('door', 520, 64, 0, 98)]}, out='warm', **o)
    m.house(x0, E, x1, D, 0, Z1 - 12, {'w': [('open', -236, 96, 26, 76), ('door', -140, 64, 0, 100, dict(leaf=70))], 'e': [('door', -240, 64, 0, 98), W(-120)], 's': [('door', 600, 64, 0, 98, dict(leaf=90)), W(450)], 'n': [('hole', 590, 84, 0, 104, dict(seed=45))]}, out='red', **o)
    for y, s in ((252, 'warm'), (-236, 'red')):                                   # shop windows: frame, awning
        for a in (-50, 46): m.box(362, y + a, 0, 372, y + a + 4, 104, 'planks')
        m.box(360, y - 50, 102, 374, y + 50, 116, 'planks'); m.box(362, y - 48, 20, 384, y + 48, 26, 'wood'); m.box(369, y - 2, 26, 373, y + 2, 102, 'wood'); m.hull([(368, y + a, z) for a in (-52, 52) for z in (132, 134)] + [(320, y + a, z) for a in (-52, 52) for z in (106, 108)], 'awn')
    m.picture((x0, 320, -90), 68, 135, 92, 28, 'dday2/sign', 3); m.picture((x0, -48, -90), 188, 135, 92, 28, 'dday2/sign1', 3)
    # the passage: arches at both ends
    for x in (x0, x1 - 16): m.wall((x, B), (x, D), 0, Z1 - 12, 16, 'stone', 'stone', [m.arch(56, 92, 0, 122)])
    # above: one floor from end to end
    m.house(x0, E, x1, A, Z1 - 12, Z2, {'w': [W(-250, Z1 + 36), W(-190, Z1 + 36), W(-120, Z1 + 36), W(8, Z1 + 36), W(110, Z1 + 36), W(190, Z1 + 36), W(262, Z1 + 36)], 'e': [('door', -100, 64, Z1, 96, dict(leaf=90)), W(120, Z1 + 36), W(250, Z1 + 36), ('hole', 8, 90, Z1 + 20, 90, dict(seed=52))], 'n': [W(520, Z1 + 36)], 's': [('hole', 480, 120, Z1, 116, dict(seed=55))]}, tops={'s': jag(320, Z1 + 50, Z2 - 20, 30, 7, (Z2 - 90, Z2)), 'w': None}, out='warm', **o)
    m.slab(x0 + 16, E + 16, x1 - 16, A - 16, Z1, 12, [(616, 176, 672, 262), (400, -288, 500, -230)], 'floor', 'ceiling', 'wood', 'y'); m.boards(400, -230, 500, -228, Z1, '-y', 40, seed=14); m.beam((440, -226, Z1 - 14), (452, -284, 20), 8, 10, 'wood')
    m.part((672, B), (384, B), Z1, Z2 - 12, [('door', 470, 64, Z1, 96, dict(leaf=80)), ('hole', 610, 70, Z1, 96, dict(seed=61))], tex='paper2'); m.part((384, D), (672, D), Z1, Z2 - 12, [('hole', 540, 110, Z1, 118, dict(seed=62)), ('door', 420, 64, Z1, 96)], tex='paper2')
    # stairs of the bakery up, and under them down to the cellar
    m.stairs(644, 142, 0, Z1, '+y', 54, run=12, rise=14.4, rail='l', solid=False); m.railing(613, 178, 613, 260, Z1, 34); m.railing(613, 176, 670, 176, Z1, 34)
    m.slab(x0 + 16, B - 0, x1 - 16, A - 16, Z2, 12, [(430, 200, 520, 270)], 'planks', 'ceil2', 'wood', 'y'); m.slab(x0 + 16, D, 560, B, Z2, 12, (), 'planks', 'ceil2', 'wood', 'y'); m.boards(560, D, 562, B, Z2, '+x', 50, seed=15)
    m.roof(x0, D, x1, A, Z2, 126, 'y', 14, 7, holes=[(1, 40, 180, .2, 1.01), (0, 0, 70, .3, 1.01)], gable='warm', rafters=0, gops=(None, [m.op(160, 40, Z2 + 36, 48)]))
    for y in (-96, -150, -204, -258): m.beam((x0 + 6, y, Z2 - 2), (x0 + 160, y, Z2 + 118), 6, 8, 'wood') if y != -150 else m.beam((x0 + 6, y, Z2 - 2), (x0 + 90, y, Z2 + 64), 6, 8, 'wood')   # what is left over the shop
    m.beam((x0 + 160, -52, Z2 + 122), (x0 + 160, -210, Z2 + 122), 7, 9, 'wood'); m.beam((520, -90, Z2 - 60), (610, -200, Z1 + 4), 9, 9, 'wood'); m.mound(610, -180, 60, 30, 'rubble', Z1, seed=17, bits=12)
    m.chimney(650, 250, Z2 + 10, Z2 + 160)
    # the outside stairs of the yard, up to the shop's floor
    m.stairs(716, -290, 0, Z1, '+y', 50, run=14, rise=12, rail='r', solid=False); m.box(689, -124, Z1 - 10, 742, -60, Z1, 'wood', 'floor'); m.railing(740, -122, 740, -62, Z1); m.railing(690, -61, 740, -61, Z1); [m.box(a, b, 0, a + 7, b + 7, Z1 - 10, 'wood') for a, b in ((734, -122), (734, -68))]
    # furniture: counters, ovens
    m.box(440, 206, 0, 460, 292, 40, 'planks', 'wood'); m.box(384, 206, 0, 398, 292, 24, 'planks', 'wood'); m.box(520, 270, 0, 600, 304, 90, 'red', 'trim'); m.box(536, 268, 34, 584, 271, 62, 'black'); m.light(560, 256, 44, 60, (1, .5, .2))
    m.table(480, 100, 0, 70, 40, angle=8); m.chair(470, 130, 0, 180)
    m.box(440, -290, 0, 460, -190, 40, 'planks', 'wood'); m.shelf(672, -180, 0, 80, 16, 90, -90, 'dday/base_wine'); m.crate(520, -80, 0, 36, 12); m.crate(556, -78, 0, 30, 40, 'crate2'); m.barrel(400, -76); m.mound(456, -262, 60, 40, 'rubble', 0, seed=19, bits=12); m.crate(640, -76, 0, 34, 0)
    m.bed(410, 260, Z1, 0); m.table(560, 280, Z1, 60, 30); m.shelf(384, 160, Z1, 60, 16, 84, 90); m.chair(500, 210, Z1, 120, True); m.table(600, 0, Z1, 60, 36, tip=True, angle=95); m.shelf(384, -160, Z1, 60, 16, 84, 90); m.debris(560, -120, 90, 16, Z1)
    for x, y, z, l in ((520, 190, Z1 - 12, 140), (520, 8, Z1 - 12, 110), (540, -170, Z1 - 12, 130), (500, 180, Z2 - 12, 120), (470, 8, Z2 - 12, 100)): m.lamp(x, y, z, l)
    m.lantern((x0, 320, -90), 200, 100, 150)


def ruins():
    kw = dict(t=16, base=(20, 'trim')); W = lambda c, z=36, h=62, **k: ('win', c, 44, z, h, dict(shutters=False, **k))
    # west: walls to the waist and to the head; a corner still stands
    m.side((-352, -336), (-352, -720), 0, 260, [('door', -430, 64, 0, 98), W(-560), W(-640), W(-640, Z1 + 30)], top=[(0, 60), (30, 96), (40, 150), (140, 160), (150, 84), (200, 78), (206, 170), (250, 180), (258, 230), (384, 250)], out='stone3', inn='plaster', **kw)
    m.side((-352, -720), (-128, -720), 0, 260, [W(-290), ('door', -190, 64, 0, 98, dict(leaf=100)), W(-290, Z1 + 30)], top=[(0, 250), (90, 236), (98, 200), (150, 190), (156, 120), (224, 112)], out='stone3', inn='plaster', **kw)
    m.side((-128, -336), (-352, -336), 0, 130, [W(-240), ('hole', -300, 60, 0, 80, dict(seed=71))], top=jag(224, 44, 112, 30, 71, (70, 60)), out='stone3', inn='plaster', **kw)
    m.slab(-336, -704, -200, -590, Z1, 12, (), 'floor', 'planks', 'wood', 'y'); m.boards(-336, -590, -200, -588, Z1, '+y', 56, seed=22); m.boards(-200, -704, -198, -590, Z1, '+x', 50, seed=23); m.beam((-206, -596, 0), (-206, -596, Z1 - 12), 10, 10, 'wood')
    m.mound(-196, -520, 134, Z1 + 0, 'rubble', 0, ry=120, flat=.2, seed=24, bits=34); m.beam((-190, -560, Z1 - 16), (-240, -620, Z1 + 4), 40, 5, 'floor'); m.crate(-316, -684, Z1, 34, 8); m.crate(-282, -690, Z1, 28, 40); m.shelf(-330, -640, 0, 60, 16, 84, 90)
    # middle: nothing left but the cellar, and the heap on its north side
    m.side((-128, -720), (128, -720), 0, 120, [('door', 0, 70, 0, 90)], top=jag(256, 24, 84, 34, 81, (110, 70)), out='brickb', inn='plaster', **kw)
    m.side((-128, -640), (-128, -336), 0, 120, [('open', -440, 70, 0, 200)], top=jag(304, 20, 92, 30, 82, (60, 60)), out='plaster', inn='plaster', t=12); m.side((128, -336), (128, -640), 0, 150, [('open', -400, 76, 0, 200), ('open', -590, 60, 0, 200)], top=jag(304, 40, 130, 30, 83, (70, 120)), out='plaster', inn='plaster', t=12)
    m.side((128, -336), (-128, -336), 0, 90, [('open', 60, 80, 0, 200)], top=jag(256, 14, 70, 34, 84), out='brickb', inn='plaster', **kw)
    m.stairs(68, -452 - 172, SEW, 0, '+y', 54, run=12.4, rise=12.571, tread='stepstone', side='stone3'); m.mound(-52, -560, 78, 74, 'rubble', SEW, seed=31, bits=18); m.barrel(-76, -470, SEW); m.light(-30, -520, SEW + 80, 90, (.85, .9, 1))
    for a, b, c, d in ((-100, -624, -100, -436), (-100, -624, 100, -624), (-100, -436, 36, -436)): m.beam((a, b, 26), (c, d, 26), 4, 4, 'wood'); [m.beam((a + (c - a) * k / 3, b + (d - b) * k / 3, 0), (a + (c - a) * k / 3, b + (d - b) * k / 3, 30), 5, 5, 'wood') for k in range(4)]
    m.beam((-60, -640, 2), (-40, -420, 2), 30, 5, 'floor'); m.sandbags(-90, -362, 0, -362, 0, 40)
    # east: three walls and most of its upper floor
    m.side((128, -720), (352, -720), 0, Z2 - 20, [W(190), ('door', 290, 64, 0, 98), W(190, Z1 + 32), W(290, Z1 + 32)], top=[(0, 150), (24, 160), (30, 222), (100, 236), (108, 262), (224, 268)], out='brickb', inn='paper', **kw)
    m.side((352, -720), (352, -336), 0, Z2 - 20, [('door', -630, 64, 0, 98, dict(leaf=70)), W(-440), W(-640, Z1 + 32), W(-540, Z1 + 32), ('hole', -530, 80, 0, 100, dict(seed=92))], top=[(0, 268), (150, 262), (160, 230), (230, 220), (238, 160), (300, 150), (308, 96), (384, 80)], out='brickb', inn='paper', **kw)
    m.side((352, -336), (128, -336), 0, 150, [W(270), ('door', 180, 64, 0, 98)], top=jag(224, 70, 140, 30, 93, (80, 90)), out='brickb', inn='paper', **kw)
    m.slab(140, -704, 336, -500, Z1, 12, [(280, -640, 336, -500)], 'floor', 'ceiling', 'wood', 'x'); m.boards(140, -500, 280, -498, Z1, '+y', 60, seed=25); m.stairs(308, -462, 0, Z1, '-y', 50, run=14, rise=12, rail='l', solid=False); m.railing(279, -640, 279, -506, Z1); m.beam((150, -508, 0), (150, -508, Z1 - 12), 10, 10, 'wood')
    m.table(180, -660, Z1, 50, 34); m.bed(160, -590, Z1, 0); m.shelf(236, -704, 0, 60, 16, 84, 180); m.table(210, -560, 0, 64, 40, tip=True, angle=30); m.debris(220, -420, 80, 18); m.debris(-250, -400, 80, 16); m.lamp(210, -600, Z1 - 12, 120)
    m.beam((236, -400, 2), (160, -490, 96), 10, 10, 'wood')


def yards():
    # north-west: the graves
    for i, (x, y) in enumerate(((-300, 640), (-360, 650), (-420, 636), (-300, 760), (-366, 752), (-430, 764), (-500, 660), (-500, 756), (-300, 870), (-370, 880), (-440, 868))):
        with m.frame(x, y, m.r.uniform(-8, 8)):
            m.bevel(-14, -30, 0, 14, 30, 5, 'tomb', 2)
            if i % 3: m.hull([(a, b, z) for a in (-13, 13) for b in (26, 33) for z in (0, 30)] + [(a, b, 40) for a in (-7, 7) for b in (26, 33)], 'tomb')
            else: m.box(-3, 27, 0, 3, 32, 52, 'tomb'); m.box(-14, 27, 32, 14, 32, 38, 'tomb')
    m.tree(-240, 720, 0, 230, 13, 1); m.grown(-560, 860, 1); m.hedge(-740, 560, -590, 560, 0, 70, 40, seed=1); m.hedge(-500, 560, -350, 560, 0, 64, 40, seed=2)
    m.wall((-768, 1000), (-768, 600), 0, 100, 14, 'field', 'field', [m.op(200, 90, 0, 200)], top=jag(400, 70, 100, 40, 5, (100, 90)), detail=True, cap='trim')
    # a bier house in the corner: a shed with two doors
    m.house(-740, 780, -600, 900, 0, 110, {'e': [('door', 840, 64, 0, 92, dict(leaf=100))], 's': [('hole', -680, 70, 0, 90, dict(seed=7))]}, t=12, out='field', inn='field'); m.roof(-740, 780, -600, 900, 110, 60, 'x', 10, 6, holes=[(0, 60, 120, .2, .9)], tex='roof2', gable='field', gt=10, rafters=40); m.crate(-716, 876, 0, 34, 10); m.barrel(-720, 806)
    # north-east: a turned house (the priest's), its garden and the lane to the yard
    with m.frame(470, 640, -28):
        W = lambda c, z=36, h=60, **k: ('win', c, 44, z, h, k)
        m.house(-150, -100, 150, 100, 0, 136, {'s': [W(-118), ('door', -52, 64, 0, 98, dict(leaf=90)), W(84)], 'n': [('hole', 40, 100, 0, 108, dict(seed=88)), W(-90)], 'w': [('door', 30, 64, 0, 98, dict(leaf=60))], 'e': [W(0)]}, t=14, out='silo', inn='paper2', base=(22, 'trim')); m.slab(-136, -86, 136, 86, 136, 10, [(60, 0, 136, 86)], 'planks', 'ceil2', 'wood', 'y'); m.roof(-150, -100, 150, 100, 136, 110, 'x', 14, 7, holes=[(1, 190, 290, .05, 1.01), (0, 220, 280, .5, 1.01)], gable='silo', gt=12, rafters=0)
        m.part((10, 86), (10, -86), 0, 126, [('door', -30, 64, 0, 96)], tex='paper2'); m.table(-70, 20, 0, 70, 40); m.chair(-70, 50, 0, 0); m.shelf(-60, 86, 0, 60, 16, 84, 0); m.bed(110, -50, 0, 0); m.lamp(-70, 0, 126, 130); m.lamp(70, -40, 126, 100); m.mound(100, 60, 66, 30, 'rubble', 0, seed=50, bits=12); m.chimney(-110, 30, 150, 290)
        m.lantern((-150, -100, 0), 112, 96, 130)
    m.hedge(250, 880, 420, 880, 0, 74, 44, seed=4); m.hedge(560, 880, 760, 850, 0, 74, 44, seed=5); m.grown(330, 800, 3); m.tree(860, 700, 0, 220, 12, 6)
    # a well
    m.prism(ngon(780, 640, 34, 8), 0, 34, 'field', 'trim'); m.prism(ngon(780, 640, 24, 8), 33, 35, 'black'); [m.beam((780 + a * 30, 640, 30), (780 + a * 30, 640, 104), 7, 7, 'wood') for a in (-1, 1)]; m.beam((742, 640, 96), (818, 640, 96), 6, 6, 'wood'); m.hull([(780 + a * 44, 640 + b * 30, 104) for a in (-1, 1) for b in (-1, 1)] + [(780 + a * 44, 640, 130) for a in (-1, 1)], 'roof2')
    # east yard: shed, wash, hedges, cart
    m.house(850, -40, 1000, 160, 0, 112, {'w': [('open', 60, 110, 0, 96)], 's': [('door', 920, 64, 0, 92, dict(leaf=80))]}, t=12, out='planks', inn='planks', detail=True); m.roof(850, -40, 1000, 160, 112, 56, 'y', 10, 6, tex='roof2', gable='planks', gt=8, holes=[(1, 60, 110, .2, .8)], rafters=44); m.crate(970, 130, 0, 40, 4); m.crate(972, 90, 0, 34, 14); m.crate(970, 128, 40, 30, 20); m.barrel(880, -20); m.lamp(925, 60, 112, 110)
    m.hedge(810, 250, 810, 400, 0, 70, 42, seed=7); m.hedge(850, -220, 1000, -220, 0, 72, 42, seed=8); m.fence(760, 30, 760, 190, 0, 60, seed=2); m.sandbags(790, -120, 790, -20, 0, 42)
    with m.frame(830, -320, 24): m.box(-46, -24, 28, 46, 24, 32, 'planks'); [m.box(-46, s * 24 - 2, 32, 46, s * 24 + 2, 48, 'planks') for s in (-1, 1)]; [m.rod((-6, s * 28 - 2, 26), (-6, s * 28 + 2, 26), 26, 'wood', 10) for s in (-1, 1)]; m.beam((46, -14, 30), (100, -14, 6), 5, 5, 'wood'); m.beam((46, 14, 30), (100, 14, 6), 5, 5, 'wood')
    # west yard: garage and wood pile
    m.house(-1000, -120, -880, 100, 0, 116, {'e': [('open', -10, 116, 0, 100)], 'n': [('door', -930, 64, 0, 92)]}, t=12, out='brickb', inn='plaster', detail=True); m.box(-1006, -126, 116, -874, 106, 126, 'planks', 'slate'); m.crate(-970, -90, 0, 40, 10); m.barrel(-976, 60); m.barrel(-950, 74); m.table(-976, 0, 0, 80, 34, 36, 90); m.lamp(-930, -10, 116, 110)
    m.sandbags(-868, 220, -790, 262, 0, 42); m.hedge(-1000, 300, -880, 300, 0, 72, 42, seed=9); [m.rod((-812, -250 + k * 15 - j * 15, 8 + 14 * (k // 5)), (-776, -250 + k * 15 - j * 15, 8 + 14 * (k // 5)), 7.5, 'bark', 7) for k, j in ((0, 0), (1, 0), (2, 0), (3, 0), (4, 0), (5, 4.5), (6, 4.5), (7, 4.5))]; m.tree(-930, 480, 0, 240, 13, 8); m.crate(-810, 440, 0, 40, 20); m.crate(-850, 452, 0, 34, 50, 'crate2')
    # south-west: a turned house without its roof; south-east: a barn with a loft
    with m.frame(-640, -560, 38):
        W = lambda c, z=36, h=60, **k: ('win', c, 44, z, h, k)
        m.house(-120, -100, 120, 100, 0, 200, {'s': [W(-60), ('door', 40, 64, 0, 98, dict(leaf=90)), W(-40, 150, 40)], 'n': [('door', -30, 64, 0, 98)], 'e': [('hole', 0, 104, 0, 110, dict(seed=77))], 'w': [W(0)]}, tops={'e': jag(200, 110, 190, 32, 3, (160, 150)), 'n': jag(240, 100, 190, 32, 4, (150, 200)), 's': [(0, 200), (150, 200), (160, 160), (240, 160)], 'w': [(0, 200), (200, 200)]}, t=14, out='stone', inn='plaster', base=(22, 'trim'))
        m.slab(-106, -86, -20, 86, 132, 10, (), 'floor', 'planks', 'wood', 'x'); m.boards(-20, -86, -18, 86, 132, '+x', 46, seed=31); m.mound(30, 30, 74, 40, 'rubble', 0, seed=33, bits=16); m.table(-70, 50, 0, 60, 36); m.lamp(-64, 0, 122, 110); m.crate(-86, -66, 0, 34, 0); [m.beam((-112, y, 198), (-10, y, 262), 6, 8, 'wood') for y in (-60, 0, 60)]
    m.house(560, -740, 800, -480, 0, 210, {'w': [('open', -600, 110, 0, 118)], 'e': [('door', -560, 64, 0, 100, dict(leaf=100)), ('open', -610, 50, 146, 56)], 'n': [('door', 620, 64, 0, 98, dict(leaf=80)), ('open', 740, 56, 150, 54)], 's': [('win', 700, 40, 40, 50), ('open', 640, 54, 150, 54)]}, t=14, out='timber', inn='planks', base=(34, 'field')); m.slab(574, -726, 786, -494, 124, 10, [(640, -640, 740, -540), (638, -726, 760, -672)], 'floor2', 'planks', 'wood', 'x'); m.roof(560, -740, 800, -480, 210, 130, 'y', 16, 7, holes=[(0, 150, 230, .2, .9)], tex='roof2', gable='planks', rafters=80, gops=(None, [m.op(120, 48, 236, 50)]))
    barn_stairs()
    for x, y, z, s in ((600, -700, 124, 40), (610, -520, 124, 36), (750, -512, 0, 40), (600, -690, 0, 44)): bale(x, y, z, s)
    m.lamp(680, -610, 124, 130); m.light(680, -620, 220, 110, (1, .85, .6))
    # streets: lamps, barricade, wrecks of carts, heaps
    for x, y, lit in ((-352, -300, 1), (352, 330, 1), (400, -430, 1), (-440, -800, 1), (470, -880, 1), (-860, -640, 0), (900, 520, 1), (-720, 480, 1)): m.post(x, y, 150, 220, lit=bool(lit))
    m.sandbags(-300, -160, -210, -190, 0, 42, seed=3); m.sandbags(150, -150, 232, -178, 0, 42, seed=4); m.crate(-220, 250, 0, 40, 14); m.crate(-262, 262, 0, 34, 40, 'crate2'); m.crate(-224, 246, 40, 28, 30); m.barrel(-180, 262); m.barrel(230, -230); m.barrel(258, -238); m.barrel(244, -214, lying=30)
    m.mound(-600, -300, 96, 46, 'rubble', 0, seed=41, bits=20); m.mound(-290, -860, 84, 50, 'rubble', 0, seed=42, bits=18); m.mound(420, -640, 60, 36, 'rubble', 0, seed=43, bits=14); m.mound(60, -880, 66, 38, 'rubble', 0, seed=44, bits=14); m.debris(-200, 0, 170, 30); m.debris(180, -120, 160, 26); m.debris(430, -440, 100, 16); m.debris(-480, -420, 120, 18); m.debris(200, -860, 180, 20); m.debris(-700, -860, 150, 14)
    m.sandbags(520, -330, 520, -440, 0, 42, seed=7); m.crate(620, -400, 0, 44, 10); m.crate(662, -380, 0, 36, 30, 'crate2'); m.hedgehog(-800, -480, 0, 40, 10); m.hedgehog(-860, -420, 0, 40, 50); m.hedgehog(880, -560, 0, 40, 20); m.crater(-820, -820, 80, 30, 'crater', seed=8); m.crater(300, -900, 74, 28, 'crater', seed=9)
    # the monument of the square, broken
    m.prism(ngon(-150, -60, 62, 8), 0, 12, 'trim', 'stepstone'); m.prism(ngon(-150, -60, 46, 8), 12, 24, 'trim', 'stepstone'); m.bevel(-172, -82, 24, -128, -38, 76, 'block', 6); m.bevel(-164, -74, 76, -136, -46, 118, 'trim', 4); m.beam((-110, -30, 8), (-60, 20, 14), 22, 22, 'trim')
    # wires with their poles
    for x, y in ((-344, 330), (330, -322)): pass


def barn_stairs(): m.stairs(772, -699, 0, 124, '-x', 50, run=13.4, rise=12.4, solid=False); m.railing(640, -671, 758, -671, 124, 34); m.railing(742, -640, 742, -540, 124, 34)


def bale(x, y, z, s):
    with m.frame(x, y, m.r.uniform(-15, 15)): m.bevel(-s * .75, -s * .5, z, s * .75, s * .5, z + s * .9, 'straw', 4)


def edges():
    """The houses that close the village. The visible side is to the right of a -> b."""
    X = 1000; R1 = ((40, 62), (160, 58)); R2 = ((40, 62), (158, 58), (270, 54)); k = 0
    def row(points, specs):
        """points along one side: a front between each two, set back or forward by what the first one says"""
        nonlocal k
        ax = 0 if abs(points[0][0] - points[-1][0]) > abs(points[0][1] - points[-1][1]) else 1
        for (a, b), sp in zip(zip(points, points[1:]), specs):
            k += 1; b = (b[0], a[1]) if ax == 0 else (a[0], b[1]); m.facade(a, b, seed=k, **sp)
    S = lambda h=230, roof=80, tex='stone', tile='roof', rows=R1, cols=2, **q: dict(h=h, roof=roof, tex=tex, tile=tile, rows=rows, cols=cols, **q)
    # south (seen from the north): from east to west
    row([(X, -X), (720, -X), (470, -1010), (200, -X), (-60, -1006), (-330, -X), (-600, -1012), (-820, -X), (-X, -X)], [S(tex='cream', door=1), S(250, tex='brickb', tile='slate', door=0), S(330, tex='stone2', rows=R2, cols=2, door=1, tile='slate'), S(230, tex='timber', timber=(120,), door=1), S(250, tex='stone', shop=True), S(330, tex='plasterx', rows=R2, door=0, tile='roof2'), S(230, tex='warm', cols=2, door=1), S(250, tex='red', cols=2)])
    # north
    row([(-X, X), (-760, X), (-500, 1008), (-240, X), (0, 1010), (260, X), (520, 1012), (760, X), (X, X)], [S(tex='red', cols=2), S(250, tex='stone3', door=1), S(230, tex='warm'), S(320, tex='stone2', rows=R2, tile='slate'), S(320, tex='brickb', rows=R2, tile='slate'), S(230, tex='timber', timber=(120,), door=1), S(250, tex='cream'), S(330, tex='stone', rows=R2, cols=2, tile='roof2')])
    # east (seen from the west)
    row([(X, X), (X, 740), (1010, 480), (X, 230), (1008, 0)], [S(250, tex='brickb', door=1), S(230, tex='stone2', door=0), S(250, tex='plasterx', tile='slate'), S(230, tex='warm', cols=2)]); row([(1008, 0), (X, -240), (1010, -480), (X, -730), (X, -X)], [S(250, tex='red', tile='slate'), S(330, tex='cream', rows=R2, door=1), S(230, tex='timber', timber=(120,), door=1), S(250, tex='stone3', cols=2, door=0)])
    # west
    row([(-X, -X), (-X, -740), (-1010, -480), (-X, -230), (-1008, 0)], [S(250, tex='stone2', door=1, tile='slate'), S(330, tex='brickb', rows=R2, door=0), S(230, tex='cream', door=1), S(230, tex='stone', cols=2)]); row([(-1008, 0), (-X, 240), (-1010, 480), (-X, 740), (-X, X)], [S(250, tex='warm', cols=2, tile='slate'), S(230, tex='timber', timber=(120,), door=1), S(250, tex='plasterx', door=0), S(330, tex='stone3', rows=R2, cols=2, tile='slate')])
    m.sky(-1072, -1072, 1072, 1072, -270, 760); m.box(-1088, -1088, -286, 1088, 1088, -250, 'black', detail=False)


def spots():
    for x, y, a, z in ((-560, 660, 0, 0), (-690, 960, -60, 0), (-400, 950, -90, 0), (-920, 700, -60, 0), (-930, 400, -90, 0), (-820, 60, 180, 0), (-930, -300, 60, 0), (-930, -700, 45, 0), (-520, -880, 60, 0), (-100, -900, 120, 0), (180, -800, 60, 0), (620, -900, 90, 0), (930, -860, 120, 0), (920, -420, 150, 0), (940, -120, 180, 0), (820, 220, -90, 0), (930, 460, 180, 0), (900, 860, -130, 0), (600, 950, -100, 0), (250, 720, -60, 0), (-660, 150, 0, Z1), (420, 110, 180, Z1), (250, -670, 90, Z1), (-290, 300, SEW, 0)): m.spot(x, y, a, z) if z != 0 or a != SEW else None
    for x, y, a, z in ((-560, 0, 0, SEW), (600, 0, 180, SEW), (30, 530, -90, SEW)): m.spot(x, y, a, z)


PARTS = [a[5:].split(',') for a in sys.argv if a.startswith('only=')]
for f in (ground, under, church, tower, hotel, east, ruins, yards, edges, spots):
    m.meter = f.__name__ if 'cost' in sys.argv else None
    if not PARTS or f.__name__ in PARTS[0] + ['ground']: f()
if PARTS and 'edges' not in PARTS[0]: m.sky(-1072, -1072, 1072, 1072, -270, 760); m.box(-1088, -1088, -286, 1088, 1088, -250, 'black', detail=False)
m.world += [('sky', 'inland'), ('_sun_vector', '0.62 0.5 -0.62'), ('_sun_light', '105'), ('_sun_color', '1 0.89 0.72'), ('_sun_ambient', '26'), ('_sun_diffuse', '60'), ('_ambient', '14')]
if __name__ == '__main__':
    e = m.build(); print(len(e[0].brushes), 'brushes', len(e), 'entities'); 'cost' in sys.argv or compile_map(e, sys.argv[1], m.name, fast='fast' in sys.argv, dark='dark' in sys.argv)

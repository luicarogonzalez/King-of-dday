"""What the towns share: textures, facades that close the map, small street things."""
from kit import *                                                                 # noqa: F401,F403
import kit as K

C = 'carentan/'
TEX = dict(
    earth=('inland/da_dirt', 1), crater=('gimp/dirt2', 0.6), rubble=('faf/rubble', 0.75), chunk=(C + 'v_stonewall_01', 0.3), brick=(C + 'brickwall_red_1', 0.35), bank=('inland/da_dirttomud', 1),
    street=('cherbourg/5_slabdrk', 0.75), plaza=(C + 'cobble', 0.75), walk=(C + 'cobblestone2', 0.75), curb=('dday/mr_cement1', 1), grass=('inland/da_grass1', 1), dirt=('beach/dirtx', 1.2), mud=('inland/da_mud', 1), gravel=('gimp/gravel', 0.75),
    stone=(C + 'v_stonewall_01', 0.75), stone2=(C + 'v_stonewall_02', 0.7), stone3=(C + 'v_stonewall_03', 0.75), block=(C + 'v_stonewall_04', 0.75), field=(C + 'stone_wall', 0.7), warm=(C + 'toujane_stonewall', 0.7), silo=(C + 'silotown_stone', 0.7),
    red=(C + 'brickwall_red_1', 0.75), brickb=('dday2/birck_wall', 0.75), plaster=('toujane/pared5', .8), plasterx=('toujane/pared9', 0.7), cream=('toujane/pared5', 0.8), stain=('toujane/pared1', 0.8), ochre=('cherbourg/wall_yellow1', 0.8),
    paper=('dday2/da_wallpaper', 1), paper2=('dday2/wallpaperd', 0.75), timber=('cherbourg/ik_woodwall128128', 1), jamb=('dday/mr_cement1', 1), trim=('dday/mr_cement1', 1), concrete=('dday2/concrete', 1),
    floor=(C + 'v_wood_floor1', 0.75), floor2=(C + 'v_woodfloor01', 0.75), tiles=('dday2/br_tiles', 0.75), flag=(C + 'cobblestone', 0.75), ceiling=(C + 'hill400_ceiling_04', 0.75), ceil2=(C + 'hill400_ceiling_03', 0.75),
    roof=(C + 'v_roof03', 0.75), slate=(C + 'v_roof04', 0.75), roof2=(C + 'v_roof01', 0.75), ridge=(C + 'v_roof03', 0.75), planks=(C + 'hill400_woodwall1wtorn', 0.75), wood=('wood/wd_sr_m14', 0.9), step=(C + 'v_wood_floor2', 0.75), stepstone=('dday3/mr_cementfloor2', 1),
    shutter=('dday2/shutter', 1), shutter2=('dday2/shutter', 0.55), door=('inland/door06', 1), glass=('dday2/window1', 1), darkglass=('faf/glass1', 0.5), iron=('dday3/rusty', 0.4), tire=('dday/trk_tire', 1), tread=('dday/trk_tread', .5), pot=(C + 'v_brick02', 0.5), bulb=('dday/base_light', 1), sandbag=('dday/sandbag3', 0.5), hedge=('caen/hedge06', 0.8), leaf=('gimp/leaves7', 0.4), bark=('gimp/bark5', 0.3),
    crate=('beach/cratex2', 1), crate2=('dday3/crate02', 1), barrel=('beach/barrel', 0.75), barreltop=('faf/barrelt', 0.4), books=('faf/bookshelf1', 0.75), sheet=('dday/bedsheet', 0.75), white=('dday2/white_wall', 1), awn=('dday2/b11', 0.75), cloth=('dday/bedsheet', 0.75),
    sewer=('dday2/da_browna', 0.75), sewerfloor=('dday3/bunker_floor', 0.75), metal=('dday3/tile8', 0.75), clip=('extra/black', 1), sky=('extra/sky1', 1), black=('extra/black', 1), nodraw=('extra/black', 1),
    win=('dday2/window1', 1), leafwin=('dday2/window_b', 1), win2=('dday2/window2', 1), win3=('toujane/ventana', 1), fdoor=('dday/door_105', 1), fdoor2=('dday2/door1', 1), shop=('dday/vllshopfront', 1), water=('dday3/brwater', 1), straw=('gimp/bark4', 0.5), tomb=('dday/mr_cement1', 1))
FLAGS = dict(sky=(1, LIGHT | SKY, 150), bulb=(0, LIGHT, 60), black=(0, 0, 0), nodraw=(0, NODRAW, 0), water=(32, WARP | T66, 0))


class Town(Kit):
    def sky(self, x0, y0, x1, y1, z0, z1):
        for a in ((x0 - 16, y0 - 16, z0, x0, y1 + 16, z1), (x1, y0 - 16, z0, x1 + 16, y1 + 16, z1), (x0, y0 - 16, z0, x1, y0, z1), (x0, y1, z0, x1, y1 + 16, z1), (x0 - 16, y0 - 16, z1, x1 + 16, y1 + 16, z1 + 16)):
            self.box(*a, 'sky', detail=False)

    def fake(self, f, u, z, w, h, tex='win', shutters=True, seed=0):
        """A window that is only painted, with its stone, sill and shutters."""
        with self.frame(*f):
            if shutters: self.box(u - w, -2, z, u + w, 0, z + h, 'shutter2')            # the shutters are one board, behind the window
            self.box(u - w / 2 - 8, -7, z - 6, u + w / 2 + 8, 0, z, 'trim'); self.box(u - w / 2 - 6, -5, z + h, u + w / 2 + 6, 0, z + h + 8, 'trim')
        self.picture(f, u, z, w, h, tex, 4)

    def facade(self, a, b, h, roof=70, depth=72, tex='stone', tile='roof', rows=((44, 60),), cols=3, w=40, door=None, shop=False, seed=0, sign=None, timber=False, chim=True, zb=0):
        """A house that closes a street: solid, seen from the right of a -> b. rows: (height, tall) of its rows of windows."""
        L = math.hypot(b[0] - a[0], b[1] - a[1]); an = math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])); g = random.Random(seed + 1); f = (a[0], a[1], an)
        with self.frame(*f):
            self.box(0, 0, zb, L, depth, h, lambda n: tex if n[2] < .5 else 'black', detail=False)
            if roof:
                self.hull([(u, v, z) for u in (0, L) for v, z in ((-14, h - 8), (-14, h - 2), (depth, h + roof), (depth, h - 8))], lambda n: tile if n[2] > .15 else 'black' if abs(n[0]) < .1 and n[1] > .5 else 'wood')
                if chim: self.chimney(L * g.uniform(.2, .8), depth * .6, h + 10, h + roof + 34)
            else: self.box(-3, -5, h - 6, L + 3, depth, h + 6, 'trim')
            self.box(0, -3, zb, L, 0, 22, 'trim')
            if timber:
                for z in timber: self.box(0, -3, z, L, 0, z + 8, 'wood')
                for u in np.linspace(3, L - 3, cols + 1): self.box(u - 4, -3, timber[0], u + 4, 0, h - 8, 'wood')
        for i, (z, tall) in enumerate(rows):
            for k in range(cols):
                u = L * (k + .5) / cols
                if i == 0 and door == k:
                    self.picture(f, u, 0, 44, 96, g.choice(('fdoor', 'fdoor2')), 1)
                    with self.frame(*f):
                        self.box(u - 32, -6, 96, u + 32, 0, 106, 'trim'); self.box(u - 30, -16, 0, u + 30, 0, 7, 'stepstone')
                    continue
                if i == 0 and shop: self.picture(f, u, 14, min(L / cols - 14, 110), 90, 'shop', 2); continue
                self.fake(f, u, z, w, tall, g.choice(('win', 'win', 'win2')), seed=seed * 50 + i * 9 + k + 1)
        if sign: self.picture(f, L * sign[1], sign[2], sign[3], sign[4], sign[0], 2)
        return f

    def spiral(self, x, y, s, z0, z1, w=40, run=12, rise=12, turn=1, start=0):
        """Square spiral stairs in a shaft of inner side s: w wide, up from z0 to z1, starting in corner `start` (0: -x -y, 1: +x -y...), counter-clockwise."""
        z, k = z0, start; n = max(1, round((s - 2 * w) / run)); run = (s - 2 * w) / n; q = s / 2
        while z < z1 - .5:
            an = 90 * (k % 4)
            with self.frame(x, y, an):                                            # along the -y side, from -x to +x
                for i in range(n):
                    if z >= z1 - .5: break
                    z += rise; u = -q + w + i * run; self.box(u, -q, z - rise - 5, u + run + 1, -q + w, z, 'stepstone', 'step')
                if z < z1 - .5: z += rise; self.box(q - w, -q, z - rise - 5, q, -q + w, z, 'stepstone', 'step')
            k += 1
        return k

    # ------------------------------------------------------------ a house from the openings of its sides
    def side(self, a, b, z0, z1, items=(), t=16, out='stone', inn='plaster', top=None, base=None, detail=False, sign=1, **kw):
        """wall() with its openings and their woodwork. items: (kind, c, width, z, height, options), c = x or y of the middle
        (the coordinate that runs along the wall). kinds: win, door, arch, hole, open."""
        ax = 0 if abs(b[0] - a[0]) >= abs(b[1] - a[1]) else 1; U = lambda c: abs(c - a[ax]) * (math.hypot(b[0] - a[0], b[1] - a[1]) / abs(b[ax] - a[ax])); ops = []
        for it in items:
            k, c, w, z, h = it[:5]; o = it[5] if len(it) > 5 else {}; u = U(c)
            ops.append(self.arch(u, w, z, h, o.get('rise')) if k == 'arch' else self.hole(u, w, z, h, o.get('seed', int(c) & 63)) if k == 'hole' else self.op(u, w, z, h))
        f = self.wall(a, b, z0, z1, t, out, inn, ops, top, base=base, detail=detail, **kw)
        for it in items:
            k, c, w, z, h = it[:5]; o = dict(it[5]) if len(it) > 5 else {}; u = U(c)
            if k == 'win': self.window(f, u, w, z, h, t, **o)
            elif k == 'door': self.doorway(f, u, w, h, z, t, **o)
        return f

    def house(self, x0, y0, x1, y1, z0, z1, sides={}, tops={}, skip='', **kw):
        """The four walls of a rectangle; sides: {'s': items...}; returns the frames of their outer faces."""
        P = dict(s=((x0, y0), (x1, y0)), e=((x1, y0), (x1, y1)), n=((x1, y1), (x0, y1)), w=((x0, y1), (x0, y0))); out = {}
        for k, (a, b) in P.items():
            if k not in skip:
                q = dict(kw); q.update(kw.get('only', {}).get(k, {})); q.pop('only', None); out[k] = self.side(a, b, z0, z1, sides.get(k, ()), top=tops.get(k), **q)
        return out

    def part(self, a, b, z0, z1, items=(), t=10, tex='plaster', tex2=None, **kw):
        """A wall inside a house."""
        return self.side(a, b, z0, z1, items, t, tex, tex2 or tex, **kw)

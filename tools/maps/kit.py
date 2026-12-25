"""Pieces to build D-Day maps in a script: walls with doors, windows, shell holes and broken tops, floors, stairs, roofs,
ground with craters and cellars, rubble, hedges, furniture. A map is a Kit filled by a script (stcroix.py...) and then
Kit.build() -> .map -> qbsp3, timvis3, arghrad.

Units: a player is 32 x 32 x 56, sees at 46, climbs steps of 18 and jumps over 36. A window sill at 36 can be jumped
through and covers somebody crouched.

Points are given in the frame of the house (Kit.frame moves and turns it) and rounded to integers in the world, unless the
frame is turned: then they stay as they are, for the walls of one house to share their planes (qbsp3 has to split much less).
Textures: roles ('stone', 'plaster'...) in Kit.tex = (texture, units for each texel). Every face is laid straight: along
the wall and down it, along the slope of a roof; a floor turns with its house.
"""
import contextlib, math, os, random, shutil, struct, subprocess, sys, tempfile
import numpy as np
from scipy.spatial import ConvexHull
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from q2map import Brush, Entity, Face, write                                      # noqa: E402

TOOLS = r'C:\Program Files (x86)\QuArK 6.6\Tools'
GAME = r'D:\2022\dday-client\dday'
BASE = r'D:\2022\dday-client\baseq2'
DETAIL, PLAYERCLIP = 0x8000000, 0x10000
LIGHT, SKY, WARP, T33, T66, FLOW, NODRAW = 1, 4, 8, 16, 32, 64, 128
REST = '0 0 0 1 1'


def hull_brush(pts, side, top=None, bottom=None):
    """Convex brush around points; faces that look up get top, down bottom, the rest side (side may be a function of the normal)."""
    P = np.unique(np.round(np.asarray(pts, float), 5), axis=0); h = ConvexHull(P); V = P[h.vertices]; mid = V.mean(0); seen, faces = [], []
    for eq in h.equations:
        n, off = eq[:3], eq[3]
        if any(np.allclose(n, m, atol=1e-6) and abs(off - o) < 1e-4 for m, o in seen): continue
        seen.append((n, off)); on = V[np.abs(V @ n + off) < 1e-4]
        if len(on) < 3: continue
        d = np.linalg.norm(on[:, None] - on[None], axis=2); i, j = np.unravel_index(np.argmax(d), d.shape); e = on[j] - on[i]
        k = int(np.argmax(np.linalg.norm(np.cross(on - on[i], e), axis=1)))
        tex = side(n) if callable(side) else top if top and n[2] > 0.5 else bottom if bottom and n[2] < -0.5 else side
        f = Face([on[i], on[j], on[k]], tex, REST)
        if f.n @ (mid - on[i]) > 0: f = Face([on[k], on[j], on[i]], tex, REST)
        faces.append(f)
    return Brush(faces)


def cost(b):
    """Sides that qbsp3 will keep for this brush: its own and the bevels it adds (they end at 49152 for a map)."""
    N = [f.n for f in b.faces]; V = b.verts(); P = [(n, f.d) for n, f in zip(N, b.faces)]
    for ax in range(3):
        for s in (1, -1):
            n = np.zeros(3); n[ax] = s
            if not any(np.allclose(n, q[0], atol=1e-3) for q in P): P.append((n, float((V @ n).max())))
    if len(P) == 6: return 6
    for f in b.faces:
        w = b.face_polygon(f)
        for i in range(len(w)):
            e = w[(i + 1) % len(w)] - w[i]; l = np.linalg.norm(e)
            if l < .5: continue
            e = e / l
            if np.abs(e).max() > .99999: continue
            for ax in range(3):
                for s in (1, -1):
                    a = np.zeros(3); a[ax] = s; n = np.cross(e, a); q = np.linalg.norm(n)
                    if q < .5: continue
                    n /= q; d = float(w[i] @ n)
                    if (V @ n).max() > d + .1 or any(np.allclose(n, p[0], atol=1e-3) and abs(d - p[1]) < .05 for p in P): continue
                    P.append((n, d))
    return len(P)


def subtract(b, cut):
    """b minus cut (both convex): its pieces. The faces of the hole get cut's textures."""
    blo, bhi = b.bounds(); clo, chi = cut.bounds()
    if blo is None or np.any(bhi <= clo + 0.1) or np.any(blo >= chi - 0.1): return [b]
    pieces, rest = [], list(b.faces)
    for f in cut.faces:
        v = Brush(rest).verts()
        if not len(v) or (v @ f.n).min() >= f.d - 0.2: return [b]
        if (v @ f.n).max() <= f.d + 0.2: continue
        out = Brush(rest + [Face(f.pts[::-1].copy(), f.tex, f.rest)]).cleaned()
        if out is not None: pieces.append(out)
        rest = rest + [Face(f.pts.copy(), f.tex, f.rest)]
    return pieces


def ngon(cx, cy, r, n=8, phase=None, ry=None):
    ph = math.pi / n if phase is None else phase
    return [(cx + r * math.cos(ph + 2 * math.pi * k / n), cy + (ry or r) * math.sin(ph + 2 * math.pi * k / n)) for k in range(n)]


def rect(x0, y0, x1, y1): return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def jag(length, lo, hi, step=26, seed=0, ends=(None, None)):
    """The top of a ruined wall: [(u, z)] that goes up and down like broken masonry (steps, not saw teeth)."""
    r = random.Random(seed); u, z, out = 0, ends[0] if ends[0] is not None else r.uniform(lo, hi), []
    while u < length:
        out.append((round(u), round(z))); w = r.uniform(.5, 1.5) * step
        if r.random() < .55: u += w; out.append((round(min(u, length)), round(z + r.uniform(-5, 5)))); u += r.uniform(3, 8)
        else: u += w
        z = min(max(z + r.uniform(-1, 1) * (hi - lo) * .55, lo), hi)
    out = [p for p in out if p[0] < length - 2]; out.append((round(length), round(ends[1] if ends[1] is not None else z)))
    keep = [out[0]]
    for p in out[1:]:
        if p[0] - keep[-1][0] >= 3: keep.append(p)
    keep[-1] = out[-1]
    return keep


def at(profile, u):
    """Height of a profile [(u, z)] at u."""
    return float(np.interp(u, [p[0] for p in profile], [p[1] for p in profile]))


class Kit:
    def __init__(self, name, title, tex, flags=None, seed=1):
        for v in tex.values(): tex_size(v[0])
        self.name, self.title, self.tex, self.flags = name, title, tex, flags or {}; self.r = random.Random(seed)
        self.brushes = []          # (brush, detail, (contents, flags, value) or None, angle of the frame)
        self.solids = []           # the ground: structural, carved
        self.cuts = []; self.ents = []; self.world = [('classname', 'worldspawn'), ('message', title)]
        self.o, self.a = (0.0, 0.0, 0.0), 0.0
        self.spots = []; self.owner, self.meter = {}, None

    # ------------------------------------------------------------ frames
    @contextlib.contextmanager
    def frame(self, x=0, y=0, angle=0, z=0):
        o, a = self.o, self.a; p = self.P(x, y, z, False); self.o, self.a = p, a + angle
        try: yield self
        finally: self.o, self.a = o, a

    def P(self, x, y, z=0, whole=True):
        c, s = math.cos(math.radians(self.a)), math.sin(math.radians(self.a))
        p = (self.o[0] + c * x - s * y, self.o[1] + s * x + c * y, self.o[2] + z)
        return p if not whole else tuple(int(round(v)) for v in p) if abs((self.a + 45) % 90 - 45) < 1e-6 else tuple(round(v, 5) for v in p[:2]) + (float(round(p[2])),)

    # ------------------------------------------------------------ brushes
    def add(self, b, detail=True, surf=None):
        if self.meter:
            f, low = sys._getframe(1), ('hull', 'box', 'prism', 'add', 'beam', 'rod', 'bevel', 'rock', '<listcomp>', '<genexpr>', '<lambda>')
            while f.f_code.co_name in low: f = f.f_back
            for k in (self.meter, '.' + f.f_code.co_name): self.owner[k] = self.owner.get(k, 0) + cost(b)
        self.brushes.append((b, detail, surf, self.a)); return b

    def hull(self, pts, tex, top=None, bottom=None, detail=True, surf=None):
        """Around points (x, y, z) of the frame. tex may be a function of the normal in the frame."""
        t = tex
        if callable(tex):
            c, s = math.cos(math.radians(self.a)), math.sin(math.radians(self.a)); t = lambda n: tex((c * n[0] + s * n[1], c * n[1] - s * n[0], n[2]))
        return self.add(hull_brush([self.P(*p) for p in pts], t, top, bottom), detail, surf)

    def box(self, x0, y0, z0, x1, y1, z1, tex, top=None, bottom=None, detail=True, surf=None):
        return self.hull([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], tex, top, bottom, detail, surf)

    def prism(self, poly, z0, z1, tex, top=None, bottom=None, detail=True, surf=None):
        return self.hull([(x, y, z) for x, y in poly for z in (z0, z1)], tex, top, bottom, detail, surf)

    def bevel(self, x0, y0, z0, x1, y1, z1, tex, b=2, top=None, **kw):
        """A box whose upper edges are cut."""
        return self.hull([(x, y, z0) for x in (x0, x1) for y in (y0, y1)] + [(x, y, z1 - b) for x in (x0, x1) for y in (y0, y1)] +
                         [(x, y, z1) for x in (x0 + b, x1 - b) for y in (y0 + b, y1 - b)], tex, top or tex, **kw)

    def beam(self, p, q, w, h, tex, **kw):
        """A square bar from p to q (any direction): w wide, h thick."""
        p, q = np.array(p, float), np.array(q, float); d = q - p; d /= np.linalg.norm(d)
        s = np.cross(d, (0, 0, 1)); s = np.array((1.0, 0, 0)) if np.linalg.norm(s) < .05 else s / np.linalg.norm(s); u = np.cross(s, d)
        return self.hull([tuple(e + s * i * w / 2 + u * j * h / 2) for e in (p, q) for i in (-1, 1) for j in (-1, 1)], tex, **kw)

    def rod(self, p, q, r, tex, n=6, r2=None, **kw):
        """A round bar from p to q."""
        p, q = np.array(p, float), np.array(q, float); d = q - p; d /= np.linalg.norm(d)
        s = np.cross(d, (0, 0, 1)); s = np.array((1.0, 0, 0)) if np.linalg.norm(s) < .05 else s / np.linalg.norm(s); u = np.cross(s, d)
        return self.hull([tuple(e + (s * math.cos(a) + u * math.sin(a)) * k) for e, k in ((p, r), (q, r2 if r2 is not None else r)) for a in np.arange(n) * 2 * math.pi / n + math.pi / n], tex, **kw)

    def wheel(self, p, q, r=17):
        """Of a truck, from p to q along its axle."""
        b = self.rod(p, q, r, 'tread', 8); a = np.array(self.P(*q, whole=False)) - np.array(self.P(*p, whole=False)); a = a / np.linalg.norm(a)
        for f in b.faces:
            if abs(f.n @ a) > .99: f.tex = 'tire'; fit(f, b.face_polygon(f), tex_size(self.t('tire')[0]))
        return b

    def rock(self, x, y, z, r, tex, rz=None, seed=None, n=9, **kw):
        """An irregular lump."""
        g = random.Random(seed) if seed is not None else self.r; pts = []
        for k in range(n):
            a, e = 2 * math.pi * k / n + g.uniform(-.3, .3), g.uniform(-.9, 1); c = math.sqrt(max(0, 1 - e * e)) * .5 + .5; q = g.uniform(.75, 1.1)
            pts.append((x + r * q * c * math.cos(a), y + r * q * c * math.sin(a), z + (rz or r) * e * q))
        try: return self.hull(pts, tex, **kw)
        except Exception: return None

    # ------------------------------------------------------------ ground
    def ground(self, poly, z, tex, zb=None, side=None):
        """Solid ground under a polygon of the plan up to z. What comes later replaces what was there."""
        zb = self.zb if zb is None else zb
        new = hull_brush([self.P(x, y, h) for x, y in poly for h in (zb, z)], side or 'earth', tex, None); big = hull_brush([self.P(x, y, h) for x, y in poly for h in (zb - 8, 4000)], side or 'earth', tex, None)
        out = []
        for b, a in self.solids: out += [(c, a) for c in subtract(b, big)]
        self.solids = out + [(new, self.a)]

    def carve(self, pts, floor, wall, ceil=None):
        """Convex air cut out of the ground."""
        self.cuts.append((hull_brush([self.P(*p) for p in pts], wall, ceil or wall, floor), self.a))    # its top is the ceiling, its bottom the floor

    def tunnel(self, x0, y0, x1, y1, z0, z1, floor='sewerfloor', wall='sewer', ceil='sewer', arch=0):
        """A straight room or passage under the ground; arch: its ceiling slopes down that much at both long sides."""
        if not arch: return self.carve([(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], floor, wall, ceil)
        P = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1 - arch)]
        P += [(x, y, z1) for x in (x0, x1) for y in (y0 + arch, y1 - arch)] if x1 - x0 >= y1 - y0 else [(x, y, z1) for x in (x0 + arch, x1 - arch) for y in (y0, y1)]
        self.carve(P, floor, wall, ceil)

    def crater(self, x, y, r, depth, tex='crater', z=0, seed=0, rim=True):
        g = random.Random(seed * 7 + 1); n = 9; A = [2 * math.pi * k / n + g.uniform(-.2, .2) for k in range(n)]; R = [r * g.uniform(.82, 1.12) for _ in range(n)]
        self.carve([(x + q * math.cos(a), y + q * math.sin(a), z + 1) for a, q in zip(A, R)] + [(x + q * .38 * math.cos(a), y + q * .38 * math.sin(a), z - depth) for a, q in zip(A, R)], tex, tex, tex)
        for k in range(int(r / 12) if rim else 0):
            a, q = g.uniform(0, 6.28), r * g.uniform(1.0, 1.3); s = g.uniform(5, 11); self.rock(x + q * math.cos(a), y + q * math.sin(a), z + 1, s, tex if g.random() < .5 else 'chunk', s * .6, seed=g.randrange(9999), n=6)

    # ------------------------------------------------------------ walls
    def wall(self, a, b, z0, z1, t=16, out='stone', inn='plaster', ops=(), top=None, jamb='jamb', detail=False, cap=None, base=None):
        """A wall from a to b (plan points): its outer side is to the right of a -> b, on the line; it is t thick to the left.
        ops: openings [(u, z low, z high), ...] along it, two or more points each (rect(): Kit.op). top: a broken top [(u, z)].
        base: (height, texture) of a band at the foot of its outer side. Returns the frame of its outer face: (x, y, angle)."""
        a, b = np.array(a, float), np.array(b, float); L = float(np.linalg.norm(b - a)); d = (b - a) / L; nl = np.array((-d[1], d[0]))
        ops = [sorted(o) for o in ops]; top = [(p[0], p[1]) for p in top] if top else [(0, z1), (L, z1)]
        us = {0.0, L} | {float(p[0]) for p in top if 0 < p[0] < L} | {float(p[0]) for o in ops for p in o if 0 < p[0] < L}; us = sorted(us); keep = [us[0]]
        for u in us[1:]:
            if u - keep[-1] > .9: keep.append(u)
        us = keep; us[-1] = L; ang = math.degrees(math.atan2(d[1], d[0]))
        zband = z0 + base[0] if base else None

        def tex(n):
            m = n[0] * -nl[0] + n[1] * -nl[1]
            return out if m > .9 else inn if m < -.9 else (cap or jamb) if n[2] > .4 else jamb
        for u0, u1 in zip(us, us[1:]):
            mid = (u0 + u1) / 2; e = 1e-3; spans = [((z0, z0), (at(top, u0 + e), at(top, u1 - e)))]
            for o in ops:
                if not o[0][0] - .01 <= mid <= o[-1][0] + .01: continue
                lo, hi = [(p[0], p[1]) for p in o], [(p[0], p[2]) for p in o]; ol, oh = (at(lo, u0 + e), at(lo, u1 - e)), (at(hi, u0 + e), at(hi, u1 - e)); nxt = []
                for s, h in spans:
                    if ol[0] >= h[0] - .5 and ol[1] >= h[1] - .5 or oh[0] <= s[0] + .5 and oh[1] <= s[1] + .5: nxt.append((s, h)); continue
                    if ol[0] > s[0] + .5 or ol[1] > s[1] + .5: nxt.append((s, (max(ol[0], s[0]), max(ol[1], s[1]))))
                    if oh[0] < h[0] - .5 or oh[1] < h[1] - .5: nxt.append(((min(oh[0], h[0]), min(oh[1], h[1])), h))
                spans = nxt
            for s, h in spans:
                bands = [(s, h, None)]
                if zband and s[0] < zband - 2 and s[1] < zband - 2 and h[0] > zband + 2 and h[1] > zband + 2: bands = [(s, (zband, zband), 1), ((zband, zband), h, None)]
                elif zband and max(h) <= zband + 2: bands = [(s, h, 1)]
                for s_, h_, low in bands:
                    if max(h_[0] - s_[0], h_[1] - s_[1]) < 1: continue
                    pts = [tuple(a + d * u + nl * v) + (z,) for u, zs in ((u0, (s_[0], h_[0])), (u1, (s_[1], h_[1]))) for v in (0, t) for z in zs]
                    f = tex if not low else (lambda n: base[1] if n[0] * -nl[0] + n[1] * -nl[1] > .9 else tex(n))
                    try: self.hull(pts, f, detail=detail)
                    except Exception: pass                                      # a sliver of a broken top
        return (a[0], a[1], ang)

    @staticmethod
    def op(u, w, z, h): return [(u - w / 2, z, z + h), (u + w / 2, z, z + h)]

    @staticmethod
    def arch(u, w, z, h, rise=None, n=6):
        """A round (or, with rise > w / 2, pointed) arch."""
        rise = w / 2 if rise is None else rise
        return [(u + w / 2 * x, z, z + h - rise + rise * (math.sqrt(max(0, 1 - x * x)) if rise <= w / 2 else 1 - abs(x) ** 1.6)) for x in np.linspace(-1, 1, n + 1)]

    @staticmethod
    def hole(u, w, z, h, seed=0, n=7):
        """A shell hole."""
        g = random.Random(seed); out = []
        for k in range(n + 1):
            x = -1 + 2 * k / n; c = math.sqrt(max(0, 1 - x * x)); m = z + h * .5
            out.append((u + w / 2 * x, m - h * .5 * c * g.uniform(.8, 1.15) - 1, m + h * .5 * c * g.uniform(.75, 1.1) + 1))
        return out

    # openings with their woodwork. f = what wall() returned; the outer side is -y in the frame of the wall
    def window(self, f, u, w, z, h, t=16, shutters=True, panes=True, stone='trim', wood='wood', sill=True, seed=0, glass=False):
        g = random.Random(seed or int(u * 7 + z)); x0, x1 = u - w / 2, u + w / 2
        with self.frame(*f):
            if sill: self.box(x0 - 8, -7, z - 6, x1 + 8, t - 2, z, stone)
            self.box(x0 - 7, -3, z + h, x1 + 7, 4, z + h + 10, stone)
            if panes:                                                              # what is left of its leaves, open inwards
                for s, side in ((x0, 1), (x1, -1)):
                    if g.random() < .6:
                        an = g.choice((90, 90, 70, 100))
                        with self.frame(s, t, side * an if side > 0 else 180 - an, z): b = self.box(0, 0, 0, w / 2 - 3, 2.4, h - 2, wood); self.fit_sides(b, 'leafwin')
            if shutters:
                lw = w / 2
                for s, side in ((x0 - 7, -1), (x1 + 7, 1)):
                    if g.random() < .85:
                        an = g.choice((0, 0, 0, 20, 45)); drop = 0 if g.random() < .8 else g.uniform(3, 10)
                        with self.frame(s, -3, (180 + an) if side < 0 else -an, z - drop):
                            b = self.box(0, 0 if side < 0 else -2.4, 0, lw, 2.4 if side < 0 else 0, h, 'shutter'); self.fit_sides(b, 'shutter')

    def doorway(self, f, u, w, h, z=0, t=16, stone='trim', leaf=None, wood='wood', step=True, seed=0):
        """Frame of a door; leaf: angle of its open leaf (None: gone)."""
        x0, x1 = u - w / 2, u + w / 2
        with self.frame(*f):
            self.box(x0 - 10, -5, z + h, x1 + 10, 4, z + h + 12, stone)
            if leaf is not None:                                                    # against the wall, out of the way
                leaf = 170
                with self.frame(x0 + 3, t, leaf, z): b = self.box(0, 0, 1, w - 6, 3, h - 4, 'door'); self.fit_sides(b, 'door')

    def fit_sides(self, b, tex, upright=True):
        """The texture once over each of the two big faces."""
        size = tex_size(self.t(tex)[0]); fs = sorted(b.faces, key=lambda f: -poly_area(b.face_polygon(f)))[:2]
        for f in fs: f.tex = tex; fit(f, b.face_polygon(f), size)
        return b

    def picture(self, f, u, z, w, h, tex, depth=2, y=0, frame=None):
        """A sign or a poster on the outer face of wall f (inner face: y = thickness, turn=True through a frame of 180)."""
        with self.frame(*f):
            if frame: self.box(u - w / 2 - 3, y - depth - 1, z - 3, u + w / 2 + 3, y, z + h + 3, frame)
            b = self.box(u - w / 2, y - depth - (2 if frame else 0), z, u + w / 2, y, z + h, frame or 'wood'); n = -np.array([-math.sin(math.radians(self.a)), math.cos(math.radians(self.a)), 0])
            for g in b.faces:
                if g.n @ n > .99: g.tex = tex; fit(g, b.face_polygon(g), tex_size(self.t(tex)[0]))
        return b

    # ------------------------------------------------------------ floors, stairs, roofs
    def slab(self, x0, y0, x1, y1, z, t=12, holes=(), top='floor', bottom='ceiling', side='wood', joists=None, detail=False):
        """A floor whose top is at z, with rectangular holes; joists: 'x' or 'y', the way its beams run under it."""
        xs = sorted({x0, x1} | {v for h in holes for v in (h[0], h[2]) if x0 < v < x1}); ys = sorted({y0, y1} | {v for h in holes for v in (h[1], h[3]) if y0 < v < y1})
        free = lambda x, y: not any(h[0] < x < h[2] and h[1] < y < h[3] for h in holes)
        for a, b in zip(ys, ys[1:]):
            run = None
            for c, d in list(zip(xs, xs[1:])) + [(None, None)]:
                ok = c is not None and free((c + d) / 2, (a + b) / 2)
                if ok: run = [run[0], d] if run else [c, d]
                elif run: self.box(run[0], a, z - t, run[1], b, z, side, top, bottom, detail=detail); run = None
        if joists:
            n = max(1, round(((y1 - y0) if joists == 'x' else (x1 - x0)) / 92)); w = 6
            for k in range(n):
                c = (y0 if joists == 'x' else x0) + ((y1 - y0) if joists == 'x' else (x1 - x0)) * (k + .5) / n; lo, hi = (x0, x1) if joists == 'x' else (y0, y1); cur = lo
                blocks = sorted(((h[0], h[2]) if joists == 'x' else (h[1], h[3])) for h in holes if (h[1] - w < c < h[3] + w if joists == 'x' else h[0] - w < c < h[2] + w)) + [(hi, hi)]
                for p, q in blocks:
                    e = min(max(p, lo), hi)
                    if e - cur > 20: self.box(*((cur, c - w / 2, z - t - 7, e, c + w / 2, z - t) if joists == 'x' else (c - w / 2, cur, z - t - 7, c + w / 2, e, z - t)), 'wood')
                    cur = max(cur, min(max(q, lo), hi))

    def boards(self, x0, y0, x1, y1, z, axis, reach, t=3, tex='floor', seed=0, w=14):
        """The broken edge of a wooden floor: boards of different length that stick out from a side. axis: '+x' '-x' '+y' '-y'."""
        g = random.Random(seed); s = 1 if axis[0] == '+' else -1
        n = int(((y1 - y0) if axis[1] == 'x' else (x1 - x0)) // w)
        for k in range(n):
            l = g.uniform(.15, 1) * reach; dz = -g.uniform(0, .18) * l if g.random() < .5 else 0; c = (y0 if axis[1] == 'x' else x0) + k * w; e = x1 if s > 0 else x0; f = y1 if s > 0 else y0
            p = [(e, c), (e + s * l, c)] if axis[1] == 'x' else [(c, f), (c, f + s * l)]; q = (0, w - 1) if axis[1] == 'x' else (w - 1, 0)
            self.hull([(p[i][0] + j * q[0], p[i][1] + j * q[1], z - v + (dz if i else 0)) for i in (0, 1) for j in (0, 1) for v in (0, t)], tex)

    def stairs(self, x, y, z0, z1, d, w, run=14, rise=12, tread='step', side='wood', solid=True, rail=None, first=0):
        """Steps from (x, y) = middle of their foot, going d ('+x' '-x' '+y' '-y') from z0 up to z1. solid: down to the floor. rail: 'l' 'r' 'lr'."""
        n = int(round((z1 - z0) / rise)); rise = (z1 - z0) / n; an = {'+x': 0, '+y': 90, '-x': 180, '-y': 270}[d]
        with self.frame(x, y, an, z0):
            for k in range(n):
                z = (k + 1) * rise; lo = 0 if solid else max(0, z - rise - 6)
                self.box(k * run, -w / 2, lo, (k + 1) * run + .5, w / 2, z, side, tread)
            for s in (rail or ''):
                y0 = (w / 2 - 3) if s == 'l' else (-w / 2 + 3)
                self.beam((4, y0, rise + 34), (n * run - 4, y0, n * rise + 30), 4, 4, 'wood')
                for k in range(1, n, 3): self.box(k * run + 5, y0 - 1.5, (k + 1) * rise, k * run + 8, y0 + 1.5, (k + 1) * rise + 32, 'wood')
        return n * run

    def railing(self, x0, y0, x1, y1, z, h=34, tex='wood', post=64, broken=0, seed=0):
        g = random.Random(seed); L = math.hypot(x1 - x0, y1 - y0); n = max(1, round(L / post)); d = ((x1 - x0) / L, (y1 - y0) / L)
        P = lambda u, z_: (x0 + d[0] * u, y0 + d[1] * u, z_)
        for k in range(n + 1): self.beam(P(L * k / n, z), P(L * k / n, z + h), 4, 4, tex) if g.random() >= broken else None
        for k in range(n):
            if g.random() >= broken:
                for q in (h - 2, h * .5) if tex == 'wood' else (h - 2,): self.beam(P(L * k / n, z + q), P(L * (k + 1) / n, z + q), 3, 3, tex)

    def roof(self, x0, y0, x1, y1, z, h, axis='x', over=14, t=7, holes=(), tex='roof', gable='stone', rafters=48, inner='planks', gt=12, gops=(None, None), detail=True, ends=(1, 1), battens=True):
        """A roof with two slopes; its ridge runs along axis, h over z. holes: (side 0 / 1, u0, u1, f0, f1): u along the ridge, f 0 at
        the eaves .. 1 at the ridge. gops: openings of the two gables."""
        if axis == 'y': fr = self.frame(x1, y0, 90); L, W = y1 - y0, x1 - x0
        else: fr = self.frame(x0, y0, 0); L, W = x1 - x0, y1 - y0
        with fr:                                                                   # u along x: 0..L, v: 0..W
            S = [(s, lambda v, s=s: v if s == 0 else W - v) for s in (0, 1)]; k = h / (W / 2); g = self.r
            for s, V in S:
                hs = [q for q in holes if q[0] == s]; us = sorted({-over * .6 * ends[0], L + over * .6 * ends[1]} | {u for q in hs for u in q[1:3]}); f0 = -over / (W / 2)
                for a, b in zip(us, us[1:]):
                    fs = [(f0, 1.0)]
                    for q in hs:
                        if q[1] <= (a + b) / 2 <= q[2]: fs = [r for lo, hi in fs for r in ((lo, min(hi, q[3])), (max(lo, q[4]), hi)) if r[1] - r[0] > .02]
                    for lo, hi in fs:
                        pts = [(u, V(f * W / 2), z + f * h + dz) for u in (a, b) for f in (lo, hi) for dz in (0, t)]
                        self.hull(pts, lambda n: tex if n[2] > .2 else inner if n[2] < -.2 else 'wood', detail=detail)
                for q in hs:                                                       # torn battens over the edge of the hole
                    for f in np.arange(q[3] + .08, q[4], .16):
                        if g.random() < .7: self.beam((q[1] - 6, V(f * W / 2), z + f * h + 1), (q[1] + (q[2] - q[1]) * g.uniform(.2, 1), V(f * W / 2), z + f * h + 1 - g.uniform(0, 5)), 3, 3, 'wood')
                n = max(2, round(L / rafters)) if rafters else 0
                for i in range(n + 1):
                    u = 6 + (L - 12) * i / max(n, 1); self.beam((u, V(2), z - 2), (u, V(W / 2), z + h - 4), 5, 6, 'wood')
            self.beam((-over * .6 * ends[0], W / 2, z + h + t - 3), (L + over * .6 * ends[1], W / 2, z + h + t - 3), 9, 7, 'ridge')
            for i, (u, o) in enumerate(((0, gops[0]), (L, gops[1]))):
                if not ends[i]: continue
                p = [(0, z), (W / 2, z + h - 1), (W, z)]
                if i == 0: self.wall((0, W), (0, 0), z, z + h, gt, gable, 'plaster', ops=[[(W - q[0], q[1], q[2]) for q in x] for x in (o or ())], top=p, detail=detail)
                else: self.wall((L, 0), (L, W), z, z + h, gt, gable, 'plaster', ops=o or (), top=p, detail=detail)

    def chimney(self, x, y, z0, z1, w=36, d=24, tex='brick'):
        self.box(x - w / 2, y - d / 2, z0, x + w / 2, y + d / 2, z1, tex); self.box(x - w / 2 - 4, y - d / 2 - 4, z1, x + w / 2 + 4, y + d / 2 + 4, z1 + 8, 'trim')
        self.box(x - w / 4 - 4, y - 4, z1 + 6, x - w / 4 + 4, y + 4, z1 + 20, 'pot')

    # ------------------------------------------------------------ rubble
    def debris(self, x, y, r, n, z=0, size=(3, 9), tex=('chunk', 'brick'), seed=None, ry=None):
        g = random.Random(seed) if seed is not None else self.r
        for _ in range(max(1, int(n * .4))):
            a, q = g.uniform(0, 6.283), math.sqrt(g.random()); s = g.uniform(*size); px, py = x + r * q * math.cos(a), y + (ry or r) * q * math.sin(a)
            if g.random() < .12: self.rock(px, py, z + s * .25, s, g.choice(tex), s * .6, seed=g.randrange(99999), n=6)
            else:                                                                 # a block of masonry
                with self.frame(px, py, g.choice((0, 0, 90, 90, 45))): self.box(-s, -s * .55, z - 1, s, s * .55, z + s * g.uniform(.4, .8), g.choice(tex))

    def mound(self, x, y, r, h, tex='rubble', z=0, ry=None, n=8, flat=.25, seed=0, bits=14, layers=2):
        """A heap that can be walked up: r wide, h high; flat: how much of it is its top."""
        g = random.Random(seed + 5); ry = ry or r
        for q in range(layers):
            ph = g.uniform(0, 1); A = [2 * math.pi * k / n + ph + g.uniform(-.15, .15) for k in range(n)]; f = 1 - q * .22; ox, oy = (0, 0) if not q else (g.uniform(-.2, .2) * r, g.uniform(-.2, .2) * ry); hh = h * (1 - q * .25)
            pts = [(x + ox + r * f * g.uniform(.86, 1.08) * math.cos(a), y + oy + ry * f * g.uniform(.86, 1.08) * math.sin(a), z - 2) for a in A]
            pts += [(x + ox + r * f * flat * math.cos(a), y + oy + ry * f * flat * math.sin(a), z + hh * g.uniform(.93, 1)) for a in A]
            self.hull(pts, tex)
        for _ in range(int(bits * .45)):
            a, q = g.uniform(0, 6.283), g.uniform(.25, 1.0); s = g.uniform(5, 13); zz = z + h * min(1, max(0, (1 - q) / (1 - flat)))
            self.debris(x + r * q * math.cos(a), y + ry * q * math.sin(a), 2, 1, zz - 2, (s * .8, s), seed=g.randrange(99999))
        for _ in range(bits // 6):
            a = g.uniform(0, 6.283); q = g.uniform(.2, .7); e = g.uniform(0, 6.283); l = g.uniform(30, 64); zz = z + h * (1 - q)
            self.beam((x + r * q * math.cos(a), y + ry * q * math.sin(a), zz - 4), (x + r * q * math.cos(a) + l * math.cos(e), y + ry * q * math.sin(a) + l * math.sin(e), zz + g.uniform(6, 34)), 6, 6, 'wood')

    # ------------------------------------------------------------ things
    def crate(self, x, y, z=0, s=40, angle=0, tex='crate', h=None):
        with self.frame(x, y, angle):
            b = self.box(-s / 2, -s / 2, z, s / 2, s / 2, z + (h or s), tex)
            for f in b.faces: fit(f, b.face_polygon(f), tex_size(self.t(tex)[0]))

    def barrel(self, x, y, z=0, r=13, h=40, tex='barrel', lying=None):
        if lying is not None:
            c, s = math.cos(math.radians(lying)), math.sin(math.radians(lying)); return self.rod((x - c * h / 2, y - s * h / 2, z + r), (x + c * h / 2, y + s * h / 2, z + r), r, tex, 8)
        self.prism(ngon(x, y, r, 8), z, z + h, tex, 'barreltop')

    def sandbags(self, x0, y0, x1, y1, z=0, h=40, t=26, seed=0):
        """A parapet of sandbags along a line: rows of bags, each a rounded lump."""
        g = random.Random(seed); L = math.hypot(x1 - x0, y1 - y0); rows = max(1, round(h / 13)); an = math.degrees(math.atan2(y1 - y0, x1 - x0)); hh = h / rows
        with self.frame(x0, y0, an):
            for k in range(rows):
                w = t * (1 - .1 * k) / 2; u = 0 if k % 2 == 0 else -19; bag = 38
                while u < L - 6:
                    a, b = max(u, 0) + g.uniform(-1, 1), min(u + bag, L) + g.uniform(-1, 1); u += bag
                    if b - a < 8: continue
                    j = g.uniform(-1.5, 1.5); z0, z1 = z + k * hh, z + (k + 1) * hh + 1
                    self.hull([(p, s * (w - 3) + j, q) for p in (a, b) for s in (-1, 1) for q in (z0, z1)] + [(p, s * w + j, q) for p in (a + 3, b - 3) for s in (-1, 1) for q in (z0 + 3, z1 - 3)], 'sandbag')

    def hedgehog(self, x, y, z=0, r=38, angle=0):
        with self.frame(x, y, angle, z + r * .56):
            for k in range(3):
                a = math.radians(k * 120); d = np.array((math.cos(a) * .816, math.sin(a) * .816, .577)) * r
                self.beam(tuple(-d), tuple(d), 7, 7, 'iron')

    def table(self, x, y, z=0, w=64, d=36, h=30, angle=0, tex='wood', legs=True, tip=False):
        with self.frame(x, y, angle):
            if tip:
                self.box(-w / 2, -2, z, w / 2, 2, z + d, tex)
                for a in (-1, 1):
                    for q in (4, d - 7): self.box(a * (w / 2 - 6) - 2, 2, z + q, a * (w / 2 - 6) + 2, h - 2, z + q + 4, 'wood')
                return
            self.box(-w / 2, -d / 2, z + h - 4, w / 2, d / 2, z + h, tex)
            for a in (-1, 1):
                for b in (-1, 1): self.box(a * (w / 2 - 5) - 2, b * (d / 2 - 5) - 2, z, a * (w / 2 - 5) + 2, b * (d / 2 - 5) + 2, z + h - 4, 'wood')

    def chair(self, x, y, z=0, angle=0, fallen=False):
        with self.frame(x, y, angle):
            if fallen: self.box(-8, -8, z, 8, -5, z + 17, 'wood'); self.box(-8, -8, z + 15, 8, 14, z + 18, 'wood'); return
            self.box(-8, -8, z + 15, 8, 8, z + 18, 'wood'); self.box(-8, 6, z + 18, 8, 9, z + 38, 'wood')
            for a in (-7, 5):
                for b in (-7, 6): self.box(a, b, z, a + 2, b + 2, z + 15, 'wood')

    def shelf(self, x, y, z=0, w=64, d=18, h=84, angle=0, tex='books'):
        """Against a wall: its back is at y, it looks to -y."""
        with self.frame(x, y, angle):
            b = self.box(-w / 2, -d, z, w / 2, 0, z + h, 'wood'); n = np.array([math.sin(math.radians(self.a)), -math.cos(math.radians(self.a)), 0])
            for f in b.faces:
                if f.n @ n > .99: f.tex = tex

    def bed(self, x, y, z=0, angle=0, tex='sheet'):
        with self.frame(x, y, angle):
            self.box(-20, -40, z + 8, 20, 40, z + 22, tex); self.box(-21, 40, z, 21, 44, z + 40, 'wood'); self.box(-21, -44, z, 21, -40, z + 26, 'wood'); self.box(-14, 24, z + 22, 14, 38, z + 27, 'white')
            for s in (-21, 19): self.box(s, -40, z + 4, s + 2, 40, z + 14, 'wood')

    def lamp(self, x, y, z, light=170, color=(1, .82, .55), drop=30, shade=True, cord=None):
        """A hanging bulb under a ceiling at z."""
        self.box(x - 1, y - 1, z - drop, x + 1, y + 1, z, 'iron')
        if shade: self.hull([(x + a, y + b, z - drop) for a in (-3, 3) for b in (-3, 3)] + [(x + a, y + b, z - drop - 7) for a in (-11, 11) for b in (-11, 11)], 'iron', bottom='bulb')
        else: self.box(x - 3, y - 3, z - drop - 6, x + 3, y + 3, z - drop, 'bulb')
        if light: self.light(x, y, z - drop - 20, light, color)

    def lantern(self, f, u, z, light=150, color=(1, .8, .5), y=0):
        """On the outer face of wall f."""
        with self.frame(*f):
            self.beam((u, y, z + 14), (u, y - 14, z + 14), 3, 3, 'iron'); self.box(u - 7, y - 21, z + 8, u + 7, y - 7, z + 11, 'iron')
            self.box(u - 5, y - 19, z - 6, u + 5, y - 9, z + 8, 'bulb')
            if light: self.light(u, y - 30, z, light, color)

    def post(self, x, y, h=150, light=230, color=(1, .82, .55), z=0, lit=True):
        """A street lamp."""
        self.prism(ngon(x, y, 8, 8), z, z + 14, 'iron'); self.rod((x, y, z + 10), (x, y, z + h), 3.4, 'iron', 6, r2=2.4); self.prism(ngon(x, y, 5, 6), z + h * .6, z + h * .6 + 4, 'iron')
        self.hull([(x + a * 6, y + b * 6, z + h) for a in (-1, 1) for b in (-1, 1)] + [(x + a * 9, y + b * 9, z + h + 20) for a in (-1, 1) for b in (-1, 1)], 'bulb' if lit else 'darkglass')
        self.hull([(x + a * 12, y + b * 12, z + h + 20) for a in (-1, 1) for b in (-1, 1)] + [(x, y, z + h + 32)], 'iron')
        if lit and light: self.light(x, y, z + h - 8, light, color)

    def tree(self, x, y, z=0, h=200, r=11, seed=0, bark='bark', leaf=None, crown=70):
        """Bare after the shelling (leaf None), or with a crown of clumps."""
        g = random.Random(seed + 77); lean = (g.uniform(-14, 14), g.uniform(-14, 14)); top = (x + lean[0], y + lean[1], z + h * .55)
        self.rod((x, y, z - 6), top, r, bark, 6, r2=r * .62); self.hull([(x + a, y + b, z - 2) for a, b in ngon(0, 0, r * 1.7, 7)] + [(x + a, y + b, z + 14) for a, b in ngon(0, 0, r * .95, 7)], bark)
        n = 4
        for k in range(n):
            a = 2 * math.pi * k / n + g.uniform(-.4, .4); l = h * g.uniform(.24, .42); s = np.array(top) - (0, 0, h * g.uniform(0, .2)); e = s + np.array((math.cos(a) * l * .75, math.sin(a) * l * .75, l * g.uniform(.6, 1)))
            self.rod(tuple(s), tuple(e), r * .42, bark, 4, r2=r * .2)
            if not leaf:
                for j in range(1):
                    b = a + g.uniform(-1, 1); q = s + (e - s) * g.uniform(.5, .9); self.rod(tuple(q), tuple(q + np.array((math.cos(b), math.sin(b), g.uniform(.3, 1))) * l * .4), r * .2, bark, 4, r2=r * .08)
            else: self.rock(*e, crown * g.uniform(.55, .8), leaf, crown * g.uniform(.4, .6), seed=g.randrange(9999), n=12)
        if leaf: self.rock(top[0], top[1], z + h * .9, crown * .85, leaf, crown * .6, seed=g.randrange(9999), n=13)

    def grown(self, x, y, kind=1, z=0, angle=None):
        """A tree with its leaves: a model of D-Day (tree1: 266 high, 230 wide; tree2: 130, 50; tree3: 200, 245; tree4: 146, 88)."""
        self.model('models/mapmodels/tree%d.md2' % kind, x, y, z, self.r.randrange(360) if angle is None else angle); self.clip(x - 8, y - 8, z, x + 8, y + 8, z + 120)

    def hedge(self, x0, y0, x1, y1, z=0, h=80, t=44, tex='hedge', seed=0, step=64, bank=0, detail=False):
        """A hedgerow: lumps of different height one after the other; bank: the earth bank under it."""
        g = random.Random(seed + 3); L = math.hypot(x1 - x0, y1 - y0); n = max(1, round(L / step)); an = math.degrees(math.atan2(y1 - y0, x1 - x0))
        with self.frame(x0, y0, an):
            if bank: self.hull([(u, s * (t / 2 + bank * .7), z - 2) for u in (-bank * .4, L + bank * .4) for s in (-1, 1)] + [(u, s * t * .42, z + bank) for u in (4, L - 4) for s in (-1, 1)], 'bank', 'bank', detail=detail)
            zb = z + max(0, bank - 4)
            self.box(4, -t * .3, zb, L - 4, t * .3, zb + h * .72, tex, detail=detail)
            for k in range(n):
                u = L * (k + .5) / n; w = L / n * .62; hh = h * g.uniform(.82, 1.12); q = t / 2 * g.uniform(.85, 1.15); j = g.uniform(-4, 4)
                self.hull([(u + a * w, b * q * .86 + j, zb - 1) for a in (-1, 1) for b in (-1, 1)] + [(u + a * w * 1.05, b * q * 1.06 + j, zb + hh * .5) for a in (-1, 1) for b in (-1, 1)] + [(u + a * w * .62, b * q * .5 + j, zb + hh) for a in (-1, 1) for b in (-1, 1)], tex)

    def fence(self, x0, y0, x1, y1, z=0, h=58, tex='planks', seed=0, miss=.1, w=13):
        g = random.Random(seed + 9); L = math.hypot(x1 - x0, y1 - y0); an = math.degrees(math.atan2(y1 - y0, x1 - x0)); n = int(L // w)
        with self.frame(x0, y0, an):
            for q in (h * .22, h * .74): self.box(0, 0, z + q, L, 4, z + q + 6, 'wood')
            for k in range(n):
                if g.random() > miss: a = g.uniform(-4, 4); self.box(k * L / n + 1, -2.4, z + 1, (k + 1) * L / n - .6, 0, z + h + a, tex)
            for k in range(max(2, round(L / 96)) + 1): u = min(max(L * k / max(2, round(L / 96)), 4), L - 4); self.box(u - 4, 0, z - 2, u + 4, 8, z + h + 5, 'wood')

    # ------------------------------------------------------------ entities
    def ent(self, cls, **k):
        brushes = k.pop('brushes', []); e = Entity([('classname', cls)] + [(a.rstrip('_') if a.endswith('_') else a, str(v)) for a, v in k.items()], brushes); self.ents.append(e); return e

    def turning(self, brushes, origin, speed=24, flags=0):
        """A func_rotating round origin (axis x: spawnflags 4) of brushes taken out of self.brushes."""
        def done(b, a, contents=0):
            out = []
            for f in b.faces:
                tex, scale = self.t(f.tex); g = Face(f.pts, tex, f.rest); lay(g, scale, a); g.rest = ' '.join(g.rest.split()[:5] + [str(contents), '0', '0']); out.append(far(g) if np.abs(g.n).max() < .99999 else g)
            return Brush(out)
        o = np.array(origin, float); org = hull_brush([o + (a, b, c) for a in (-4, 4) for b in (-4, 4) for c in (-4, 4)], 'black')
        self.ent('func_rotating', speed=speed, spawnflags=1 | 4 | flags, dmg=0, brushes=[done(b, a) for b, _, _, a in brushes] + [done(org, 0, 0x1000000)])

    def org(self, x, y, z=0): return '%d %d %d' % self.P(x, y, z)

    def light(self, x, y, z, value, color=(1, .85, .6), **k): self.ent('light', origin=self.org(x, y, z), light=int(value), _color='%g %g %g' % tuple(color), **k)

    def spot(self, x, y, angle, z=0, side=None):
        """A place to come in: anybody's in a free for all; with teams, of the half where it is."""
        p = self.P(x, y, z + 26); self.spots.append((p, (angle + self.a) % 360, side))

    def model(self, path, x, y, z=0, angle=0, **k): self.ent('misc_md2', model=path, origin=self.org(x, y, z), angle=int(angle + self.a) % 360, **k)

    def place(self, name, x0, y0, z0, x1, y1, z1): pass

    def clip(self, x0, y0, z0, x1, y1, z1): self.box(x0, y0, z0, x1, y1, z1, 'clip', surf=(PLAYERCLIP, NODRAW, 0))

    def t(self, role): v = self.tex.get(role, role); return v if isinstance(v, tuple) else (v, 1.0)

    # ------------------------------------------------------------ the map
    def build(self):
        if self.owner: print('sides: ' + '  '.join('%s %d' % x for x in sorted(self.owner.items(), key=lambda x: -x[1])) + '  = %d of 49152' % sum(v for k, v in self.owner.items() if k[0] != '.'))
        out = []; pieces = self.solids
        for cut, _ in self.cuts:
            nxt = []
            for b, a in pieces: nxt += [(c, a) for c in subtract(b, cut)]
            pieces = nxt
        for b, d, s, a in [(b, False, None, a) for b, a in pieces if b.valid()] + self.brushes:
            faces = []
            if not b.valid(.3): continue
            for f in b.faces:
                if len(b.face_polygon(f)) < 3: continue
                tex, scale = self.t(f.tex); c, fl, v = s or self.flags.get(f.tex, (0, 0, 0)); g = Face(f.pts, tex, f.rest)
                if f.rest == REST and f.tex in self.rough and np.abs(g.n).max() < .99999: g.rest = '0 0 0 %g %g' % (scale, scale)      # one texinfo for all the slopes of rubble
                elif f.rest == REST: lay(g, scale, a)
                if np.abs(g.n).max() < .99999: g = far(g)
                if d and not c & (8 | 16 | 32): c |= DETAIL
                g.rest = ' '.join(g.rest.split()[:5] + [str(c), str(fl), str(v)]); faces.append(g)
            if len(faces) > 3: out.append(Brush(faces))
        ents = [Entity(self.world, out)] + self.ents
        half = sorted(p[0][self.split] for p in self.spots)[len(self.spots) // 2] if self.spots else 0
        for p, an, side in self.spots:
            o = side if side is not None else int(p[self.split] >= half)
            ents.append(Entity([('classname', 'info_reinforcements_start'), ('origin', '%d %d %d' % p), ('angle', str(int(an))), ('obj_owner', str(o))]))
        if self.spots: ents.insert(1, Entity([('classname', 'info_player_start'), ('origin', '%d %d %d' % self.spots[0][0]), ('angle', str(int(self.spots[0][1])))]))
        for i, (team, name) in enumerate((('usa', 'Allies'), ('grm', 'Axis')) if self.spots else ()):
            ents.append(Entity([('classname', 'info_team_start'), ('origin', '%d %d %d' % self.spots[-1 - i][0]), ('dll', team), ('obj_owner', str(i)), ('message', name), ('kills', '50'), ('count', '99'), ('nextmap', self.name)]))
        return ents
    rough = {'chunk', 'brick', 'rubble', 'crater', 'sandbag', 'leaf', 'hedge', 'bark', 'mud', 'bank', 'straw', 'iron', 'tomb'}
    split = 0          # the axis that divides the map between the two teams
    zb = -400


def far(f):
    """The same plane from three points far apart: with four decimals, brushes that share it get the very same one."""
    n = f.n; u = np.cross(n, (0, 0, 1) if abs(n[2]) < .9 else (1, 0, 0)); u /= np.linalg.norm(u); v = np.cross(n, u); o = n * f.d
    g = Face([o + u * 1024, o, o + v * 1024], f.tex, f.rest)
    return g if g.n @ n > 0 else Face([o + v * 1024, o, o + u * 1024], f.tex, f.rest)


# ---------------------------------------------------------------- textures
def poly_area(p):
    if len(p) < 3: return 0.0
    return float(np.linalg.norm(sum(np.cross(p[i] - p[0], p[i + 1] - p[0]) for i in range(1, len(p) - 1)))) / 2


def lay(f, scale, angle=0):
    """The texture straight: s along the wall (level), t down it. On a floor, along the frame turned by angle."""
    n = f.n
    if abs(n[2]) > .97:
        a = math.radians(angle); s, t = np.array((math.cos(a), math.sin(a), 0)), np.array((math.sin(a), -math.cos(a), 0))
    else:
        s = np.array((-n[1], n[0], 0.0)); s /= np.linalg.norm(s); t = np.array((0, 0, -1.0)); t = t - n * (t @ n); t /= np.linalg.norm(t)
    f.set_std_vecs(s / scale, 0.0, t / scale, 0.0)


def fit(f, poly, size):
    """The texture once over the face, upright and not mirrored."""
    n = f.n
    if abs(n[2]) > .9:
        e = max(((poly[(i + 1) % len(poly)] - poly[i]) for i in range(len(poly))), key=np.linalg.norm); s = e / np.linalg.norm(e); t = np.cross(s, n) * (1 if n[2] < 0 else 1)
    else:
        s = np.array((-n[1], n[0], 0.0)); s /= np.linalg.norm(s); t = np.array((0, 0, -1.0)); t = t - n * (t @ n); t /= np.linalg.norm(t)
    a, b = poly @ s, poly @ t; ka, kb = size[0] / max(a.max() - a.min(), 1), size[1] / max(b.max() - b.min(), 1)
    f.rest = REST; f.set_std_vecs(s * ka, -a.min() * ka, t * kb, -b.min() * kb)
    if f.rest == REST: f.rest = '0 0 0 1.0 1'


_FS = None


def fs():
    global _FS
    if _FS is None:
        from q2bsp import PakFS
        _FS = PakFS(GAME, BASE)
    return _FS


def tex_size(name):
    if len(name) > 31: raise SystemExit('a .bsp takes 31 letters for a texture: ' + name)
    i = fs().wal_info(name)
    if not i: raise SystemExit('no texture ' + name)
    return i[:2]


# ---------------------------------------------------------------- compile
def run(cmd, cwd, quiet=True):
    r = subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, errors='replace'); tail = r.stdout.strip().splitlines()
    if r.returncode or not quiet: print('\n'.join(tail[-12:]))
    if r.returncode: raise SystemExit('%s failed (%d)' % (os.path.basename(cmd[0]), r.returncode))
    return r.stdout


def big_qbsp():
    """qbsp3 with 256 MB of stack: with the 1 MB it has, it dies on maps with many detail brushes."""
    src, dst = os.path.join(TOOLS, 'qbsp3.exe'), os.path.join(tempfile.gettempdir(), 'dday_qbsp3.exe')
    if not os.path.exists(dst):
        d = bytearray(open(src, 'rb').read()); struct.pack_into('<I', d, struct.unpack_from('<I', d, 0x3c)[0] + 24 + 72, 256 << 20); open(dst, 'wb').write(d)
    return dst


def luxels(bsp):
    """KB of light that arghrad will write (it stops at 2048), and the textures that take most."""
    from q2bsp import Bsp
    b = Bsp(bsp); use = {}
    for i, f in enumerate(b.faces):
        s, t, fl, _, name = b.texinfo[f[4]] if len(f) > 4 else b.texinfo[f[-1]]
        if fl & (SKY | WARP | NODRAW): continue
        P = b.face_verts(i); n = 3
        for q in (P @ np.array(s[:3]) + s[3], P @ np.array(t[:3]) + t[3]): n *= math.ceil(q.max() / 16 - 1e-4) - math.floor(q.min() / 16 + 1e-4) + 1
        use[name] = use.get(name, 0) + n
    return sum(use.values()) / 1024, sorted(use.items(), key=lambda x: -x[1])[:8]


def same_vis(bsp, old):
    """The visibility of old in bsp, when both are the same tree (a map compiled again with other faces or light): saves timvis3."""
    d, o = open(bsp, 'rb').read(), open(old, 'rb').read(); L, O = ([struct.unpack_from('<ii', x, 8 + 8 * i) for i in range(19)] for x in (d, o)); lump = lambda x, T, i: x[T[i][0]:T[i][0] + T[i][1]]
    tree = lambda x, T: (lump(x, T, 1), [lump(x, T, 4)[i:i + 24] for i in range(0, T[4][1], 28)], [lump(x, T, 8)[i:i + 20] for i in range(0, T[8][1], 28)], lump(x, T, 14))
    if tree(d, L) != tree(o, O) or not O[3][1]: return False
    v = lump(o, O, 3); at_ = len(d) + -len(d) % 4; d = bytearray(d + bytes(at_ - len(d)) + v); struct.pack_into('<ii', d, 8 + 8 * 3, at_, len(v)); open(bsp, 'wb').write(d); print('visibility of', os.path.basename(old)); return True


def compile_map(ents, folder, name, light=('-bounce', '3', '-chop', '256'), fast=False, dark=False):
    """Writes and compiles; arghrad finds its files from <...>/quake2/<game>/maps, so all of it happens there. Returns the .bsp.
    With vis=<a .bsp> in the command line it takes the visibility of that one, if the tree has not changed."""
    root = os.path.join(folder, 'quake2', 'ddmap'); maps = os.path.join(root, 'maps'); os.makedirs(maps, exist_ok=True); m = os.path.join(maps, name + '.map'); bsp = m[:-4] + '.bsp'
    write(m, ents, header=name + ' (tools/maps)'); out = run([big_qbsp(), m], maps)
    if 'leaked' in out.lower(): raise SystemExit('LEAK: see ' + m[:-4] + '.lin')
    d = open(bsp, 'rb').read(); L = [struct.unpack_from('<ii', d, 8 + 8 * i) for i in range(19)]
    n = dict(faces=L[6][1] // 20, texinfo=L[5][1] // 76, brushsides=L[15][1] // 4, brushes=L[14][1] // 12, planes=L[1][1] // 20, nodes=L[4][1] // 28, leafs=L[8][1] // 28, verts=L[2][1] // 12)
    print('  '.join('%s %d' % x for x in n.items()))
    for k, top in (('texinfo', 8192), ('brushsides', 49152), ('faces', 32767), ('brushes', 8192), ('leafs', 32767), ('verts', 65535)):
        if n[k] > top * .92: print('** %s: %d of %d **' % (k, n[k], top))
    names = {d[L[5][0] + i + 40:L[5][0] + i + 72].split(b'\0')[0].decode('latin-1').lower() for i in range(0, L[5][1], 76)}
    for t in ['pics/colormap.pcx'] + ['textures/%s.wal' % t for t in names]:
        p = os.path.join(root, *t.split('/'))
        if not os.path.exists(p):
            b = fs().read(t)
            if b is None: print('** missing', ascii(t)); continue
            os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(b)
    kb, most = luxels(bsp); print('light %d KB of 2048: %s' % (kb, '  '.join('%s %d' % (t, n / 1024) for t, n in most)))
    if kb > 2040: raise SystemExit('too much light data: coarser textures')
    old = [a[4:] for a in sys.argv if a.startswith('vis=')]
    if not (old and same_vis(bsp, old[0])):
        v = run([os.path.join(TOOLS, 'timvis3.exe')] + (['-fast'] if fast else []) + [bsp], maps); print('  '.join(x.strip() for x in v.splitlines() if 'average' in x.lower() or 'visdata' in x.lower()))
    if not dark: run([os.path.join(TOOLS, 'arghrad.exe')] + list(light) + [bsp], maps)
    d = open(bsp, 'rb').read(); print('light %d KB of 2048, %.1f MB' % (struct.unpack_from('<i', d, 8 + 8 * 7 + 4)[0] / 1024, len(d) / 1048576)); return bsp

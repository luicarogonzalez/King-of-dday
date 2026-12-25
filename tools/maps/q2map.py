"""Quake 2 .map reading/writing and brush geometry for the random map generator.

Reads QuArK 6.6 maps (faces tagged ;TX1/;TX2, whose three points also carry the
texture alignment for TXQBSP), WinBSPC decompiles and plain qbsp3 maps.

Faces keep their original text; moving a brush moves the three points, and for
faces in the standard Quake 2 projection the offset/rotation/scale are
recomputed so the texture stays put on the surface (texture lock).
"""
import math
import re

import numpy as np

EPS = 0.01

NUM = r'(-?\d+(?:\.\d+)?(?:[eE][-+]?\d+)?)'
FACE_RE = re.compile(r'\(\s*' + r'\s+'.join([NUM] * 3) + r'\s*\)\s*\(\s*' + r'\s+'.join([NUM] * 3) +
                     r'\s*\)\s*\(\s*' + r'\s+'.join([NUM] * 3) + r'\s*\)\s*("[^"]*"|\S+)\s*(.*)$')
GROUP_RE = re.compile(r';\s*(.+?:[gpeb]\[\d+\].*)$')
NUM_ONLY = re.compile(NUM)

SURF_LIGHT, SURF_SKY, SURF_NODRAW = 1, 4, 128
CONTENTS_SOLID, CONTENTS_LAVA, CONTENTS_SLIME, CONTENTS_WATER = 1, 8, 16, 32

# qbsp3 textures.c
BASEAXIS = [
    ((0, 0, 1), (1, 0, 0), (0, -1, 0)),    # floor
    ((0, 0, -1), (1, 0, 0), (0, -1, 0)),   # ceiling
    ((1, 0, 0), (0, 1, 0), (0, 0, -1)),    # west wall
    ((-1, 0, 0), (0, 1, 0), (0, 0, -1)),   # east wall
    ((0, 1, 0), (1, 0, 0), (0, 0, -1)),    # south wall
    ((0, -1, 0), (1, 0, 0), (0, 0, -1)),   # north wall
]


def cross3(a, b):
    """a x b for 3-vectors (np.cross is slow on single vectors)."""
    return np.array((a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]))


def fmt(v):
    r = round(v)
    if abs(v - r) < 1e-4:
        return str(int(r))
    return ('%.4f' % v).rstrip('0').rstrip('.')


def rot_matrix(k):
    """Rotation by k*90 degrees counter-clockwise around +Z."""
    c, s = [(1, 0), (0, 1), (-1, 0), (0, -1)][k % 4]
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]], float)


def texture_axis(n):
    best, bestaxis = 0, 0
    for i, (norm, _, _) in enumerate(BASEAXIS):
        dot = n[0] * norm[0] + n[1] * norm[1] + n[2] * norm[2]
        if dot > best + 1e-9:
            best, bestaxis = dot, i
    _, xv, yv = BASEAXIS[bestaxis]
    return np.array(xv, float), np.array(yv, float)


def first_axis(v):
    return 0 if v[0] else 1 if v[1] else 2


_REST = {}      # a face's texture parameters (Face.rest) -> _rest_info: maps share most of them


def _rest_info(rest):
    """(offset/rotation/scale, [contents, flags, value] as written, contents, flags) of texture parameters
    rest, read once per distinct text (faces ask for their contents and flags hundreds of thousands of
    times per map). contents / flags None: not a number (Face raises as it reads it)."""
    r = _REST.get(rest)
    if r is None:
        p = rest.split()
        vals = tuple([float(x) for x in p[:5]] + [0.0] * (5 - len(p[:5])))
        extra = tuple(p[5:8])
        try:
            c = int(extra[0]) if extra else 0
        except ValueError:
            c = None
        try:
            fl = int(extra[1]) if len(extra) >= 2 else 0
        except ValueError:
            fl = None
        if len(_REST) > 500000:
            _REST.clear()
        r = _REST[rest] = (vals, extra, c, fl)
    return r


class Face:
    __slots__ = ('pts', 'tex', 'rest', 'comment', 'n', 'd', '_fold')   # _fold: generate.fold_offsets

    def __init__(self, pts, tex, rest='0 0 0 1 1', comment=''):
        self.pts = np.asarray(pts, float).reshape(3, 3)
        self.tex = tex
        self.rest = rest
        self.comment = comment
        self.update_plane()

    def update_plane(self):
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = self.pts.tolist()
        ux, uy, uz, vx, vy, vz = ax - bx, ay - by, az - bz, cx - bx, cy - by, cz - bz
        # the cross product by hand: np.cross costs ~40 us a call on 3-vectors, and maps build thousands
        nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        ln = math.sqrt(nx * nx + ny * ny + nz * nz)
        if ln > 0:
            nx, ny, nz = nx / ln, ny / ln, nz / ln
        self.n = np.array((nx, ny, nz))
        self.d = nx * bx + ny * by + nz * bz

    @property
    def is_tx(self):
        return self.comment.startswith('TX')

    def tex_params(self):
        vals, extra, _, _ = _rest_info(self.rest)
        return list(vals), list(extra)

    def surf_flags(self):
        flags = _rest_info(self.rest)[3]
        return int(self.rest.split()[6]) if flags is None else flags

    def contents(self):
        c = _rest_info(self.rest)[2]
        return int(self.rest.split()[5]) if c is None else c

    def copy(self):
        return Face(self.pts.copy(), self.tex, self.rest, self.comment)

    def text(self):
        s = ' '.join('( %s %s %s )' % tuple(fmt(c) for c in p) for p in self.pts)
        s += ' %s %s' % (self.tex, self.rest)
        if self.comment:
            s += ' ;' + self.comment
        return s

    # standard projection -------------------------------------------------
    def std_vecs(self):
        """(A, sA, B, sB): texture s = A.p + sA, t = B.p + sB as qbsp3 computes them."""
        (xoff, yoff, rot, xs, ys), _ = self.tex_params()
        xs = xs or 1.0
        ys = ys or 1.0
        vecs = list(texture_axis(self.n))
        sv, tv = first_axis(vecs[0]), first_axis(vecs[1])
        if rot == 0: sinv, cosv = 0.0, 1.0
        elif rot == 90: sinv, cosv = 1.0, 0.0
        elif rot == 180: sinv, cosv = 0.0, -1.0
        elif rot == 270: sinv, cosv = -1.0, 0.0
        else:
            a = math.radians(rot)
            sinv, cosv = math.sin(a), math.cos(a)
        for v in vecs:
            ns = cosv * v[sv] - sinv * v[tv]
            nt = sinv * v[sv] + cosv * v[tv]
            v[sv], v[tv] = ns, nt
        return vecs[0] / xs, xoff, vecs[1] / ys, yoff

    def tex_vecs(self):
        """(A, sA, B, sB): texture s = A.p + sA, t = B.p + sB in texels, as the compiler maps this face.

        TXQBSP (QuArK) faces: with p - P0 = a (P1 - P0) + b (P2 - P0) in the plane,
        ;TX1 gives s = 128 b, t = -128 a and ;TX2 gives s = 128 a, t = -128 b
        (checked against compiled BSP texinfo of Unbase_pvm, all faces)."""
        if not self.is_tx:
            return self.std_vecs()
        P0, P1, P2 = self.pts
        e1, e2 = P1 - P0, P2 - P0
        Gi = np.linalg.inv(np.array([[e1 @ e1, e1 @ e2], [e1 @ e2, e2 @ e2]]))
        al = Gi[0, 0] * e1 + Gi[0, 1] * e2
        be = Gi[1, 0] * e1 + Gi[1, 1] * e2
        if self.comment.startswith('TX1'):
            S, T = 128 * be, -128 * al
        else:
            S, T = 128 * al, -128 * be
        return S, -S @ P0, T, -T @ P0

    def set_std_vecs(self, A, sA, B, sB):
        """Pick offset/rotation/scale whose projection matches s = A.p + sA, t = B.p + sB on this plane."""
        n = self.n
        xv, yv = texture_axis(n)
        sv, tv = first_axis(xv), first_axis(yv)
        k = 3 - sv - tv
        la = A[k] / n[k]
        lb = B[k] / n[k]
        A2 = A - la * n
        B2 = B - lb * n
        sA += la * self.d
        sB += lb * self.d
        a2 = np.array([A2[sv], A2[tv]])
        b2 = np.array([B2[sv], B2[tv]])
        best = None
        for sign in (1, -1):
            la2 = np.linalg.norm(a2)
            if la2 < 1e-9:
                return
            theta = math.atan2(sign * a2[1], sign * a2[0])
            xs = sign / la2
            w = np.array([math.sin(theta), -math.cos(theta)])
            proj = w @ b2
            if abs(proj) < 1e-9:
                continue
            ys = 1.0 / proj
            err = np.linalg.norm(b2 - w / ys)
            cand = (err, ys < 0, theta, xs, ys)
            if best is None or cand[:2] < best[:2]:
                best = cand
        if best is None:
            return
        _, _, theta, xs, ys = best
        deg = math.degrees(theta) % 360.0
        if abs(deg - round(deg)) < 0.01:
            deg = float(round(deg)) % 360.0
        _, extra = self.tex_params()
        # qbsp3 reads the shift and rotation with atoi(): write them rounded, not truncated
        vals = [fmt(round(sA)), fmt(round(sB)), fmt(round(deg) % 360), fmt(round(xs, 6)), fmt(round(ys, 6))] + extra
        self.rest = ' '.join(vals)

    def transformed(self, R, T):
        f = self.copy()
        f.pts = self.pts @ R.T + T
        if np.linalg.det(R) < 0:          # a mirror: the points the other way round keep the normal outward
            f.pts = f.pts[::-1].copy()
        f.update_plane()
        if not self.is_tx:
            A, sA, B, sB = self.std_vecs()
            # s'(p') = s(R^T (p' - T))
            A2, B2 = R @ A, R @ B
            f.set_std_vecs(A2, sA - A2 @ T, B2, sB - B2 @ T)
        return f


_TRIPLES = {}


def _triples(n):
    if n not in _TRIPLES:
        import itertools
        _TRIPLES[n] = np.array(list(itertools.combinations(range(n), 3)), dtype=np.intp)
    return _TRIPLES[n]


def axis_face(axis, sign, value, tex, rest='0 0 0 1 1'):
    """Face on plane coord[axis] == value, outward normal sign*e_axis."""
    a, b = [(1, 2), (2, 0), (0, 1)][axis]
    p1 = np.zeros(3)
    p1[axis] = value
    ea = np.zeros(3); ea[a] = 64
    eb = np.zeros(3); eb[b] = 64
    if sign < 0:
        ea, eb = eb, ea
    return Face([p1 + ea, p1, p1 + eb], tex, rest)


class Brush:
    def __init__(self, faces):
        self.faces = faces
        self._v = None
        self.kind = None    # 'shell' / 'roof' for walls the generator adds
        self.tile = -1      # index of the placed tile it belongs to

    def face_polygon(self, f):
        """Vertices of face f, counter-clockwise seen from outside (along f.n)."""
        v = self.verts()
        if not len(v):
            return v
        on = v[np.abs(v @ f.n - f.d) < EPS * 10]
        if len(on) < 3:
            return on[:0]
        c = on.mean(0)
        u = cross3(f.n, (0, 0, 1) if abs(f.n[2]) < 0.9 else (1, 0, 0))
        u /= np.linalg.norm(u)
        w = cross3(f.n, u)
        ang = np.arctan2((on - c) @ w, (on - c) @ u)
        return on[np.argsort(ang)]

    def verts(self):
        """Corners of the brush: every triple of planes solved at once, kept if inside all planes."""
        if self._v is None:
            v = np.zeros((0, 3))
            if len(self.faces) >= 4:
                N = np.array([f.n for f in self.faces])
                D = np.array([f.d for f in self.faces])
                idx = _triples(len(self.faces))
                M = N[idx]
                ok = np.abs(np.linalg.det(M)) >= 1e-6
                if ok.any():
                    P = np.linalg.solve(M[ok], D[idx[ok]][..., None])[..., 0]
                    P = P[np.all(P @ N.T - D <= EPS, axis=1)]
                    if len(P):
                        v = np.unique(np.round(P, 3), axis=0)
            self._v = v
        return self._v

    def bounds(self):
        """(lo, hi) of the corners, (None, None) without any; kept with them (read only: shared)."""
        v = self.verts()
        b = getattr(self, '_b', None)
        if b is None or b[0] is not v:
            if len(v):
                lo, hi = v.min(0), v.max(0)
                lo.flags.writeable = hi.flags.writeable = False
            else:
                lo = hi = None
            b = self._b = (v, lo, hi)
        return b[1], b[2]

    def valid(self, min_size=0.5):
        lo, hi = self.bounds()
        return lo is not None and len(self.verts()) >= 4 and np.all(hi - lo > min_size)

    def contents(self):
        c = 0
        for f in self.faces:
            c |= f.contents()
        return c

    def is_sky(self):
        return any(f.surf_flags() & SURF_SKY for f in self.faces)

    def cleaned(self):
        """Drop faces that no longer touch the brush (after clipping)."""
        v = self.verts()
        keep = []
        for f in self.faces:
            if np.sum(np.abs(v @ f.n - f.d) < EPS * 10) < 3:
                continue
            if any(np.allclose(f.n, g.n, atol=1e-5) and abs(f.d - g.d) < EPS for g in keep):
                continue   # qbsp3: "duplicate plane"
            keep.append(f)
        b = Brush(keep)
        return b if b.valid() else None

    def transformed(self, R, T):
        b = Brush([f.transformed(R, T) for f in self.faces])
        if self._v is not None:
            b._v = np.round(self._v @ R.T + T, 3)   # rigid motion: same corners, moved
        b.kind = self.kind
        return b

    def ref_face(self, n):
        """Face whose normal is closest to n (texture source for new faces)."""
        return max(self.faces, key=lambda f: f.n @ n)

    def clip_box(self, lo, hi):
        """Intersection with an axis-aligned box, or None."""
        blo, bhi = self.bounds()
        if blo is None or np.any(bhi <= lo + EPS) or np.any(blo >= hi - EPS):
            return None
        faces = list(self.faces)
        for axis in range(3):
            if blo[axis] < lo[axis] - EPS:
                faces.append(_clip(self, axis, -1, lo[axis]))
            if bhi[axis] > hi[axis] + EPS:
                faces.append(_clip(self, axis, 1, hi[axis]))
        if len(faces) == len(self.faces):
            return self
        return Brush(faces).cleaned()

    def subtract_box(self, lo, hi):
        """This brush minus an axis-aligned box: list of brushes (self if they don't overlap)."""
        blo, bhi = self.bounds()
        if blo is None or np.any(bhi <= lo + EPS) or np.any(blo >= hi - EPS):
            return [self]
        pieces = []
        rem = list(self.faces)
        for axis in range(3):
            for sign, value in ((-1, lo[axis]), (1, hi[axis])):
                # part beyond this box plane survives
                outside = Brush(rem + [_clip(self, axis, -sign, value)]).cleaned()
                if outside is not None:
                    pieces.append(outside)
                rem = rem + [_clip(self, axis, sign, value)]
                inner = Brush(rem)
                if not inner.valid():
                    return pieces
        return pieces


def _clip(brush, axis, sign, value):
    """New face for brush on plane coord[axis]==value keeping sign*coord <= sign*value."""
    n = np.zeros(3); n[axis] = sign
    ref = brush.ref_face(n)
    _, extra = ref.tex_params()
    return axis_face(axis, sign, value, ref.tex, ' '.join(['0 0 0 1 1'] + extra))


def box_brush(lo, hi, tex, rest='0 0 0 1 1', top=None, bottom=None):
    faces = []
    for axis in range(3):
        faces.append(axis_face(axis, -1, lo[axis], bottom if (axis == 2 and bottom) else tex, rest))
        faces.append(axis_face(axis, 1, hi[axis], top if (axis == 2 and top) else tex, rest))
    return Brush(faces)


class Entity:
    def __init__(self, keys=None, brushes=None):
        self.keys = list(keys or [])
        self.brushes = list(brushes or [])
        self.group = ''

    def get(self, k, default=None):
        for kk, v in self.keys:
            if kk == k:
                return v
        return default

    def set(self, k, v):
        for i, (kk, _) in enumerate(self.keys):
            if kk == k:
                self.keys[i] = (k, v)
                return
        self.keys.append((k, v))

    def delete(self, k):
        self.keys = [(kk, v) for kk, v in self.keys if kk != k]

    @property
    def classname(self):
        return self.get('classname', '')

    def origin(self):
        o = self.get('origin')
        return np.array([float(x) for x in o.split()[:3]]) if o else None


def parse(path):
    ents = []
    ent = None
    brush = None
    group = ''
    with open(path, encoding='latin-1') as fh:
        for raw in fh:
            line = raw.strip()
            if not line:
                continue
            if line.startswith(';') or (line.startswith('//') and brush is None):
                m = GROUP_RE.match(line)
                if m:
                    group = m.group(1)
                continue
            if line.startswith('{'):
                if ent is None:
                    ent = Entity()
                    ent.group = group
                else:
                    brush = []
                continue
            if line.startswith('}'):
                if brush is not None:
                    if brush:
                        ent.brushes.append(Brush(brush))
                    brush = None
                else:
                    ents.append(ent)
                    ent = None
                continue
            if line.startswith('"'):
                m = re.match(r'"([^"]*)"\s+"([^"]*)"', line)
                if m:
                    ent.keys.append((m.group(1), m.group(2)))
                continue
            if line.startswith('('):
                comment = ''
                if ';' in line:
                    line, comment = line.split(';', 1)
                if '//' in line:
                    line = line.split('//', 1)[0]
                m = FACE_RE.match(line.strip())
                if m:
                    g = m.groups()
                    tex = g[9].strip('"').strip().replace(' ', '_')   # TrenchBroom quotes names with spaces
                    rest = g[10].strip() or '0 0 0 1 1'
                    p = rest.split()
                    if not all(NUM_ONLY.fullmatch(x) for x in p):    # an editor wrote '∞' for a scale (toujane)
                        rest = ' '.join(x if NUM_ONLY.fullmatch(x) else '1' if i in (3, 4) else '0'
                                        for i, x in enumerate(p))
                    brush.append(Face([float(x) for x in g[:9]], tex, rest, comment.strip()))
    return ents


def write(path, ents, header=''):
    out = []
    if header:
        out += ['// ' + h for h in header.splitlines()]
    for e in ents:
        out.append('{')
        for k, v in e.keys:
            out.append('"%s" "%s"' % (k, v))
        for b in e.brushes:
            out.append('{')
            out += [f.text() for f in b.faces]
            out.append('}')
        out.append('}')
    with open(path, 'w', encoding='latin-1', newline='\n') as fh:
        fh.write('\n'.join(out) + '\n')

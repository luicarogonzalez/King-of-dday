"""Minimal Quake 2 BSP (v38) and PAK readers, used to check generated maps."""
import os
import re
import struct

import numpy as np

LUMP_ENTITIES, LUMP_PLANES, LUMP_VERTEXES, LUMP_NODES, LUMP_TEXINFO, LUMP_FACES = 0, 1, 2, 4, 5, 6
LUMP_LEAFS, LUMP_LEAFBRUSHES, LUMP_EDGES, LUMP_SURFEDGES, LUMP_MODELS, LUMP_BRUSHES, LUMP_BRUSHSIDES = \
    8, 10, 11, 12, 13, 14, 15


class Bsp:
    def __init__(self, path):
        data = open(path, 'rb').read()
        ident, version = struct.unpack_from('<4si', data, 0)
        if ident != b'IBSP' or version != 38:
            raise ValueError('%s: not a Quake 2 BSP' % path)
        lumps = [struct.unpack_from('<ii', data, 8 + 8 * i) for i in range(19)]

        def lump(i):
            ofs, ln = lumps[i]
            return data[ofs:ofs + ln]

        pl = lump(LUMP_PLANES)
        self.planes = [struct.unpack_from('<4fi', pl, o)[:4] for o in range(0, len(pl), 20)]
        vx = lump(LUMP_VERTEXES)
        self.verts = np.frombuffer(vx, '<f4').reshape(-1, 3).astype(float)
        ti = lump(LUMP_TEXINFO)
        self.texinfo = []
        for o in range(0, len(ti), 76):
            v = struct.unpack_from('<8f', ti, o)
            flags, value = struct.unpack_from('<ii', ti, o + 32)
            name = ti[o + 40:o + 72].split(b'\0')[0].decode('latin-1')
            self.texinfo.append((np.array(v[:4]), np.array(v[4:]), flags, value, name))
        ed = lump(LUMP_EDGES)
        self.edges = np.frombuffer(ed, '<u2').reshape(-1, 2)
        self.surfedges = np.frombuffer(lump(LUMP_SURFEDGES), '<i4')
        fc = lump(LUMP_FACES)
        self.faces = []
        for o in range(0, len(fc), 20):
            planenum, side, firstedge, numedges, texinfo = struct.unpack_from('<HhiHh', fc, o)
            self.faces.append((planenum, side, firstedge, numedges, texinfo))
        self.entities_text = lump(LUMP_ENTITIES).split(b'\0')[0].decode('latin-1')
        nd = lump(LUMP_NODES)
        self.nodes = [struct.unpack_from('<iii', nd, o) for o in range(0, len(nd), 28)]   # plane, front, back
        lf = lump(LUMP_LEAFS)
        self.leafs = [struct.unpack_from('<i', lf, o) + struct.unpack_from('<HH', lf, o + 24)
                      for o in range(0, len(lf), 28)]   # contents, firstleafbrush, numleafbrushes
        self.leafbrushes = np.frombuffer(lump(LUMP_LEAFBRUSHES), '<u2')
        md = lump(LUMP_MODELS)
        self.models = []
        for o in range(0, len(md), 48):
            v = struct.unpack_from('<9f3i', md, o)
            self.models.append({'mins': v[0:3], 'maxs': v[3:6], 'origin': v[6:9], 'headnode': v[9]})
        br = lump(LUMP_BRUSHES)
        self.brushes = [struct.unpack_from('<3i', br, o) for o in range(0, len(br), 12)]   # firstside, n, contents
        bs = lump(LUMP_BRUSHSIDES)
        self.brushsides = [struct.unpack_from('<Hh', bs, o) for o in range(0, len(bs), 4)]  # planenum, texinfo

    def model_brushes(self, m):
        """Brush indices of model m (0 = world), from the leaves under its head node."""
        out, stack = set(), [self.models[m]['headnode']]
        while stack:
            n = stack.pop()
            if n < 0:
                _, first, num = self.leafs[-1 - n]
                out.update(int(b) for b in self.leafbrushes[first:first + num])
                continue
            _, front, back = self.nodes[n]
            stack += [front, back]
        return sorted(out)

    def entities(self):
        """List of entities as lists of (key, value)."""
        import re
        ents, cur = [], None
        for tok in re.finditer(r'\{|\}|"([^"]*)"', self.entities_text):
            t = tok.group(0)
            if t == '{':
                cur, pending = [], None
            elif t == '}':
                ents.append(cur)
                cur = None
            elif cur is not None:
                if pending is None:
                    pending = tok.group(1)
                else:
                    cur.append((pending, tok.group(1)))
                    pending = None
        return ents

    def face_verts(self, i):
        _, _, first, num, _ = self.faces[i]
        out = []
        for se in self.surfedges[first:first + num]:
            e = self.edges[abs(se)]
            out.append(self.verts[e[0] if se >= 0 else e[1]])
        return np.array(out)

    def face_normal(self, i):
        planenum, side = self.faces[i][:2]
        n = np.array(self.planes[planenum][:3])
        return -n if side else n


def _usable(name, data):
    """False for a .wal whose header is not a texture's (size 1..4096, first mip inside the file)."""
    if not name.endswith('.wal'):
        return True
    if len(data) < 100:
        return False
    w, h = struct.unpack_from('<II', data, 32)
    ofs = struct.unpack_from('<I', data, 40)[0]
    return 0 < w <= 4096 and 0 < h <= 4096 and ofs + w * h <= len(data)


class PakFS:
    """Looks files up the way the Vortex client does (r1q2 qcommon/files.c FS_AddGameDirectory and
    FS_LoadPaks): game dirs in the order given (the mod first); in each, its .pak files before its loose
    files, every *.pak of it (pak<N>.pak by number, then the others by name: the last loaded is searched
    first). So pak0's e1u1/box3_7.wal wins over a loose copy, as in the game."""

    def __init__(self, *gamedirs):
        self.dirs = [d for d in gamedirs if d and os.path.isdir(d)]
        self.paks = []          # (path, index), in search order
        self.order = []         # ('pak', path, index) and ('dir', path), in search order
        for d in self.dirs:
            names = [f for f in os.listdir(d) if f.lower().endswith('.pak') and os.path.isfile(os.path.join(d, f))]
            numbered = sorted((int(m.group(1)), f) for f in names for m in [re.match(r'pak(\d+)\.pak$', f, re.I)] if m)
            others = sorted(f for f in names if not re.match(r'pak\d+\.pak$', f, re.I))
            for f in reversed([f for _, f in numbered] + others):
                p = os.path.join(d, f)
                try:
                    idx = self._index(p)
                except (OSError, struct.error, UnicodeDecodeError):
                    continue
                self.paks.append((p, idx))
                self.order.append(('pak', p, idx))
            self.order.append(('dir', d, None))

    @staticmethod
    def _index(path):
        with open(path, 'rb') as fh:
            ident, ofs, ln = struct.unpack('<4sii', fh.read(12))
            fh.seek(ofs)
            raw = fh.read(ln)
        idx = {}
        for o in range(0, len(raw), 64):
            name = raw[o:o + 56].split(b'\0')[0].decode('latin-1').lower()
            fofs, flen = struct.unpack_from('<ii', raw, o + 56)
            idx[name] = (fofs, flen)
        return idx

    def read(self, name):
        """The first copy of name in search order; for a .wal the first that is a texture (a web page saved
        as one by a client's HTTP download is skipped)."""
        name = name.replace('\\', '/').lower()
        for kind, path, idx in self.order:
            if kind == 'dir':
                p = os.path.join(path, name)
                if not os.path.isfile(p):
                    continue
                with open(p, 'rb') as fh:
                    data = fh.read()
            elif name in idx:
                ofs, ln = idx[name]
                with open(path, 'rb') as fh:
                    fh.seek(ofs)
                    data = fh.read(ln)
            else:
                continue
            if _usable(name, data):
                return data
        return None

    def names(self, prefix, ext):
        """Every name under prefix ending in ext (the part between), in the paks and the folders."""
        prefix, ext = prefix.lower(), ext.lower()
        out = set()
        for kind, path, idx in self.order:
            if kind == 'pak':
                out.update(n[len(prefix):-len(ext)] for n in idx if n.startswith(prefix) and n.endswith(ext))
                continue
            top = os.path.join(path, prefix)
            for d, _, files in os.walk(top):
                for f in files:
                    if f.lower().endswith(ext):
                        rel = os.path.relpath(os.path.join(d, f), top).replace('\\', '/')
                        out.add(rel[:-len(ext)].lower())
        return out

    def wal_info(self, tex):
        """(width, height, flags, contents, value) of textures/<tex>.wal, or None."""
        data = self.read('textures/%s.wal' % tex)
        if not data:
            return None
        w, h = struct.unpack_from('<II', data, 32)
        flags, contents, value = struct.unpack_from('<iii', data, 88)
        return w, h, flags, contents, value

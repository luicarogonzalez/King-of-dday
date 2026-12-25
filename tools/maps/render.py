"""Pictures of a compiled map without the game: every pixel's ray walks the BSP and takes texture x lightmap, with the
hires textures and the sky of D-Day; misc_md2 models are drawn over it.

    python render.py <map.bsp> <cams.json> <out.png> [--w 800] [--h 500] [--cols 2] [--gain 2.0]

cams.json: [[label, x, y, z of the eyes, pitch (> 0 looks down), yaw, fov (100)], ...]
"""
import io, json, math, os, struct, sys
import numpy as np
from numba import njit, prange
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from q2bsp import Bsp, PakFS
from kit import GAME, BASE
FS = None
def fs_():
    global FS
    FS = FS or PakFS(GAME, BASE)
    return FS
PAL = None
def picture(name):
    """(image as the client shows it, size in texels of the .wal, how much finer it is)"""
    global PAL
    fs = fs_()
    if PAL is None: PAL = np.frombuffer(fs.read('pics/colormap.pcx')[-768:], np.uint8).reshape(256, 3)
    d = fs.read('textures/%s.wal' % name)
    if d is None: print('missing', name); return np.full((16, 16, 4), 255, np.uint8), 16, 16, 1
    w, h = struct.unpack_from('<II', d, 32); o = struct.unpack_from('<I', d, 40)[0]
    for e in ('.tga', '.png', '.jpg'):
        q = fs.read('textures/' + name + e)
        if q:
            try: im = Image.open(io.BytesIO(q)).convert('RGBA')
            except Exception: continue
            k = 1 if w >= 256 or im.size[0] <= w else 2
            return np.asarray(im.resize((w * k, h * k), Image.LANCZOS)), w, h, k
    ix = np.frombuffer(d, np.uint8, w * h, o).reshape(h, w); a = PAL[ix].copy(); a[ix == 255] = PAL[ix[ix != 255]].mean(0) if (ix != 255).any() else 0
    return np.dstack([a, np.where(ix == 255, 0, 255).astype(np.uint8)]), w, h, 1

def offsets(ents, n):
    """Where each inline model stands: its entity's origin (func_rotating with an origin brush)."""
    out = np.zeros((n, 3))
    for e in map(dict, ents):
        if e.get('model', '').startswith('*') and e.get('origin'):
            out[int(e['model'][1:])] = [float(t) for t in e['origin'].split()]
    return out

def load(path, texroots):
    b = Bsp(path)
    data = open(path, 'rb').read()
    L = [struct.unpack_from('<ii', data, 8 + 8 * i) for i in range(19)]
    lump = lambda i: data[L[i][0]:L[i][0] + L[i][1]]
    nodes = np.frombuffer(lump(4), np.dtype([('p', '<i4'), ('c', '<i4', 2), ('b', '<i2', 6), ('ff', '<u2'), ('nf', '<u2')]))
    faces = np.frombuffer(lump(6), np.dtype([('p', '<u2'), ('s', '<i2'), ('fe', '<i4'), ('ne', '<i2'), ('ti', '<i2'), ('st', 'u1', 4), ('lo', '<i4')]))
    light = np.frombuffer(lump(7), np.uint8)
    planes = np.array([p[:4] for p in b.planes], np.float64)
    models = np.frombuffer(lump(13), np.dtype([('mi', '<f4', 3), ('ma', '<f4', 3), ('o', '<f4', 3), ('h', '<i4'), ('ff', '<i4'), ('nf', '<i4')]))
    texid, atlas, tw, th, to = {}, [], [], [], []
    off = 0; tk_ = []
    tix = np.zeros(len(b.texinfo), np.int32)
    tv = np.zeros((len(b.texinfo), 8)); fl = np.zeros(len(b.texinfo), np.int32)
    for i, (s, t, flags, val, name) in enumerate(b.texinfo):
        tv[i, :4] = s; tv[i, 4:] = t; fl[i] = flags
        if name not in texid:
            im, w, h, k = picture(name); tk_.append(k); w *= k; h *= k
            texid[name] = len(tw); tw.append(w); th.append(h); to.append(off); atlas.append(im.reshape(-1, 4)); off += w * h
        tix[i] = texid[name]
    atlas = np.concatenate(atlas).astype(np.float32)
    nf = len(faces)
    vstart = np.zeros(nf + 1, np.int32); V = []
    smin = np.zeros((nf, 2)); ext = np.zeros((nf, 2), np.int32)
    for i in range(nf):
        P = b.face_verts(i); V.append(P); vstart[i + 1] = vstart[i] + len(P)
        t = tv[faces['ti'][i]]
        s_ = P @ t[:3] + t[3]; t_ = P @ t[4:7] + t[7]
        for k, q in enumerate((s_, t_)):
            a, c = math.floor(q.min() / 16 + 1e-4) , math.ceil(q.max() / 16 - 1e-4)
            smin[i, k] = a * 16; ext[i, k] = c - a + 1
    V = np.concatenate(V)
    return dict(planes=planes, np_=nodes['p'].astype(np.int32), nc=nodes['c'].astype(np.int32), nff=nodes['ff'].astype(np.int32), nnf=nodes['nf'].astype(np.int32),
                fp=faces['p'].astype(np.int32), fs=faces['s'].astype(np.int32), fti=faces['ti'].astype(np.int32), flo=faces['lo'].astype(np.int32),
                vstart=vstart, V=V, smin=smin, ext=ext, tv=tv, fl=fl, tix=tix, tk=np.array(tk_, np.float64), tw=np.array(tw, np.int32), th=np.array(th, np.int32), to=np.array(to, np.int32),
                atlas=atlas, light=light, heads=models['h'].astype(np.int32), offs=offsets(b.entities(), len(models)), ents=b.entities())

@njit(cache=True)
def hit_face(f, px, py, pz, nx, ny, nz, vstart, V):
    """Is the point in one of the triangles that the client draws (a fan from the first corner)? With an edge test, a face in which
    qbsp3 repeats a corner looked like a hole, and in the game it is not."""
    a = vstart[f]; n = vstart[f + 1] - a; ax, ay, az = V[a, 0], V[a, 1], V[a, 2]
    for k in range(1, n - 1):
        b, c = a + k, a + k + 1; lo = hi = 0.0; X = (ax, V[b, 0], V[c, 0]); Y = (ay, V[b, 1], V[c, 1]); Z = (az, V[b, 2], V[c, 2]); ok = True
        for i in range(3):
            j = (i + 1) % 3; ex, ey, ez = X[j] - X[i], Y[j] - Y[i], Z[j] - Z[i]; qx, qy, qz = px - X[i], py - Y[i], pz - Z[i]; ln = math.sqrt(ex * ex + ey * ey + ez * ez)
            if ln < 1e-6: ok = False; break
            q = ((ey * qz - ez * qy) * nx + (ez * qx - ex * qz) * ny + (ex * qy - ey * qx) * nz) / ln; lo = min(lo, q); hi = max(hi, q)
        if ok and (lo > -.02 or hi < .02) and (hi > .05 or lo < -.05 or n == 3): return True
    return False

@njit(cache=True)
def trace(head, o, d, tmax, planes, np_, nc, nff, nnf, fp, fs_, vstart, V, sn, s0, s1):
    sp = 0
    sn[0] = head; s0[0] = 0.0; s1[0] = tmax; sp = 1
    while sp:
        sp -= 1
        n, t0, t1 = sn[sp], s0[sp], s1[sp]
        while n >= 0:
            p = np_[n]
            nx, ny, nz, D = planes[p, 0], planes[p, 1], planes[p, 2], planes[p, 3]
            da = nx * o[0] + ny * o[1] + nz * o[2] - D
            dd = nx * d[0] + ny * d[1] + nz * d[2]
            a, b = da + dd * t0, da + dd * t1
            if a >= 0 and b >= 0: n = nc[n, 0]; continue
            if a < 0 and b < 0: n = nc[n, 1]; continue
            t = -da / dd
            side = 0 if a >= 0 else 1
            # far side with this node's faces: pushed as (~node marker)
            sn[sp] = nc[n, 1 - side]; s0[sp] = t; s1[sp] = t1; sp += 1
            sn[sp] = -1000000 - n; s0[sp] = t; s1[sp] = t; sp += 1
            t1 = t; n = nc[n, side]
        if n <= -1000000:
            k = -1000000 - n
            px, py, pz = o[0] + d[0] * t0, o[1] + d[1] * t0, o[2] + d[2] * t0
            p = np_[k]
            nx, ny, nz = planes[p, 0], planes[p, 1], planes[p, 2]
            facing = nx * d[0] + ny * d[1] + nz * d[2] < 0
            for f in range(nff[k], nff[k] + nnf[k]):
                if (fs_[f] == 0) != facing: continue
                if hit_face(f, px, py, pz, nx, ny, nz, vstart, V): return f, t0
    return -1, tmax

@njit(parallel=True, cache=True)
def render(W, H, o, fwd, right, up, fx, fy, sky, heads, offs, planes, np_, nc, nff, nnf, fp, fs_, fti, flo, vstart, V, smin, ext, tv, fl, tix, tk, tw, th, to, atlas, light, inten):
    out = np.zeros((H, W, 4), np.float32)
    for y in prange(H):
        sn = np.zeros(512, np.int64); s0 = np.zeros(512); s1 = np.zeros(512); d = np.zeros(3)
        for x in range(W):
            a, b = (2 * (x + .5) / W - 1) * fx, (1 - 2 * (y + .5) / H) * fy
            for k in range(3): d[k] = fwd[k] + a * right[k] + b * up[k]
            ln = math.sqrt(d[0] ** 2 + d[1] ** 2 + d[2] ** 2)
            for k in range(3): d[k] /= ln
            oo = o.copy(); acc = np.zeros(3); left = 1.0; gone = 0.0
            for layer in range(24):
                best, bt, bh = -1, 16384.0, 0
                for hi in range(len(heads)):       # a mover with an origin stands off it by offs
                    f, t = trace(heads[hi], oo - offs[hi], d, bt, planes, np_, nc, nff, nnf, fp, fs_, vstart, V, sn, s0, s1)
                    if f >= 0 and t < bt: best, bt, bh = f, t, hi
                ti = fti[best] if best >= 0 else -1
                out[y, x, 3] = (gone + bt) * (d[0] * fwd[0] + d[1] * fwd[1] + d[2] * fwd[2])
                if best >= 0 and fl[ti] & 48 and not fl[ti] & 4 and layer < 23:
                    # glass: the texture as it is (no lightmap), a third or two thirds of it, over what is behind
                    px, py, pz = oo[0] - offs[bh, 0] + d[0] * bt, oo[1] - offs[bh, 1] + d[1] * bt, oo[2] - offs[bh, 2] + d[2] * bt
                    s = tv[ti, 0] * px + tv[ti, 1] * py + tv[ti, 2] * pz + tv[ti, 3]
                    t = tv[ti, 4] * px + tv[ti, 5] * py + tv[ti, 6] * pz + tv[ti, 7]
                    q = tix[ti]
                    c = to[q] + (int(math.floor(t * tk[q])) % th[q]) * tw[q] + int(math.floor(s * tk[q])) % tw[q]
                    al = (0.33 if fl[ti] & 16 else 0.66) * atlas[c, 3] / 255
                    for k in range(3):
                        acc[k] += left * al * atlas[c, k]
                        oo[k] += d[k] * (bt + 0.1)
                    left *= 1 - al
                    gone += bt + 0.1
                    continue
                if best < 0 or fl[ti] & 4:
                    # env cube
                    ax, ay, az = abs(d[0]), abs(d[1]), abs(d[2])
                    if ax >= ay and ax >= az: ff = 0 if d[0] > 0 else 1; m = ax
                    elif ay >= az: ff = 2 if d[1] > 0 else 3; m = ay
                    else: ff = 4 if d[2] > 0 else 5; m = az
                    q0, q1, q2 = d[0] / m, d[1] / m, d[2] / m
                    if ff == 0: s, t = -q1, q2
                    elif ff == 1: s, t = q1, q2
                    elif ff == 2: s, t = q0, q2
                    elif ff == 3: s, t = -q0, q2
                    elif ff == 4: s, t = -q1, -q0
                    else: s, t = -q1, q0
                    N = sky.shape[1]
                    i = min(max(int((1 - t) * .5 * N), 0), N - 1); j = min(max(int((s + 1) * .5 * N), 0), N - 1)
                    for k in range(3): out[y, x, k] = acc[k] + left * sky[ff, i, j, k]
                    break
                px, py, pz = oo[0] - offs[bh, 0] + d[0] * bt, oo[1] - offs[bh, 1] + d[1] * bt, oo[2] - offs[bh, 2] + d[2] * bt
                s = tv[ti, 0] * px + tv[ti, 1] * py + tv[ti, 2] * pz + tv[ti, 3]
                t = tv[ti, 4] * px + tv[ti, 5] * py + tv[ti, 6] * pz + tv[ti, 7]
                q = tix[ti]; w, h = tw[q], th[q]
                si, tj = int(math.floor(s * tk[q])) % w, int(math.floor(t * tk[q])) % h
                c = to[q] + tj * w + si
                # distant texels blur: average of a small footprint
                st = int(bt / (W * 1.3)) ; 
                r0 = g0 = b0 = 0.0; cnt = 0
                for jj in range(0, min(st, 8) + 1, 1 if st < 4 else 2):
                    for ii in range(0, min(st, 8) + 1, 1 if st < 4 else 2):
                        c = to[q] + ((tj + jj) % h) * w + (si + ii) % w
                        r0 += atlas[c, 0]; g0 += atlas[c, 1]; b0 += atlas[c, 2]; cnt += 1
                r0 /= cnt; g0 /= cnt; b0 /= cnt
                l0 = l1 = l2 = 255.0
                if flo[best] >= 0 and not fl[ti] & 8:
                    u, v = (s - smin[best, 0]) / 16, (t - smin[best, 1]) / 16
                    ew, eh = ext[best, 0], ext[best, 1]
                    iu, iv = int(u), int(v)
                    iu = min(max(iu, 0), ew - 1); iv = min(max(iv, 0), eh - 1)
                    iu1, iv1 = min(iu + 1, ew - 1), min(iv + 1, eh - 1)
                    fu, fv = u - iu, v - iv
                    l0 = l1 = l2 = 0.0
                    for (a_, b_, w_) in ((iu, iv, (1 - fu) * (1 - fv)), (iu1, iv, fu * (1 - fv)), (iu, iv1, (1 - fu) * fv), (iu1, iv1, fu * fv)):
                        c = flo[best] + 3 * (b_ * ew + a_)
                        l0 += light[c] * w_; l1 += light[c + 1] * w_; l2 += light[c + 2] * w_
                l0, l1, l2 = min(l0 * 2, 255), min(l1 * 2, 255), min(l2 * 2, 255)        # gl_modulate 2, as our client has it
                out[y, x, 0] = acc[0] + left * min(r0 * inten, 255) * l0 / 255
                out[y, x, 1] = acc[1] + left * min(g0 * inten, 255) * l1 / 255
                out[y, x, 2] = acc[2] + left * min(b0 * inten, 255) * l2 / 255
                break
    return out

def statues(im, ents, o, fwd, right, up, fx, fy):
    H, W = im.shape[:2]
    fs = fs_()
    for e in ents:
        e = dict(e)
        if e.get('classname') != 'misc_md2': continue
        d = fs.read(e['model'])
        if not d or d[:4] != b'IDP2': continue
        h = struct.unpack_from('<17i', d, 0)
        sw, sh_, fsz, nv, nst, nt, ofs_sk, ofs_st, ofs_t, ofs_f = h[2], h[3], h[4], h[6], h[7], h[8], h[11], h[12], h[13], h[14]
        q = ofs_f + int(e.get('frame', 0)) * fsz
        sc = np.array(struct.unpack_from('<3f', d, q)); tr = np.array(struct.unpack_from('<3f', d, q + 12))
        v = np.frombuffer(d, np.uint8, nv * 4, q + 40).reshape(-1, 4)[:, :3] * sc + tr
        if e.get('scale2x') == '1': v = v * 2
        a = math.radians(float(e.get('angle', 0))); c, s = math.cos(a), math.sin(a)
        v = v @ np.array([[c, s, 0], [-s, c, 0], [0, 0, 1]]) + np.array([float(t) for t in e['origin'].split()])
        st = np.frombuffer(d, '<i2', nst * 2, ofs_st).reshape(-1, 2)
        T = np.frombuffer(d, '<i2', nt * 6, ofs_t).reshape(-1, 6)
        sk = d[ofs_sk:ofs_sk + 64].split(b'\0')[0].decode()
        try: skin = np.asarray(Image.open(io.BytesIO(fs.read(sk))).convert('RGB').resize((sw, sh_)), np.float32)
        except Exception: skin = np.full((sh_, sw, 3), 120, np.float32)
        P = v - o; zc = P @ fwd
        X = (P @ right / zc / fx + 1) * W / 2; Y = (1 - P @ up / zc / fy) * H / 2
        for t in T:
            i = t[:3]
            if (zc[i] < 4).any(): continue
            x0, x1 = int(max(X[i].min(), 0)), int(min(X[i].max() + 1, W - 1)); y0, y1 = int(max(Y[i].min(), 0)), int(min(Y[i].max() + 1, H - 1))
            if x1 < x0 or y1 < y0: continue
            gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
            den = (Y[i[1]] - Y[i[2]]) * (X[i[0]] - X[i[2]]) + (X[i[2]] - X[i[1]]) * (Y[i[0]] - Y[i[2]])
            if abs(den) < 1e-9: continue
            b0 = ((Y[i[1]] - Y[i[2]]) * (gx - X[i[2]]) + (X[i[2]] - X[i[1]]) * (gy - Y[i[2]])) / den
            b1 = ((Y[i[2]] - Y[i[0]]) * (gx - X[i[2]]) + (X[i[0]] - X[i[2]]) * (gy - Y[i[2]])) / den
            b2 = 1 - b0 - b1
            zz = b0 * zc[i[0]] + b1 * zc[i[1]] + b2 * zc[i[2]]
            sub = im[y0:y1 + 1, x0:x1 + 1]
            ok = (b0 >= 0) & (b1 >= 0) & (b2 >= 0) & (zz < sub[:, :, 3] - .5)
            tc = st[t[3:]]
            uu = np.clip(b0 * tc[0, 0] + b1 * tc[1, 0] + b2 * tc[2, 0], 0, sw - 1).astype(int); vv = np.clip(b0 * tc[0, 1] + b1 * tc[1, 1] + b2 * tc[2, 1], 0, sh_ - 1).astype(int)
            sub[ok, :3] = np.minimum(skin[vv, uu][ok] * 2.2, 255) * np.array([.7, .7, .62]); sub[ok, 3] = zz[ok]

def main():
    bsp, cams, out = sys.argv[1:4]
    opt = dict(zip(sys.argv[4::2], sys.argv[5::2]))
    W, H, cols = int(opt.get('--w', 800)), int(opt.get('--h', 500)), int(opt.get('--cols', 2))
    m = load(bsp, [])
    name = dict(m['ents'][0]).get('sky', 'inland'); sky = []
    for suf in ('rt', 'lf', 'bk', 'ft', 'up', 'dn'):       # +x, -x, +y, -y, up, down
        q = next((fs_().read('env/' + name + suf + e) for e in ('.tga', '.pcx') if fs_().read('env/' + name + suf + e)), None)
        sky.append(np.asarray((Image.open(io.BytesIO(q)) if q else Image.new('RGB', (256, 256))).convert('RGB').resize((512, 512)), np.float32))
    sky = np.stack(sky); gain = float(opt.get('--gain', 2.0))
    cams = json.load(open(cams, encoding='utf-8'))
    ims = []
    for label, x, y, z, pitch, yaw, *fov in cams:
        p, a = math.radians(pitch), math.radians(yaw)
        f = np.array([math.cos(p) * math.cos(a), math.cos(p) * math.sin(a), -math.sin(p)])
        r = np.array([math.sin(a), -math.cos(a), 0.0]); u = np.cross(r, f)
        fx = math.tan(math.radians((fov[0] if fov else 100) / 2))
        im = render(W, H, np.array([x, y, z], float), f, r, u, fx, fx * H / W, sky, m['heads'], m['offs'], *[m[k] for k in
              ('planes', 'np_', 'nc', 'nff', 'nnf', 'fp', 'fs', 'fti', 'flo', 'vstart', 'V', 'smin', 'ext', 'tv', 'fl', 'tix', 'tk', 'tw', 'th', 'to', 'atlas', 'light')], gain)
        statues(im, m['ents'], np.array([x, y, z], float), f, r, u, fx, fx * H / W)
        im = Image.fromarray(np.clip(im[:, :, :3], 0, 255).astype(np.uint8))
        ImageDraw.Draw(im).text((8, 6), label, fill=(255, 225, 150), font=ImageFont.truetype('arialbd.ttf', 18))
        ims.append(im)
    rows = (len(ims) + cols - 1) // cols
    sh = Image.new('RGB', (W * cols, H * rows))
    for i, im in enumerate(ims): sh.paste(im, (i % cols * W, i // cols * H))
    sh.save(out); print('wrote', out, sh.size)

if __name__ == '__main__':
    main()

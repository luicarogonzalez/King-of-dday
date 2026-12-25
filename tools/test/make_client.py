"""Makes the folder of the client: the r1q2 of the owner, the base game and the D-Day files that are really here (the
Git LFS pointers are left out). client.ps1 runs it when the folder is not there; it can be run again.

    python make_client.py [client folder]

The MD3 models that D-Day Chile has for Q2PRO, with the name tris.md2, are left out: r1q2 stops with "unknown fileid".
Under all of them there is an MD2 model, the original one, in pak0.pak or in the folder.
"""
import os, shutil, struct, sys

QUAKE = r'D:\Quake 2'
DDAY = r'D:\2022\ddaychile\installer\Dday Normandy\dday'
OUT = sys.argv[1] if len(sys.argv) > 1 else r'D:\2022\dday-poc-client'
SKIP = {'maps', 'navigation', 'stats', 'save', 'ents'}
KEYS = {'6': 'mine', '7': 'wire', '8': 'mud', '9': 'hedgehog', 'c': 'bandage', 'n': 'skills', 'k': 'talents'}
CVARS = {'name': 'Soldier', 'skin': 'usa/usa', 'rate': '25000', 'msg': '0', 'hand': '0', 'fov': '90', 'cl_run': '1',
         'freelook': '1', 'crosshair': '0', 'sensitivity': '3', 'm_pitch': '0.022', 'vid_ref': 'gl', 'gl_modulate': '2',
         'gl_texturemode': 'GL_LINEAR_MIPMAP_LINEAR', 's_volume': '0.5', 'allow_download': '0'}


def copy(src, dst):
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if not os.path.exists(dst) or os.path.getsize(dst) != os.path.getsize(src):
        shutil.copy2(src, dst)


def head(path):
    with open(path, 'rb') as f:
        return f.read(24)


def pak_without_md3(src, dst):
    d = open(src, 'rb').read(); o, n = struct.unpack_from('<ii', d, 4); out = bytearray(12); table = b''
    for i in range(o, o + n, 64):
        a, z = struct.unpack_from('<ii', d, i + 56)
        if d[a:a + 4] != b'IDP3':
            table += d[i:i + 56] + struct.pack('<ii', len(out), z); out += d[a:a + z]
    out[:12] = b'PACK' + struct.pack('<ii', len(out), len(table))
    open(dst, 'wb').write(out + table)


for f in ('r1q2.exe', 'ref_gl.dll', 'jpeg62.dll', 'libpng16.dll', 'zlib1.dll', r'baseq2\pak0.pak', r'baseq2\pak1.pak', r'baseq2\pak2.pak'):
    copy(os.path.join(QUAKE, f), os.path.join(OUT, f))

files = pointers = md3 = 0
for root, dirs, names in os.walk(DDAY):
    rel = os.path.relpath(root, DDAY)
    if rel == '.':
        dirs[:] = [d for d in dirs if d not in SKIP]
    for f in names:
        src, dst = os.path.join(root, f), os.path.join(OUT, 'dday', rel, f)
        h = head(src)
        if h.startswith(b'version https://git-lfs'):
            pointers += 1
        elif h.startswith(b'IDP3'):
            md3 += 1
        elif f.lower().endswith('.pak'):
            os.makedirs(os.path.dirname(dst), exist_ok=True); pak_without_md3(src, dst); files += 1
        elif rel != '.' or f in ('autoexec.cfg', 'default.cfg'):
            copy(src, dst); files += 1
for m in ('dday1.bsp', 'dday2.bsp'):
    copy(os.path.join(DDAY, 'maps', m), os.path.join(OUT, 'dday', 'maps', m))

# the keys of D-Day and the new ones; its other lines are "seta", which r1q2 does not know
cfg = os.path.join(OUT, 'dday', 'config.cfg')
if not os.path.exists(cfg):
    binds = [l for l in open(os.path.join(DDAY, 'config.cfg')).read().splitlines() if l.startswith('bind ') and l.split()[1] not in KEYS]
    lines = binds + ['bind %s "%s"' % x for x in KEYS.items()] + ['set %s "%s"' % x for x in CVARS.items()]
    open(cfg, 'w', newline='\r\n').write('\n'.join(lines) + '\n')
print('%s: %i D-Day files, %i left out because they are not downloaded (LFS), %i MD3' % (OUT, files, pointers, md3))

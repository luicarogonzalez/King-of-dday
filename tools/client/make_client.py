"""Makes the folder of our own client from the pieces, and brings it up to date.

    python make_client.py <client folder> [--engine <folder with r1q2.exe and ref_gl.dll>] [--mod-only]

- Base game and D-Day files: hard links to the originals (they take no room), so nothing here may write into them.
- What r1q2 cannot read is left out or fixed: MD3 models named .md2 (under each of them there is the original MD2),
  broken maps, textures of more than 1024 pixels (made smaller), .pkz files (made .pak).
- The skins of weapons and objects of pak2.pak and pak9.pak are for Q2PRO: the first ones have their contrast already
  raised (r1q2 raises it again: burnt or black), the others belong to the MD3 models. The original .pcx is used.
- zz_mod.pak: what the mod and the client add. It loads the last one, so it goes over everything else.
--mod-only: only the program and zz_mod.pak, a few seconds. The config of the player is never touched.
"""
import argparse, io, os, struct, sys, zipfile
from concurrent.futures import ThreadPoolExecutor
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
MOD = os.path.dirname(os.path.dirname(HERE))
ENGINE = os.path.join(MOD, 'engine')
QUAKE = r'D:\Quake 2'
DDAY = r'D:\2022\ddaychile\installer\Dday Normandy\dday'
FOLDERS = {'env', 'maps', 'models', 'pics', 'players', 'shout', 'sound', 'sprites', 'textures'}
GOOD = {'.bsp', '.wal', '.jpg', '.png', '.tga', '.pcx', '.wav', '.md2', '.sp2'}
IMAGES = {'.jpg', '.png', '.tga'}
MAX = 1024                  # of a texture in ref_gl
Image.MAX_IMAGE_PIXELS = None


originals = set()           # .pcx of the models


def wrong_skin(pack, name):
    name = name.lower().replace('\\', '/')
    if not name.startswith(('models/weapons/', 'models/objects/')) or name[-4:] not in IMAGES or name[:-4] + '.pcx' not in originals:
        return False
    return pack in ('pak2.pak', 'pak9.pak') or name == 'models/weapons/usa/g_bhmg/skin.jpg'


def write(path, data):
    """never into the file that is there: it can be a hard link to an original"""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.new', 'wb') as f:
        f.write(data)
    os.replace(path + '.new', path)


def same(a, b):
    return os.path.exists(b) and os.path.samefile(a, b)


def link(src, dst):
    if same(src, dst):
        return
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    if os.path.exists(dst):
        os.remove(dst)
    try:
        os.link(src, dst)
    except OSError:         # another disk
        write(dst, open(src, 'rb').read())


def size(d, ext):
    """of an image, from its first bytes"""
    if ext == '.png' and d[:4] == b'\x89PNG':
        return struct.unpack('>II', d[16:24])
    if ext == '.tga' and len(d) > 18:
        return struct.unpack_from('<HH', d, 12)
    i = 2
    while ext == '.jpg' and i + 9 < len(d) and d[i] == 255:
        if d[i + 1] in (0xC0, 0xC1, 0xC2):
            return struct.unpack_from('>HH', d, i + 5)
        i += 2 + struct.unpack_from('>H', d, i + 2)[0]
    return 0, 0


def smaller(d, ext):
    im = Image.open(io.BytesIO(d)); im.load()
    im.thumbnail((MAX, MAX), Image.LANCZOS)
    out = io.BytesIO()
    if ext == '.jpg':
        im.convert('RGB').save(out, 'JPEG', quality=92)
    else:
        im = im if im.mode in ('RGB', 'RGBA', 'L') else im.convert('RGBA')
        im.save(out, 'PNG' if ext == '.png' else 'TGA')
    return out.getvalue()


def broken_map(d, whole):
    """a map this engine cannot open: other format, cut, or over the limits (d: at least the header)"""
    if len(d) < 160 or d[:4] != b'IBSP' or struct.unpack_from('<i', d, 4)[0] != 38:
        return True
    lumps = [struct.unpack_from('<ii', d, 8 + 8 * i) for i in range(19)]
    if any(o < 0 or n < 0 or o + n > whole for o, n in lumps):
        return True
    return lumps[6][1] // 20 > 32767 or lumps[13][1] // 48 > 1024 or lumps[14][1] // 12 > 8192


def check(name, d, whole, notes):
    """what to do with a file, from its first bytes: 'keep', 'skip' or 'shrink'"""
    ext = os.path.splitext(name)[1].lower()
    if ext == '.md2' and d[:4] != b'IDP2':
        notes.append(('model', name)); return 'skip'
    if ext == '.bsp' and broken_map(d, whole):
        notes.append(('map', name)); return 'skip'
    if ext in IMAGES and max(size(d, ext)) > MAX:
        return 'shrink'
    return 'keep'


def shrink(name, d, notes):
    try:
        d = smaller(d, os.path.splitext(name)[1].lower()); notes.append(('shrunk', name)); return d
    except Exception:
        notes.append(('image', name)); return None


def pak(path, files):
    """files: (name, bytes); the names of a pak have 55 letters at most"""
    table = b''
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.new', 'wb') as f:
        f.write(bytes(12)); n = 0
        for name, d in files:
            raw = name.replace('\\', '/').encode('latin-1')
            if len(raw) > 55:
                raise SystemExit('name too long for a pak: ' + name)
            table += raw.ljust(56, b'\0') + struct.pack('<ii', f.tell(), len(d)); f.write(d); n += 1
        where = f.tell(); f.write(table); f.seek(0); f.write(b'PACK' + struct.pack('<ii', where, len(table)))
    os.replace(path + '.new', path)
    return n


def clean(files, notes, pack=''):
    for name, d in files:
        if wrong_skin(pack, name):
            notes.append(('skin', name)); continue
        what = check(name, d, len(d), notes)
        if what == 'shrink':
            d = shrink(name, d, notes)
        if what != 'skip' and d is not None:
            yield name, d


def in_pak(path):
    with open(path, 'rb') as f:
        _, o, n = struct.unpack('<4sii', f.read(12)); f.seek(o); t = f.read(n)
        for i in range(0, n, 64):
            a, z = struct.unpack_from('<ii', t, i + 56); f.seek(a)
            yield t[i:i + 56].split(b'\0')[0].decode('latin-1'), f.read(z)


def in_zip(path):
    with zipfile.ZipFile(path) as z:
        for i in z.infolist():
            if not i.is_dir() and os.path.splitext(i.filename)[1].lower() in GOOD and len(i.filename) <= 55:
                yield i.filename, z.read(i)


def in_folder(root, folders):
    for top in folders:
        for r, _, names in os.walk(os.path.join(root, top)):
            for x in sorted(names):
                if os.path.splitext(x)[1].lower() in GOOD:
                    p = os.path.join(r, x); yield os.path.relpath(p, root), open(p, 'rb').read()


def loose(out, rel, notes):
    src, dst = os.path.join(DDAY, rel), os.path.join(out, 'dday', rel)
    if wrong_skin('', rel):
        notes.append(('skin', rel))
        if os.path.exists(dst):
            os.remove(dst)
        return
    if same(src, dst):
        return
    with open(src, 'rb') as f:
        d = f.read(65536)
    what = check(rel, d, os.path.getsize(src), notes)
    if what == 'keep':
        link(src, dst)
    elif what == 'shrink' and not os.path.exists(dst):
        d = shrink(rel, open(src, 'rb').read(), notes)
        if d is not None:
            write(dst, d)


def fresh(src, dst):
    return os.path.exists(dst) and os.path.getmtime(dst) >= max(os.path.getmtime(src), os.path.getmtime(__file__))


a = argparse.ArgumentParser(); a.add_argument('out'); a.add_argument('--engine', default=ENGINE + r'\Release')
a.add_argument('--mod-only', action='store_true'); a = a.parse_args()
notes = []

if not a.mod_only:
    for f in ('pak0.pak', 'pak1.pak', 'pak2.pak'):
        link(os.path.join(QUAKE, 'baseq2', f), os.path.join(a.out, 'baseq2', f))
    names = []
    for top in sorted(FOLDERS):
        for r, _, files in os.walk(os.path.join(DDAY, top)):
            names += [os.path.relpath(os.path.join(r, x), DDAY) for x in files if os.path.splitext(x)[1].lower() in GOOD]
    originals.update(n.lower().replace('\\', '/') for n in names if n.lower().endswith('.pcx'))
    originals.update(n.lower() for n, _ in in_pak(os.path.join(DDAY, 'pak0.pak')) if n.lower().endswith('.pcx'))
    with ThreadPoolExecutor(8) as ex:
        list(ex.map(lambda n: loose(a.out, n, notes), names))
    print('%i loose files' % len(names))
    for f in sorted(os.listdir(DDAY)):
        src = os.path.join(DDAY, f); base, ext = os.path.splitext(f)
        dst = os.path.join(a.out, 'dday', base.replace(' ', '_') + '.pak')
        if ext.lower() in ('.pak', '.pkz') and not fresh(src, dst):
            print('%s: %i files' % (f, pak(dst, clean((in_pak if ext.lower() == '.pak' else in_zip)(src), notes, f.lower()))))

for f in ('jpeg62.dll', 'libpng16.dll', 'zlib1.dll', 'ref_gl.dll', 'r1q2.exe'):
    p = os.path.join(a.engine, f)
    if not os.path.exists(p) and f not in ('ref_gl.dll', 'r1q2.exe'):       # the three of the images are never compiled
        p = os.path.join(QUAKE, f)
    write(os.path.join(a.out, f), open(p, 'rb').read())
files = {}
for root in (MOD, os.path.join(ENGINE, 'assets', 'dday')):
    for name, d in in_folder(root, ('models', 'pics', 'sound', 'env')):
        files[name.lower().replace('\\', '/')] = (name, d)
print('zz_mod.pak: %i files' % pak(os.path.join(a.out, 'dday', 'zz_mod.pak'), clean(files.values(), notes)))
for f in sorted(os.listdir(os.path.join(MOD, 'maps'))) if os.path.isdir(os.path.join(MOD, 'maps')) else ():       # our own maps
    if f.endswith('.bsp'):
        d, dst = open(os.path.join(MOD, 'maps', f), 'rb').read(), os.path.join(a.out, 'dday', 'maps', f)
        if not os.path.exists(dst) or open(dst, 'rb').read() != d:
            write(dst, d); print('maps/' + f)
for f in ('default.cfg', 'autoexec.cfg'):       # of the client, when it has them
    src = os.path.join(ENGINE, 'assets', 'dday', f)
    if os.path.exists(src):
        write(os.path.join(a.out, 'dday', f), open(src, 'rb').read())
for kind, text in (('shrunk', 'textures made smaller'), ('map', 'maps left out'), ('model', 'models left out'), ('image', 'images that cannot be read'), ('skin', 'skins for Q2PRO left out')):
    n = [x for k, x in notes if k == kind]
    if n:
        print('%s: %i%s' % (text, len(n), '' if kind in ('shrunk', 'skin') else ' (' + ', '.join(sorted(n)[:12]) + ')'))

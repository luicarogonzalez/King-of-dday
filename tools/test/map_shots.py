"""Pictures of a map in the real client, on a hidden desktop, and how fast it goes there.

    python map_shots.py <port> <gamex86_64.so> <work folder> <map.bsp> <cams.json> <client folder> [fps]

cams.json as in tools/maps/render.py: [[label, x, y, z of the eyes, pitch, yaw], ...]. The client folder is a copy of the client for tests
(tools/client/make_client.py): never the one of the player. One picture per place in <work folder>/shots, or with fps the timerefresh of each.
"""
import json, os, re, shutil, socket, subprocess, sys, time
sys.dont_write_bytecode = True
PORT, SO, WORK, BSP, CAMS, FOLDER, FPS = int(sys.argv[1]), sys.argv[2], os.path.abspath(sys.argv[3]), sys.argv[4], json.load(open(sys.argv[5])), os.path.abspath(sys.argv[6]), 'fps' in sys.argv[7:]
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); MAP = os.path.basename(BSP)[:-4]
if FOLDER.lower() == r'd:\2022\dday-client': raise SystemExit('that is the client of the player')
os.environ['DDAY_CLIENT'] = FOLDER; os.environ['SHOTS'] = os.path.join(WORK, 'shots'); os.makedirs(os.environ['SHOTS'], exist_ok=True); sys.path.insert(0, os.path.join(ROOT, 'engine', 'tools', 'test'))
from game import Game                                                              # noqa: E402


def rc(c, t=1):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(t); s.sendto(b'\xff\xff\xff\xffrcon pocpoc ' + c.encode(), ('127.0.0.1', PORT)); o = ''
    try:
        while True: o += s.recv(65536)[10:].decode('latin-1'); s.settimeout(.25)
    except OSError: pass
    return o


def put(src, dst):
    """never into the file that is there: it can be a hard link to the client of the player"""
    os.makedirs(os.path.dirname(dst), exist_ok=True); shutil.copyfile(src, dst + '.new'); os.replace(dst + '.new', dst)


run = os.path.join(WORK, 'run-%d' % PORT); put(BSP, os.path.join(FOLDER, 'dday', 'maps', MAP + '.bsp')); put(BSP, os.path.join(run, 'dday', 'maps', MAP + '.bsp')); os.utime(os.path.join(run, 'dday', 'maps', MAP + '.bsp'), (4e9, 4e9))     # newer than the one of maps/: server.sh leaves it
subprocess.Popen([r'C:\Program Files\Git\bin\bash.exe', os.path.join(ROOT, 'tools', 'test', 'server.sh'), str(PORT), '120', SO.replace('\\', '/'), run.replace('\\', '/'), '+set', 'afk_time', '0', '+set', 'cover', '0'], env=dict(os.environ, MAP=MAP))
for _ in range(60):
    if 'map' in rc('status'): break
    time.sleep(.3)
cfg = open(r'D:\2022\dday-client\dday\config.cfg', encoding='latin-1').read(); cfg = re.sub(r'(?m)^set (vid_fullscreen|gl_mode|name|soldier_pw|logfile) .*\n', '', cfg).replace('bind F5 "zz"', 'bind F5 "screenshot"')
c = os.path.join(FOLDER, 'dday', 'config.cfg'); open(c + '.new', 'w', encoding='latin-1', newline='\n').write(cfg + 'set name "Shots"\nset logfile "2"\nset soldier_asked "1"\n' + ('set cl_maxfps "1000"\nset r_maxfps "1000"\nset gl_swapinterval "0"\nbind F6 "timerefresh"\n' if FPS else '')); os.replace(c + '.new', c)
log = os.path.join(FOLDER, 'dday', 'qconsole.log')
if os.path.exists(log): os.remove(log)
W, H = 1280, 720; g = Game(FOLDER, W, H, args='+set cl_gun 0 +connect 127.0.0.1:%d' % PORT, desktop='ddmap%d' % PORT); sc = H * .85 / 299; x0 = (W - 488 * sc) / 2; y0 = (H - 299 * sc) / 2; ok = False
for _ in range(50):
    time.sleep(.5); ok = 'panel Class' in rc('sv panel 0')
    if ok: break
time.sleep(1); g.click(x0 + 54 * sc, y0 + 79 * sc); time.sleep(3.5); print('in the map' if ok else '** it did not get in', rc('sv soldier 0')[:80].strip())
for l, x, y, z, p, a, *_ in CAMS:
    rc('sv tele 0 %d %d %d %d %d' % (x, y, z - 22, a % 360, p)); time.sleep(.5)
    if FPS: g.key('F6'); time.sleep(2)
    else: g.shot(re.sub(r'\W', '_', l), .15)
g.quit(); subprocess.run(['docker', 'stop', '-t', '2', 'dd-test-%d' % PORT], capture_output=True)
t = open(log, encoding='latin-1', errors='replace').read() if os.path.exists(log) else ''
print('\n'.join(sorted({x.strip()[:150] for x in t.splitlines() if re.search(r"can't find|couldn't|could not|missing|not found|VirtualAlloc|ERROR|seconds \(", x, re.I)})[:30]))

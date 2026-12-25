"""Makes the routes of the bots for a map of maps/ (navigation/<map>.nav) with the game itself, and says what is wrong with it.

    python routes.py <port> <gamex86_64.so> <new run folder> <map> [more commands of the server console...]
"""
import os, shutil, socket, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); port, so, run, name = int(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]


def rc(c, t=25):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(t); s.sendto(b'\xff\xff\xff\xffrcon pocpoc ' + c.encode(), ('127.0.0.1', port)); o = ''
    try:
        while True: o += s.recv(65536)[10:].decode('latin-1'); s.settimeout(.4)
    except OSError: return o


os.makedirs(run, exist_ok=True)
p = subprocess.Popen([r'C:\Program Files\Git\bin\bash.exe', ROOT.replace('\\', '/') + '/tools/test/server.sh', str(port), '55', so, run, '+set', 'cover', '0'], env=dict(os.environ, MAP=name))
for _ in range(60):
    if 'map' in rc('status', .5): break
    time.sleep(.2)
else: print(open(run + '/server.log', errors='replace').read()[-800:])
print(rc('sv cover routes').split('----')[0]); nav = os.path.join(run, 'dday', 'navigation', name + '.nav')
if os.path.exists(nav): os.makedirs(os.path.join(ROOT, 'navigation'), exist_ok=True); shutil.copyfile(nav, os.path.join(ROOT, 'navigation', name + '.nav'))
for c in sys.argv[5:]: print(rc(c))
subprocess.run(['docker', 'stop', '-t', '2', 'dd-test-%d' % port], capture_output=True); p.wait(30)

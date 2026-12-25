"""Where people come in, in a free for all: how far from the others, whether somebody sees them, and whether it can be guessed.

    python tools/test/test_spawns.py <port> <gamex86_64.so> <new run folder> <map> [seconds]
Ten bots; each time one of them comes back, the positions of all are looked at with sv soldier.
"""
import sys, os, re, subprocess, time, socket, math, collections; HERE = os.path.dirname(os.path.abspath(__file__)); sys.dont_write_bytecode = True
port, so, run, m = int(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]; secs = float(sys.argv[5]) if len(sys.argv) > 5 else 45
def rc(c, t=5):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.settimeout(t); s.sendto(b'\xff\xff\xff\xffrcon pocpoc ' + c.encode(), ('127.0.0.1', port)); o = ''
    try:
        while True: o += s.recv(65536)[10:].decode('latin-1'); s.settimeout(.03)
    except OSError: return o
os.makedirs(run + '/dday', exist_ok=True); open(run + '/dday/b.cfg', 'w', newline='\n').write(''.join('set %s\n' % x for x in ('ffa 1', 'bots 1', 'alliedlevel 5', 'axislevel 5', 'timelimit 0')))
p = subprocess.Popen([r'C:\Program Files\Git\bin\bash.exe', HERE.replace('\\', '/') + '/server.sh', str(port), str(int(secs + 40)), so, run, '+exec', 'b.cfg'], env=dict(os.environ, MAP=m))
for _ in range(60):
    if 'map' in rc('status', 1): break
    time.sleep(.3)
ids = []; t = time.time()
while time.time() - t < 22 and len(ids) < 10: ids = [int(l.split()[0]) for l in rc('sv listplayers').split('\n') if l.split()[:1] and l.split()[0].isdigit()]; time.sleep(1)
hp, at, near, where = {}, {}, [], collections.Counter(); t = time.time()
while time.time() - t < secs:
    for k in ids:
        q = re.search(r'health (-?\d+)/.*origin (-?\d+) (-?\d+) (-?\d+)', rc('sv soldier %d' % k))
        if not q: continue
        h, o = int(q[1]), tuple(map(int, q.groups()[1:]))
        if h > 0 and hp.get(k, 1) <= 0: d = [math.dist(o, at[j]) for j in ids if j != k and hp.get(j, 0) > 0 and j in at]; near.append(min(d) if d else 9999); where[tuple(v // 64 for v in o)] += 1
        hp[k], at[k] = h, o
subprocess.run(['docker', 'stop', '-t', '2', 'dd-test-%d' % port], capture_output=True); p.wait(60); near.sort()
print('%s: %d came back in %d s, nearest player: worst %d, middle %d; %d different places, the most used %d times' % (m, len(near), secs, near[0] if near else 0, near[len(near) // 2] if near else 0, len(where), max(where.values()) if where else 0))

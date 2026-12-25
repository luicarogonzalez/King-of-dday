"""The cover (src/p_cover.c) on many maps: pieces, spots cut off, and how open each map is without and with it. Starts its own server.

    python tools/test/cover_maps.py <port> <gamex86_64.so> <new run folder> <map> [<map> ...]         one line for each map
ROLLS=10 before the command: ten times each one, cut off is the sum
"""
import sys,os,re,subprocess,time; sys.dont_write_bytecode=True; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE)
from player import Rcon
rolls=int(os.environ.get('ROLLS','1')); port,so,run,maps=int(sys.argv[1]),sys.argv[2],sys.argv[3],sys.argv[4:]; r=Rcon(port,'pocpoc')
import socket
def rc(c,t=20):
    s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.settimeout(t); s.sendto(b'\xff\xff\xff\xffrcon pocpoc '+c.encode(),('127.0.0.1',port)); o=''
    try:
        while True: o+=s.recv(65536)[10:].decode('latin-1'); s.settimeout(.25)
    except OSError: return o
p=subprocess.Popen([r'C:\Program Files\Git\bin\bash.exe',HERE.replace('\\','/')+'/server.sh',str(port),str(30+(6+2*rolls)*len(maps)),so,run,'+set','sv_allow_map','1'],env=dict(os.environ,MAP=maps[0],MAPS=' '.join(maps)))
for _ in range(80):
    if 'map' in r('status'): break
    time.sleep(.3)
for i,m in enumerate(maps):
    o=rc('map '+m) if i else ''; cut=0
    for _ in range(rolls-1): o+=rc('sv cover reroll'); v=rc('sv cover verify'); cut+=int((re.findall(r'(\d+) cut off',v) or [999])[0]); o+=v if ' 0 cut off' not in v else ''
    o+=rc('sv cover reroll')+rc('sv cover verify')+rc('sv cover measure')
    if m not in o: print('%-14s DOWN'%m,flush=True); break
    c=re.findall(r'Cover: (\d+) pieces \((\d+) entities\).*?(\d+) spots of floor, \d+ traces, (\d+) ms',o); v=sum(map(int,re.findall(r'(\d+) cut off',o))); q=re.findall(r'(with\w*): floor (\d+), sees (\d+), cover near (\d+)%, seen by ([\d.]+)%',o); no=re.findall(r'No:(.*)',o)
    print('%-14s'%m,('pieces %2s/%-3s floor %5s %4s ms | cut off %s | sees %4s -> %-4s near cover %3s%% -> %s%% seen by %5s%% -> %s%% |'%(*c[-1],v,q[0][2],q[1][2],q[0][3],q[1][3],q[0][4],q[1][4]) if c and len(q)==2 else 'nothing: '+o[-200:].replace('\n',' ')),(no or [''])[-1][:110],flush=True)
subprocess.run(['docker','stop','-t','2','dd-test-%d'%port],capture_output=True); p.wait(20)

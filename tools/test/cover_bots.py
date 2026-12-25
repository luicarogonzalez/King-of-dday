"""Do the bots still fight with the cover? Ten of them, some seconds in each map: deaths, and how much of the time the living ones do not move.

    python tools/test/cover_bots.py <port> <gamex86_64.so> <new run folder> <cover 0|1> <seconds> <map> [<map> ...]          one line for each map
"""
import sys,os,re,subprocess,time,socket,math; sys.dont_write_bytecode=True; HERE=os.path.dirname(os.path.abspath(__file__))
port,so,run,cover,secs,maps=int(sys.argv[1]),sys.argv[2],sys.argv[3],sys.argv[4],float(sys.argv[5]),sys.argv[6:]
def rc(c,t=15):
    s=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.settimeout(t); s.sendto(b'\xff\xff\xff\xffrcon pocpoc '+c.encode(),('127.0.0.1',port)); o=''
    try:
        while True: o+=s.recv(65536)[10:].decode('latin-1'); s.settimeout(.06)
    except OSError: return o
os.makedirs(run+'/dday',exist_ok=True); tdm=os.environ.get('TDM','0'); open(run+'/dday/b.cfg','w',newline='\n').write(''.join('set %s\n'%x for x in ('ffa %d'%(tdm=='0'),'tdm '+tdm,'tdm_count_bots 1','bots 1','alliedlevel 5','axislevel 5','sv_allow_map 1','cover '+cover,'timelimit 0')))
p=subprocess.Popen([r'C:\Program Files\Git\bin\bash.exe',HERE.replace('\\','/')+'/server.sh',str(port),str(int(40+(secs+25)*len(maps))),so,run,'+exec','b.cfg'],env=dict(os.environ,MAP=maps[0],MAPS=' '.join(maps)))
for _ in range(60):
    if 'map' in rc('status',1): break
    time.sleep(.3)
for i,m in enumerate(maps):
    if i: rc('map '+m)
    t=time.time(); ids=[]
    while time.time()-t<22 and len(ids)<10: ids=[int(l.split()[0]) for l in rc('sv listplayers').split('\n') if l.split()[:1] and l.split()[0].isdigit()]; time.sleep(1)
    time.sleep(3); last={}; still=moves=dead=0; alive={}; t=time.time()
    while time.time()-t<secs:
        for k in ids:
            q=re.search(r'health (-?\d+)/.*origin (-?\d+) (-?\d+) (-?\d+)',rc('sv soldier %d'%k))
            if not q: continue
            hp=int(q[1]); at=tuple(map(int,q.groups()[1:]))
            if hp<=0:
                dead+=alive.get(k,False); alive[k]=False; last.pop(k,None); continue
            alive[k]=True
            if k in last and time.time()-last[k][0]>=2.5: moves+=1; still+=math.dist(at,last[k][1])<24; last[k]=(time.time(),at)
            last.setdefault(k,(time.time(),at))
        time.sleep(.2)
    print('%-13s cover %s: %2d bots, %3d deaths in %d s, still %2d%% of %d looks'%(m,cover,len(ids),dead,secs,100*still/max(1,moves),moves),flush=True)
subprocess.run(['docker','stop','-t','4','dd-test-%d'%port],capture_output=True); p.wait(20); log=open(run+'/server.log',encoding='latin-1').read(); print('errors:',re.findall(r'(?im)^.*(?:error|overflow|bad ).*$',log)[:5])

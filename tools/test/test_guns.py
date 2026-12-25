"""Measures the weapon of a class of both nations in the game and compares it with the table of p_guns.c. One server,
one class each time (a minute or two), with a new run folder:

    tools/test/server.sh <port> 200 <so> <run> +set sv_iplimit 16 +set afk_time 0 &     python tools/test/test_guns.py <port> <class 1-9> [dday]

Each shooter empties a magazine on the chest of a target that stands still, at 300 and at 860 units: damage, shots per
second, how many bullets the weapon itself sends out of the body (nobody pulls the mouse down against the recoil), and the reload. For the launchers and the sniper, the
time of the whole cycle. To see other nations, put them in "dll" of the two info_team_start of <run>/dday/ents/dday2_ffa.ent.
"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
import gun_balance as gb
port,cls=int(sys.argv[1]),int(sys.argv[2]); dday='dday' in sys.argv; r=Rcon(port,'pocpoc'); LANE=(437,1191,16)
NAMES=['Infantry','Officer','Light Gunner','Heavy Gunner','Sniper','Airborne','Engineer','Medic','Flamethrower']
class Shooter(Player):
    """keeps what each frame says, also the ones that come with a reliable message: who is being hit gets one every time"""
    def __init__(s,name): super().__init__(port,name); s.rec=[]; s.gun=0; s.fov=90; s.vz=20
    def ps(s,m,i):
        super().ps(m,i); f,=struct.unpack_from('<H',m,i); i+=2
        for b,n in ((1,1),(2,6),(4,6),(8,1),(16,1),(32,2),(64,6)): i+=n if f&b else 0
        if f&128: s.vz=struct.unpack_from('<3b',m,i)[2]/4; i+=3
        for b,n in ((256,6),(512,3),(4096,1)): i+=n if f&b else 0
        if f&8192: s.gun=m[i]; i+=7
        if f&1024: i+=4
        if f&2048: s.fov=m[i]
        s.rec.append((s.frame,s.stats[1],s.stats[3]))
    def pump(s):
        k=s.k; late=[]
        class Tap:
            def recv(_,n):
                d=k.recv(n); a,=struct.unpack_from('<I',d) if len(d)>8 else (0,)
                if a!=0xffffffff and a>>31 and (a&0x7fffffff)>s.inseq: late.append(d[8:])
                return d
        s.k=Tap()
        try: super().pump()
        finally: s.k=k
        for m in late:
            i=m.find(b'\x14')
            while 0<=i<len(m)-12:
                f,_,_,n=struct.unpack_from('<iiBB',m,i+1)
                if s.frame<f<s.frame+40 and m[i+11+n:i+12+n]==b'\x11': s.frame=f; s.ps(m,i+12+n); break
                i=m.find(b'\x14',i+1)
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear')        # the places of the test have to be free
for c in ('level_max 40','level_health 700','gun_dday %d'%dday): r('set '+c)
P=[]
def join(name,c):
    p=Shooter(name).connect(); P.append(p); run(P,15,lambda: 'Choose a Class' in p.menu); run(P,.3); w=p.menu.split(' | '); p.weap=w[w.index('Choose a Class')+c][13:].strip(); pick(P,p,0,0,c-1); p.log.clear(); run(P,12,lambda: any('Your class' in x for x in p.log)); return p
t=join('Target',1); join('Other',8); A=[join('Ann',cls),join('Bob',cls)]; run(P,4.2)
I={w[1].strip():int(w[0]) for w in (l.split(None,1) for l in r('sv listplayers').split('\n')) if len(w)==2 and w[0].isdigit()}; r('sv givexp %d 900000'%I['Target'])
tele=lambda p,x,y,z: r('sv tele %d %g %g %g'%(I[p.name],x,y,z)); heal=lambda p: r('sv hurt %d %d 0 58 1'%(I['Target'],I[p.name]))
def look(p,h=36.5): d=[t.org[0]-p.org[0],t.org[1]-p.org[1],t.org[2]-24+h-p.org[2]-p.vz]; p.yaw=math.degrees(math.atan2(d[1],d[0])); p.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1])))
def aimed(p,on,secs=6):
    e=time.time()+secs; n=0
    while time.time()<e and (p.fov<84)!=on:
        if n%6==0 and not p.q and not p.buf: p.cmd('scope')
        n+=1; run(P,.05)
    run(P,.3)
def trigger(p):
    """as fast as the weapon lets a player who does it well"""
    if cls==1 and not re.search('M1 G|SVT',p.weap): j='Aris' in p.weap; p.btn=int((17<=p.gun<=(29 if j else 56) or p.gun>=(73 if j else 99)) and not p.btn)
    elif cls==1 or 'Gewehr' in p.weap: p.btn=1-p.btn
    else: p.btn=1
def magazine(p,secs=11):
    """(chest damage, shots/s, part that lands, rounds)"""
    heal(p); run(P,.4); full=t.stats[1]; look(p); run(P,.5); look(p); run(P,.2); t.rec.clear(); p.rec.clear(); n0=p.stats[3]; e=time.time()+secs; h=time.time()+1
    while p.stats[3]>0 and time.time()<e:
        trigger(p); run(P,.05)
        if cls==4: look(p)          # the heavy guns push him back
        if cls==4 and time.time()>h: heal(p); h=time.time()+1        # a head shot of these takes a hundred times more
    p.btn=0; run(P,.5); S=[(b[0],a[2]-b[2]) for a,b in zip(p.rec,p.rec[1:]) if b[2]<a[2]]; H=[a[1]-b[1] for a,b in zip(t.rec,t.rec[1:]) if b[1]<a[1]]
    if len(S)<2: return None
    n=sum(x[1] for x in S); one=min(H) if H else 0; one=[x for x in H if x<1.6*one]; one=max(set(one),key=one.count) if one else 0
    hits=sum(max(1,round(x/one)) if x<9*one else 1 for x in H) if cls in (1,4) else (full-t.stats[1])/max(one,1)
    return one,(n-S[-1][1])/((S[-1][0]-S[0][0])/10),min(1,hits/n) if one else 0,n0
def reload(p):
    aimed(p,False,2); b=p.stats[3]; p.cmd('reload'); run(P,.15); f=p.frame; run(P,8,lambda: p.stats[3]>b); return (p.frame-f)/10+.1 if p.stats[3]>b else 0
def cycle(p,shots=5):
    """frames between shots of somebody who does everything at once"""
    F=[]; last=p.stats[3]; k=0; e=time.time()+22
    while len(F)<shots and time.time()<e:
        up=p.fov<=40 if cls==5 else p.fov<84; k+=1; p.btn=0; free=not p.q and not p.buf and k%2==0
        if p.stats[3]<last: F.append(p.frame)
        last=p.stats[3]
        if last==0:
            if cls==5: break
            if free: p.cmd('reload')
        elif up: p.btn=1
        elif free: p.cmd('scope')
        run(P,.03)
    p.btn=0; run(P,.4); g=[b-a for a,b in zip(F,F[1:])]; return 10*len(g)/sum(g) if g else 0
T=gb.table({}); ids={x.split(':')[0] for c,l in gb.CLASSES if c==NAMES[cls-1] for x in l.split()}
for p in A:
    tele(p,*LANE); p.yaw=180; p.pitch=-50; run(P,.4)
    if cls in (4,7): p.cmd('stance'); run(P,.6)
    if cls in (5,7): print('%-14s %-16s %.2f shots/s, reload %.1f s, rounds %d x%d'%(NAMES[cls-1],p.weap,cycle(p),reload(p),p.stats[3],p.stats[5]),flush=True)
    else:
        M=[]; p.cmd('reload'); run(P,4.5) if p.stats[3]<8 else None; mags=p.stats[5]
        for dist in (300,860):
            tele(t,LANE[0]-dist,LANE[1],LANE[2]); run(P,.4); K=[]
            for _ in range(2 if cls==1 and dist>300 else 1): aimed(p,cls!=9); m=magazine(p); q=reload(p); K+=[m] if m else []
            M.append(((K[0][0],sum(m[1] for m in K)/len(K),sum(m[2] for m in K)/len(K),K[0][3]) if K else None,q))
        ok=[m for m in M if m[0]]
        if ok: print('%-14s %-16s chest %3d, %5.2f shots/s, reload %.1f s, rounds %3d x%d, land %s'%(NAMES[cls-1],p.weap,ok[0][0][0],sum(m[0][1] for m in ok)/len(ok),max(m[1] for m in ok),ok[0][0][3],mags,'  '.join('%du %3.0f%%'%(d,100*m[0][2]) if m[0] else '%du ?'%d for d,m in zip((300,860),M))),flush=True)
    tele(p,-300,1100,60)
for i in sorted(ids): g=gb.Gun(i,NAMES[cls-1],T,dday); print('  table: %-13s chest %3d, %5.2f shots/s, reload %.1f s, rounds %3d x%d, land 300u %3.0f%%  860u %3.0f%%'%(i,g.dmg*2,g.per_s,g.rel,g.mag,g.mags,100*g.lands(300,made_up=0).mean(),100*g.lands(860,made_up=0).mean()))
for p in P: p.cmd('disconnect')
run(P,.4)

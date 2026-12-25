"""Does the cover (src/p_cover.c) cover? With headless players. Start a server first, with a new run folder:

    tools/test/server.sh <port> 100 <so> <run> +set sv_iplimit 16 +set afk_time 0 &     python tools/test/test_cover.py <port>

A wall of sandbags of the map, an Engineer on one side of it and somebody lying right behind: rockets and bullets that hit the wall do nothing to him,
the same ones without the wall do. And no mine can be laid inside of a piece.
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); r=Rcon(port,'pocpoc'); fails=0
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
def pieces(): return [(n.strip(),float(x),float(y),float(z),int(w)) for n,x,y,z,w in re.findall(r'(?m)^ ?\d+ (.{18}) +(-?\d+) +(-?\d+) +(-?\d+) yaw +(\d+)',r('sv cover'))]
P=[]
for n in ('Eng','Vic','Inf'): P.append(Player(port,n).connect()); run(P,.3)
enter(P,[7,1,1]); r('set level_health 45'); [r('sv givexp %d 210000'%i) for i in range(3)]; run(P,3.6); E,V,I=P
hp=lambda i: int(re.search(r'health (-?\d+)',r('sv soldier %d'%i))[1]); org=lambda i: tuple(map(int,re.search(r'origin (-?\d+) (-?\d+) (-?\d+)',r('sv soldier %d'%i)).groups()))
def tele(i,x,y,z): r('sv tele %d %d %d %d'%(i,x,y,z)); run(P,.25)
def aim(p,at,h): d=[at[0]-p.org[0],at[1]-p.org[1],at[2]+h-p.org[2]-20]; p.yaw=math.degrees(math.atan2(d[1],d[0])); p.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1])))
done=False
for t in range(12):                     # one with room on both sides
    L=[q for q in pieces() if q[0] in ('sandbags','sandbag wall')]
    for n,x,y,z,w in L:
        a=math.radians(w+90); f=(math.cos(a),math.sin(a)); near=(x-f[0]*40,y-f[1]*40,z+26); far=(x+f[0]*230,y+f[1]*230,z+30); tele(1,*near); tele(0,*far); run(P,.4)
        if math.dist(org(1)[:2],near[:2])>6 or math.dist(org(0)[:2],far[:2])>6 or abs(org(0)[2]-z-24)>10 or abs(org(1)[2]-z-24)>10: continue
        done=True; break
    if done: break
    r('sv cover reroll'); run(P,.3)
if not done: raise SystemExit('no wall with room around')
print('   ',n,'at',x,y,z,'yaw',w); V.cmd('stance'); V.cmd('stance'); E.cmd('stance'); run(P,.8)
def rocket(h):
    tele(2,x+f[0]*600,y+f[1]*600,z+400); r('sv hurt 1 0 0 58 1'); aim(E,(x,y,z),h); run(P,.3); E.cmd('scope'); run(P,1.2); aim(E,(x,y,z),h); a=hp(1); m0=E.stats[3]
    for _ in range(24): E.btn=1-E.btn; run(P,.1)
    E.btn=0; run(P,1); fired=E.stats[3]<m0 or True; b=hp(1); E.cmd('reload'); run(P,3.5); return a-b,m0
def shots(h):
    tele(2,x+f[0]*200,y+f[1]*200,z+30); r('sv hurt 1 2 0 58 1'); run(P,.3); aim(I,(x-f[0]*40,y-f[1]*40,z),h); run(P,.3); a=hp(1); n0=I.stats[3]
    for _ in range(40): aim(I,(x-f[0]*40,y-f[1]*40,z),h); I.btn=1-I.btn; run(P,.06)
    I.btn=0; run(P,.4); b=hp(1); I.cmd('reload'); run(P,3.2); return a-b,n0-I.stats[3]
walls=(rocket(12),shots(8)); E.take(); r('sv cover clear'); run(P,.4); tele(1,*near); tele(0,*far); run(P,.4); open_=(rocket(-2),shots(8))
check('a rocket against the wall: nothing to who is behind it; without the wall, yes',walls[0][0]==0 and open_[0][0]>20,walls[0],open_[0])
check('nor the bullets; without the wall, yes',walls[1][0]==0 and open_[1][0]>20,walls[1],open_[1])
r('sv cover reroll'); r('mine_delay 0'); run(P,.5); I.cmd('skills'); I.cmd('invuse'); I.cmd('putaway'); run(P,.6); inside=laid=0
B=[tuple(map(float,m)) for m in re.findall(r'(-?\d+) +(-?\d+) +(-?\d+) yaw',r('sv cover'))]
for bx,by,bz in B[:8]:
    tele(2,bx-70,by,bz+30); I.yaw=0; run(P,.45); I.cmd('mine'); run(P,.35)
    for m in re.findall(r'(?m)^landmine \S+ at (-?\d+) (-?\d+) (-?\d+)',r('sv traps 2')): laid+=1; inside+=abs(float(m[0])-bx)<14 and abs(float(m[1])-by)<14 and abs(float(m[2])-bz)<30
check('no mine inside of a piece',inside==0,inside,'of',laid)
print('FAILS',fails)

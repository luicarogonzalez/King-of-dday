"""What each class has for free (p_talents.c, CLASSES): its health and what it does better. Start a server first, with a new run folder:

    tools/test/server.sh <port> 100 <so> <run> +set sv_iplimit 16 +set afk_time 0 &       python tools/test/test_classes.py <port> <test> [<test> ...]

numbers  health of the nine at levels 0 and 20, what each one is told, and the cvar changed and wrong
hits     Heavy Gunner, Light Gunner, Airborne: with "sv hurt"
wait     Engineer and Medic
reload   Infantry
hip      Officer: what lands without aiming
fire     Flamethrower and Sniper: how far the flames go, and the volume of the steps
bots     (needs +set bots 1) they have the health of their class
GAIN and TEXT are the defaults. What is hard to see with them is also measured with another gain.
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); r=Rcon(port,'pocpoc'); X,Y,Z=-233,793,17; bad=0
NAMES=['','infantry','officer','light_gunner','heavy_gunner','sniper','airborne','engineer','medic','flamethrower']
HEALTH=[0,100,100,110,120,80,90,110,100,120]
GAIN=[0,.12,.15,.45,.12,.65,.33,.47,.8,.5]
TEXT=['','12% faster reload','15% less spread from the hip','Who you hit is 45% slower for 2 s','12% less damage from bullets','65% quieter footsteps','33% of your hits bleed','47% less wait between traps','0.8 health back a second','50% more reach of the flames']
def check(what,ok,*seen):
    global bad; bad+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
class Ear(Player):
    """keeps the volume of the steps that it hears"""
    def __init__(s,*a): super().__init__(*a); s.steps=[]
    def pump(s):
        k=s.k; ids={i-288 for i,t in s.cs.items() if 288<=i<544 and re.match(r'player/step\d|.*step',t)}
        class Tap:
            def recv(_,n):
                d=k.recv(n)
                for i in range(8,len(d)-4):
                    if d[i]==9 and d[i+1]<32 and d[i+1]&8 and d[i+2] in ids: s.steps.append(d[i+3]/255 if d[i+1]&1 else 1.)
                return d
        s.k=Tap()
        try: super().pump()
        finally: s.k=k
P=[]; I={}
def join(*cls,kind=Player):
    new=[kind(port,'%s%d'%(NAMES[c][:5],len(P)+i)).connect() for i,c in enumerate(cls)]; P.extend(new)
    if not enter(P,[*[1]*(len(P)-len(new)),*cls]) and len(new)==len(P): raise SystemExit('they do not come in')
    I.update({w[1].strip():int(w[0]) for w in (l.split(None,1) for l in r('sv listplayers').split('\n')) if len(w)==2 and w[0].isdigit()}); return new
go=lambda t,u=None: run(P,t,u); num=lambda pat,t: int(re.search(pat,t)[1])
hp=lambda p: tuple(map(int,re.search(r'health (-?\d+)/(\d+)',r('sv soldier %d'%I[p.name])).groups()))
tele=lambda p,x,y,z=Z: r('sv tele %d %d %d %d'%(I[p.name],x,y,z)); gain=lambda c,g: (r('set class_%s "%d %g"'%(NAMES[c],HEALTH[c],g)),go(.15))
def hurt(v,a,dmg,mod,n,part='leg'): m=re.search(r'hurt (\d+) times: (-?\d+) health, (\d+)',r('sv hurt %d %d %d %d %d %s'%(I[v.name],I[a.name],dmg,mod,n,part))); go(.05); return tuple(map(int,m.groups()))
def lost(v,a,dmg,mod,calls,part='leg',n=6): t=[hurt(v,a,dmg,mod,n,part) for _ in range(calls)]; return sum(x[1] for x in t)/sum(x[0] for x in t),sum(x[2] for x in t)/sum(x[0] for x in t)

def numbers():
    ps=join(*range(1,10)); said=[next((l for l in p.log if 'Your class is' in l),'') for p in ps]
    check('health at level 0',[hp(p) for p in ps]==[(h,h) for h in HEALTH[1:]],[hp(p)[1] for p in ps]); check('each one is told what he has',all('%d health. %s.'%(HEALTH[c],TEXT[c]) in said[c-1] for c in range(1,10)),*['\n         '+x for x in said])
    for p in ps: r('sv givexp %d 210000'%I[p.name]); go(.05)
    go(.5); check('at level 20: 40 more',[hp(p) for p in ps]==[(h+40,h+40) for h in HEALTH[1:]],[hp(p) for p in ps]); r('set class_sniper "200 0.65"'); go(.2); a=hp(ps[4]); t=r('set class_sniper "hello"'); go(.2); b=hp(ps[4]); check('the cvar with the server running; a wrong one is the default',a[1]==240 and b[1]==120,a,b); r('set class_sniper "80 0.65"')
    r('sv killplayer %d'%I[ps[4].name]); ps[4].take(); go(14,lambda: any('Your class' in l for l in ps[4].log)); go(.3); check('he comes in again with his',hp(ps[4])==(120,120),hp(ps[4]),[l for l in ps[4].take() if 'Your class' in l])
def hits():
    lg,hg,air,sn,inf=join(3,4,6,5,1); go(3.2); [tele(p,X+40*i,Y-100) for i,p in enumerate((lg,hg,air,sn,inf))]; go(.3)
    a=lost(hg,inf,40,3,25)[0]; b=lost(sn,inf,40,3,4)[0]; check('Heavy Gunner: 12% less from a bullet',abs(a/b-1+GAIN[4])<.03,'%.2f and %.2f another class'%(a,b)); a=lost(hg,inf,40,57,3)[0]; b=lost(sn,inf,40,57,3)[0]; check('and the same as anybody from a mine',a==b,a,b)
    speed=lambda p: num(r'speed (\d+)',r('sv gun %d'%I[p.name])); hurt(sn,inf,5,3,1,'chest'); go(.2); a=speed(sn); hurt(sn,lg,5,3,1,'chest'); go(.2); b=speed(sn); go(1.3); d=speed(sn); go(1); c=speed(sn); check('Light Gunner: who he hits runs 45% slower for 2 seconds',abs(b/a-1+GAIN[3])<.01 and b==d and c==a,a,b,d,c)
    a=lost(sn,air,4,3,40)[1]; b=lost(sn,inf,4,3,10)[1]; check('Airborne: about 33% of the hits bleed, nobody else',.23<a<.43 and b==0,'%.3f of 240, %.3f of 60'%(a,b))
def wait():
    eng,med,inf=join(7,8,1); go(3.2); r('set mine_delay 40'); r('set level_health 2')
    for p in (eng,inf): r('sv givexp %d 1000'%I[p.name]); p.cmd('skills'); go(.5); p.cmd('invuse'); go(.5); p.cmd('putaway')
    tele(eng,X,Y); tele(inf,X+140,Y); tele(med,X,Y+200); go(1); out=[]
    for p in (eng,inf): p.take(); p.cmd('mine'); go(1); a=p.take(); p.cmd('mine'); go(.7); out.append((p.name,[l for l in p.take() if re.search(r'\d',l)][-1:],a[-1:]))
    w=[int((re.findall(r'(\d+)',x[1][0]) if x[1] else [0])[-1]) for x in out]; check('Engineer: 21 s between two mines, the others 40',18<=w[0]<=22 and 36<=w[1]<=40,out)
    hurt(med,inf,40,57,1); hurt(inf,eng,40,57,1); go(.2); a,b=hp(med)[0],hp(inf)[0]; t=time.time(); go(14); t=time.time()-t; c,d=hp(med)[0],hp(inf)[0]; check('Medic: 0.8 a second, the others nothing',abs((c-a)/t-GAIN[8])<.1 and b==d,'%.2f a second'%((c-a)/t),(a,c),(b,d))
    hurt(med,inf,1,57,1); go(4); check('not over the maximum',hp(med)==(100,100),hp(med))
def reload():
    inf=next(p for p in join(1,1) if 'M1 G' not in r('sv gun %d'%I[p.name])); go(3.2)        # the Garand is not reloaded until it is empty
    tele(inf,X-150,Y+150); go(.3)
    def once(): inf.btn=1; go(.12); inf.btn=0; go(1.5); b=inf.stats[3]; inf.cmd('reload'); go(.15); f=inf.frame; go(8,lambda: inf.stats[3]>b); n=inf.frame-f+1; go(1.2); return n/10
    x=[]
    for g in (0,GAIN[1],.9): gain(1,g); x.append([once() for _ in range(2)])
    m=[sum(v)/2 for v in x]; check('Infantry: 12% faster, and 90% a lot',.82<m[1]/m[0]<.95 and m[2]<.75*m[0],x); gain(1,GAIN[1])
def hip():
    off,t,inf=join(2,4,1); go(3.2); r('set level_health 700'); r('sv givexp %d 210000'%I[t.name]); go(.3); tele(inf,X,Y-200); tele(off,437,1191,16); tele(t,-163,1191,16); go(.4)
    def land(n=24):         # one bullet at a time, that the recoil does not take part
        hit=0; q=off.stats[3]
        for k in range(n):
            if k%12==0: r('sv hurt %d %d 0 58 1'%(I[t.name],I[inf.name])); go(.15); d=[t.org[0]-off.org[0],t.org[1]-off.org[1],t.org[2]-off.org[2]-26]; off.yaw=math.degrees(math.atan2(d[1],d[0])); off.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1]))); go(.1)
            h=t.stats[1]; b=off.stats[3]; off.btn=1; go(.5,lambda: off.stats[3]<b); off.btn=0; go(.3); hit+=t.stats[1]<h
        off.cmd('reload'); go(3.4); return hit
    x=[]
    for g in (0,.7): gain(2,g); x.append(land())
    gain(2,GAIN[2]); check('Officer: without aiming more bullets land (70% less spread)',x[1]>x[0]+4,'%d and %d of 24'%tuple(x))
def fire():
    fl,t=join(9,4); ear,sn=join(1,5,kind=Ear); go(3.2); r('set level_health 700'); r('sv givexp %d 210000'%I[t.name]); go(.3); tele(ear,X+100,Y+190); tele(sn,X+100,Y+100); out=[]
    for g,top in ((0,440),(GAIN[9],600)):          # from far to near: who burns goes on burning
        gain(9,g); far=0
        for d in range(top,250,-30):
            tele(fl,437,1191,16); tele(t,437-d,1191,16); go(.2); aim(fl,t.org); h=t.stats[1]; fl.btn=1; go(.6); fl.btn=0; go(1.1)
            if t.stats[1]<h: far=d; break
        out.append(far); r('sv killplayer %d'%I[t.name]); t.log.clear(); go(14,lambda: any('Your class' in l for l in t.log)); go(3.2)
    gain(9,GAIN[9]); check('Flamethrower: the flames go 50% further, and what they spread is the same',out[0]>0 and 1.25<out[1]/out[0]<1.6,out)
    v=[]
    for g in (0,GAIN[5]):
        gain(5,g); tele(sn,X+100,Y+100); go(.3); ear.steps.clear(); sn.yaw=180; sn.fwd=sn.run; go(1.1); sn.yaw=0; go(1.1); sn.fwd=0; v.append(list(ear.steps)); go(.3)
    gain(5,GAIN[5]); m=[sum(x)/max(1,len(x)) for x in v]; check('Sniper: 65% less noise',v[0] and v[1] and abs(m[1]/m[0]-1+GAIN[5])<.08,'%.2f (%d steps) and %.2f (%d)'%(m[0],len(v[0]),m[1],len(v[1])))
def bots():
    join(1); go(12); n=0; wrong=[]
    for l in r('sv listplayers').split('\n'):
        w=l.split()
        if not w or not w[0].isdigit() or int(w[0]) in I.values() and I[P[0].name]==int(w[0]): continue
        a,b=r('sv gun %s'%w[0]),r('sv soldier %s'%w[0]); c=re.search(r'class (\d+)',a); h=re.search(r'health (-?\d+)/(\d+)',b)
        if c and h: n+=1; wrong+=[(l,a,b)]*(int(h[2])!=HEALTH[int(c[1])])
    check('the bots have the health of their class',n>2 and not wrong,n,wrong)
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear')
for name in sys.argv[2:]:
    print(name,flush=True); t=time.time(); globals()[name](); print('  %.0f s'%(time.time()-t))
for p in P: p.cmd('disconnect')
run(P,.4); print('FAILS',bad); sys.exit(bad>0)

"""The upgrade Handling (UP_HANDLING, in p_guns.c): recoil, feet while aiming and time to aim. Start a server first, with a new run folder:

    tools/test/server.sh <port> 80 <so> <run> +set sv_iplimit 16 +set afk_time 0 &     python tools/test/test_handling.py <port> <run> kick|rocket|walk|aim

Everybody has 10 points in it (their files are written in <run> before they come in) and the cvar up_handling is what changes: 0, and 0.05.
rocket: at times one of the two does not get to fire (all zeros). Run it again.
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); RUN=sys.argv[2]; r=Rcon(port,'pocpoc'); fails=0; NAMES=['Infantry','Officer','Light Gunner','Heavy Gunner','Sniper','Airborne','Engineer','Medic','Flamethrower']
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
class Shooter(Player):
    kick=side=gun=0
    def __init__(s,*a): super().__init__(*a); s.rec=[]
    def ps(s,m,i):
        super().ps(m,i); f,=struct.unpack_from('<H',m,i); i+=2
        for b,n in ((1,1),(2,6),(4,6),(8,1),(16,1),(32,2),(64,6),(128,3),(256,6)): i+=n if f&b else 0
        if f&512: s.kick,s.side=[x/4 for x in struct.unpack_from('<2b',m,i)]; i+=3
        if f&4096: i+=1
        if f&8192: s.gun=m[i]
        s.rec.append((s.frame,s.kick,s.side,s.stats[3],s.gun))
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear'); os.makedirs(RUN+'/dday/soldiers',exist_ok=True)
def join(classes):
    P=[]
    for k,c in enumerate(classes):
        n='H%d%s'%(c,'abcdefghijklmnop'[k]); open(RUN+'/dday/soldiers/%s.txt'%n.lower(),'w',newline='\n').write('soldier 2\ncredits 0\nseconds 1\n'+''.join('class %d 0 20 0 0\nupgrade %d handling 10\n'%(m,m) for m in range(1,10))); P.append(Shooter(port,n).connect()); run(P,.2)
    enter(P,classes); run(P,1.5); return P,{w[1].strip():int(w[0]) for w in (l.split(None,1) for l in r('sv listplayers').split('\n')) if len(w)==2 and w[0].isdigit()}
gun=lambda p: re.search(r'weapon (.+?) rounds .* speed (\d+)',r('sv gun %d'%I[p.name])).groups()
def kick():
    global I
    P,I=join([c for c in (1,2,3,4,5,6,8) for _ in (0,1)]); check('their points are there','handling 10' in r('sv soldier %d'%I[P[0].name]),r('sv soldier %d'%I[P[0].name]).split('\n')[-1]); r('set gun_reload 1'); out={p.name:[] for p in P}
    for p in P: p.pitch=-20; p.cmd('stance') if p.name[1]=='4' else 0
    run(P,.7); [p.cmd('scope') for p in P if p.name[1]=='4']; run(P,.8)
    for g in (0,.05,0,.05):
        r('set up_handling %g'%g); run(P,.2)
        for p in P: p.rec=[]
        t=time.time(); n=0
        while time.time()-t<1.6:
            n+=1
            for p in P: p.btn=(n//2%2) if p.name[1] in '158' else 1
            run(P,.05)
        for p in P: p.btn=0
        run(P,1); 
        for p in P: k=[x[1] for x in p.rec]; out[p.name].append((sum(x*x for x in k)/max(1,sum(x!=0 for x in k)))**.5)
        [p.cmd('reload') for p in P if p.name[1]!='4']; run(P,3.8)       # the Heavy Gunner would stop aiming, and he has enough
    R=[]
    for p in P:
        a,b,c,d=out[p.name]; k=(b+d)/max(.01,a+c); R.append(k); check('%-13s %-18s'%(NAMES[int(p.name[1])-1],gun(p)[0]),.25<k<.8 and a>0,'the kick is %.2f of what it was, from %.2f to %.2f'%(k,(a+c)/2,(b+d)/2))
    check('about half in all',.42<sum(R)/len(R)<.6,'%.2f'%(sum(R)/len(R)))
def rocket():
    global I
    P,I=join([7,7]); out={p.name:[] for p in P}
    run(P,2)                                                             # just in, he does not crouch yet
    for p in P: p.pitch=-20; p.cmd('stance')
    run(P,.7)
    for g in (0,.05,0,.05):                                              # one shot each time, crouched and aiming: the highest kick of two, the frame of the shot is lost at times
        r('set up_handling %g'%g); run(P,.2); [p.cmd('scope') for p in P]; run(P,1.2)
        for p in P: p.rec=[]; p.btn=1
        run(P,.4)
        for p in P: p.btn=0
        run(P,1)
        for p in P: out[p.name].append(-min([x[1] for x in p.rec]+[0])); p.cmd('reload')
        run(P,4.5)
    for p in P: a,b,c,d=out[p.name]; k=max(b,d)/max(.01,a,c); check('%-13s %-18s'%(NAMES[6],gun(p)[0]),min(max(a,c),max(b,d))>0 and .4<k<.6,'the kick is %.2f of what it was'%k,out[p.name])
def walk():
    global I
    P,I=join([1,2,3,5,6,7,8,4,9]); out=[]
    for p in P: r('sv tele %d %d %d 17'%(I[p.name],-400+60*P.index(p),793))
    v0=[int(gun(p)[1]) for p in P]
    for g in (0,.05): r('set up_handling %g'%g); [p.cmd('scope') for p in P]; run(P,1.6); out.append([int(gun(p)[1]) for p in P]); [p.cmd('scope') for p in P]; run(P,1.6)
    for p,v,a,b in zip(P,v0,*out):
        c=int(p.name[1]); check('%-13s %-18s'%(NAMES[c-1],gun(p)[0]),(abs(a/v-1/1.75)<.02 and abs(b/v-1.5/1.75)<.02) if c<9 else a==b==v,'%d, aiming %d, with ten points %d'%(v,a,b))
    p=P[-1]; r('set respec_cost 0'); r('set respec_wait 0'); run(P,.3); p.take(); p.cmd('skills'); [p.cmd('invnext') for _ in range(17)]; p.cmd('invdrop'); run(P,1); p.take(); p.cmd('invuse'); run(P,1); check('the Flamethrower cannot put points there',any('does nothing with your weapon' in l for l in p.take()),r('sv soldier %d'%I[p.name]).split('\n')[-1][:140])
def aim():
    global I
    P,I=join([1,2,3,6,8,5]); out={p.name:[] for p in P}; ready={}         # the first frame of the weapon that is already aimed
    for g in (0,.05):
        r('set up_handling %g'%g); run(P,.2); T={p.name:[] for p in P}
        for k in range(8):
            for p in P: p.rec=[]; p.f0=p.frame; p.cmd('scope')
            run(P,1.5)
            for p in P:
                if p.name not in ready:
                    v=[x[4] for x in p.rec if x[0]>p.f0+1]; ks=[k for k in range(1,len(v)-4) if v[k]-v[k-1]!=1 and v[k]!=v[k-1] and all(v[k+n+1]-v[k+n]==1 for n in range(4))]; print('   ',p.name,v[:12]) if not ks else 0; ready[p.name]=v[ks[0]] if ks else -99
                hit=[x[0] for x in p.rec if ready[p.name]<=x[4]<=ready[p.name]+6]; T[p.name].append(hit[0]-p.f0 if hit else 9)
            [p.cmd('scope') for p in P]; run(P,1.1)
        for p in P: out[p.name].append(sum(T[p.name])/len(T[p.name])/10)
    for p in P: a,b=out[p.name]; c=int(p.name[1]); check('%-13s %-18s'%(NAMES[c-1],gun(p)[0]),b<a-.02 if c!=5 else abs(a-b)<.08,'%.2f s to aim, %.2f with ten points'%(a,b))
I={}
for t in sys.argv[3:]: print(t,flush=True); globals()[t]()
print('FAILS',fails)

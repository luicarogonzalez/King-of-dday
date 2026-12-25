"""The recoil of the weapon of each class (RECOIL in p_guns.c), both nations. Start a server first, with a new run folder:

    tools/test/server.sh <port> 100 <so> <run> +set sv_iplimit 16 +set afk_time 0 &     python tools/test/test_recoil.py <port> [kick] [aim] [classes, as 27]

kick    everybody holds the trigger for three seconds: how much the view goes up, how many shots, and that it comes back to 0
aim     an Officer at 860 units: with the aim still, and pulling down what his view has gone up. The bullets go where he looks
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); r=Rcon(port,'pocpoc'); fails=0; ONLY=''.join(x for x in sys.argv[2:] if x.isdigit()) or '12345678'; NAMES=['Infantry','Officer','Light Gunner','Heavy Gunner','Sniper','Airborne','Engineer','Medic']
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
class Shooter(Player):
    kick=0; side=0
    def ps(s,m,i):
        super().ps(m,i); f,=struct.unpack_from('<H',m,i); i+=2
        for b,n in ((1,1),(2,6),(4,6),(8,1),(16,1),(32,2),(64,6),(128,3),(256,6)): i+=n if f&b else 0
        if f&512: s.kick,s.side=[x/4 for x in struct.unpack_from('<2b',m,i)]
        s.rec.append((s.frame,s.kick,s.side,s.stats[3],s.stats[1]))
    rec=[]
    def pump(s):          # as in test_guns.py: also the frames that come with a reliable message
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
def ids(): return {w[1].strip():int(w[0]) for w in (l.split(None,1) for l in r('sv listplayers').split('\n')) if len(w)==2 and w[0].isdigit()}
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear')        # the places of the test have to be free
def join(names,classes):
    P=[]
    for n in names: p=Shooter(port,n).connect(); p.rec=[]; P.append(p); run(P,.25)
    enter(P,classes); run(P,3.5); return P
def kick():
    P=join(['K%d%s'%(c,'abcdefghijklmnop'[2*k+i]) for k,c in enumerate(map(int,ONLY)) for i in (0,1)],[c for c in map(int,ONLY) for i in (0,1)]); I=ids(); W={p.name:re.search(r'(?:weapon )?([\w. -]+?)[,:]',r('sv gun %d'%I[p.name])) for p in P}; G={p.name:r('sv gun %d'%I[p.name]).split('\n')[0][:70] for p in P}
    for p in P:
        p.pitch=-20
        if p.name[1] in '47': p.cmd('stance')       # these are fired from the ground, aiming
    run(P,.7)
    for p in P:
        if p.name[1] in '47': p.cmd('scope')
    run(P,1.2)
    for p in P: p.rec=[]
    t=time.time(); n=0
    while time.time()-t<3:
        n+=1
        for p in P: p.btn=(n//2%2) if p.name[1] in '158' else (n//6%2) if p.name[1]=='7' else 1
        run(P,.05)
    for p in P: p.btn=0
    run(P,1.6)
    for p in P:
        c=int(p.name[1]); shots=sum(max(0,a[3]-b[3]) for a,b in zip(p.rec,p.rec[1:]) if a[3]-b[3]<4); up=-min(x[1] for x in p.rec); side=max(abs(x[2]) for x in p.rec); end=p.rec[-1][1]
        if min(x[4] for x in p.rec)<=0: print('  -    %s died meanwhile: the rocket of the one next to him'%p.name); continue
        check('%-13s %s'%(NAMES[c-1],G[p.name]),(shots>0 or c in (5,7)) and end==0 and up>=(.5 if c==4 else .75),'%d shots, up %.2f, side %.2f, at the end %.2f, health %d'%(shots,up,side,end,p.rec[-1][4]))
    for p in P: p.cmd('disconnect')
    run(P,.4)
def aim():
    P=join(['Target','Other','Ana'],[1,1,2]); t,o,a=P; I=ids(); r('set level_max 40'); r('set level_health 900'); r('sv givexp %d 900000'%I['Target']); run(P,.3); L=(437,1191,16); tele=lambda p,x: r('sv tele %d %g %g %g'%(I[p.name],x,L[1],L[2])); tele(a,L[0]); tele(t,L[0]-860); r('sv tele %d -300 1100 60'%I['Other']); run(P,.8); out=[]; vz=20
    def look(up): d=[t.org[k]-a.org[k] for k in range(3)]; a.yaw=math.degrees(math.atan2(d[1],d[0])); a.pitch=-math.degrees(math.atan2(d[2]+10-vz,math.hypot(d[0],d[1])))+up
    for pull in (0,1):
        a.cmd('reload'); run(P,4); r('sv hurt %d %d 0 58 1'%(I['Target'],I['Ana'])); a.cmd('scope'); run(P,1); hp,n0=t.stats[1],a.stats[3]; look(0); run(P,.3); e=time.time()+2.2; a.btn=1
        while time.time()<e: look(-a.kick*.72 if pull else 0); run(P,.05)
        a.btn=0; run(P,.8); out.append((hp-t.stats[1])/max(1,n0-a.stats[3])); print('   ','pulling down' if pull else 'aim still   ','%d bullets, %d health, %.0f each'%(n0-a.stats[3],hp-t.stats[1],out[-1])); a.cmd('scope'); run(P,.3)
    check('whoever corrects it hits more',out[1]>out[0]*1.25,out)
for t in [x for x in sys.argv[2:] if not x.isdigit()] or ['kick','aim']: print(t); globals()[t]()
print('FAILS',fails)

"""The 12 talents (p_talents.c), three for everybody and one of each class, with 5 ranks: what each one does in the game. Start a server first, with a new run folder:

    tools/test/server.sh <port> 100 <so> <run> +set sv_iplimit 16 +set afk_time 0 &       python tools/test/test_talents.py <port> <run> <test> [<test> ...]

buy      the menu: 5 ranks at most, 10 points in all; the ones of before are gone and their points are back
hits     Sapper, Blood trail, Fresh clip (the last one shooting)
kills    Adrenaline and Quick magazine
speed    Runner, Relocate, Bulldozer in the mud and in the bear trap
rest     Big drum, Field surgeon, Napalm (it lasts 20 s)
Their files are written in <run> before they come in. Each one is measured with its cvar at 0 and at its value, or against somebody without it.
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); RUN=sys.argv[2]; r=Rcon(port,'pocpoc'); X,Y,Z=-233,793,17; LANE=(437,1191,16); bad=0; P=[]; I={}
OWN=dict(zip(range(1,10),'freshclip quickmag bigdrum bulldozer relocate bloodtrail demolition surgeon napalm'.split())); VALUE=dict(freshclip=.05,quickmag=.1,bigdrum=.06,bulldozer=-.12,relocate=.04,bloodtrail=.03,demolition=.05,surgeon=8,napalm=.8,adrenaline=5,runner=.02,sapper=-.06)
def check(what,ok,*seen):
    global bad; bad+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
go=lambda t,u=None: run(P,t,u); num=lambda pat,t: int(re.search(pat,t)[1])
def join(*who):
    """who: (class, 'talent rank talent rank...')"""
    os.makedirs(RUN+'/dday/soldiers',exist_ok=True); new=[]
    for c,t in who:
        n='T%d%s'%(c,'abcdefghijklmnop'[len(P)]); w=t.split(); open(RUN+'/dday/soldiers/%s.txt'%n.lower(),'w',newline='\n').write('soldier 2\ncredits 0\nseconds 1\nclass %d 0 20 0 0\n'%c+''.join('%s %d %s %s\n'%('skill' if k in ('mud','beartrap') else 'talent',c,k,v) for k,v in zip(w[::2],w[1::2]))); p=Player(port,n).connect(); P.append(p); new.append(p); go(.2)
    enter(P,[c for c,_ in who]); go(3.4); I.update({w[1].strip():int(w[0]) for w in (l.split(None,1) for l in r('sv listplayers').split('\n')) if len(w)==2 and w[0].isdigit()}); return new
soldier=lambda p: r('sv soldier %d'%I[p.name]); hp=lambda p: num(r'health (-?\d+)/',soldier(p)); tele=lambda p,x,y,z=Z: r('sv tele %d %d %d %d'%(I[p.name],x,y,z)); speed=lambda p: num(r'speed (\d+)',r('sv gun %d'%I[p.name])); rounds=lambda p: num(r'rounds (\d+)',r('sv gun %d'%I[p.name]))
# hurt(..., more='more'): with the wounds and the health that he has
def rank(k,on=1): r('set talent_%s %g'%(k,VALUE[k]*on)); go(.15)
def hurt(v,a,dmg,mod,n,part='leg',more=''): m=re.search(r'hurt (\d+) times: (-?\d+) health, (\d+)',r('sv hurt %d %d %d %d %d %s %s'%(I[v.name],I[a.name],dmg,mod,n,part,more))); go(.05); return int(m[2])/int(m[1])
def heal(p): r('sv killplayer %d'%I[p.name]); go(.3); go(14,lambda: hp(p)>0); go(3.4)

def buy():
    *ps,old=join(*[(c,'') for c in range(1,10)],(1,'aim 3 tough 3 adrenaline 2')); s=soldier(old); check('points of the talents that are gone come back',re.search(r'points \d+/\d+/8\b',s) and 'adrenaline 2' in s and 'tough' not in s,s.split('\n')[-1][-70:],re.search(r'points \S+',s)[0])
    for p in ps:
        p.take(); p.cmd('talents'); [p.cmd('invuse') for _ in range(6)]; p.cmd('invnext'); [p.cmd('invuse') for _ in range(6)]; p.cmd('invnext'); p.cmd('invuse'); p.cmd('putaway')
    go(15,lambda: all(not p.q and not p.buf for p in ps)); go(.5)
    for c,p in enumerate(ps,1): s=soldier(p).split('\n')[-1]; check('%-10s'%OWN[c],s.endswith('%s 5 adrenaline 5 runner 0 sapper 0'%OWN[c]),s[-60:],'|',p.menu.split(' | ')[3:5])
def hits():
    a,b,air,inf,big=join((1,'sapper 5'),(3,''),(6,'bloodtrail 5'),(1,'freshclip 5'),(4,'')); [tele(p,X+50*i,Y-100) for i,p in enumerate((a,b,air,big))]; r('set level_health 100'); go(.3)
    x,y=hurt(a,b,100,57,3),hurt(b,a,100,57,3); check('Sapper: 30% less from a mine',(x,y)==(70,100),x,y); x=hurt(a,a,100,57,1); check('not from his own',x==100,x); x=hurt(a,b,40,3,6); y=hurt(b,b,40,3,1); check('nor from the bullets',x>20,x)
    r('set class_airborne "90 0"'); go(.2); x=sum(hurt(b,air,40,3,6) for _ in range(6))/6; r('set class_airborne "90 1"'); go(.2); hurt(b,air,40,3,1); r('set class_airborne "90 0"'); go(.2); hurt(b,a,1,57,1); hurt(b,air,1,3,1); r('set class_airborne "90 1"'); go(.15); hurt(b,air,1,3,1); y=sum(hurt(b,air,40,3,6,'leg','more') for _ in range(6))/6; check('Blood trail: 15% more to who is bleeding',abs(y/x-1.15)<.03,'%.1f -> %.1f'%(x,y)); r('set class_airborne "90 0.33"')
    r('set level_health 900'); heal(big); tele(inf,LANE[0],LANE[1]); tele(big,LANE[0]-220,LANE[1]); go(.6); r('sv hurt %d %d 0 58 1'%(I[big.name],I[inf.name])); r('set class_heavy_gunner "120 0"'); inf.cmd('scope'); go(1); d=[big.org[k]-inf.org[k] for k in range(3)]; inf.yaw=math.degrees(math.atan2(d[1],d[0])); inf.pitch=math.degrees(math.atan2(14,220)); out={0:[],1:[]}
    for on in (0,1):         # a whole magazine each time: the M1 is not reloaded before
        rank('freshclip',on); t=time.time()
        while rounds(inf)>0 and time.time()-t<18: h=hp(big); inf.btn=1; go(.15); inf.btn=0; go(1); out[on].append(h-hp(big))
        inf.cmd('reload'); go(3.2); inf.cmd('scope') if speed(inf)>150 else 0; go(.6)
    print('   ',r('sv gun %d'%I[inf.name])[:60],out); mid=lambda l: sorted(l)[len(l)//2]; rest=mid(out[0]+out[1][1:]); check('Fresh clip: the first bullet, 25% more, and not the others',rest>0 and abs(out[1][0]/rest-1.25)<.03 and abs(out[0][0]/rest-1)<.03 and max(out[1][1:])<=rest+1,'the others',rest,'the first',out[0][0],'->',out[1][0])
def kills():
    off,oth,v,w=join((2,'quickmag 5 adrenaline 5'),(2,''),(1,''),(1,'')); [tele(p,X+60*i,Y-100) for i,p in enumerate((off,oth,v,w))]; go(.3); off.pitch=oth.pitch=-60; full=(rounds(off),rounds(oth))
    off.btn=oth.btn=1; go(2.4); off.btn=oth.btn=0; go(.4); hurt(off,w,60,57,1); hurt(oth,w,60,57,1); a,b=(rounds(off),hp(off)),(rounds(oth),hp(oth)); off.take(); r('sv hurt %d %d 9999 58 1'%(I[v.name],I[off.name])); r('sv hurt %d %d 9999 58 1'%(I[w.name],I[oth.name])); go(.4); c,d=(rounds(off),hp(off)),(rounds(oth),hp(oth))
    check('Quick magazine: half of it back',c[0]-a[0]==int(full[0]*.5+.5),'of %d:'%full[0],a[0],'->',c[0]); check('Adrenaline: 25 of health',c[1]-a[1]==25,a[1],'->',c[1],[l for l in off.take() if l.startswith('+')]); check('without them, nothing',b==d,b,d)
    go(14,lambda: hp(v)>0); go(3.4); n=rounds(off); hurt(v,off,9999,58,1); go(.3); check('and never over a full one',rounds(off)==full[0],n,rounds(off))
def speed_():
    a,sn,hg,eng,inf=join((8,'runner 5'),(5,'relocate 5'),(4,'bulldozer 5'),(7,'mud 5 beartrap 5'),(1,'')); 
    def lane(p): tele(p,*LANE); p.yaw=180; go(.4); p.fwd=p.run; go(.8); a=(p.frame,p.org); go(1); b=(p.frame,p.org); p.fwd=0; go(.2); v=speed(p); p.d=math.dist(a[1][:2],b[1][:2])/((b[0]-a[0])/10); return v
    rank('runner',0); r('sv hurt %d %d 0 58 1'%(I[a.name],I[a.name])); a.cmd('stance'); a.cmd('stance'); a.cmd('stance'); go(.5); x=lane(a); d=a.d; rank('runner'); a.cmd('stance'); a.cmd('stance'); a.cmd('stance'); go(.5); y=lane(a); check('Runner: 10% faster',abs(y/x-1.1)<.015,x,y,'feet %.0f %.0f'%(d,a.d)); tele(a,X+300,Y)
    tele(sn,X,Y-200); go(.4); sn.pitch=-60; x=speed(sn); sn.btn=1; go(.3); sn.btn=0; go(.4); y=speed(sn); go(1.9); z=speed(sn); go(1.3); w=speed(sn); check('Relocate: 20% faster for 3 s after the shot',abs(y/x-1.2)<.012 and z==y and w==x,x,y,z,w)
    [r('set %s 0'%c) for c in ('mud_delay','beartrap_delay')]; x0,y0=LANE[:2]
    def lay(what): r('sv traps clear'); tele(eng,x0,y0); eng.yaw=180; eng.pitch=30; go(.5); eng.cmd(what); go(.5); T=r('sv traps'); m=re.search(what+r' \S+ at (-?\d+) (-?\d+) (-?\d+)',T); print('   ',T.strip()[:90],eng.take()[-2:]); tele(eng,X,Y+60); go(1); return m
    m=lay('mud'); mx,my=(int(m[1]),int(m[2])) if m else (x0-60,y0); out=[]
    for p in (inf,hg):
        tele(p,mx+34,my); p.yaw=180; go(.3); p.fwd=p.run; w=[]
        for _ in range(12): go(.05); w.append((p.frame,p.org[0]))
        p.fwd=0; w=dict(w); w=sorted((k,v) for k,v in w.items() if abs(v-mx)<36); out.append(max([(b[1]-c[1])/(c[0]-b[0])*10 for b,c in zip(w,w[2:])]+[0])); tele(p,X+80,Y+60+60*(p is hg)); go(.3)
    check('Bulldozer: the mud holds him 60% less',abs(out[1]/out[0]-1.48)<.12,'Infantry %.0f, Heavy Gunner %.0f'%tuple(out),'90 and 133 is 1.48'); out=[]
    for p in (inf,hg):
        m=lay('beartrap'); bx,by=int(m[1]),int(m[2]); go(1); fwd=p.run; tele(p,bx,by); go(.3); p.yaw=180; p.fwd=fwd; t=time.time(); go(5,lambda: abs(p.org[0]-bx)>40); out.append(time.time()-t+.3); p.fwd=0; tele(p,X+80,Y+60); go(.2)
    check('and the bear trap 1.2 s and not 3',2.7<out[0]<4 and .9<out[1]<2,'Infantry %.1f s, Heavy Gunner %.1f s'%tuple(out))
def rest():
    lg,no,med,m0,f1,f2,v1,v2=join((3,'bigdrum 5'),(3,''),(8,'surgeon 5'),(8,''),(9,'napalm 5'),(9,''),(1,''),(1,'')); g=lambda p: r('sv gun %d'%I[p.name])
    a,b=rounds(lg),rounds(no); base={'BAR':20,'MP43':35}; w=lambda p: next((v for k,v in base.items() if k in g(p)),0); check('Big drum: 30% more rounds',a==int(w(lg)*1.3+.5) and b==w(no),g(lg)[:50],a,'|',g(no)[:50],b)
    r('set class_medic "100 0"'); [tele(p,X-60*i,Y-100) for i,p in enumerate((med,m0))]; go(.4); [hurt(p,no,110,57,1) for p in (med,m0)]; a=hp(med),hp(m0); [p.cmd('bandage') for p in (med,m0)]; go(4.8); b=hp(med),hp(m0); check('Field surgeon: 90 and not 50',b[0]-a[0]==90 and b[1]-a[1]==50,a,b)
    r('set level_health 900'); [heal(p) for p in (v1,)]; heal(v2); L=[]
    for f,v,y in ((f1,v1,LANE[1]),(f2,v2,LANE[1]-0)): L.append((f,v))
    tele(f1,LANE[0],LANE[1]); tele(v1,LANE[0]-110,LANE[1]); tele(f2,X,Y); tele(v2,X-110,Y); go(.5)
    for f,v in L: d=[v.org[k]-f.org[k] for k in range(3)]; f.yaw=math.degrees(math.atan2(d[1],d[0])); f.btn=1
    go(1); f1.btn=f2.btn=0; go(.2); tele(f1,LANE[0]+250,LANE[1]+60); tele(f2,X+250,Y); tele(v1,LANE[0]-400,LANE[1]); tele(v2,X-60,Y-300); t=time.time(); last={}; h={v:hp(v) for _,v in L}
    while time.time()-t<15:
        go(.5)
        for _,v in L:
            q=hp(v); last[v]=time.time()-t if q<h[v]-1 else last.get(v,0); h[v]=q
    check('Napalm: he burns 12 s and not 8',10.3<last[v1]<13.2 and 6.3<last[v2]<9.2,'%.1f s, %.1f s without it'%(last[v1],last[v2]))
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear')
for t in sys.argv[3:]: print(t,flush=True); {'speed':speed_}.get(t) and speed_() or t!='speed' and globals()[t]()
print('FAILS',bad); sys.exit(bad>0)

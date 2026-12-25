"""Compares the weapons of each class with the numbers of the table of src/p_guns.c, without a server.

    python tools/test/gun_balance.py [now|dday] [gun_<id>="damage rate reload rounds mags spread hip kick" ...]

The number is the time to kill of somebody who hits with 30, 50 and 70% of his bullets, reloads included, at 300 and 860
units, against 100 and 140 of health (level 0 and 20): the mean of the 12 cases. "index" is how far each weapon is from
the ones of its class, as the mean of the ratios. "duel" is how many duels it wins against the first of its class, both
shooting at once with the same aim. "hip" is the time without aiming at 250 units, half of the bullets well pointed.

The model: a bullet goes to the head 7% of the times, chest 40, stomach 25, leg 28. What the weapon itself scatters is
added to the misses of the player; he makes up for half of the climb of the recoil (RECOIL in p_guns.c), nothing of its sides. It was compared with the
game (test_guns.py).
"""
import re,sys,os
import numpy as np
rng=np.random.default_rng(7); N=6000
SRC=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','src','p_guns.c')
CLASSES=[('Infantry','m1:usa,usm m98k:grm enfield:gbr m9130:rus svt:pol carcano:ita arisaka:jpn'),('Officer','thompson:usa,usm mp40:grm sten:gbr ppsh41:rus mors:pol b38:ita type100:jpn'),
 ('Airborne','mp43_airborne:all'),('Light Gunner','bar:usa,usm mp43:grm bren:gbr pps43:rus rkm:pol k43:ita type99:jpn'),('Heavy Gunner','m1919:usa,usm mg42:grm,jpn vickers:gbr dpm:rus mg34:pol breda:ita'),
 ('Sniper','m1903:usa,usm m98ks:grm,ita enfields:gbr m9130s:rus pol98ks:pol arisakas:jpn'),('Medic','browning:all')]
# what the code of each weapon does by itself: spread, growth of the spread and climb (degrees) per bullet, jitter (degrees), bullets per frame of the gun
OWN={'bar':(10,12,.12,0,1),'mp43':(10,12,.12,0,1),'ppsh41':(20,0,0,0,1.5),'vickers':(10,0,0,.7,1.5),'mg34':(10,0,0,.7,1.5)}
KIND=dict(Infantry=(0,0,0,0,1),Officer=(20,0,0,0,1),Sniper=(0,0,0,0,1),Medic=(20,15,0,0,1)); KIND['Light Gunner']=KIND['Airborne']=(10,0,0,0,1); KIND['Heavy Gunner']=(10,0,0,.7,1); OWN['breda']=(10,0,0,0,1); OWN['k43']=(0,0,0,0,1)
MADE_UP=.5; BACK=.72; SIDE=.35       # recoil_back, and the part of a kick that goes to a side
ONE_HIT_HEAD=('Infantry','Heavy Gunner','Sniper')     # the others count a head as a chest
PART=np.array([.07,.40,.25,.28]); TIMES=np.array([2,2,1.5,1.15]); GRID=[(p,h,d) for p in(.3,.5,.7) for h in(100,140) for d in(300,860)]

def table(over={}):
    """id -> (numbers, D-Day: damage rounds mags shots/s reload)"""
    T={}
    for i,n,d in re.findall(r'\{ "(\w+)",\s*"\w+",\s*\w+,\s*"([\d. ]+)",\s*"([\d. ]+)" \}',open(SRC).read()): T[i]=([float(x) for x in over.get(i,n).split()],[float(x) for x in d.split()])
    return T
class Gun:
    def __init__(s,i,cls,T,dday=False):
        n,d=T[i]; s.id=i; s.cls=cls; own=OWN.get(i,KIND[cls]); s.burst=own[4]
        dmg,rate,rel,rounds,mags,spread,hip,kick=(d[0],1,1,d[1],d[2],0,0,0) if dday else (list(n)+[0])[:8]
        s.dmg=dmg; s.per_s=d[3]*rate; s.rel=d[4]/rel; s.mag=int(rounds); s.mags=mags; s.spread=own[0]+spread; s.bloom=own[1]; s.climb=own[2]; s.jit=own[3]; s.hip=hip; s.kick=kick; s.climb*=not kick
    def lands(s,dist,hip=False,made_up=None):
        """chance of each bullet of a magazine of not leaving the body because of the weapon. made_up: part of the climb that
        the player makes up for"""
        if made_up is None: made_up=MADE_UP
        k=np.arange(min(s.mag,40)); u=lambda: rng.random((400,len(k)))*2-1
        if hip: r,h=((u()*s.hip,u()*s.hip) if s.hip else (400-u()*600,u()*600))
        else: sp=s.spread+np.minimum(k,8)*s.bloom; r,h=u()*sp,u()*sp
        r=r*dist/8192; h=h*dist/8192+np.tan(np.radians(k*s.climb*(1-made_up)))*dist
        if s.kick:
            K=s.kick*(1.25 if hip else 1); keep=BACK**(10*s.burst/s.per_s); up=0.; side=np.zeros(400); U=[]; V=[]
            for _ in k: U.append(up); V.append(side); up=(up+K)*keep; side=(side+K*SIDE*(rng.random(400)*2-1))*keep
            h=h+np.tan(np.radians(np.array(U)*(1-made_up)))*dist; r=r+np.tan(np.radians(np.array(V).T))*dist
        if s.jit and not hip: j=np.tan(np.radians(s.jit))*dist; r=r+u()*j; h=h+u()*j
        return ((abs(r)<16)&(h<12)&(h>-36)).mean(0)
    def when(s,n):
        """moment of each of the first n bullets"""
        t,now,left,acc=[],0.,s.mag,0.
        while len(t)<n:
            acc+=s.burst; m=int(acc+1e-9); acc-=m
            for _ in range(min(m,left)): t.append(now); left-=1
            if left<=0: now+=s.rel; left=s.mag; acc=0.
            else: now+=s.burst/s.per_s
        return np.array(t[:n])
    def fight(s,p,hp,dist,hip=False):
        """seconds and bullets until the kill, N times"""
        n=int(min(500,max(40,hp/(s.dmg*1.6)/p*6+8))); hit=rng.random((N,n))<p*np.resize(s.lands(dist,hip),n); part=rng.choice(4,p=PART,size=(N,n)); d=np.floor(s.dmg*TIMES[part])
        if s.cls in ONE_HIT_HEAD: d=np.where(part==0,9999,d)
        dead=np.cumsum(np.where(hit,d,0),1)>=hp; i=np.where(dead.any(1),dead.argmax(1),n-1); return s.when(n)[i],i+1
def compare(T,dday=False,out=print):
    R={}
    for cls,l in CLASSES:
        G=[(Gun(x.split(':')[0],cls,T,dday),x.split(':')[1]) for x in l.split()]; F=[[g.fight(*c) for c in GRID] for g,_ in G]; S=np.array([[t.mean() for t,_ in f] for f in F]); L=np.log(S+.1); mid=L.mean(0)
        out('%s'%cls)
        for (g,na),f,s,l_ in zip(G,F,S,L):
            idx=np.exp((l_-mid).mean())-1; duel=np.mean([(a[0]<b[0]-1e-6).mean()+(abs(a[0]-b[0])<1e-6).mean()/2 for a,b in zip(f,F[0])]); at=lambda k,v: np.mean([s[i] for i,c in enumerate(GRID) if c[k]==v]); kills=g.mag/np.mean([f[i][1].mean() for i,c in enumerate(GRID) if c[0]==.5])
            hip=g.fight(.5,120,250,True)[0].mean(); R[g.id]=(s.mean(),idx,duel,kills)
            out('  %-13s %-8s chest %3d  %4.1f/s  %3d x%-2d %3.1fs | 30%% %4.2f  50%% %4.2f  70%% %4.2f | 300u %4.2f  860u %4.2f | 100hp %4.2f  140hp %4.2f | mean %4.2f | index %+4.0f%%  duel %3.0f%% | kills/mag %4.1f  in all %3.0f | hip %4.2f'%(g.id,na,g.dmg*2,g.per_s,g.mag,g.mags,g.rel,at(0,.3),at(0,.5),at(0,.7),at(2,300),at(2,860),at(1,100),at(1,140),s.mean(),100*idx,100*duel,kills,kills*(g.mags+1),hip))
    return R
if __name__=='__main__':
    T=table({a.split('=')[0].replace('gun_',''):a.split('=')[1] for a in sys.argv[1:] if '=' in a}); compare(T,'dday' in sys.argv[1:])

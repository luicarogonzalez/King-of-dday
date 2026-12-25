"""Duels between the classes at level 0 and 20, without a server, with the weapons of src/p_guns.c (gun_balance.py) and the talents proposed in DISENO.md.

    python tools/test/class_duels.py m0|mnow|mnew|up|aim

Both see each other at the same time, stand where they are and aim the same. No traps, cover, speed or time to aim, so the Heavy Gunner is
better here than in a match: he is always set up. Engineer and Flamethrower are not in it. Weapons of USA and Germany.
"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); sys.dont_write_bytecode=True
import numpy as np, gun_balance as gb
from functools import lru_cache
rng=np.random.default_rng(3); T=gb.table({}); N=700; NB=70
C=['Infantry','Officer','Light Gunner','Heavy Gunner','Sniper','Airborne','Medic']; W=dict(zip(C,(['m1','m98k'],['thompson','mp40'],['bar','mp43'],['m1919','mg42'],['m1903','m98ks'],['mp43_airborne'],['browning'])))
HP=dict(zip(C,(100,100,110,120,80,90,100)))
class S:      # who fights: class, weapon, level 20 or not, talents: None, 'now' (the ones of today, combat ones full) or 'new' (proposal); gear
    def __init__(s,cls,gun,lv,tal=None,gear=False): s.cls,s.gun,s.lv,s.tal,s.gear=cls,gun,lv,tal,gear; s.key=(cls,gun,lv,tal,gear)
def weapon(s):
    g=gb.Gun(s.gun,s.cls,T); n=T[s.gun][0]; rate,rel=n[1],n[2]; r0=T[s.gun][1]
    if s.lv: rate+=.2; g.dmg*=1.1                                      # 20 points: Damage 10 and Fire rate 10
    if s.tal and s.cls=='Sniper': rate+=.24
    g.per_s=r0[3]*min(rate,2); g.rel=r0[4]/rel/(1.12 if s.cls=='Infantry' else 1)
    if s.tal=='new' and s.cls=='Light Gunner': g.mag=int(g.mag*1.3)
    if s.gear: g.mag+=10 if g.mag>=30 else max(1,g.mag//3)
    return g
@lru_cache(None)
def lands(key,dist): g=weapon(S(*key)); return g,np.resize(g.lands(dist),NB),g.when(NB)
def seq(a,p,dist): g,l,t=lands(a.key,dist); return g,t,rng.random((N,NB))<p*l,rng.choice(4,p=gb.PART,size=(N,NB))
def kill(a,b,A,B,dist):      # seconds that a needs to kill b
    g,t,hit,part=A; _,tb,hb,_=B; new=a.tal=='new'; d=np.floor(g.dmg*gb.TIMES[part]).astype(float); first=np.where(hit.any(1),hit.argmax(1),NB); k=np.arange(NB)
    if a.cls=='Infantry' and new: d*=1+.12*(k%g.mag==0)
    if a.cls=='Officer' and new and dist<250: d*=1.12
    if a.cls=='Sniper' and new: d*=np.where(part==3,1.15,1)
    if a.cls=='Medic' and new: d*=1.15
    if a.cls=='Airborne' and new and dist>600: d*=1.09
    if a.cls=='Light Gunner' and new: d*=1+.09*(k>first[:,None])
    bleed=np.zeros((N,NB))
    if a.cls=='Airborne':
        q=hit&(rng.random((N,NB))<.33+(.09 if a.tal=='now' else 0)); f=np.where(q.any(1),q.argmax(1),NB-1); on=k>f[:,None]; bleed=np.where(on,4*(t-t[f][:,None]),0)
        if new: d*=1+.09*on
    if b.cls=='Heavy Gunner': d*=.88*(.88 if b.tal=='new' else 1)
    if b.tal=='now' and b.cls in('Infantry','Light Gunner','Sniper','Medic'): d*=.91
    if b.cls=='Officer' and b.tal=='new' and dist<600: d*=.85        # he moves
    if b.cls=='Light Gunner' and b.tal=='new': tf=np.where(hb.any(1),tb[np.minimum(hb.argmax(1),NB-1)],1e9); d*=np.where(t>tf[:,None],.88,1)
    if b.gear: d=np.maximum(d/2,d-10)
    if a.cls in gb.ONE_HIT_HEAD: save=.45 if b.cls=='Heavy Gunner' and b.tal=='new' else .33 if b.gear else .09; d=np.where(part==0,np.where(rng.random((N,NB))<save,0,9999),d)
    hp=HP[b.cls]+(40 if b.lv else 0); reg=(1. if b.lv else 0)+(.8 if b.cls=='Medic' else 0)+(.5 if b.gear else 0); d=np.where(hit,d,0)
    if b.cls=='Infantry' and b.tal=='new':
        h=np.full(N,float(hp)); out=np.full(N,1e6)
        for i in range(NB): h-=d[:,i]*np.where(h<40,.79,1); out=np.where((out>1e5)&(h+reg*t[i]<=0),t[i],out)
        return out
    dead=np.cumsum(d,1)+bleed>=hp+reg*t; return np.where(dead.any(1),t[dead.argmax(1)],1e6)
def duel(a,b,cases):
    w=[]
    for pa,pb,dist in cases: A,B=seq(a,pa,dist),seq(b,pb,dist); x,y=kill(a,b,A,B,dist),kill(b,a,B,A,dist); w.append((x<y-1e-6).mean()+(abs(x-y)<1e-6).mean()/2)
    return np.mean(w)
D=(150,300,860); ALL=[(p,p,d) for p in(.3,.5,.7) for d in D]
def meet(ca,cb,ka,kb,cases=ALL): return np.mean([duel(S(ca,x,*ka),S(cb,y,*kb),cases) for x in W[ca] for y in W[cb]])
def matrix(k,title):
    M=np.array([[50. if a==b else 100*meet(a,b,k,k) for b in C] for a in C]); M=(M+100-M.T)/2; print(title); print('               '+' '.join('%8s'%c[:8] for c in C)+'     mean')
    for i,c in enumerate(C): print('%-14s'%c,' '.join('%7.0f%%'%v for v in M[i]),'%7.0f%%'%np.mean(np.delete(M[i],i)),flush=True)
if __name__=='__main__':
    which=sys.argv[1]; L0=(False,None,False); NOW=(True,'now',False); NEW=(True,'new',False); FULL=(True,'new',True)
    if which=='m0': matrix(L0,'LEVEL 0 against LEVEL 0')
    if which=='mnow': matrix(NOW,'LEVEL 20 against 20, talents of today')
    if which=='mnew': matrix(NEW,'LEVEL 20 against 20, proposal')
    if which=='up':
        print('LEVEL 20 AGAINST LEVEL 0, same class, same aim: duels that the 20 wins'); print('               no talents  today   proposal  +best gear')
        for c in C: print('%-14s'%c,*['%8.0f%%'%(100*meet(c,c,k,L0)) for k in ((True,None,False),NOW,NEW,FULL)],flush=True)
    if which=='aim':
        print('what the level is worth in aim: duels that the 20 wins when he hits 50% of the time and the 0 hits...'); qs=(.5,.6,.7,.8,.9); print('               '+' '.join('%6.0f%%'%(100*q) for q in qs))
        for name,k in (('proposal',NEW),('+best gear',FULL)):
            for c in C: print('%-11s%-14s'%(name,c),' '.join('%6.0f%%'%(100*meet(c,c,k,L0,[(.5,q,d) for d in D])) for q in qs),flush=True)

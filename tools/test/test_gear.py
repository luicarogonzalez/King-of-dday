"""The gear (src/p_gear.c) with headless players. Start a server first (tools/test/server.sh <port> 110 <so> <new run folder> +set cover 0 +set sv_iplimit 16), then:

    python test_gear.py <port> [hits] [gun] [guns] [body] [ground] [drops] [again] [other] [saved] [rolls] [bots]      two or three to a server: each one is about half a minute

hits    less damage, by what and never more than 15% of a hit (gear_most); headshots and bleeding, how many of 300
gun     rounds and magazines: now, in the next life, after taking it off
guns    the same for a launcher and a sniper rifle
body    the belt gives health back and the boots run faster
ground  who takes it, wears it or keeps it; the backpack full; the menu of text of the clients that are not ours
drops   who leaves one and who does not: a player, a suicide; who takes it
again   a friend who lets himself be killed
other   another person, and the dead himself
saved   it is there when he comes back
bots    what they leave, and that they do not take anything. It needs +set bots 1 +set alliedlevel 2 +set axislevel 2, and is not in the others
rolls   what each quality gives, 600 of them, and how many of each fall
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from test_traps import *
fails=0; X,Y,Z=ARENA; RANGE=dict(damage=(1,5),headshot=(10,33),bleed=(10,33),rounds=(5,15),mags=(1,3),regen=(2,10),speed=(1,8)); KIND=dict(helmet=['damage','headshot'],armor=['damage','bleed'],weapon=['rounds','mags'],belt=['regen'],boots=['speed'])
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
def gear(g,i,*what):
    """{place: (kind, quality, {affix: value})}, after giving him one if it says what"""
    t=g.r('sv gear %d %s'%(i,' '.join(map(str,what)))); out={}
    for p,k,q,a in re.findall(r'^gear (\d+) (\w+) (\d) ?(.*)$',t,re.M): a=a.split(); out[int(p)]=(k,int(q),dict(zip(a[::2],map(int,a[1::2]))))
    return out
def ground(g): return [(k,int(q),(int(x),int(y),int(z))) for k,q,x,y,z in re.findall(r'^ground (\w+) (\d) at (-?\d+) (-?\d+) (-?\d+)',g.r('sv gear 0'),re.M)]
def gun(g,i): m=re.search(r'weapon (.+?) rounds (\d+) mags (\d+) speed (\d+)',g.r('sv gun %d'%i)); return m[1],int(m[2]),int(m[3]),int(m[4])
def hurt(g,i,by,dmg,mod,n,part=''):
    out=(0,0,0,0)
    while n>0:                      # not all in one frame: their messages would throw the players out
        m=re.search(r'hurt (\d+) times: (-?\d+) health, (\d+) bleeding, (\d+) wounds',g.r('sv hurt %d %d %d %d %d %s'%(i,by,dmg,mod,min(n,25),part))); out=tuple(a+int(b) for a,b in zip(out,m.groups())); n-=25; g.run(.12)
    return out
def t_hits(g):
    p=g.ps[1]; g.tele(0,X-200,Y,Z); g.tele(1,X,Y,Z,.5); gear(g,1,'clear'); g.r('level_health 5000'); g.run(.2); R,MINE,FIRE,KNIFE=3,57,102,36        # health for a hundred headshots
    each=lambda *a: (lambda r:r[1]/r[0])(hurt(g,1,0,*a)); a=[each(100,m,20) for m in (R,MINE,FIRE,KNIFE)]; gear(g,1,'helmet','damage',5); b=[each(100,m,20) for m in (R,MINE,FIRE,KNIFE)]; gear(g,1,'armor','damage',4); c=[each(100,m,20) for m in (R,MINE,FIRE,KNIFE)]
    check('5 less with the helmet, 9 with the armor too: rifle, mine and knife, not fire',[round(x-y) for x,y in zip(a,b)]==[5,5,0,5] and [round(x-y) for x,y in zip(a,c)]==[9,9,0,9],a,b,c)
    d=each(20,MINE,40); e=each(50,R,20,'chest'); check('never more than 15% of a hit, and in the chest too',d==17,d,'chest',e)
    dead=lambda: hurt(g,1,0,50,KNIFE,300,'head')[1]/5000/300;        # the knife: the same damage with every weapon
    none=sum(dead() for _ in range(3))/3; gear(g,1,'clear'); bare=sum(dead() for _ in range(3))/3; gear(g,1,'helmet','headshot',33); h=sum(dead() for _ in range(3))/3
    check('headshots that kill, of 900: 91% with nothing, 67% with 33',.87<bare<.95 and .87<none<.95 and .61<h<.73,'%.2f %.2f %.2f'%(bare,none,h))
    w=[hurt(g,1,0,50,R,300,'chest')[3]]; gear(g,1,'armor','bleed',33); w.append(hurt(g,1,0,50,R,300,'chest')[3]); check('wounds in the chest that bleed, of 300: all, and two of three with 33',w[0]==300 and 170<w[1]<230,w)
    g.r('level_health 45'); g.respawn(1); g.run(3.3); gear(g,1,'clear'); gear(g,1,'armor','bleed',100); g.buy(0,wire=5); m=g.lay(0,'wire'); g.tele(1,*m['org'][:2],Z,2.6); s=g.soldier(1); check('in the wire with an armor that always stops it: hurt and not bleeding',s['wounds']&512==0 and s['hp']<s['max']-60,s); g.tele(1,X,Y+200,Z,.3)
    gear(g,1,'clear'); g.tele(1,*m['org'][:2],Z,1.3); check('without it he bleeds',g.soldier(1)['wounds']&512); g.tele(1,X,Y+200,Z,.2)
def t_gun(g):
    p=g.ps[0]; gear(g,0,'clear'); g.respawn(0); g.run(3.3); n,r,m,_=gun(g,0); cap=lambda x,k: max(1,int(x*k/30+.5)) if k<30 else x
    p.take(); gear(g,0,'weapon','rounds',15,'mags',3); g.run(.3); check('put on in the middle of a life: the same magazines',gun(g,0)[1:3]==(r,m),n,r,m,p.take()[:1]); [(setattr(p,'btn',1),g.run(.25),setattr(p,'btn',0),g.run(.35)) for _ in range(r+3) if p.stats[3]>0]; p.cmd('reload'); g.run(6,lambda:p.stats[3]>1); check('but the next magazine has more',gun(g,0)[1]==r+cap(15,r),gun(g,0)[:3])
    g.respawn(0); g.run(1); a=gun(g,0); check('in the next life: %d more rounds and 3 more magazines'%cap(15,r),a[1:3]==(r+cap(15,r),m+3),a); q=lambda: p.cmd('gear') or g.run(.5)
    q(); p.cmd('invnext') ; g.run(.2); print('   ',p.menu[:120]); p.cmd('putaway'); g.run(.3); gear(g,0,'clear'); g.run(.2); check('without it they go away',gun(g,0)[2]==m,gun(g,0)); gear(g,0,'weapon','mags',2); g.run(.2); b=gun(g,0)[2]; gear(g,0,'clear'); gear(g,0,'weapon','mags',3); g.run(.2); c=gun(g,0)[2]; [p.cmd('drop ammo') or g.run(.2) for _ in range(m+3)]; g.run(.2); gear(g,0,'clear'); gear(g,0,'weapon','mags',3); g.run(.2); check('and only the ones he gave back come again',(b,c,gun(g,0)[2])==(m+2,m+3,0),b,c,gun(g,0)[2])
    g.respawn(0); g.run(1); gear(g,0,'clear'); g.respawn(0); g.run(1); gear(g,0,'weapon','mags',3); g.run(.2); a=gun(g,0)[2]; gear(g,0,'clear'); g.run(.2); check('put on and taken off in the same life: he loses nothing',a==gun(g,0)[2]==m,a,gun(g,0)[2])
def t_guns(g):
    p=g.ps[0]; cap=lambda x,k: max(1,int(x*k/30+.5)) if k<30 else x
    for cls,name in ((7,'launcher'),(5,'sniper')):
        gear(g,0,'clear'); p.cmd('class'); g.run(.8); pick(g.ps,p,0,0,cls-1); g.run(.6); g.respawn(0); g.run(1); g.r('sv givexp 0 210000'); a=gun(g,0); gear(g,0,'weapon','rounds',15,'mags',2); g.respawn(0); g.run(1); b=gun(g,0); want=(a[1],a[2]+5) if name=='launcher' else (a[1]+cap(15,a[1]),a[2]+2); check(name,b[1:3]==want,a[:3],b[:3])
    p.cmd('class'); g.run(.8); pick(g.ps,p,0,0,0); g.run(.6); g.respawn(0); g.run(1); gear(g,0,'clear')
def t_body(g):
    g.tele(0,X-200,Y,Z); g.tele(1,X,Y,Z,.4); [gear(g,i,'clear') for i in (0,1)]; a=gun(g,1)[3]; gear(g,1,'boots','speed',8); g.run(.2); b=gun(g,1)[3]; check('the boots: 8% faster, now',abs(b/a-1.08)<.012,a,b)
    p=g.ps[1]; p.yaw=270; g.tele(1,-200,980,Z,.3); p.fwd=p.run; g.run(1); v=g.soldier(1)['speed']; p.fwd=0; g.run(.4); gear(g,1,'clear'); g.tele(1,-200,980,Z,.3); p.fwd=p.run; g.run(1); w=g.soldier(1)['speed']; p.fwd=0; check('and he does run it',1.05<v/w<1.11,w,v)
    gear(g,1,'belt','regen',10); hurt(g,1,0,50,57,1); h=g.hp(1); g.run(12); d=g.hp(1)-h; check('the belt: 1 every 2 seconds',5<=d<=7,d); gear(g,1,'clear')
def t_ground(g):
    a,b=g.ps[0],g.ps[1]; [gear(g,i,'clear') for i in (0,1)]; g.tele(0,X-60,Y,Z); g.tele(1,X+190,Y,Z,.3); b.take(); gear(g,0,'boots',3,'ground'); g.run(1.2); o=ground(g); check('it falls beside him and stays on the floor',len(o)==1 and o[0][:2]==('boots',3) and dist(o[0][2],(X-60,Y))<140,o)
    g.tele(1,*o[0][2][:2],Z,.4); x=gear(g,1); check('who walks over it wears it if he had none',list(x)==[4] and x[4][:2]==('boots',3) and not ground(g),x,[l for l in b.take() if 'boots' in l][:1])
    def drop(*w): g.tele(1,X+190,Y,Z,.1); g.tele(0,X-60,Y,Z,.1); gear(g,0,*w,'ground'); g.run(1.2); g.tele(1,*ground(g)[0][2][:2],Z,.4)
    drop('boots',1); check('the second one goes to the backpack',sorted(gear(g,1))==[4,5] and gear(g,1)[4][1]==3)
    for n in range(11): gear(g,1,('helmet','armor','belt')[n%3],1+n%3)
    for _ in range(4): gear(g,1,'weapon',2)
    n=len(gear(g,1)); drop('boots',2); k=ground(g); said=b.take(); check('17 pieces: the next one stays on the floor, and it says why',n==17 and len(k)==1 and any('full' in l for l in said),n,k,[l for l in said if 'full' in l][:1])
    b.menu=''; b.cmd('gear'); g.run(.8,lambda:b.menu); check('the menu of text, full',b.menu.count('|')>=18 and b.menu_bytes<1024 and '12/12' in b.menu,b.menu_bytes,'bytes',b.menu); g.tele(1,X+190,Y,Z,.2); c=g.soldier(1)['credits']
    [b.cmd('invnext') for _ in range(5)]; g.run(.6); b.cmd('invdrop'); g.run(.4); m=gear(g,1); b.cmd('invdrop'); g.run(.4); e=gear(g,1); check('invdrop asks, and the second time it sells',len(m)==17 and len(e)==16 and 5 not in e and g.soldier(1)['credits']>c,[l for l in b.take() if 'sell' in l or 'sold' in l])
    b.cmd('invnext'); b.cmd('invuse'); g.run(.6); f=gear(g,1); p=[k for k in e if e[k]!=f.get(k)]; check('ENTER on one: it is the one that he wears now',len(p)==2 and min(p)<5<=max(p) and f[min(p)]==e[max(p)],p); b.cmd('putaway'); g.tele(1,X,Y,Z,1); [gear(g,i,'clear') for i in (0,1)]; g.tele(1,*k[0][2][:2],Z,.4); g.tele(1,X,Y,Z)
def killer(g):
    [g.r(c) for c in ('gear_drop 100','gear_drop_bot 0','gear_time 6','level_health 0','bag_time 2')]; [gear(g,i,'clear') for i in range(3)]
    def kill(i,by):
        g.respawn(i) if g.hp(i)<=0 else 0; g.run(3.3); g.tele(i,X+200,Y,Z,.2); g.tele(by if by!=i else 0,X-200,Y,Z,.2); g.r('sv hurt %d %d 999 3 1'%(i,by)) if by!=i else g.r('sv killplayer %d'%i); g.run(1.3); return ground(g)
    return kill
def t_drops(g):
    kill=killer(g)
    o=kill(1,0); check('a player killed by another leaves one, where he fell',len(o)==1 and dist(o[0][2],(X+200,Y))<150,o); g.run(5.5); check('and it goes after its time',not ground(g))
    o=kill(1,0); g.tele(0,*o[0][2][:2],Z,.5); check('who killed him takes it',len(gear(g,0))==1 and not ground(g),gear(g,0)); check('a suicide leaves nothing',not kill(2,2)); 
def t_again(g):
    kill=killer(g); n=[len(kill(1,0)) for _ in range(5)]; check('the same one again and again: less each time, and at the fifth nothing',n[:2]==[1,1] and n[4]==0,n);
def t_other(g):
    kill=killer(g); o=kill(1,0); o=kill(2,1); check('and another person is worth all',len(o)==1,o)
    g.respawn(2); g.run(3.3); g.tele(2,*o[0][2][:2],Z,.5) if ground(g) else 0; check('the dead one cannot take what he left',len(gear(g,2))==0)
def t_saved(g):
    gear(g,1,'clear'); [gear(g,1,k,3) for k in KIND]; gear(g,1,'helmet',1); gear(g,1,'boots',2); a=gear(g,1); n=g.ps[1].name; g.ps[1].cmd('disconnect'); g.run(1); g.ps.pop(1); g.run(.6); g.join(n); ok=enter([g.ps[-1]],[1]); i=next(int(l.split()[0]) for l in g.r('sv listplayers').split('\n') if l.split()[1:2]==[n]); b=gear(g,i); check('he comes back: the same 7',ok and len(a)==7 and a==b,b)
def t_bots(g):
    [gear(g,i,'clear') for i in range(3)]; [g.r(c) for c in ('gear_drop 0','gear_drop_bot 100','gear_time 40')]; bots=[int(l.split()[0]) for l in g.r('sv listplayers').split('\n') if l.split() and l.split()[0].isdigit() and int(l.split()[0])>2]; n=0; say('    bots',bots)
    for b in bots[:3]: g.r('sv hurt %d 0 999 57 1'%b); g.run(.3); n=max(n,len(ground(g)))
    check('a bot killed by a player leaves one',n>=len(bots[:3])-1 and n>0,n); g.r('gear_drop 100'); g.r('gear_drop_bot 0'); g.run(3.3); k=len(ground(g)); b=next((b for b in bots if ' health' in g.r('sv soldier %d'%b) and g.hp(b)>0),None)
    if b is not None: g.r('sv hurt 1 %d 999 57 1'%b); g.run(.6); check('a player killed by a bot: nothing',len(ground(g))<=k,k,len(ground(g)))
    o=ground(g); [g.r('sv tele %d %d %d %d'%(b,*o[0][2][:2],o[0][2][2]+25)) for b in bots if b!=99][:1]; g.run(.8); check('a bot over it does not take it',o[0] in ground(g),o[0]); g.run(6); check('and the server goes on','map' in g.r('status'))
def t_rolls(g):
    lo,hi,tot={},{},0
    for q in (1,2,3):
        for k in KIND:
            for _ in range(3):
                gear(g,2,'clear'); [g.r('sv gear 2 %s %d'%(k,q)) for _ in range(12)]; x=gear(g,2,k,q); tot+=len(x)
                for kk,qq,a in x.values():
                    assert kk==k and qq==q and len(a)==(1 if q==1 else len(KIND[k])) and set(a)<=set(KIND[k]),(kk,qq,a)
                    for n,v in a.items(): lo[n,q]=min(v,lo.get((n,q),99)); hi[n,q]=max(v,hi.get((n,q),0))
    for n,(a,b) in RANGE.items(): print('    %-9s'%n,'  '.join('%d-%d'%(lo[n,q],hi[n,q]) for q in (1,2,3)))
    check('%d pieces, all inside; each quality gives more than the one before'%tot,all(a<=lo[n,1]<=lo[n,2]<=lo[n,3] and hi[n,1]<=hi[n,2]<=hi[n,3]<=b for n,(a,b) in RANGE.items()) and all(lo[n,1]<=a+1 for n,(a,b) in RANGE.items())); gear(g,2,'clear'); g.r('gear_drop 15'); d=list(map(int,re.findall(r'\d+',g.r('sv gear 2 drops 100000')))); check('of 100000 players killed: 15% leave one, 69 25 6',abs(d[0]-85000)<900 and abs(d[1]/sum(d[1:])-.69)<.02 and abs(d[3]/sum(d[1:])-.06)<.01,d)
if __name__=='__main__':
    g=Game(int(sys.argv[1]),['Ana','Beto','Ciro'])
    for t in sys.argv[2:] or ('hits','gun','guns','body','ground','drops','again','other','saved','rolls'):
        for i in range(len(g.ps)): g.respawn(i) if g.hp(i)<=0 else 0
        say(t); globals()['t_'+t](g)
    print('FAILS',fails); sys.exit(fails>0)

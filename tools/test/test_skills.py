"""The bear trap, the trap bag, the smoke grenade and Looting, with headless players. Start a server first (tools/test/server.sh <port> 100 ...), then:

    python test_skills.py <port> [bear] [bag] [smoke] [loot]       each one about half a minute; two at once need two servers

bear    it holds and bleeds, he can shoot and bandage meanwhile, and no other one takes him just after
bag     who takes it, a shot, the owner, and that it looks like a real one
smoke   the cloud grows and goes, and the bots do not see through it
loot    the bag of a dead player gives ammo, never over what he comes in with
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from test_traps import *
fails=0; X,Y,Z=ARENA
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
def put(g,i,cmd,org=ARENA,yaw=0):
    m=g.lay(i,cmd,org,yaw); return m if isinstance(m,dict) else None
def t_bear(g):
    g.buy(0,beartrap=5); p,v=g.ps[0],g.ps[1]; m=put(g,0,'beartrap'); check('laid',m and m['kind']=='beartrap',m); ox,oy,oz=m['org']; g.tele(0,ox-60,oy,Z,1.3); o=g.soldier(0); check('its owner stands on it: nothing',(g.tele(0,ox,oy,Z,.6),g.soldier(0)['wounds'])[1]==0 and len(g.traps(0))==1)
    g.tele(0,ox-150,oy+90,Z); g.tele(1,ox-110,oy,Z); h=g.hp(1); v.take(); v.yaw=0; v.fwd=v.run; g.run(.9); a=g.soldier(1); g.run(1.2); b=g.soldier(1); said=v.take()
    check('he runs over it: held where it is, hurt and bleeding',abs(a['org'][0]-ox)<34 and dist(a['org'],b['org'])<4 and 25<=h-b['hp']<=60 and b['wounds'],a['org'],b['org'],h-b['hp'],[l for l in said if 'bleed' in l][:1])
    v.up=200; g.run(.5); v.up=0; j=g.soldier(1)['org']; check('he cannot jump out',j[2]<=b['org'][2]+2,j); r0=v.stats[3]; v.btn=1; g.run(.4); v.btn=0; g.run(.2); check('but he can shoot',v.stats[3]<r0,r0,v.stats[3])
    g.run(2.5); c=g.soldier(1); v.fwd=0; check('after 3 s he goes on, and the trap is gone',c['org'][0]>ox+60 and not g.traps(0),c['org']); g.run(.4)
    m=put(g,0,'beartrap'); g.run(1.1); g.r('sv tele 1 %d %d %d'%(m['org'][0],m['org'][1],Z)); g.run(.4); check('another one just after: not yet',len(g.traps(0))==1 and [t['age'] for t in g.traps(0)],g.traps(0)); g.tele(1,X,Y+200,Z,3); w=g.soldier(1)['wounds']
    v.take(); v.cmd('bandage'); g.run(4.6); check('he bandages: no more blood',w and g.soldier(1)['wounds']==0,v.take()[-1:])
    g.tele(1,m['org'][0],m['org'][1],Z,.5); g.r('sv killplayer 1'); g.run(1); check('dead in it: the trap goes',not g.traps(0)); 
def t_bag(g):
    g.buy(0,fakebag=5); q,v=g.ps[0],g.ps[1]; m=put(g,0,'fakebag'); check('laid, on the floor',m and m['kind']=='fakebag' and m['box']==(30,30),m); ox,oy,oz=m['org']; g.tele(1,ox+120,oy+90,Z); g.run(1.6); g.tele(0,ox,oy,Z,.5); check('its owner walks over it: nothing',len(g.traps(0))==1)
    g.tele(0,ox-300,oy,Z); h=g.hp(1); c=g.soldier(1)['credits']; g.tele(1,ox,oy,Z,.6); b=g.soldier(1); check('somebody takes it: it blows up and gives nothing',not g.traps(0) and h-b['hp']>90 and b['credits']==c,h-b['hp'])
    g.respawn(1); g.run(3.3); m=put(g,0,'fakebag'); ox,oy,oz=m['org']; g.tele(0,ox-250,oy+150,Z); g.tele(1,ox+230,oy,Z,1.2); h=g.hp(1)
    for k in range(6):
        d=(ox-v.org[0],oy-v.org[1],oz+4-v.org[2]-20); v.yaw=math.degrees(math.atan2(d[1],d[0])); v.pitch=-math.degrees(math.atan2(d[2]+k%3*3-3,math.hypot(d[0],d[1]))); v.btn=1; g.run(.2); v.btn=0; g.run(.7)
        if not g.traps(0): break
    check('a shot from far away sets it off, and he is not hurt',not g.traps(0) and g.hp(1)==h,h-g.hp(1)); v.pitch=0
def t_smoke(g):
    p=g.ps[0]; g.respawn(0) if g.hp(0)<300 else 0; g.buy(0,smoke=5); g.r('smoke_speed 330'); g.tele(0,-200,980,Z); p.yaw=270; p.pitch=-5; g.run(.3); p.take(); p.cmd('smoke'); g.run(.5); k=[t['kind'] for t in g.traps(0)]; check('the grenade flies',k==['smokenade'],k,p.take()[-3:] if not k else ''); g.run(2.6); t=g.traps(0); check('and it is a cloud on the floor',t and t[0]['kind']=='smoke' and t[0]['org'][2]<Z,t); p.pitch=0
    sx,sy,sz=t[0]['org']; t0=time.time(); say2=lambda: tuple(map(int,re.search(r'sees (\d) (\d)',g.r('sv sees 0 1')).groups()))
    def look(a,b): g.tele(0,sx+a[1],sy-a[0],Z,.05); g.tele(1,sx+b[1],sy-b[0],Z,.25); return say2()        # along the street of dday2, that goes from north to south
    check('through the cloud nobody sees',look((-180,0),(140,0))==(0,0) and look((-180,30),(130,-20))==(0,0)); check('from outside to inside, neither',look((-180,0),(-20,0))==(0,0))
    check('beside it, yes',look((-180,-110),(130,-110))==(1,1)); check('two inside, next to each other, too',look((-20,0),(20,20))[0]==1)
    g.run(24,lambda:not g.traps(0)); check('the cloud goes away by itself, after 18 s with 5 points',not g.traps(0) and 14<time.time()-t0<22,'%.0f s'%(time.time()-t0)); check('and then he is seen',look((-180,0),(140,0))==(1,1))
def mags(g,i): return int(re.search(r'mags (\d+)',g.r('sv soldier %d'%i)).group(1))
def t_loot(g):
    p=g.ps[0]; g.r('level_health 0')
    def kill():         # Beto dies by Ana, and Ana goes for the bag
        g.respawn(1); g.run(3.3); g.tele(1,X+200,Y,Z,.4); g.r('sv hurt 1 0 999 3 1'); g.run(1.2); a=mags(g,0); p.take(); g.tele(0,X+200,Y,Z,.6); b=mags(g,0); g.tele(0,X-200,Y,Z); return a,b,[l for l in p.take() if 'credits' in l or 'magazine' in l]
    full=mags(g,0); [p.cmd('drop ammo') or g.run(.15) for _ in range(6)]; g.tele(0,X-200,Y,Z,.4); a,b,said=kill(); check('without the skill: only the credits',a==b==full-6 and len(said)==1,full,a,b,said)
    g.buy(0,loot=2); a,b,said=kill(); check('2 points, 8 magazines: 4 more',b-a==4,a,b,said); a,b,said=kill(); check('and never over what he comes in with',b==full,a,b,said)
if __name__=='__main__':
    g=Game(int(sys.argv[1]),['Ana','Beto','Ciro'])
    for t in sys.argv[2:] or ('bear','bag','smoke','loot'):
        g.r('sv traps clear'); say(t); globals()['t_'+t](g)
        for i in range(len(g.ps)): g.respawn(i) if t!=sys.argv[-1] and g.hp(i)<300 else 0
    print('FAILS',fails); sys.exit(fails>0)

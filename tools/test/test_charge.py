"""The charge of TNT (c4, detonate) with headless players. Start a server first (tools/test/server.sh <port> 100 ...), then:

    python test_charge.py <port> [place] [boom] [shoot] [rules] [bots]      each one about half a minute; two at once need two servers

place   on the floor, on a wall, on a ceiling that is too far, and that the players go through it
boom    not before it is ready, by distance, the owner, several in a row, too far away
shoot   a bullet of an enemy sets it off
bots    a server with +set bots 1 +set alliedlevel 5 +set axislevel 5
rules   without the skill, how many at once, dead, who leaves, and that the kill is of its owner
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from test_traps import *
fails=0; X,Y,Z=ARENA
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
def wall(g):
    """walks west from the arena until something stops him"""
    p=g.ps[0]; g.tele(0,X,Y,Z); p.yaw=180; p.fwd=p.run; last=None
    for _ in range(12):
        g.run(.4); o=g.soldier(0)['org']
        if last and math.dist(o,last)<4: break
        last=o
    p.fwd=0; g.run(.3); return g.soldier(0)['org']
def plant(g,i,org,yaw=0,pitch=0):
    g.ps[i].pitch=pitch; m=g.lay(i,'c4',org,yaw); g.ps[i].pitch=0
    new=[t for t in g.traps(i) if t['kind']=='charge']; return (min(new,key=lambda t:t['age']) if new else None),m
def t_place(g):
    g.buy(0,charge=5); m,said=plant(g,0,ARENA); check('on the floor, in front of him',m and 10<dist(m['org'],ARENA)<60 and abs(m['org'][2]-(Z-24+8))<8,m or said)
    if m: ox,oy,oz=m['org']; g.tele(0,ox-150,oy+90,Z); p=g.ps[1]; p.yaw=0; g.tele(1,ox-90,oy,oz+20); p.fwd=p.run; g.run(1.2); p.fwd=0; o=g.soldier(1)['org']; check('an enemy walks through it, and it stays',o[0]>ox+20 and len(g.traps(0))==1,o)
    w=wall(g); m,said=plant(g,0,w,180); check('on the wall in front of him, at the height of his eyes',m and 0<w[0]-m['org'][0]<40 and m['org'][2]>w[2]+8,w,m or said)
    m2,_=plant(g,0,w,180,-40); check('looking up: higher on the same wall',m and m2 and m2['org'][2]>m['org'][2]+8,m2)
    m3,_=plant(g,0,ARENA,0,-85); check('looking at the sky: on the floor',m3 and m3['org'][2]<Z,m3)
def t_boom(g):
    g.buy(0,charge=5); p=g.ps[0]; g.r('sv traps clear'); m,_=plant(g,0,ARENA); p.cmd('detonate'); g.run(.4); check('too soon: not ready',len(g.traps(0))==1 and any('not ready' in l for l in p.take()))
    ox,oy,oz=m['org']; g.tele(0,ox-150,oy,Z); g.tele(1,ox+60,oy,Z); g.tele(2,ox,oy+150,Z); g.run(1); h=[g.hp(i) for i in range(3)]; p.cmd('detonate'); g.run(.8); d=[h[i]-g.hp(i) for i in range(3)]
    check('at 60 more than at 150; the owner too',d[1]>d[2]>40 and d[0]>40 and not g.traps(0),d)
    for i in range(3): g.respawn(i) if g.hp(i)<200 else 0
    for a in range(3): plant(g,0,(X,Y+60*a,Z))
    n=len(g.traps(0)); g.tele(0,*wall(g)); g.tele(1,X+300,Y,Z); g.run(1.2); p.take(); p.cmd('detonate'); g.run(1); check('three in a row with one order',n==3 and not g.traps(0),n)
    p.cmd('detonate'); g.run(.4); check('with none planted it says so',any('no charges' in l for l in p.take()))
    plant(g,0,ARENA); g.r('c4_range 100'); g.tele(0,X-150,Y,Z); g.run(1); p.cmd('detonate'); g.run(.5); far=p.take(); left=len(g.traps(0)); g.r('c4_range 1500'); p.cmd('detonate'); g.run(.6)
    check('too far away: it stays, and nearer it goes off',left==1 and any('too far' in l for l in far) and not g.traps(0),far)
def t_shoot(g):
    g.buy(0,charge=5); m,_=plant(g,0,ARENA); ox,oy,oz=m['org']; g.tele(0,ox-60,oy+110,Z); g.tele(2,ox-60,oy-300,Z); q=g.ps[1]; g.tele(1,ox+190,oy,Z,1.5); h=g.hp(0); r0=q.stats[3]
    for k in range(6):
        d=(ox-q.org[0],oy-q.org[1],oz-q.org[2]-20); q.yaw=math.degrees(math.atan2(d[1],d[0])); q.pitch=-math.degrees(math.atan2(d[2]+k%3*2-2,math.hypot(d[0],d[1]))); q.btn=1; g.run(.2); q.btn=0; g.run(.7)
        if not g.traps(0): break
    check('the shots of an enemy set it off, and it hurts who is near',not g.traps(0) and h-g.hp(0)>40,'shots',r0-q.stats[3],'the owner lost',h-g.hp(0)); q.pitch=0
def t_rules(g):
    p,q=g.ps[1],g.ps[0]; g.tele(1,*ARENA); p.take(); p.cmd('c4'); g.run(.4); check('without the skill',any('need the skill' in l for l in p.take()) and not g.traps(1))
    g.buy(0,charge=1); [plant(g,0,(X,Y+50*a,Z)) for a in range(2)]; one=len(g.traps(0)); g.buy(0,charge=2); [plant(g,0,(X,Y+50*a,Z)) for a in range(3)]; two=len(g.traps(0)); check('at once: 1 with one point, 2 with three',(one,two)==(1,2),one,two)
    g.r('c4_delay 5'); plant(g,0,ARENA); q.take(); g.run(.4); q.cmd('c4'); g.run(.4); check('the wait between two',any('Next charge in' in l for l in q.take())); g.r('c4_delay 0'); g.r('sv traps clear'); g.run(5)
    g.r('level_health 0'); g.respawn(1); g.run(3.3); m,_=plant(g,0,ARENA); ox,oy,oz=m['org']; g.tele(0,ox-330,oy,Z); g.tele(2,ox,oy+400,Z); g.tele(1,ox+40,oy,Z,1.2); k=re.search(r'kills (\d+)',g.r('sv soldier 0')).group(1); q.take(); q.cmd('detonate'); g.run(1)
    k2=re.search(r'kills (\d+)',g.r('sv soldier 0')).group(1); said=[l for l in q.take() if 'TNT' in l]; check('the kill is of its owner, and the text says how',int(k2)==int(k)+1 and said,said)
    g.r('level_health 45'); plant(g,0,ARENA); g.run(1.2); g.r('sv killplayer 0'); g.run(.6); q.cmd('detonate'); g.run(.6); check('dead: it stays and he cannot',len(g.traps(0))==1)
    q.cmd('disconnect'); g.run(1); g.ps.pop(0); g.run(1.5); check('he leaves: his charges too',' 0 entities' in g.r('sv traps').split('\n')[-1] or 'traps 0' in g.r('sv traps'),g.r('sv traps').split('\n')[-1])
def t_bots(g,secs=35):
    """bots fighting around charges that go off all the time: the server goes on, and they die by them"""
    import random; g.buy(0,charge=5); g.r('c4_arm 0.3'); n=0; t0=time.time(); q=g.ps[0]; q.take(); lt=lambda:int(re.search(r'time (\d+)',g.r('sv traps 15')).group(1)); l0=lt()
    while time.time()-t0<secs:
        spots=[pos(g,i) for i in range(3,14)]; spots=[o for o in spots if o and o[0]>0]
        if spots: o=random.choice(spots); q.yaw=random.choice((0,90,180,270)); g.r('sv tele 0 %d %d %d'%o[1:4]); g.run(.15); q.cmd('c4'); n+=1; g.run(.5); q.cmd('detonate')
        g.run(.25)
        if q.stats[1]<=0: g.run(4)
    said=[l for l in q.log if 'TNT' in l]; adv=lt()-l0; check('%d charges, %d bots at the end: the clock of the game goes on'%(n,len(spots)),spots and abs(adv-(time.time()-t0))<4,adv,'deaths by them',len(said))
if __name__=='__main__':
    g=Game(int(sys.argv[1]),['Ana','Beto','Ciro'])
    for t in sys.argv[2:] or ('place','boom','shoot','rules'):
        g.r('sv traps clear'); say(t); globals()['t_'+t](g)
        for i in range(len(g.ps)): g.respawn(i) if t!='rules' and g.hp(i)<300 else 0
    print('FAILS',fails); sys.exit(fails>0)

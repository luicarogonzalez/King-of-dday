"""Tests of p_traps.c with headless players. Start a server first (tools/test/server.sh <port> ...), then:

    python test_traps.py <port> <test> [<test> ...]

mine, kill, wire, bleed, bandage, mud, hedgehog, limits, leave, newmap, end, rocket, spawn, floor, door, bots, nobots, bothogs, crowd    see the function of each one
Players are put on the traps with "sv tele"; what is on the ground comes from "sv traps". No wait between traps, and 1000
health at level 20 to measure without dying (kill: the default). ARENA is a flat place of dday2 (dday1: ARENA=x,y,z). The players keep their
ranks in the run folder of the server: with a new folder they start from zero. bots, nobots and bothogs need +set bots 1; leave goes last.
"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
ARENA=tuple(map(int,os.environ.get('ARENA','-233,793,17').split(',')))
SKILL=dict(mines=0,wire=1,mud=2,hedgehog=3,charge=4,beartrap=5,fakebag=6,smoke=7,stamina=8,aid=9,ammo=10,regen=11,loot=12)

class Game:
    def __init__(g,port,names,classes=None):
        g.port=port; g.r=Rcon(port,'pocpoc'); g.ps=[]
        for _ in range(60):
            if g.r('status'): break
            time.sleep(.5)
        for c in ('sv cover clear','sv_iplimit 100','mine_delay 0','wire_delay 0','mud_delay 0','hedgehog_delay 0','c4_delay 0','beartrap_delay 0','fakebag_delay 0','smoke_delay 0','level_health 45'): g.r(c)
        for n in names: g.join(n)
        if not enter(g.ps,classes or [1]*len(names)): raise SystemExit('no entran')
        for i in range(len(names)): g.r('sv givexp %d 210000'%i)
        g.run(3.5)                                      # out of the protection of the spawn
    def join(g,n): g.ps.append(Player(g.port,n).connect()); return g.ps[-1]
    def run(g,secs,until=None): return run(g.ps,secs,until)
    def soldier(g,i):
        m=re.search(r'health (-?\d+)/(\d+) wounds (\d+) stamina (-?\d+)/(\d+) credits (\d+) origin (-?\d+) (-?\d+) (-?\d+) speed (\d+)',g.r('sv soldier %d'%i))
        v=list(map(int,m.groups())); return dict(hp=v[0],max=v[1],wounds=v[2],stamina=v[3],credits=v[5],org=v[6:9],speed=v[9])
    def hp(g,i): return g.soldier(i)['hp']
    def xp(g,i): m=re.search(r'level (\d+) xp (\d+)',g.r('sv soldier %d'%i)); return tuple(map(int,m.groups()))
    def tele(g,i,x,y,z,secs=.25): g.r('sv tele %d %s %s %s'%(i,x,y,z)); g.run(secs)
    def respawn(g,i):
        """kills player i and waits until he comes in again"""
        p=g.ps[i]; g.run(3.2); p.take(); g.r('sv killplayer %d'%i); return g.run(25,lambda:any('Your class is' in l for l in p.log))
    def traps(g,i=''):
        return [dict(kind=m[0],owner=m[1],org=tuple(map(int,m[2:5])),box=(int(m[5]),int(m[6])),hp=int(m[7]),age=int(m[8]))
            for m in re.findall(r'^(\w+) (\S+) at (-?\d+) (-?\d+) (-?\d+) box (\d+) (\d+) health (-?\d+) age (\d+)',g.r('sv traps %s'%i),re.M)]
    def buy(g,i,**ranks):
        p=g.ps[i]
        for k,n in ranks.items():
            p.cmd('skills')
            for _ in range(SKILL[k]): p.cmd('invnext')
            for _ in range(n): p.cmd('invuse')
        p.cmd('inven'); g.run(1.5+.12*sum(SKILL[k]+n+1 for k,n in ranks.items()))
        return g.r('sv soldier %d'%i).split('\n')[-1].strip()
    def lay(g,i,what,org=ARENA,yaw=0):
        """puts player i at org looking at yaw and lays a trap; gives it back, or what the game said"""
        p=g.ps[i]; p.yaw=yaw; g.tele(i,*org,.4); p.take(); p.cmd(what); g.run(.35); kind=dict(mine='landmine',wire='barbwire').get(what,what)
        said=[l for l in p.take() if re.search('room|Next|Too close|too many|ground|need the skill',l)]; new=[t for t in g.traps(i) if t['kind']==kind]
        return min(new,key=lambda t:t['age']) if new and not said else ' / '.join(said) or 'nothing'
def say(*a): print(*a,flush=True)
def dist(a,b): return math.dist(a[:2],b[:2])

def t_mine(g):
    """time to arm, damage by distance, the owner, crawling, chain"""
    say('  ranks',g.buy(0,mines=5)); x,y,z=ARENA
    m=g.lay(0,'mine'); say('  laid',m); t0=time.time(); mx,my,mz=m['org']; hp=[g.hp(i) for i in range(3)]
    g.tele(0,mx-60,my,mz+25); g.tele(2,mx,my-120,mz+25); g.tele(1,mx,my,mz+25)
    g.run(6,lambda:not g.traps(0)); say('  exploded %.1f s after it was laid, with the enemy on it since before'%(time.time()-t0))
    g.run(.3); say('  damage: on it %d, at 60 (owner) %d, at 120 %d'%tuple(hp[i]-g.hp(i) for i in (1,0,2)))
    m=g.lay(0,'mine'); mx,my,mz=m['org']; g.tele(1,mx,my+140,mz+25); g.run(2.5); h=g.hp(0); g.tele(0,mx,my,mz+25); g.run(1.5)
    say('  the owner on his own armed mine: %d damage, mines %d'%(h-g.hp(0),len(g.traps(0))))
    g.tele(0,x-140,y,z); p=g.ps[1]; p.cmd('stance'); p.cmd('stance'); g.run(1.2); h=g.hp(1); g.tele(1,mx-40,my,mz+25); p.yaw=0; p.fwd=p.run; g.run(1.2); p.fwd=0
    say('  crawls over it from x %d to %d: %d damage, mines %d'%(mx-40,g.soldier(1)['org'][0],h-g.hp(1),len(g.traps(0))))
    g.tele(1,mx,my,mz+25,.6); say('  crawling still on it: mines',len(g.traps(0))); p.cmd('stance'); g.run(1); say('  stands up on it: %d damage, mines %d'%(h-g.hp(1),len(g.traps(0))))
    a=g.lay(0,'mine',(x-60,y,z)); b=g.lay(0,'mine',(x-60,y,z),90); say('  chain: two mines at distance %d'%dist(a['org'],b['org'])); g.tele(0,x-140,y,z); g.tele(1,x+100,y+100,z); g.run(2.2)
    g.tele(1,a['org'][0],a['org'][1],a['org'][2]+25); g.run(.8); say('  steps on one: mines left',len(g.traps(0)))
def t_kill(g):
    """deaths with the default health (100, level 0): obituary, experience of the owner, bag"""
    g.r('level_health 5'); e=len(g.ps); g.join('Eva'); d=e+1; g.join('Dani'); say('  enter',enter(g.ps[e:],[1,1])); g.r('sv givexp %d 3000'%e); g.run(3.5); say('  ranks',g.buy(e,mines=1,wire=1)); E=g.ps[e]
    for what in ('mine','wire','bleeding'):
        g.run(14,lambda:g.hp(d)>0); g.run(3.5); m=g.lay(e,'mine' if what=='mine' else 'wire'); mx,my,mz=m['org']; x0=g.xp(e); g.tele(e,mx-150,my,mz+25); g.run(2.2); E.take(); g.ps[d].take(); h=g.hp(d); t0=time.time()
        g.tele(d,mx,my,mz+25,.15 if what=='bleeding' else 0)
        if what=='bleeding': g.tele(d,mx,my-130,mz+25)
        g.run(60,lambda:g.ps[d].stats[1]<=0); t0=time.time()-t0; g.run(.6); org=g.soldier(d)['org']
        say('  %s: health %d, died %.1f s after; owner reads %s; victim reads %s; xp %s -> %s'%(what,h,t0,E.take()[:4],g.ps[d].take()[:6],x0,g.xp(e)))
        c0=g.soldier(e)['credits']; g.tele(e,mx,my,mz+25,.5); g.tele(e,*org,.6); say('  bag: credits %d -> %d'%(c0,g.soldier(e)['credits']))
        if what=='bleeding': g.run(14,lambda:g.hp(d)>0); g.run(1); h=g.soldier(d); g.run(6); say('  after coming in again: wounds %d, health %d, 6 s later %d'%(h['wounds'],h['hp'],g.hp(d)))
def t_wire(g):
    say('  ranks',g.buy(0,wire=5))
    m=g.lay(0,'wire'); say('  laid',m); mx,my,mz=m['org']; g.tele(0,mx-150,my,mz+25)
    h=g.hp(1); g.tele(1,mx,my,mz+25,.15); a=g.hp(1); say('  first hit',h-a); g.run(3); s=g.soldier(1); say('  3 s inside, still: %d in all, wounds %d'%(h-s['hp'],s['wounds']))
    for pps in (20,100): speed(g,1,(mx-70,my,mz+25),pps)
    h=g.hp(0); g.tele(0,mx,my,mz+25); g.run(1.5); say('  the owner inside: %d damage'%(h-g.hp(0)))
    g.buy(0,mines=1); m2=g.lay(0,'mine',(mx-70,my+10,mz+25)); say('  mine at %d of the wire; traps %d'%(dist(m2['org'],m['org']),len(g.traps(0)))); g.tele(0,mx-160,my-60,mz+25); g.run(2.1); g.tele(1,m2['org'][0],m2['org'][1],m2['org'][2]+25); g.run(.8); say('  it goes off: traps left',g.traps(0))
def t_bleed(g):
    """health lost still and moving, twice 8 seconds"""
    say('  ranks',g.buy(0,wire=5)); m=g.lay(0,'wire'); mx,my,mz=m['org']; g.tele(0,mx-150,my,mz+25); p=g.ps[1]; g.tele(1,mx,my,mz+25,.2); g.tele(1,mx,my-130,mz+25)
    for name,v in (('still',0),('moving',1)):
        h=g.hp(1); t0=time.time(); out=[]
        while time.time()-t0<8:
            p.fwd=v*p.run*(1 if int(2*time.time())%2 else -1); g.run(.2); n=g.hp(1)
            if n!=h: out.append('%.1f:-%d'%(time.time()-t0,h-n)); h=n
        say('  %s: second:health'%name,' '.join(out))
    p.fwd=0
def t_bandage(g):
    say('  ranks',g.buy(0,wire=5)); m=g.lay(0,'wire'); mx,my,mz=m['org']; g.tele(0,mx-150,my,mz+25); p=g.ps[1]
    p.take(); p.cmd('bandage'); g.run(.5); say('  without a wound:',p.take())
    def wound(): g.tele(1,mx,my,mz+25,.2); g.tele(1,mx,my-130,mz+25); p.take()
    def bandage(secs=6):
        t0=time.time(); p.cmd('bandage'); ok=g.run(secs,lambda:any('bandaged your' in l or 'stopped' in l for l in p.log)); return '%.1f s, %s, wounds %d'%(time.time()-t0,p.take(),g.soldier(1)['wounds'])
    wound(); say('  still, First aid 0:',bandage())
    wound(); p.cmd('bandage'); g.run(1); p.fwd=p.run; g.run(.5); p.fwd=0; g.run(4); say('  walks after 1 s:',p.take(),'wounds',g.soldier(1)['wounds'])
    wound(); p.cmd('bandage'); g.run(1); p.btn=1; g.run(.3); p.btn=0; g.run(4); say('  fires after 1 s:',p.take(),'wounds',g.soldier(1)['wounds'])
    say('  ranks',g.buy(1,aid=5)); wound(); h=g.hp(1); say('  still, First aid 5:',bandage(),'health %d -> %d'%(h,g.hp(1)))
def t_mud(g):
    say('  ranks',g.buy(0,mud=5)); m=g.lay(0,'mud'); say('  laid',m); mx,my,mz=m['org']; g.tele(0,mx-150,my+60,mz+25)
    for pps in (20,50,100): speed(g,1,(mx-100,my,mz+25),pps)
    g.tele(1,mx-100,my-100,mz+25); say('  the owner:'); speed(g,0,(mx-100,my,mz+25),20)
def t_hedgehog(g):
    say('  ranks',g.buy(0,hedgehog=5)); p=g.ps[1]; x,y,z=ARENA
    for yaw in (0,45,90,135,180,225,270,315):
        g.r('hedgehog_time 1'); m=g.lay(0,'hedgehog',yaw=yaw); o=g.soldier(0)['org']; q=g.ps[0]; q.yaw=yaw+180; q.fwd=q.run; g.run(.6); q.fwd=0; say('  yaw %3d'%yaw,m if isinstance(m,str) else 'at %d %d of him'%(m['org'][0]-o[0],m['org'][1]-o[1]),'| walks back %d'%dist(o,g.soldier(0)['org'])); g.run(1)
    g.r('hedgehog_time 200')
    m=g.lay(0,'hedgehog'); say('  laid',m); mx,my,mz=m['org']
    for i in (0,1):
        q=g.ps[i]; q.yaw=0; g.tele(1-i,mx-60,my-130,mz+25); g.tele(i,mx-100,my,mz+25); q.fwd=q.run; g.run(1.5); s=g.soldier(i)['org']; q.fwd=0
        g.tele(i,mx-100,my,mz+25); q.fwd=q.run; q.up=200; g.run(1.8); j=g.soldier(i)['org']; q.up=0; q.fwd=0; g.run(.5)
        say('  %s runs against it from x %d: stops at x %d (it is at %d); jumping: x %d z %+d; hedgehogs %d'%(q.name,mx-100,s[0],mx,j[0],j[2]-mz-25,len(g.traps(0))))
    q=g.ps[0]; q.yaw=0; g.tele(1,mx-60,my-130,mz+25); best=0
    for n in range(12):                                 # jumps each time a bit nearer
        g.tele(0,mx-100,my,mz+25,.5); q.fwd=q.run; g.run(.05*n); q.up=200; g.run(.15); q.up=0; g.run(1); q.fwd=0; best=max(best,g.soldier(0)['org'][0])
    say('  jumping over it at the best moment of 12: gets to x %d'%best)
    def shoot(to,secs):
        g.tele(0,mx-110,my,mz+25); g.tele(1,mx+90,my,mz+25); h=g.hp(1); d=(to[0]-q.org[0],to[1]-q.org[1],to[2]-q.org[2]-20); q.yaw=math.degrees(math.atan2(d[1],d[0])); q.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1])))
        r0=q.stats[3]; t0=time.time()
        while time.time()-t0<secs and any(t['org']==m['org'] for t in g.traps(0)): q.btn^=1; g.run(.25)
        q.btn=0; g.run(.2); return 'rounds %d -> %d, %.0f s, enemy -%d, this hedgehog %s'%(r0,q.stats[3],time.time()-t0,h-g.hp(1),[t['hp'] for t in g.traps(0) if t['org']==m['org']])
    say('  shooting at the legs of the enemy behind it:',shoot((mx+90,my,mz+10),2)); q.cmd('reload'); g.run(4)
    say('  shooting at it:',shoot((mx,my,mz+20),5)); q.cmd('reload'); g.run(4); say('  after a reload:',shoot((mx,my,mz+20),6)); q.pitch=0
    g.r('sv traps clear'); g.tele(1,x+64,y,z); g.tele(0,x,y,z); m=g.lay(0,'hedgehog'); say('  with an enemy 64 units ahead:',m,'enemy at',g.soldier(1)['org']); g.tele(1,x,y-130,z); m=g.lay(0,'hedgehog')
    if not isinstance(m,str): mx,my,mz=m['org']; g.tele(1,mx,my,mz+25,.6); g.ps[1].yaw=90; g.ps[1].fwd=g.ps[1].run; g.run(.6); g.ps[1].fwd=0; say('  he is teleported inside: hedgehogs',len(g.traps(0)),'and walks',dist(m['org'],g.soldier(1)['org']))
def t_limits(g):
    """how many at once and the wait, by rank, with a delay of 10 seconds"""
    i=len(g.ps); p=g.join('Lim%d'%(time.time()%100000)); enter([p],[1]); g.r('sv givexp %d 210000'%i); say('  each line: rank, what the game says, traps at once')
    for what,k in (('mine','mines'),('wire','wire'),('mud','mud'),('hedgehog','hedgehog')):
        for rank in range(1,6) if what=='mine' else (1,3,5):
            g.buy(i,**{k:1 if what=='mine' or rank==1 else 2}); g.r('%s_delay 0'%what)
            for n in range(4): g.lay(i,what,yaw=90*n)
            c=len([t for t in g.traps(i) if t['kind']==dict(mine='landmine',wire='barbwire').get(what,what)]); g.r('%s_delay 10'%what); g.run(.4)
            g.lay(i,what); p.cmd(what); g.run(.5); say('  %s rank %d:'%(what,rank),p.take(),c); g.r('%s_delay 0'%what); g.run(11-rank)
def t_leave(g):
    """time on the ground and what stays when the owner dies or leaves"""
    say('  ranks',g.buy(1,mines=1,wire=1,mud=1,hedgehog=1)); g.r('mine_time 5')
    m=g.lay(1,'mine'); t0=time.time(); g.run(9,lambda:not g.traps(1)); say('  mine_time 5: gone after %.1f s'%(time.time()-t0+.35)); g.r('mine_time 120')
    for i,w in enumerate(('mine','wire','mud','hedgehog')): g.lay(1,w,yaw=90*i); g.run(.3)
    say('  four traps:',[t['kind'] for t in g.traps(1)]); g.r('sv killplayer 1'); g.run(3); say('  owner dead:',len(g.traps(1)))
    g.ps[1].cmd('disconnect'); g.run(1); g.ps.pop(1); g.run(1.5); say('  owner left: his',len([t for t in g.traps() if t['owner']=='Beto']),g.r('sv traps').split('\n')[-1])
def t_newmap(g):
    """the next map: no traps, and no wait left from the one before"""
    say('  ranks',g.buy(0,mines=5)); g.r('mine_delay 200'); say('  ',g.lay(0,'mine')); p=g.ps[0]; p.take(); p.cmd('mine'); g.run(.5); say('  again:',p.take())
    say(g.r('sv traps').split('\n')[-1]); g.r('gamemap dday2'); time.sleep(2)
    for q in g.ps: q.pump(); q.begun=False; q.frame=-1; q.menu=''; q.log=[]; q.stats=[0]*32; q.cmd('new')
    say('  in the new map:',enter(g.ps,[1]*len(g.ps),25)); g.run(3.5); say(g.r('sv traps').split('\n')[-1]); say('  ',g.lay(0,'mine')); g.r('mine_delay 0')
def t_spawn(g):
    """a trap on every place where a player comes in, and somebody who comes in on a mine"""
    say('  ranks',g.buy(0,mines=5,hedgehog=5)); n=0; refused=0
    while n<4:
        g.respawn(1); o=g.soldier(1)['org']; n+=1; g.tele(1,*ARENA); m=g.lay(0,'mine',o); h=g.lay(0,'hedgehog',(o[0]-50,o[1],o[2])); say('  came in at',o,'| mine:',m if isinstance(m,str) else 'at %d'%dist(m['org'],o),'| hedgehog:',h if isinstance(h,str) else 'at %d'%dist(h['org'],o))
    g.r('trap_spawn_dist 0'); m=g.lay(0,'mine'); g.respawn(1); t0=time.time(); h=g.hp(1); g.tele(1,m['org'][0],m['org'][1],m['org'][2]+25,0)
    g.run(8,lambda:not g.traps(0)); say('  put on a mine just after coming in: it goes off after %.1f s, damage %d'%(time.time()-t0,h-g.hp(1))); g.r('trap_spawn_dist 80')
def t_end(g):
    """the match ends with somebody bleeding on the wire and another one on a mine"""
    say('  ranks',g.buy(0,mines=5,wire=5)); w=g.lay(0,'wire'); m=g.lay(0,'mine',yaw=180); g.tele(1,w['org'][0],w['org'][1],w['org'][2]+25,1); g.r('timelimit 0.01'); g.tele(2,m['org'][0],m['org'][1],m['org'][2]+25,0)
    g.run(1); h=(g.hp(1),g.hp(2)); g.run(6); say('  health at the end %s, 6 s later %s, traps %d'%(h,(g.hp(1),g.hp(2)),len(g.traps()))); g.r('timelimit 0'); say('  ',g.r('sv traps').split('\n')[-1])
def t_rocket(g):
    """the rocket of an Engineer against a mine and against the wire, without anybody on them"""
    say('  ranks',g.buy(0,mines=5,wire=5)); e=len(g.ps); p=g.join('Inge'); say('  enter',enter([p],[7])); g.run(3.5)
    for what in ('mine','wire'):
        m=g.lay(0,what); mx,my,mz=m['org']; g.tele(0,mx-60,my-140,mz+25); g.tele(1,mx-160,my+120,mz+25); g.tele(2,mx-160,my-140,mz+25); g.run(2); h=g.hp(0)
        g.tele(e,mx+150,my,mz+25); d=(mx-p.org[0],my-p.org[1],mz+4-p.org[2]-4); p.yaw=math.degrees(math.atan2(d[1],d[0])); p.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1])))
        g.run(.3); p.cmd('stance') if what=='mine' else 0; g.run(1); p.cmd('scope'); g.run(.8); p.take(); p.btn=1; g.run(.3); p.btn=0; g.run(4,lambda:not g.traps(0)); say('  %s: left %s, owner -%d, rounds %d'%(what,[t['kind'] for t in g.traps(0)],h-g.hp(0),p.stats[3]),p.take()[:3]); g.run(4)
def t_floor(g):
    """dday2: standing on the floor piece *27 (x 1736-1792, y 1040-1104), that breaks (or a lift: edit the .ent of the run folder)"""
    say('  ranks',g.buy(0,mines=5,hedgehog=5,mud=5,wire=5)); g.tele(0,1764,1072,20,1); say('  stands at',g.soldier(0)['org'])
    for what in ('mine','wire','mud','hedgehog'):
        for yaw in (0,90,180,270):
            m=g.lay(0,what,(1764,1072,20),yaw); say('  %s yaw %d:'%(what,yaw),m if isinstance(m,str) else (m['org'],'ON IT' if 1736<m['org'][0]<1792 and 1040<m['org'][1]<1104 else 'outside'))
def t_door(g):
    """dday2: hedgehog, wire and mine where the door *21 opens"""
    say('  ranks',g.buy(0,mines=5,wire=5,hedgehog=5)); p=g.ps[1]
    for what in ('hedgehog','wire','mine'):
        for side,yaw in ((-1340,0),(-1248,180)):
            m=g.lay(0,what,(side,329,25),yaw); g.tele(0,-1400 if side<-1294 else -1190,329,25)
            a,b=(-1360,0) if side>-1294 else (-1230,180); g.tele(1,a,329,25); h=g.hp(1); p.yaw=b; xs=[]
            for _ in range(8): p.fwd=p.run; g.run(.5); xs.append(g.soldier(1)['org'][0])
            p.fwd=0; g.run(3); say('  %s from x %d:'%(what,side),m if isinstance(m,str) else m['org'],'| enemy walks from x %d, every half second:'%a,xs,'damage',h-g.hp(1),'traps',len(g.traps(0))); g.run(1)
def pos(g,i):
    m=re.search(r'health (-?\d+)/\d+ .*origin (-?\d+) (-?\d+) (-?\d+) speed (\d+)',g.r('sv soldier %d'%i)); return tuple(map(int,m.groups())) if m else None
def t_bots(g,secs=60,lay=True,kinds=('mine','wire','mud','hedgehog')):
    """a minute with bots (server with +set bots 1): Ana and Beto put traps where the bots have walked"""
    say('  ranks',g.buy(0,mines=5,wire=5,mud=5,hedgehog=5),g.buy(1,mines=5,wire=5,mud=5,hedgehog=5)); g.run(8)
    ids=[int(n) for n in re.findall(r'^\D{0,3}(\d+)\D',g.r('sv listplayers'),re.M)]; bots=[i for i in range(3,16) if pos(g,i)]
    import random; trail=[]; still={}; long=[]; n=0; laid=0; t0=time.time(); lt0=int(re.search(r'time (\d+)',g.r('sv traps 15')).group(1)); worst=0
    while time.time()-t0<secs:
        b=bots[n%len(bots)]; o=pos(g,b); n+=1
        if o and o[0]>0:
            if o[4]>60: trail.append(o[1:4])
            a=still.get(b)
            if a and math.dist(a[0],o[1:4])<24:
                if time.time()-a[1]>8 and not a[2]: a[2]=1; long.append((b,o[1:4],[t['kind'] for t in g.traps() if dist(t['org'],o[1:4])<70]))
            else: still[b]=[o[1:4],time.time(),0]
        if lay and len(trail)>8 and n%2:
            w=(n//2)%2; h=g.ps[w]; h.yaw=random.choice((0,90,180,270)); q=random.choice(trail[-25:]); g.r('sv tele %d %d %d %d'%(w,*q)); g.run(.12); h.cmd(kinds[(n//4)%len(kinds)]); laid+=1
        g.run(.06)
    e=int(re.search(r'time (\d+)',g.r('sv traps 15')).group(1)); say('  %d bots, %d traps tried, %d on the ground; the game advanced %d s in %.0f'%(len(bots),laid,len(g.traps()),e-lt0,time.time()-t0)); say('  bots 8 s in the same place (with the traps nearer than 70):',long)
def t_nobots(g):
    """the same without traps, to compare"""
    t_bots(g,60,False)
def t_bothogs(g): t_bots(g,75,True,('hedgehog',))
def t_crowd(g):
    """16 players with all their traps in the same area: entities, and the rate of the server"""
    while len(g.ps)<16: g.join('P'+chr(65+2*len(g.ps)))
    say('  enter',enter(g.ps[3:],[1+i%8 for i in range(len(g.ps)-3)],8),'playing',sum(p.stats[1]>0 for p in g.ps))
    for i in range(3,16): g.r('sv givexp %d 210000'%i)
    for k in range(4):
        for p in g.ps[3 if k==0 else 0:]:
            p.cmd('skills'); [p.cmd('invnext') for _ in range(k)]; [p.cmd('invuse') for _ in range(5)]
        g.run(3)
    lt=lambda:int(re.search(r'time (\d+)',g.r('sv traps 15')).group(1)); t0=time.time(); l0=lt()
    for n in range(12):         # the listing of all the traps does not fit in one answer: only the last line is used
        for i,p in enumerate(g.ps):
            if n%4==0: g.r('sv tele %d %d %d %d'%(i,ARENA[0]-150+(i%4)*100,ARENA[1]-150+(i//4)*100,30)); 
            p.yaw=90*(n%4)+i*20; p.cmd(('mine','wire','mud','hedgehog')[n%4])
        g.run(1.2)
        if n%4==3: say('  ',g.r('sv traps 15').split('\n')[-1])
    say('  refused:',sum(any('too many' in l for l in p.log) for p in g.ps),'players')
    say('  the game advanced %d s in %.0f'%(lt()-l0,time.time()-t0)); say('  health of all:',[p.stats[1] for p in g.ps])
def speed(g,i,start,pps,yaw=0,secs=1.6):
    """runs from start sending pps packets per second and prints the speed at each place"""
    p=g.ps[i]; p.yaw=yaw; g.tele(i,*start,.3); others=[q for q in g.ps if q is not p]; p.ms=1000//pps; t0=time.time(); last=0; path=[]; n=0
    while time.time()-t0<secs:
        now=time.time()-t0
        while n<now*pps: p.pump(); p.fwd=p.run; p.send(); n+=1
        if now-last>.045:
            last=now
            for q in others: q.pump(); q.send()
        if not path or path[-1][1]!=tuple(p.org): path.append((now,tuple(p.org)))
        time.sleep(.002)
    p.fwd=0; p.ms=50; g.run(.3)
    say('  %3d packets/s, speed by position (x from the start: units/s):'%pps,' '.join('%d:%d'%(b[1][0]-start[0],math.dist(a[1][:2],b[1][:2])/max(b[0]-a[0],.001)) for a,b in zip(path[::2],path[2::2])))
TESTS={k[2:]:v for k,v in list(globals().items()) if k.startswith('t_')}
if __name__=='__main__':
    g=Game(int(sys.argv[1]),['Ana','Beto','Ciro'])
    for t in sys.argv[2:]:
        for i in range(len(g.ps)):                      # all of them with their health
            if t!=sys.argv[2] and g.hp(i)<g.soldier(i)['max']: g.respawn(i); g.run(3.2)
        g.r('sv traps clear'); say(t); TESTS[t](g)

"""Tests of the Team Deathmatch (p_tdm.c) with headless players. Start a server first, with a new run folder:

    tools/test/server.sh <port> 280 <so> <run> +set ffa 0 +set tdm 1 +set sv_iplimit 16 &
    python tools/test/test_tdm.py <port> <test> [<test> ...]

warmup, suicide, leave, entry, balance, ask, friendly, talents, fire, burnout, safe, traps, charge, bag, gear, bleed, spawn, frags, time, tie, draw, hud, crowd, bots    see each one
Every test starts with nobody inside. The ones that end a match go last and alone (frags, time, tie, draw), with
+set sv_maplist dday1,dday2 +set sv_allow_map 1: without the second one the engine refuses to change the map. bots needs +set bots 1 +set alliedlevel 3 +set axislevel 3. Each line says OK or FAIL and what was seen.
"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
ARENA=(-233,793,17)
NAMES=['Ana','Beto','Ciro','Dora','Eloy','Fabi','Gina','Hugo','Ines','Juan']      # different ports for each one
fails=0
def say(*a): print(*a,flush=True)
def check(what,ok,*seen):
    global fails; fails+=not ok; say('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen)
class LongRcon(Rcon):
    """the state of 16 players comes in more than one packet"""
    def __call__(s,c):
        s.k.settimeout(.01)
        try:
            while True: s.k.recv(65536)
        except OSError: s.k.settimeout(.6)
        t=Rcon.__call__(s,c); s.k.settimeout(.04)
        try:
            while len(t)>900: t+=s.k.recv(65536)[4:].decode('latin-1').replace('print\n','',1)
        except OSError: pass
        s.k.settimeout(.6); return t.strip()
class Game:
    def __init__(g,port):
        g.port=port; g.r=LongRcon(port,'pocpoc'); g.ps={}
        for _ in range(60):
            if g.r('status'): break
            time.sleep(.5)
        g.r('sv cover clear'); g.cvars(); g.r('sv_iplimit 100'); g.r('level_health 45')
    def cvars(g,**k):
        for c,v in dict(dict(minplayers=4,count_bots=0,countdown=2,grace=30,fraglimit=50,timelimit=10,suddendeath=60,win_xp=50,balance_time=3),**k).items(): g.r('tdm_%s %s'%(c,v))
        for c in ('mine','wire','mud','hedgehog','c4'): g.r(c+'_delay 0')
    def run(g,secs,until=None): return run(list(g.ps.values()),secs,until)
    def join(g,names,classes=None,secs=22):
        ps=[]
        for n in names: ps.append(Player(g.port,n).connect()); g.ps[n]=ps[-1]; g.run(.4)
        t=time.time(); classes=classes or [1]*len(ps); chosen=set(); done=lambda p: any('Your class' in x for x in p.log) and p.stats[1]>0
        while time.time()-t<secs and not all(done(p) for p in ps):
            for p,c in zip(ps,classes):
                if p.name not in chosen and 'Choose a Class' in p.menu: pick([p],p,0,0,c-1); chosen.add(p.name)
            g.run(.1)
        g.run(.4); return all(done(p) for p in ps)
    def leave(g,*names):
        for n in names: g.ps[n].cmd('disconnect')
        g.run(.4)
        for n in names: g.ps.pop(n)
        g.run(.3)
    def st(g):
        t=g.r('sv tdm'); m=re.match(r'(\w+)( sudden)? score (-?\d+)-(-?\d+) players (\d+)-(\d+) people (\d+) time (\d+) left (\d+)',t)
        if not m: return None
        s=dict(state=m[1],sudden=bool(m[2]),score=(int(m[3]),int(m[4])),players=(int(m[5]),int(m[6])),people=int(m[7]),time=int(m[8]),left=int(m[9]),p={})
        for l in re.findall(r'^\s*(\d+) (.+?) team (\d) class (\d+) level (\d+) score (-?\d+) kills (\d+) deaths (\d+) health (-?\d+)( bot)?( menu)?',t,re.M):
            s['p'][l[1]]=dict(id=int(l[0]),team=int(l[2]),cls=int(l[3]),level=int(l[4]),score=int(l[5]),kills=int(l[6]),deaths=int(l[7]),hp=int(l[8]),bot=bool(l[9]),menu=bool(l[10]))
        return s
    def id(g,n): return g.st()['p'][n]['id']
    def team(g,t): return [n for n,p in g.st()['p'].items() if p['team']==t]
    def soldier(g,n):
        t=g.r('sv soldier %d'%g.id(n)); m=re.search(r'health (-?\d+)/(\d+) wounds (\d+).*credits (\d+) origin (-?\d+) (-?\d+) (-?\d+) speed (\d+)',t); x=re.search(r'level (\d+) xp (\d+).*kills (\d+) deaths (\d+)',t)
        v=[int(i) for i in m.groups()]; return dict(hp=v[0],max=v[1],wounds=v[2],credits=v[3],org=v[4:7],speed=v[7],xp=tuple(map(int,x.groups()[:2])),kills=int(x[3]),deaths=int(x[4]))
    def tele(g,n,x,y,z,secs=.25,yaw=None):
        if yaw is not None: g.ps[n].yaw=yaw
        g.r('sv tele %d %d %d %d'%(g.id(n),x,y,z)); g.run(secs)
    def hurt(g,v,a,dmg,mod,times=1): t=g.r('sv hurt %d %d %d %d %d'%(g.id(v),g.id(a),dmg,mod,times)); g.run(.15); m=re.search(r'times: (-?\d+) health, (\d+)',t); return (int(m[1]),int(m[2])) if m else t
    def kill(g,v,a): g.run(.1); g.hurt(v,a,5000,58); g.run(1,lambda:g.ps[v].stats[1]<=0)
    def alive(g,*names): return g.run(15,lambda:all(g.ps[n].stats[1]>0 for n in names)) and (g.run(3.4) or True)      # and out of the protection
    def wait(g,state,secs=15): return g.run(secs,lambda:(g.st() or {}).get('state')==state)
    def match(g,n=4,classes=None,**k):
        """n players in a match that has begun, out of the protection of the spawn"""
        g.cvars(**dict(dict(minplayers=n),**k)); ok=g.join(NAMES[:n],classes); ok=g.wait('match') and ok; g.run(3.6); s=g.st(); a,b=g.team(0),g.team(1)
        check('a match of %d'%n,ok and s['state']=='match' and abs(len(a)-len(b))<2,s['players'] if s else s); return a,b
    def strong(g):
        """level 20 and full health for everybody (1000): what is measured does not kill"""
        s=g.st()
        for n,p in s['p'].items(): g.r('sv givexp %d 210000'%p['id']); g.r('sv hurt %d %d 0 58 1'%(p['id'],p['id']))
        g.run(.3)
    def buy(g,n,skill,ranks):
        i=dict(mines=0,wire=1,mud=2,hedgehog=3,charge=4,beartrap=5,fakebag=6)[skill]; g.r('sv givexp %d 210000'%g.id(n)); p=g.ps[n]; p.cmd('skills'); [p.cmd('invnext') for _ in range(i)]; [p.cmd('invuse') for _ in range(ranks)]; p.cmd('putaway'); g.run(1+.12*(i+ranks))
    def traps(g): return re.findall(r'^(\w+) (\S+) at (-?\d+) (-?\d+) (-?\d+)',g.r('sv traps'),re.M)
    def lay(g,n,what,org=ARENA):
        g.r('sv traps clear'); p=g.ps[n]; g.tele(n,*org,.4,yaw=0); p.take(); p.cmd(what); g.run(.4); t=g.traps(); return tuple(map(int,t[0][2:])) if t else p.take()
    def empty(g):
        if g.ps: g.leave(*list(g.ps))
        g.run(.2); time.sleep(.5)

def t_warmup(g):
    """3 players: nothing counts. The fourth: countdown and a clean match"""
    g.cvars(); g.join(NAMES[:3],[1,2,5]); s=g.st(); a,b,c=NAMES[:3]
    check('warmup with 3',s['state']=='warmup' and s['people']==3,s['state'],s['players'])
    seen=[v for v in g.ps[a].cs.values() if 'Waiting' in v]; check('the message',seen==['Waiting for players 3/4'],seen)
    g.run(3.2); e=[n for n in (b,c) if s['p'][n]['team']!=s['p'][a]['team']][0]; x0=g.soldier(a); d0=g.soldier(e); g.ps[a].take(); g.ps[e].take(); g.kill(e,a); g.run(.5); s=g.st(); x=g.soldier(a); o=g.soldier(e)['org']
    check('a death in the warmup: no score, XP, bag nor death',s['score']==(0,0) and s['p'][a]['score']==0 and x['xp']==x0['xp'] and x['kills']==x0['kills'] and g.soldier(e)['deaths']==d0['deaths'],s['score'],x['xp'],[l for l in g.ps[e].log if 'shredded' in l or 'wire' in l][:1])
    g.tele(a,*o,.6); check('no credits to take',g.soldier(a)['credits']==x0['credits']); g.buy(a,'mines',1); g.tele(a,*ARENA,.4); g.ps[a].cmd('mine'); g.run(.5); n=len(g.traps()); g.alive(e); g.hurt(e,a,30,58)
    g.ps[a].take(); hp=g.soldier(e)['hp']; ok=g.join(['Dora'],[9]); c=g.wait('match',20); g.run(.4); s=g.st(); say('   ',[l for l in g.ps[a].take() if 'match' in l.lower()])
    q={k:g.soldier(k) for k in s['p']}; check('the match with 4',ok and c and s['players']==(2,2) and s['score']==(0,0),s['players'],s['score'])
    check('everybody comes in clean',all(v['hp']==v['max'] and not v['wounds'] for v in q.values()) and not g.traps() and n==1,'%d of health before; traps %d -> %d;'%(hp,n,len(g.traps())),{k:v['org'] for k,v in q.items()})
    check('classes kept',[s['p'][k]['cls'] for k in NAMES[:4]]==[1,2,5,9],[s['p'][k]['cls'] for k in NAMES[:4]])
    g.run(3.2); x0=g.soldier(a); g.kill(e,a); g.run(.5); s=g.st(); x=g.soldier(a); t=s['p'][a]['team']; check('and now a death counts',s['score'][t]==1 and s['score'][1-t]==0 and x['kills']==x0['kills']+1 and s['p'][e]['deaths']==1,s['score'],x0['kills'],x['kills'])
def t_suicide(g):
    """a suicide, and a change of team with a wound, are a frag for the others"""
    a,b=g.match(4,minplayers=2,balance_time=0); v=a[0]; g.hurt(v,v,5000,57); g.run(1); s=g.st(); check('a suicide: 0-1, and -1 for him',s['score']==(0,1) and s['p'][v]['score']==-1 and s['p'][v]['deaths']==1,s['score'],s['p'][v]); g.alive(v)
    g.leave(b[0]); g.hurt(v,b[1],30,58); p=g.ps[v]; p.cmd('dday_menu_team'); g.run(1.5); p.cmd('invnext'); p.cmd('invuse'); g.run(1.5); s=g.st(); check('he changes with a wound: one more',s['p'][v]['team']==1 and s['score']==(0,2),s['score'],s['p'][v],[l for l in p.log if 'team' in l][-2:])
def t_leave(g):
    """under the minimum in the middle: a grace time, back in time, and then the warmup"""
    a,b=g.match(4,grace=8); g.kill(b[0],a[0]); g.run(.3); s=g.st(); t=s['p'][a[0]]['team']; v=[n for n in NAMES[:4] if n not in (a[0],b[0])][0]
    g.leave(v); g.run(1); s=g.st(); check('it goes on with 3',s['state']=='match' and s['score'][t]==1,s['state'],s['score'],[x for x in g.ps[a[0]].cs.values() if 'Waiting' in x])
    ok=g.join(['Juan']); g.run(.5); s=g.st(); check('somebody comes: the match goes on',ok and s['state']=='match' and s['score'][t]==1,s['players'],s['score']); g.run(8); check('and it is not cut after the grace',g.st()['state']=='match')
    g.leave('Juan'); t0=time.time(); g.wait('warmup',15); s=g.st(); check('nobody comes: warmup',s['state']=='warmup' and s['score']==(0,0),'after %.1f s'%(time.time()-t0),s['score'],[l for l in g.ps[a[0]].take() if 'enough' in l])
def t_entry(g):
    """each one goes to the smaller team; with the same size, to the one that is losing"""
    g.cvars(minplayers=2); sizes=[]
    for n in NAMES[:5]:
        g.join([n]); s=g.st(); sizes.append((len(g.team(0)),len(g.team(1))))
    check('always even',all(abs(x-y)<2 for x,y in sizes),sizes); g.join([NAMES[5]]); g.wait('match'); g.run(3.6); a,b=g.team(0),g.team(1); g.kill(b[0],a[0]); g.run(.3); s=g.st(); g.join([NAMES[6]]); t=g.st()['p'][NAMES[6]]['team']; check('3-3 and losing: he goes there',s['score'][1-t]>s['score'][t],s['score'],'team',t)
def t_balance(g):
    """two of the same team leave: the last one who came into the other goes there, only when he dies, with his score"""
    a,b=g.match(6,minplayers=2); s=g.st(); say('   ',a,b)
    g.leave(*b[1:]); g.run(1); g.kill(b[0],a[-1]); g.run(4); s=g.st(); last=a[-1]; check('3-1: nobody alive is moved',s['players']==(3,1) or s['players']==(1,3),s['players'],[l for l in g.ps[last].log if 'uneven' in l][:1])
    before=g.st()['p'][last]; g.alive(b[0]); g.kill(a[0],b[0]); g.run(1); s=g.st(); say('    another one dies:',s['players']); g.alive(a[0],b[0]); cr=g.soldier(last)['credits']; g.ps[last].take()
    if s['p'][last]['team']==before['team'] and s['players'] in ((3,1),(1,3)): g.kill(last,b[0]); g.run(1)
    s=g.st(); moved=[n for n in a if s['p'][n]['team']!=before['team']]; check('one is moved: 2-2',s['players']==(2,2) and len(moved)==1,s['players'],moved,[l for l in g.ps[moved[0]].log if 'even' in l][:2] if moved else '')
    if moved:
        m=moved[0]; ok=g.alive(m); q=g.st()['p'][m]; check('he comes in there with his class and score',ok and q['cls']==1 and q['score']==(before['score'] if m==last else s['p'][m]['score']),q)
        others=[n for n in s['p'] if s['p'][n]['team']==before['team']]; g.leave(*others); g.run(1); s=g.st(); say('    the two of the other team leave:',s['players']); b0=[n for n in s['p'] if n!=m][0]
        for n in (m,b0): g.r('sv hurt %d %d 5000 58 1'%(g.id(n),g.id(n))); g.run(.1)
        g.run(4.5); g.r('sv killplayer %d'%g.id(m)); g.run(2); s2=g.st(); check('the same one is not moved twice in a row',s2['p'][m]['team']==q['team'],{n:p['team'] for n,p in s2['p'].items()})
def t_ask(g):
    """the player asks to change, from the menu"""
    def ask(n,team): p=g.ps[n]; p.menu=''; p.take(); p.cmd('dday_menu_team'); g.run(3,lambda:'Choose a Team' in p.menu); m=p.menu; [p.cmd('invnext') for _ in range(team)]; p.cmd('invuse'); g.run(1); return p.take(),m
    a,b=g.match(4,minplayers=2); s=g.st(); t0=s['p'][a[0]]['team']; r,m=ask(a[0],1); check('2-2: he cannot',g.st()['p'][a[0]]['team']==0 and any('uneven' in l for l in r),m,'|',[l for l in r if 'uneven' in l])
    g.r('tdm_balance_time 0'); g.leave(b[0]); r,m=ask(a[0],1); g.run(.3); s=g.st(); check('2-1: he can, and he dies for it without a frag for them',s['p'][a[0]]['team']==1 and s['score']==(0,0),s['players'],s['score'],[l for l in r if 'team' in l]); ok=g.alive(a[0]); check('he comes in there',ok and g.soldier(a[0])['hp']>0)
    r,m=ask(a[0],0); check('and not again at once',g.st()['p'][a[0]]['team']==1,[l for l in r if 'again' in l or 'uneven' in l])
def modnum():
    src=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../src/'); h=''.join(open(src+f,encoding='latin-1').read() for f in ('g_local.h','x_fire.h')); return {k.lower():int(v) for k,v in re.findall(r'^#define\s+MOD_(\w+)\s+(\d+)',h,re.M)}
def t_friendly(g):
    """each kind of damage, 6 times, to a team mate and to an enemy (what comes after the hit: wounds, bleeding, slowness)"""
    a,b=g.match(4,classes=[6,6,6,6]); M=modnum(); g.tele(a[0],*ARENA); g.tele(a[1],ARENA[0]+90,ARENA[1],ARENA[2]); g.tele(b[0],ARENA[0]-90,ARENA[1],ARENA[2]); bad=[]; none=[]
    g.r('class_airborne "90 1"'); g.r('sv givexp %d 210000'%g.id(a[0]))
    for k in 'pistol shotgun shotgun2 rifle lmg hmg submg sniper browning knife fists bayonet helmet rocket r_splash g_splash hg_splash tnt_splash explosive mine wire wound fire_splash on_fire fireball bottle tankhit airstrike_splash plonk'.split():
        if k not in M: say('    no MOD_%s'%k); continue
        m=g.hurt(a[1],a[0],20,M[k],6); w=g.soldier(a[1])['wounds']; e=g.hurt(b[0],a[0],5,M[k],2)
        if m!=(0,0) or w: bad.append((k,m,w))
        if not isinstance(e,tuple) or e[0]<=0: none.append((k,e))
        if g.ps[b[0]].stats[1]<=0: g.alive(b[0])
    s=g.st(); check('no kind of damage to a team mate',not bad and s['score']==(0,0),bad); check('and all of them hurt the enemy',not none,none)
    h=g.soldier(a[0])['hp']; e=g.hurt(a[0],a[0],20,M['mine'],1); check('his own explosion does hurt him',e[0]==20,e)
def aimshoot(g,n,to,secs,taps=True):
    p=g.ps[n]; d=(to[0]-p.org[0],to[1]-p.org[1],to[2]-p.org[2]-22); p.yaw=math.degrees(math.atan2(d[1],d[0])); p.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1]))); g.run(.3); t=time.time()
    while time.time()-t<secs: p.btn=1; g.run(.35); p.btn=0 if taps else 1; g.run(.12)
    p.btn=0; g.run(.2)
def t_fire(g):
    """real attacks: knife, Light Gunner, Engineer and Flamethrower, at a team mate and at an enemy"""
    x,y,z=ARENA; a,b=g.match(6,classes=[9,9,7,7,3,3]); s=g.st(); by={(s['p'][n]['cls'],s['p'][n]['team']):n for n in s['p']}; say('   ',by)
    g.strong()
    n=a[0]; mate=a[1]; foe=b[0]; out=[]
    for v in (mate,foe):
        g.alive(n,v); g.tele(n,x,y,z,.2,yaw=0); g.tele(v,x+45,y,z,.3); g.ps[n].cmd('use melee'); g.run(1.2); h=g.soldier(v)['hp']; aimshoot(g,n,(x+45,y,z),1.6); out.append(h-g.soldier(v)['hp'])
    check('knife: team mate 0, enemy more',out[0]==0 and out[1]!=0,out)
    for cls,name,dist_,secs in ((3,'machine gun',150,2),(7,'rocket',200,3),(9,'flames',110,2.5)):
        g.run(10)       # a bullet can light the tank of a flamethrower: until that fire is out
        who=[n for (c,t),n in by.items() if c==cls]
        if not who: continue
        n=who[0]; t=s['p'][n]['team']; mate=[k for k in s['p'] if s['p'][k]['team']==t and k!=n][0]; foe=[k for k in s['p'] if s['p'][k]['team']!=t][0]; out=[]
        for v,w in ((mate,foe),(foe,mate)):
            g.alive(n,v); 
            for k in s['p']:
                if k not in (n,v): g.tele(k,x-400,y-150,z,0)
            g.tele(n,x-dist_//2,y,z,.2,yaw=0); g.tele(v,x+dist_//2,y,z,.4)
            if cls==9: g.ps[n].cmd('use Flamethrower'); g.run(1.5)      # he had the knife
            if cls==7: g.ps[n].cmd('stance'); g.run(1); g.ps[n].cmd('scope'); g.run(1)
            h=g.soldier(v); q=g.ps[n].stats[3]; g.ps[v].take(); aimshoot(g,n,(x+dist_//2,y,z-6 if cls==7 else z+5),secs,cls!=9); g.run(.5); q-=g.ps[n].stats[3]; g.run(1); e=g.soldier(v); out.append((h['hp']-e['hp'],e['wounds'],[l for l in g.ps[v].take() if 'hit' in l or 'burn' in l or l=='ate'][:1],'rounds %d'%q))
            if cls==7: g.ps[n].cmd('stance'); g.ps[n].cmd('stance'); g.ps[n].cmd('reload'); g.run(5)
        check(name+': team mate 0, enemy more',out[0][0]==0 and not out[0][1] and not out[0][2] and (out[1][0]>0 or 'ate' in out[1][2]),'team mate',out[0],'enemy',out[1])
def t_burnout(g):
    """two enemies that burn side by side and do not move: the fire ends (burn_time), and does not go from one to the other for ever"""
    x,y,z=ARENA; a,b=g.match(4,classes=[9,9,3,3]); g.strong(); g.r('burn_time 8'); s=g.st(); n=[k for k in s['p'] if s['p'][k]['cls']==9][0]; t=s['p'][n]['team']; f=[k for k in s['p'] if s['p'][k]['team']!=t]; m=[k for k in s['p'] if s['p'][k]['team']==t and k!=n][0]
    g.tele(m,x-400,y-150,z,0); g.tele(n,x-55,y,z,.2,yaw=0); g.tele(f[0],x+55,y,z,0); g.tele(f[1],x+55,y+36,z,.4); aimshoot(g,n,(x+55,y,z+5),1,False); g.tele(n,x-400,y-100,z,0); log=[]; t0=time.time()
    while time.time()-t0<17: g.run(1); s=g.st(); log.append((round(time.time()-t0),s['p'][f[0]]['hp'],s['p'][f[1]]['hp']))
    end=[max([i for i,_,_ in log[1:] if [q for q in log if q[0]==i][0][k]!=log[max(0,[q[0] for q in log].index(i)-1)][k]] or [0]) for k in (1,2)]
    check('both burnt',log[0][1]<1000 and min(q[2] for q in log)<1000,log[0]); check('and the fire ends by itself',max(end)<=14 and log[-1][1:]==log[-3][1:],'last loss at',end,log[::3]+log[-1:])
def t_talents(g):
    """what the Light Gunner does better slows an enemy and not a team mate"""
    a,b=g.match(4,classes=[3,3,3,3]); x,y,z=ARENA; g.strong(); g.run(1); out=[]
    for n in (a[1],b[0]):
        g.tele(n,x-150,y,z,.3,yaw=0); q=g.ps[n]; q.fwd=q.run; g.run(.5); v0=g.soldier(n)['speed']; g.hurt(n,a[0],1,modnum()['shotgun2']); g.run(.3); out.append((v0,g.soldier(n)['speed'])); q.fwd=0; g.run(.5)
    check('Light Gunner: a team mate goes on, an enemy is slower',out[0][1]>.9*out[0][0] and out[1][1]<.7*out[1][0],out)
def make_ent(folder):
    """ents/dday2_tdm.ent: the entities of dday2 and a spawn area of team 0 in the ARENA, from x -150"""
    d=open('D:/2022/ddaychile/installer/Dday Normandy/dday/maps/dday2.bsp','rb').read(); o,l=struct.unpack_from('<ii',d,8); os.makedirs(folder,exist_ok=True)
    open(os.path.join(folder,'dday2_tdm.ent'),'wb').write(d[o:o+l].rstrip(b'\0')+b'{\n"min" "-150 700 -50"\n"max" "50 900 150"\n"obj_owner" "0"\n"classname" "spawn_protect"\n}\n')
def t_safe(g):
    """a mine that goes off next to somebody who is in the spawn area of his team, and then out of it. Before the server:
    python test_tdm.py ent <run>/dday/ents"""
    a,b=g.match(4); v,w=a; e=b[0]; g.strong(); g.buy(e,'mines',5); x,y,z=ARENA; out=[]
    for at in (-125,-269):
        g.tele(v,x-300,y,z); g.tele(w,x-400,y,z); m=g.lay(e,'mine'); g.tele(e,x-500,y,z); g.run(2); g.tele(v,at,y,z,.5); o=g.soldier(v); h=o['hp']; g.tele(w,m[0],m[1],m[2]+25,1); out.append((h-g.soldier(v)['hp'],round(abs(o['org'][0]-m[0])),o['org'][0]))
    check('in his spawn area nothing, out of it yes',out[0][0]==0 and out[1][0]>50 and out[0][1]<80,'(damage, distance to the mine, x)',out)
def t_traps(g):
    """on the traps of a team mate and of an enemy"""
    a,b=g.match(4); own,mate,foe=a[0],a[1],b[0]; x,y,z=ARENA; g.strong(); g.tele(b[1],x-500,y,z)
    for w in ('mines','wire','mud','hedgehog'): g.buy(own,w,3)
    for what in ('mine','wire'):
        for n in (mate,foe):
            m=g.lay(own,what); g.tele(own,x-150,y,z); g.run(2.1); h=g.soldier(n)['hp']; g.ps[n].take(); g.tele(n,m[0],m[1],m[2]+25,1.2); e=g.soldier(n); left=len(g.traps()); d=h-e['hp']
            if n==mate: check('%s, a team mate on it: nothing'%what,d==0 and not e['wounds'] and left==1,d,e['wounds'],left)
            else: check('%s, an enemy on it'%what,d>0,d,'wounds',e['wounds'],'traps left',left)
            g.tele(n,x+300,y,z,.2); g.ps[n].cmd('bandage')
    g.run(4.5); m=g.lay(own,'mine'); g.run(2.1); g.tele(own,m[0]-60,m[1],m[2]+25); g.tele(mate,m[0]+60,m[1],m[2]+25); h=[g.soldier(n)['hp'] for n in (own,mate)]; g.tele(foe,m[0],m[1]+30,m[2]+25); g.tele(foe,m[0],m[1],m[2]+25,1); d=[h[i]-g.soldier(n)['hp'] for i,n in enumerate((own,mate))]; check('an enemy sets it off next to the owner and the team mate: only the owner loses',d[0]>0 and d[1]==0,d)
    for n in (mate,foe):
        m=g.lay(own,'mud'); g.tele(own,x-200,y+80,z); g.tele(n,m[0]-15,m[1],m[2]+25,.2,yaw=0); p=g.ps[n]; p.fwd=p.run; g.run(.25); v=g.soldier(n)['speed']; p.fwd=0; g.run(.2); check('mud, %s'%('a team mate runs' if n==mate else 'an enemy is slow'),v>140 if n==mate else 0<v<=95,v)
    g.tele(foe,x+300,y,z); g.tele(mate,x+300,y+80,z); m=g.lay(own,'hedgehog'); g.tele(own,x-200,y+80,z); p=g.ps[mate]; g.tele(mate,m[0]-90,m[1],m[2]+25,.3,yaw=0); p.fwd=p.run; g.run(1.2); p.fwd=0; o=g.soldier(mate)['org']; check('the hedgehog stops a team mate',o[0]<m[0]-20,o[0],m[0])
def t_charge(g):
    """a charge of TNT next to a team mate and to an enemy"""
    a,b=g.match(4); own,mate,foe=a[0],a[1],b[0]; x,y,z=ARENA; g.strong(); g.tele(b[1],x-500,y,z); g.buy(own,'charge',5); m=g.lay(own,'c4'); g.tele(own,x-300,y,z); g.tele(mate,m[0]+60,m[1],z); g.tele(foe,m[0],m[1]+60,z); g.run(1.2)
    h=[g.soldier(n)['hp'] for n in (mate,foe)]; g.ps[own].cmd('detonate'); g.run(.8); d=[h[i]-g.soldier(n)['hp'] for i,n in enumerate((mate,foe))]; check('nothing to the team mate, the enemy loses',d[0]==0 and d[1]>50 and not g.traps(),d)
def t_bag(g):
    """the bag is for the enemies of the dead player"""
    a,b=g.match(4); x,y,z=ARENA; g.tele(b[0],x,y,z); g.tele(b[1],x-200,y,z); g.tele(a[0],x-300,y,z); g.kill(b[0],a[0]); g.run(1.2); c=g.soldier(b[1])['credits']; g.tele(b[1],x,y,z,.6); g.tele(b[1],x-200,y,z,.3); d=g.soldier(b[1])['credits']; c0=g.soldier(a[1])['credits']; g.tele(a[1],x,y,z,.6); e=g.soldier(a[1])['credits']
    check('his team mate cannot take it, an enemy can',c==d and e>c0,'team mate %d -> %d, enemy %d -> %d'%(c,d,c0,e))
def t_gear(g):
    """the piece that a dead player leaves is for his enemies, as the bag"""
    a,b=g.match(4); x,y,z=ARENA; g.r('gear_drop 100'); has=lambda n: g.r('sv gear %d'%g.id(n)).count('gear '); g.tele(b[0],x,y,z); g.tele(b[1],x-200,y,z); g.tele(a[0],x-300,y,z); g.tele(a[1],x+190,y,z); g.kill(b[0],a[0]); g.run(1.2)
    m=re.search(r'^ground (\w+) \d at (-?\d+) (-?\d+)',g.r('sv gear %d'%g.id(a[0])),re.M); check('he leaves one',m); u,v=int(m[2]),int(m[3]); g.tele(b[1],u,v,z,.7); g.tele(b[1],x-200,y,z,.3); c=has(b[1]); g.tele(a[1],u,v,z,.7); check('his team mate cannot take it, an enemy can',c==0 and has(a[1])==1,c,has(a[1])); g.r('gear_drop 0')
def t_bleed(g):
    """the wire of one, a shot of another one, and he bleeds to death: the frag is of the wire. If its owner is not there any more, of the shooter"""
    a,b=g.match(6,minplayers=2); own,shoot=a[0],a[1]; x,y,z=ARENA; g.strong(); g.buy(own,'wire',2); g.r('tdm_balance_time 0')
    for left in (False,True):
        v=b[0]; g.alive(v); m=g.lay(own,'wire'); g.tele(own,x-200,y,z); g.tele(v,m[0],m[1],m[2]+25,.15); g.tele(v,x+200,y,z,.2); hp=g.soldier(v); g.hurt(v,shoot,1,modnum()['submg'],1); g.r('wire_bleed 400'); w=g.soldier(v)['wounds']
        g.r('sv traps clear'); m=g.lay(own,'wire'); g.r('wire_bleed 4'); g.tele(v,m[0],m[1],m[2]+25,.15); g.tele(v,x+200,y,z,.05); s0=g.st()
        g.r('sv hurt %d %d 1 %d 0'%(g.id(v),g.id(shoot),modnum()['submg'])); shot(g,shoot,v)
        if left: g.leave(own)
        s0=g.st(); g.r('wire_bleed 5000'); g.ps[v].take(); g.run(6,lambda:g.ps[v].stats[1]<=0); g.r('wire_bleed 4'); g.run(.3); s=g.st(); d={n:s['p'][n]['kills']-s0['p'][n]['kills'] for n in s['p'] if n in s0['p'] and s['p'][n]['kills']!=s0['p'][n]['kills']}
        check('the owner %s'%('left: the one who shot him' if left else 'of the wire has it'),d=={(shoot if left else own):1},d,[l for l in g.ps[v].take() if v in l][:1])
def shot(g,n,v):
    """a real bullet that does not kill, so that the wound of the wire stays"""
    o=g.soldier(v)['org']; g.tele(n,o[0]-150,o[1],o[2]+2,.15,yaw=0); h=g.soldier(v)['hp']; p=g.ps[n]; p.pitch=8; g.run(.15); p.btn=1; g.run(.25); p.btn=0; g.run(.1); say('    shot: health %d -> %d wounds %d'%(h,g.soldier(v)['hp'],g.soldier(v)['wounds']))
def t_spawn(g):
    """where they come in: the places of their team, not the one with an enemy next to it, nor always the same"""
    a,b=g.match(4); own=[]; v=b[0]
    for _ in range(4): g.kill(v,a[0]); g.run(15,lambda:g.ps[v].stats[1]>0); g.run(.4); own.append(tuple(g.soldier(v)['org'][:2])); g.run(3.1)
    side=lambda o: o[0]<-1200; check('team 1 on its side, in several places',all(side(o) for o in own) and len(set((o[0]//60,o[1]//60) for o in own))>1,own)
    near=[]
    for o in own[:4]:
        g.tele(a[0],o[0]+70,o[1]+20,-20,.2); g.kill(v,a[1]); g.run(15,lambda:g.ps[v].stats[1]>0); g.run(.3); q=g.soldier(v)['org']; near.append(round(math.dist(q[:2],g.soldier(a[0])['org'][:2]))); g.run(3.1)
    check('an enemy waits next to a place: he comes in far from him',min(near)>300,near)
def score(g,a,b,n):
    for _ in range(n): g.alive(b); g.kill(b,a); g.run(.3)
def after(g,a):
    p=g.ps[a]; g.run(3); return p.stats[13],p.menu,[l for l in p.log if 'wins' in l or 'draw' in l or 'Your team' in l or 'Next map' in l]
def rejoin(g,classes=None,secs=40):
    """everybody goes on into the next map, as a real client"""
    t=time.time(); at=g.st()['time']; now=at
    while time.time()-t<secs and now>=at:
        for p in g.ps.values(): p.btn^=129                    # any button ends the intermission
        g.run(.3); now=(g.st() or {}).get('time',at)
    names=list(g.ps); g.ps={}; time.sleep(1); return g.join(names,classes)      # "map" starts the server again: they connect again
def t_frags(g):
    """the first team to the limit; XP for its people; the next map and its match"""
    a,b=g.match(4,fraglimit=3); m0=re.search(r'map\s*: (\S+)',g.r('status')); x0=[g.soldier(n)['xp'] for n in (a[0],a[1],b[0])]; lv=g.soldier(a[0])['max']; score(g,a[0],b[0],3); g.run(.5); s=g.st(); x=[g.soldier(n)['xp'] for n in (a[0],a[1],b[0])]
    check('it ends with 3',s['state']=='over' and s['score']==(3,0),s['state'],s['score'],after(g,a[0])[2]); check('XP: his 3 kills and 50, a team mate 50, the enemy 0',x[1][1]-x0[1][1]==50 and x[2]==x0[2] and x[0][1]-x0[0][1]==50+100+100+75,x0,x)
    say('    screen:',g.ps[b[0]].menu); g.cvars(minplayers=4); ok=rejoin(g); m1=re.search(r'map\s*: (\S+)',g.r('status')); s=g.st(); check('the next map',ok and m1[1]!=m0[1],m0[1],'->',m1[1]); ok=g.wait('match'); s=g.st(); check('and its match',ok and s['score']==(0,0) and s['players']==(2,2),s and s['state'],s and s['players'])
def t_time(g):
    a,b=g.match(4,timelimit=.35); g.kill(a[0],b[0]); g.run(.3); s=g.st(); left=s['left']; clock=[g.ps[a[0]].cs]; g.run(left+3,lambda:g.st()['state']=='over'); s=g.st(); check('it ends by time and team 1 wins',s['state']=='over' and s['score']==(0,1),s['score'],after(g,a[0])[2])
def t_tie(g):
    a,b=g.match(4,timelimit=.35); g.kill(a[0],b[0]); g.alive(a[0]); g.kill(b[0],a[0]); g.run(25,lambda:g.st()['sudden']); s=g.st(); check('1-1 at the end: sudden death',s['sudden'] and s['score']==(1,1),s['score'],[l for l in g.ps[a[0]].log if 'udden' in l]); g.alive(b[0]); g.kill(b[0],a[0]); g.run(.5); s=g.st(); check('the next frag wins',s['state']=='over' and s['score']==(2,1),s['score'],after(g,a[0])[2])
def t_draw(g):
    a,b=g.match(4,timelimit=.2,suddendeath=5); g.run(25,lambda:g.st()['state']=='over'); s=g.st(); x=after(g,a[0]); check('nobody: a draw after the sudden death',s['state']=='over' and s['score']==(0,0),x[2],x[1][:60])
def t_hud(g):
    """what the screen has: stats of two players of each team and the texts"""
    a,b=g.match(4); g.kill(b[0],a[0]); g.run(3); g.r('sv givexp %d 3000'%g.id(a[0])); g.run(.3)
    for n in (a[0],b[1]):
        p=g.ps[n]; say('    %s: his team %d, enemy %d, his frags %d, level %d, credits %d, clock %r'%(n,p.stats[23],p.stats[26],p.stats[14],p.stats[12],p.stats[2],p.cs.get(p.stats[24])))
    p,q=g.ps[a[0]],g.ps[b[1]]; check('each one sees his team first',p.stats[23]==1 and p.stats[26]==0 and q.stats[23]==0 and q.stats[26]==1 and p.stats[14]==1 and p.stats[12]==g.st()['p'][a[0]]['level']>0); check('the clock',bool(re.match(r'\d+:\d\d$',p.cs.get(p.stats[24],''))),p.cs.get(p.stats[24])); check('no text in the middle during the match',p.stats[27]==0)
    p.menu=''; p.cmd('scoreboard'); g.run(4,lambda:'TEAM DEATH' in p.menu); say('    '+p.menu.replace(' | ','\n    ')); check('the scores have the 4',all(n in p.menu for n in NAMES[:4]))
def t_crowd(g):
    """16 players: everybody comes in at once in the match, the scores and the time of the server"""
    names=NAMES+['Luis','Nora','Paz','Quino','Sofia','Tito']; g.cvars(minplayers=16,countdown=3); ok=g.join(names,[1+i%9 for i in range(16)],50); check('16 come in',ok,g.st()['players']); ok=g.wait('match',15); g.run(1); s=g.st(); t0,l0=time.time(),s['time']
    check('8 against 8, all alive',s['players']==(8,8) and all(p['hp']>0 for p in s['p'].values()),s['players'])
    for p in g.ps.values(): p.fwd=p.run; p.btn=1
    g.run(20); s=g.st(); say('    20 s of running and shooting: the game advanced %d s in %.0f'%(s['time']-l0,time.time()-t0)); [setattr(p,'fwd',0) or setattr(p,'btn',0) for p in g.ps.values()]
    p=g.ps['Ana']; g.run(4); p.menu=''; p.cmd('scoreboard'); g.run(4,lambda:'TEAM DEATH' in p.menu); check('the 16 are in the scores',sum(n in p.menu for n in names)==16,[n for n in names if n not in p.menu],p.menu[-60:])
def t_bots(g,secs=70):
    """2 people and bots in a match (tdm_count_bots 1): even teams, frags only against the other team"""
    g.cvars(minplayers=4,count_bots=1,fraglimit=0); g.join(NAMES[:2]); g.run(20,lambda:g.st()['state']=='match'); s=g.st(); check('the match begins with the bots',s['state']=='match',s['state'],s['players']); t=time.time(); uneven=0; n=0
    while time.time()-t<secs:
        g.run(1); s=g.st(); n+=1; uneven+=abs(s['players'][0]-s['players'][1])>1
    log=g.ps[NAMES[0]].log; check('even all the time',not uneven,s['players'],'of',n,'times',uneven); k=sum(p['kills'] for p in s['p'].values()); d=sum(p['deaths'] for p in s['p'].values()); check('they fight',k>0,'score',s['score'],'kills',k,'deaths',d,{x:(p['team'],p['kills'],p['deaths']) for x,p in s['p'].items()}); check('no friendly fire',not any('riendly' in l for l in log))
TESTS={k[2:]:v for k,v in list(globals().items()) if k.startswith('t_')}
if __name__=='__main__':
    if sys.argv[1]=='ent': make_ent(sys.argv[2]); raise SystemExit
    g=Game(int(sys.argv[1]))
    for t in sys.argv[2:]:
        say(t); 
        try: TESTS[t](g)
        except Exception as e:
            import traceback; fails+=1; say('  FAIL it broke:',repr(e)); traceback.print_exc()
        g.empty()
    say('failures',fails)

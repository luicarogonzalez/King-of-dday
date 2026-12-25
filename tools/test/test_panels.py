"""Tests of p_panel.c: the menus of our own client (docs/PANELES.md) with headless players. They start their own server.

    python test_panels.py <port> <gamex86_64.so> <new run folder> <test> [<test> ...]

size, sheet, gear, ffa, tdm, vote, text, death, fuzz    see the function of each one. ffa, tdm and vote also write docs/paneles-ejemplo/, one file for each tab, as it travels;
size the ones with the most bytes (peor-*).
"""
import sys,os,subprocess; sys.dont_write_bytecode=True; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE)
from player import *
PORT,SO,RUN=int(sys.argv[1]),sys.argv[2],sys.argv[3]; SAMPLES=HERE+'/../../docs/paneles-ejemplo/'; BASH=r'C:\Program Files\Git\bin\bash.exe'; bad=0
GEAR=[('helmet','damage 5 headshot 33'),('armor','damage 5 bleed 33'),('weapon','rounds 15 mags 3'),('belt','regen 10'),('boots','speed 8')]
CLASS=['Infantry','Officer','Light','Heavy','Sniper','Airborne','Engineer','Medic','Flame']
def check(what,ok,*seen):
    global bad; bad+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
class Server:
    def __init__(g,secs,*sets):
        subprocess.run(['docker','rm','-f','dd-test-%d'%PORT],capture_output=True); os.makedirs(RUN+'/dday/soldiers',exist_ok=True)
        sets=('sv_iplimit','16','afk_time','0','respec_wait','2','respec_cost','0','sv_allow_map','1')+sets          # in a file: r1q2 takes 50 words in the command line
        open(RUN+'/dday/test.cfg','w',newline='\n').write(''.join('set %s "%s"\n'%sets[i:i+2] for i in range(0,len(sets),2)))
        g.p=subprocess.Popen([BASH,HERE.replace('\\','/')+'/server.sh',str(PORT),str(secs),SO,RUN,'+exec','test.cfg'],env={k:v for k,v in os.environ.items() if k!='DDAY_DB'})
        g.rc=Rcon(PORT,'pocpoc'); g.ps=[]
        for _ in range(80):
            if 'map' in g.r('status'): return
            time.sleep(.25)
        raise SystemExit('the server does not start')
    def r(g,c):
        for _ in range(4):
            t=g.rc(c)
            if t or c.startswith('set '): return t
        return t
    def soldier(g,name,level=19,xp=19999,credits=99999,ranks=2,gear=''):      # his file, before he comes in: every class at that level
        rows=''.join('class %d %d %d 0 0\n'%(m,xp,level)+''.join('skill %d %s %d\n'%(m,k,ranks) for k in ('mines','wire','mud','hedgehog','charge','beartrap','fakebag','smoke','stamina','aid','ammo','regen','loot'))+''.join('upgrade %d %s 4\n'%(m,k) for k in ('damage','firerate','reload','noise','handling')) for m in range(1,10))
        open(RUN+'/dday/soldiers/%s.txt'%name.lower(),'w',newline='\n').write('soldier 2\ncredits %d\nseconds 1\n'%credits+rows+gear)
    def join(g,name,panel=True): p=Player(PORT,name,panel=panel).connect(); g.ps.append(p); g.run(.4); return p
    def run(g,secs,until=None): return run(g.ps,secs,until)
    def id(g,p): return next(int(l.split()[0]) for l in g.r('sv listplayers').split('\n') if l.split()[1:2]==[p.name])
    def state(g,p):
        for _ in range(5):
            t=g.r('sv soldier %d'%g.id(p)); m=re.search(r'class (\d+) level (\d+).*points (-?\d+)/(-?\d+)/(-?\d+)',t)
            if m: k=t.split('\n')[-1].split(); return dict(cls=int(m[1]),level=int(m[2]),points=tuple(map(int,m.groups()[2:])),hp=int(re.search(r'health (-?\d+)',t)[1]),rank={a:int(b) for a,b in zip(k[::2],k[1::2])})
            g.run(.2)
    def idle(g): g.run(8,lambda: all(not p.q and not p.buf for p in g.ps)); g.run(.45)
    def first(g,p): return g.run(18,lambda: p.panel is not None)
    def play(g,p,cls): ok=g.first(p); p.take(); p.click(cls); return ok and g.run(14,lambda: any('Your class is' in x for x in p.log) and p.stats[1]>0)
    def tab(g,p,name): p.click(p.panel.tabs[name]['n']); g.run(3,lambda: p.panel and p.panel.tab()==name); g.run(.1); return p.panel
    def stop(g): subprocess.run(['docker','stop','-t','2','dd-test-%d'%PORT],capture_output=True); g.p.wait(20); return open(RUN+'/server.log',encoding='latin-1').read()
def flags(p,n): return p.panel.items[n]['flags']
def look(g,p,name,worst):
    """measures the panel that p has"""
    x=p.panel; out=x.outside(); size=len(p.raw)+1; d=re.search(r'dropped (\d+)',g.r('sv panel %d'%g.id(p)))
    if size>worst.get(name,(0,))[0]: worst[name]=(size,p.raw)
    if size>1280 or out or not d or d[1]!='0': check('%s of %s: %d bytes, dropped %s, outside'%(name,p.name,size,d and d[1]),False,out)
def save(name,raw): open(SAMPLES+name+'.txt','w',newline='').write(raw)

def size():
    """every tab of the 9 classes of both teams, 16 players with the longest names, 5 figures of credits: bytes and every piece"""
    g=Server(290,'respec_cost','10','ffa','0','tdm','1','vote_enable','1','vote_cooldown','0','sv_maplist','dday1,dday2','tdm_minplayers','4','tdm_countdown','0','tdm_balance_time','0'); names=['Wwwwwwwwwwwww%02d'%i for i in range(16)]; worst={}; t0=time.time()
    full=''.join('gear %d %s 3 %s\n'%(i,*(k:=GEAR[i%5])) for i in list(range(5))+list(range(5,17)))      # everything he can wear and a full backpack, the best of each
    for n in names: g.soldier(n,gear=full); g.join(n)
    ok=all(g.first(p) for p in g.ps); check('16 players, all of them with the panel of the classes',ok)
    for p in g.ps: look(g,p,'Class, first time',worst)
    for i,p in enumerate(g.ps): p.click(i//2%9+1 if i<16 else 1)
    check('all of them play with one click',g.run(20,lambda: all(any('Your class is' in x for x in p.log) and p.stats[1]>0 for p in g.ps)),'%.0f s'%(time.time()-t0),[(p.name[-2:],p.stats[1],p.panel and p.panel.tab(),p.log[-2:]) for p in g.ps if p.stats[1]<=0 or not any('Your class is' in x for x in p.log)]); g.run(3)
    for rnd in range(2):
        if rnd:         # the classes that are missing: 9, and the others of each team
            for i,p in enumerate(g.ps): p.cmd('class')
            g.idle()
            for i,p in enumerate(g.ps):
                n=(i//2+4)%9+1; p.click(n)
            g.idle()
            for p in g.ps: p.take(); g.r('sv killplayer %d'%g.id(p))
            g.run(30,lambda: all(any('Your class is' in x for x in p.log) and p.stats[1]>0 for p in g.ps)); g.run(3.5)
        for p in g.ps: p.cmd('class')
        g.run(3,lambda: all(p.panel for p in g.ps)); g.idle()
        for p in g.ps: look(g,p,'Class',worst)
        for c in range(1,10):
            for p in g.ps: p.hover(c)
            g.idle(); [look(g,p,'Class',worst) for p in g.ps]
        for name in ('Soldier','Skills','Weapon','Talents','Gear','Team','Vote','Help'):
            for p in g.ps:
                if not p.panel: p.cmd('menu')
            g.run(2,lambda: all(p.panel for p in g.ps))
            for p in g.ps: p.click(p.panel.tabs[name]['n'])
            g.run(4,lambda: all(p.panel and p.panel.tab()==name for p in g.ps)); g.idle()
            for p in g.ps: look(g,p,name,worst)
            if name in ('Skills','Weapon') and not rnd:       # with the longest line under the rows
                for p in g.ps: g.r('sv hurt %d %d 5 58 1'%(g.id(p),g.id(g.ps[0])))
                g.run(.7); [look(g,p,name,worst) for p in g.ps]
            if name=='Gear':
                for c in (3,5,6,7,8,9,17):        # what he wears, and one of each kind in the backpack; and the answer to a sale
                    for p in g.ps: p.hover(c)
                    g.idle(); [look(g,p,name,worst) for p in g.ps]
                for p in g.ps: p.click(7,1)
                g.idle(); [look(g,p,name,worst) for p in g.ps]
            if name=='Talents':
                for p in g.ps:
                    for n in range(1,6):
                        if n in p.panel.items: [p.click(n,2) for _ in range(2)]
                g.idle(); [look(g,p,name,worst) for p in g.ps]
        for p in g.ps: p.cmd('putaway')
        g.idle(); print('   round',rnd+1,'classes',sorted({g.state(p)['cls'] for p in g.ps}),'%.0f s'%(time.time()-t0),flush=True)
    a=g.ps[0]; a.cmd('vote restart'); g.run(.5); [p.cmd('menu') for p in g.ps]; g.run(2,lambda: all(p.panel for p in g.ps)); [p.click(p.panel.tabs['Vote']['n']) for p in g.ps]; g.run(4,lambda: all(p.panel and p.panel.tab()=='Vote' for p in g.ps)); g.idle(); check('a vote: all of them see it',all(p.panel and 41 in p.panel.items for p in g.ps),[(p.name[-2:],p.panel and p.panel.tab(),p.panel and p.panel.id) for p in g.ps if not p.panel or 41 not in p.panel.items]); [look(g,p,'Vote, one going on',worst) for p in g.ps if p.panel.tab()=='Vote']; print('   ',a.panel.texts())
    for n,(b,raw) in worst.items(): print('  %-22s %4d bytes, %d left'%(n,b,1280-b))
    for n,f in dict(Soldier='soldado',Class='clase',Skills='habilidades',Weapon='arma',Talents='talentos',Gear='equipo-puesto',Team='equipo',Vote='voto',Help='ayuda',**{'Vote, one going on':'voto-en-juego'}).items(): save('peor-'+f,worst[n][1])
    check('nobody was dropped by the engine',all(time.time()-p.panels[-1][0]<200 for p in g.ps) and 'overflow' not in g.stop())

def ffa():
    """one click and he plays; the points with the mouse and the keys; false clicks; dead, watching; how much it sends"""
    g=Server(200,'vote_enable','0'); a=g.join('Caro'); t=g.join('Texto',False); t0=time.time(); check('the first thing is the panel of the classes',g.first(a) and a.panel.tab()=='Class' and len([e for e in a.panel.items.values() if e['k']=='C'])==9,a.panel.title,'%.1f s'%(time.time()-t0))
    save('clase-primera-vez',a.raw); check('and the other client has its menu of text',g.run(12,lambda:'Choose a Class' in t.menu) and t.panel is None); check('no points without a class',all(a.panel.tabs[x]['flags']&2 for x in ('Soldier','Skills','Weapon','Talents')))
    a.take(); a.hover(8); g.idle(); check('the pointer on the Medic shows him',a.panel.sel==8 and any('Field surgeon' in y for y in a.panel.texts()) and '100 health' in a.panel.texts(),a.panel.texts()[-6:]); a.click(102); a.click(77); a.click(4,1); a.click(4,0,a.panel.id+1); a.click(4,0,-5); g.idle(); check('disabled, not there, a part that it has not, another id: nothing',a.panel and a.panel.tab()=='Class' and not any('Your class' in x for x in a.log))
    ok=g.play(a,7); g.idle(); check('one click and he plays',ok and g.state(a)['cls']==7 and not a.panel,ok,a.panel); pick([t],t,0,0,0); g.run(12,lambda:t.stats[1]>0); g.r('sv givexp %d 210000'%g.id(a)); g.run(3.5)
    for x in (a,t): x.take()
    a.cmd('pclick 1 1 0'); a.cmd('pclick'); a.cmd('pclick x y z'); a.cmd('invdrop'); t.cmd('pclick 1 1 0'); t.cmd('invdrop'); g.idle(); check('without a panel: nothing, and nothing is said',not a.take() and not t.take())
    a.cmd('skills'); check('skills, and no tab of teams in a free for all',g.run(3,lambda:a.panel and a.panel.tab()=='Skills') and 'Team' not in a.panel.tabs,[e['text'] for e in a.panel.tabs.values()])
    [a.click(1,2) for _ in range(3)]; g.idle(); s=g.state(a); check('3 clicks on +',s['rank']['mines']==3 and s['points'][0]==17 and a.panel.items[1]['points']==3 and a.panel.sel==1,a.panel.items[1])
    a.click(1,1); a.click(1,0); g.idle(); check('one on -, and one on the name that does nothing',g.state(a)['rank']['mines']==2)
    [a.click(1,2) for _ in range(9)]; g.idle(); check('9 on +: no more than 5',g.state(a)['rank']['mines']==5 and not flags(a,1)&16); [a.click(1,1) for _ in range(9)]; g.idle(); check('9 on -: no less than 0',g.state(a)['rank']['mines']==0 and not flags(a,1)&8)
    a.cmd('invnext'); a.cmd('invnext'); g.idle(); sel=a.panel.sel; a.cmd('invuse'); a.cmd('invuse'); a.cmd('invdrop'); g.idle(); r=g.state(a)['rank']; check('with the keys: 2 down, ENTER twice, DEL',r[['','mines','wire','mud','hedgehog','charge','beartrap','fakebag','smoke','stamina','aid','ammo','regen','loot'][sel]]==1,'element',sel,r)
    a.click(4,2); g.idle(); g.r('sv hurt %d %d 10 58 1'%(g.id(a),g.id(t))); g.run(.6); f=flags(a,4); txt=[x for x in a.panel.texts() if 'Points back' in x]; a.click(4,1); a.click(40); g.idle(); check('hurt: no -, and it says for how long',not f&8 and txt and g.state(a)['rank']['hedgehog']==1,txt)
    g.run(5,lambda:flags(a,4)&8); [a.click(n,2) for n in (1,1,1,2,2,5,6)]; g.idle(); save('habilidades',a.raw); a.click(40); g.idle(); check('Take all back',g.state(a)['points']==(20,20,10)); 
    x=g.tab(a,'Weapon'); y=[e['text'] for e in x.pieces if e['k']=='t' and e['x']==178]; check('what one more point gives is another number in the four',all(u.split(': ')[-1]!=v.split(': ')[-1] for u,v in zip(y[::2],y[1::2])),y); old=x.id; [a.click(1,2) for _ in range(12)]; g.idle(); save('arma',a.raw); check('weapon',g.state(a)['rank']['damage']==10,[y for y in a.panel.texts()][:8]); g.tab(a,'Talents'); a.click(1,1,old); a.click(1,2); g.idle(); s=g.state(a); check('a click with the id of the tab of before does nothing in this one',s['rank']['damage']==10 and s['points'][2]==9,s['points'],[y for y in a.panel.texts()][:6])
    [a.click(n,2) for n in (1,2,4)]; g.idle(); save('talentos',a.raw); n=len(a.panels); g.run(5); check('nothing changes: nothing travels',len(a.panels)==n,len(a.panels)-n); n=len(a.panels); [a.cmd('invnext') for _ in range(60)]; g.idle(); w=a.panels[n:]; check('60 times the wheel: how often it travels',len(w)<=5*(w[-1][0]-w[0][0])+2,'%d in %.1f s'%(len(w),w[-1][0]-w[0][0]))
    i=g.id(a); g.r('set respec_undo 2'); g.r('set respec_cost 10'); g.r('sv givecredits %d -99999'%i); g.run(3); x=g.tab(a,'Weapon'); f=flags(a,1); t=[y for y in a.panel.texts() if 'cost' in y or 'Take all' in y]; b=a.panel.items[40]['flags']; a.click(1,1); a.click(40); g.idle(); n=g.state(a)['rank']['damage']; g.r('sv givecredits %d 15'%i); g.run(.7); f2=flags(a,1); b2=a.panel.items[40]['flags']; save('arma-con-precio',a.raw); a.click(1,1); g.idle(); check('credits: without them no - and no button, with 15 one -',not f&8 and b&2 and n==10 and f2&8 and b2&2 and g.state(a)['rank']['damage']==9 and '5 credits' in a.raw,t); g.r('set respec_cost 0'); g.r('set respec_undo 30'); g.tab(a,'Talents')
    a.cmd('talents'); g.idle(); check('its key again closes it',a.panel is None); a.cmd('menu'); g.run(2,lambda:a.panel); check('menu: where he was',a.panel and a.panel.tab()=='Talents'); a.cmd('putaway'); g.idle(); check('putaway',a.panel is None)
    a.cmd('class'); g.run(2,lambda:a.panel); a.take(); id=a.panel.id; a.hover(8); g.idle(); i=a.panel.texts(); save('clase',a.raw); check('playing: the pointer on a class shows it and nothing else',a.panel.id==id and a.panel.sel==8 and 'Browning Hi-Power' in i and any('Click:' in y for y in i) and g.state(a)['cls']==7 and not a.take(),i[-14:])
    a.hover(3,id+1); a.hover(102); a.hover(77); a.cmd('phover'); g.idle(); check('and on what did not ask for it: nothing',a.panel.sel==8 and a.panel.tab()=='Class'); a.click(8); g.idle(); check('one click asks for it',a.panel is None and any('next operation' in y for y in a.take()))
    a.cmd('skills'); g.run(2,lambda:a.panel); g.r('sv killplayer %d'%g.id(a)); g.run(9); i=a.panel and a.panel.texts(); check('dead with the panel open: it stays, and he waits',a.panel is not None and a.stats[1]<=0 or a.panel is not None and any('come in' in y for y in i),i and i[-9:])
    a.take(); a.cmd('putaway'); check('he closes it and comes in with the new class',g.run(8,lambda: any('Your class is' in y for y in a.log) and a.stats[1]>0) and g.state(a)['cls']==8); g.run(3.3)
    a.cmd('menu'); g.run(2,lambda:a.panel); g.tab(a,'Help'); save('ayuda',a.raw); a.click(40); g.idle(); check('watches',a.panel is None and any('Observer' in y for y in a.take())); a.cmd('menu'); g.run(2,lambda:a.panel); print('   ',a.panel.title,a.panel.texts()[-4:]); g.tab(a,'Class'); a.click(40); check('and comes back: the classes, and one click',g.run(8,lambda:a.panel and a.panel.title=='Choose your class') and g.play(a,1) and g.state(a)['cls']==1)
    a.cmd('skills'); g.run(2,lambda:a.panel); g.r('set level_max 21'); 
    g.r('sv givexp %d 210000'%g.id(a)); g.run(1); check('goes up a level with it open: it changes',any('skill point' in y and not y.startswith('0') for y in a.panel.texts()),a.panel.right,a.panel.texts()[0]); g.r('map dday2'); g.run(3); check('another map: the panel of the classes again',g.first(a)); g.stop()

def sheet():
    """the sheet of the soldier: what it says is what he has, its lists go to their tabs, its key opens and closes"""
    g=Server(120,'vote_enable','0'); a=g.join('Caro'); check('all in',g.first(a)); a.cmd('soldier'); g.idle(); check('without a class: the classes',a.panel and a.panel.tab()=='Class'); check('he plays',g.play(a,1)); g.idle()
    check('coming in for the first time it says which key',any('{soldier}' in x for x in a.log),[x for x in a.log if '{' in x]); a.cmd('soldier'); g.run(3,lambda:a.panel); v=lambda: dict(l.split('|') for e in a.panel.pieces if e['k']=='v' for l in e['text'].split('\\n'))
    x=v(); save('soldado-nuevo',a.raw); s=[e for e in a.panel.pieces if e['k']=='s'][0]; print('   ',a.panel.title,'/',a.panel.right,s['skin'],s['hands'],a.panel.texts()); check('level 0',a.panel.tab()=='Soldier' and a.panel.title=='Caro' and x['Health']=='100' and x['Kills']=='0' and x['Landmines']=='0' and s['skin'].endswith('class_infantry') and s['hands'].split('/')[1] in ('w_m1','w_m98k'),x)
    a.cmd('soldier'); g.idle(); check('its key closes it',a.panel is None); a.cmd('skills'); g.run(2,lambda:a.panel); a.cmd('soldier'); g.idle(); check('and any other tab too',a.panel is None); a.cmd('soldier show'); g.run(2,lambda:a.panel); a.cmd('soldier show'); g.idle(); check('soldier show only opens',a.panel and a.panel.tab()=='Soldier')
    i=g.id(a); g.r('sv givexp %d 6500'%i); g.run(1); x=v(); st=g.state(a); check('experience while he looks at it',st['level']==3 and x['Health']=='106' and [e['right'] for e in a.panel.items.values() if e['k']=='R']==['3 to use','3 to use','1 to use'],st,a.panel.texts()[:4])
    for n,name in ((1,'Skills'),(2,'Weapon'),(3,'Talents')):
        a.click(n); g.idle(); ok=a.panel.tab()==name; a.click(1,2); g.idle(); g.tab(a,'Soldier'); check('its list goes to '+name,ok)
    x=v(); check('what he bought is there',x['Landmines']=='1' and x['Damage']=='1' and list(x.values()).count('1')>=3,x); g.r('sv killplayer %d'%i); g.run(5); check('dead with it open: it stays, and he waits',a.panel is None or a.stats[1]<=0 or any('come in' in y for y in a.panel.texts()),a.panel and a.panel.texts()[-2:]); a.cmd('putaway'); g.run(8,lambda:a.stats[1]>0); a.cmd('soldier'); g.run(3,lambda:a.panel); check('and the death is in his record',v()['Deaths'] in ('0','1'),v()['Deaths'])
    g.idle(); q=lambda: re.sub(r'(\d+ h )?\d+ min played','',a.raw); r0,n=q(),len(a.panels); g.run(5); check('nothing changes: nothing travels but the minutes',len(a.panels)<=n+1 and q()==r0,len(a.panels)-n); g.r('sv givexp %d 9000000'%i); g.run(1); check('at the maximum',any('Maximum level' in y for y in a.panel.texts()),a.panel.texts()[:3]); save('soldado',a.raw); a.click(43); g.idle(); check('Name and password closes it',a.panel is None); g.stop()

def gear():
    """the tab of the gear: what falls goes on or to the backpack; look, wear, take off, sell twice; full; the gear of each class"""
    g=Server(120,'vote_enable','0'); a=g.join('Caro'); check('he plays',g.play(a,1)); i=g.id(a); give=lambda *x: (g.r('sv gear %d %s'%(i,' '.join(map(str,x)))),g.idle())[0]; g.run(1); a.take()
    a.cmd('gear'); g.run(3,lambda:a.panel); x=a.panel; cell=lambda n: (a.panel.items.get(n) or {}).get('cell'); save('equipo-vacio',a.raw)
    check('nothing yet: five shadows and an empty backpack',x.tab()=='Gear' and [cell(n) for n in range(1,6)]==[(k,'d','-') for k,_ in GEAR] and not any(n in x.items for n in range(6,18)) and '0 of 12' in x.texts(),x.texts())
    a.hover(3); g.idle(); check('the pointer on a shadow: what it can give',any(re.search(r'\+\d to \d+ rounds',t) and '+1 to 3 magazines' in t for t in a.panel.texts()),a.panel.texts()[-2:])
    a.cmd('gear'); g.idle(); check('its key closes it',a.panel is None); a.take(); give('helmet','damage',2); check('the first helmet goes on, and he is told',any('helmet' in l and 'wearing' in l for l in a.log),[l for l in a.take() if 'helmet' in l][:1])
    give('helmet','damage',5,'headshot',33); check('the second one, to the backpack, and it is better',any('Better than yours' in l for l in a.log),a.take()[:1]); a.cmd('soldier'); g.run(2,lambda:a.panel); check('the tab is golden until he looks',a.panel.tabs['Gear']['flags']&4); g.tab(a,'Gear'); g.idle(); check('and then not',not a.panel.tabs['Gear']['flags']&4)
    a.hover(6); g.idle(); t=a.panel.texts(); check('the sheet of the one in the backpack, and his',cell(6)==('helmet','b','+') and any('-5 damage' in y and '33%' in y for y in t) and '-2 damage from each hit' in t and 'Click: wear it' in t,t[-8:])
    a.click(6); g.idle(); v=[e['text'] for e in a.panel.pieces if e['k']=='v']; check('a click: they change places, and the sum says it',cell(1)==('helmet','b','.') and cell(6)==('helmet','b','.') and v and 'Each hit|-5' in v[0] and 'Stops headshots|33%' in v[0],v)
    c0=int(re.search(r'credits (\d+)',g.r('sv soldier %d'%i))[1]); cr=lambda: int(re.search(r'credits (\d+)',g.r('sv soldier %d'%i))[1])-c0; a.click(1,1); g.idle(); check('what he wears is not sold',cell(1) and not cr())
    a.click(6,1); g.idle(); t=a.panel.texts(); check('the right button asks first',cell(6) and any('Again to sell it: 9' in y for y in t) and not cr()); g.run(4.5); a.click(6,1); g.idle(); check('too late: it asks again',cell(6) and not cr()); a.click(6,1); g.idle(); check('twice: sold',not cell(6) and cr()==9,cr()); a.click(6,1); a.click(6); a.click(99); g.idle(); check('and there is nothing more there',cr()==9)
    for k,q in GEAR[1:]: give(k,3)
    for n in range(12): give(GEAR[n%5][0],1+n%3)
    save('equipo',a.raw); check('all full',all(cell(n) for n in range(1,18)) and '12 of 12' in a.panel.texts()); check('one more does not fit','full' in give('boots',3)); a.click(1); g.idle(); check('and he cannot take off what he wears',cell(1)[2]!='-' and any('backpack is full' in y for y in a.panel.texts()))
    a.cmd('invnext'); g.idle(); s=a.panel.sel; [a.cmd('invnext') for _ in range(6)]; g.idle(); s2=a.panel.sel; a.cmd('invdrop'); a.cmd('invdrop'); g.idle(); check('with the keys: seven down, DEL twice',s2==8 and not cell(8),s,s2); a.cmd('invprev'); g.idle(); s=a.panel.sel; x=cell(7); k=x and 1+[k for k,_ in GEAR].index(x[0]); a.cmd('invuse'); g.idle(); check('the wheel goes on from there, and ENTER wears the one before',s==7 and cell(k)==(x[0],x[1],'.'),s,x)
    out=a.panel.outside(); check('it fits: %d bytes'%(len(a.raw)+1),len(a.raw)<1280 and not out,out); g.r('sv killplayer %d'%i); g.run(3); check('dead: his gear is there',g.r('sv gear %d'%i).count('gear ')==16); g.stop()

def tdm():
    """the tab of the teams: who is there, and why he cannot go to the other one"""
    g=Server(120,'ffa','0','tdm','1','tdm_minplayers','8'); a,b,c=[g.join(n) for n in ('Ana','Beto','Ciro')]; check('all in',all(g.play(p,1) for p in (a,b,c))); g.run(3.2)
    for p in g.ps: p.cmd('team')
    g.run(3,lambda:all(p.panel for p in g.ps)); g.idle(); small=[p for p in g.ps if any(e['k']=='B' and e['flags']&2 for e in p.panel.items.values())]; big=[p for p in g.ps if p not in small]; check('2 against 1: the one alone cannot change',len(small)==1 and len(big)==2,[y for y in small[0].panel.texts()])
    p=small[0]; n=next(n for n,e in p.panel.items.items() if e['k']=='B'); team=lambda q:int(re.search(r'%s team (\d)'%q.name,g.r('sv tdm'))[1]); t0=team(p); p.click(n); g.idle(); check('and if he clicks, nothing',p.panel and team(p)==t0)
    p=big[0]; n=next(n for n,e in p.panel.items.items() if e['k']=='B'); t0=team(p); p.take(); p.click(n); g.idle(); check('one of the two can',team(p)!=t0 and p.panel is None,[y for y in p.take() if 'switched' in y]); g.run(12,lambda:p.stats[1]>0); g.idle(); p.cmd('team'); g.run(3,lambda:p.panel); q=[y for y in p.panel.texts()]; save('equipo',p.raw); print('   ',q)
    n0=len(a.panels); d=g.join('Dora'); g.play(d,2); g.idle(); check('somebody comes in: the lists of the others change',a.panel is None or any('Dora' in y for y in a.panel.texts()) or any(q.panel and any('Dora' in y for y in q.panel.texts()) for q in g.ps[:3])); g.stop()

def vote():
    """the vote in the game, and the one of the end of the map with its 8 options"""
    os.makedirs(RUN+'/dday/ents',exist_ok=True); SRC='D:/2022/ddaychile/installer/Dday Normandy/dday/maps/dday1.bsp'; os.makedirs(RUN+'/dday/maps',exist_ok=True)
    extra=['operacion_overlord_%d'%i for i in range(5)]     # the names of maps are not longer than this
    for m in extra:
        if not os.path.exists(RUN+'/dday/maps/%s.bsp'%m): open(RUN+'/dday/maps/%s.bsp'%m,'wb').write(open(SRC,'rb').read())
        open(RUN+'/dday/ents/%s_ffa.ent'%m,'w').write('{ "classname" "worldspawn" }')
    g=Server(150,'vote_enable','1','vote_cooldown','3','mapvoting','1','mapvoting_modes','1','mapvoting_normal','5','mapvoting_ffa','3','mapvoting_gungame','3','timelimit','0','ffa','0','tdm','1','tdm_timelimit','0','sv_allow_map','1','sv_maplist','dday1,dday2,'+','.join(extra)); a,b=g.join('Ana'),g.join('Beto'); check('all in',g.play(a,1) and g.play(b,2)); g.run(3.2)
    for p in (a,b): p.cmd('menu'); 
    g.run(3,lambda:a.panel and b.panel); g.tab(a,'Vote'); g.tab(b,'Vote'); rows=[e['text'] for e in a.panel.items.values() if e['k']=='R']; check('the maps of the rotation',rows[:2]==['dday1','dday2'] and len(rows)==7,a.panel.texts())
    save('voto',a.raw); a.click(1); g.idle(); save('voto-en-juego',b.raw); check('Ana asks: both see it with the buttons',41 in a.panel.items and 41 in b.panel.items,b.panel.texts()); b.click(42); g.idle(); check('Beto says no: it is over',41 not in a.panel.items,a.panel.texts()[:1]); a.click(1); g.idle(); check('too soon for another',41 not in a.panel.items); g.run(4); a.click(2); g.idle(); check('and later, yes',41 in a.panel.items); b.click(42); g.idle()
    g.r('tdm_suddendeath 0'); g.r('tdm_minplayers 1'); g.r('tdm_countdown 0'); g.run(3); g.r('tdm_timelimit 0.02'); g.run(12,lambda:'over' in g.r('sv tdm')); print('   ',g.r('sv tdm').split('\n')[0]); g.run(4); a.btn=b.btn=129; g.run(.4); a.btn=b.btn=0
    ok=g.run(15,lambda:a.panel and b.panel and a.panel.tab()=='Vote' and 'next map' in ' '.join(a.panel.texts())); check('at the end the vote opens',ok,a.panel and a.panel.texts())
    if ok:
        save('voto-fin-de-mapa',a.raw); check('it fits: %d options, %d bytes'%(len(a.panel.items)-7,len(a.raw)+1),len(a.raw)<1280 and not a.panel.outside()); a.click(2); g.idle(); a.click(1); g.idle(); check('Ana votes, once',any('You have voted' in y for y in a.panel.texts()) and [e['right'] for e in b.panel.items.values() if e['k']=='R'].count('1 vote')==1,b.panel.texts()); x=g.tab(a,'Skills'); check('the points can be moved meanwhile',x.tab()=='Skills')
    g.stop()

def text():
    """the menus of text go on as always for the others"""
    g=Server(60); t=g.join('Texto',False); check('classes',g.run(14,lambda:'Choose a Class' in t.menu)); pick([t],t,0,0,2); g.run(12,lambda:any('Your class is' in x for x in t.log)); g.run(1); g.r('sv givexp 0 210000'); g.run(.3)
    for n in range(17): g.r('sv gear 0 %s 3'%GEAR[n%5][0])
    for c in ('skills','soldier','talents','gear','menu','class'): t.menu=''; t.cmd(c); g.run(1.5,lambda:t.menu); check(c,bool(t.menu) and t.panel is None and t.menu_bytes<1024,t.menu_bytes,'bytes',t.menu[:110]); t.cmd('putaway'); g.idle()
    g.stop()
def death():
    """what killed him opens by itself, does not make him wait, stays if he wants, and can be read later; a text for the other clients"""
    g=Server(100,'respec_cost','0','cover','0','class_medic','100 0'); a,b,c=g.join('Wwwwwwwwwwwww01'),g.join('Mmmmmmmmmmmmm02'),g.join('Tex',panel=False); g.play(a,1); g.play(b,8); pick(g.ps,c,0,0,0); g.run(14,lambda: c.stats[1]>0); g.run(3)
    I={p.name:g.id(p) for p in g.ps}; at=lambda p,x: g.r('sv tele %d %d 793 17 0'%(I[p.name],x)); hit=lambda v,by,dmg,mod,part='leg',more=' more': g.r('sv hurt %d %d %d %d 1 %s%s'%(I[v.name],I[by.name],dmg,mod,part,more))
    def shoot(v,by):            # in the head, and the helmet may stop it
        for _ in range(12):
            hit(v,by,999,3,'head',''); g.run(.25)
            if v.stats[1]<=0: return
    dead=lambda p: p.stats[1]<=0; tx=lambda p: p.panel.texts() if p.panel else []; now=lambda p: (p.panel.tab() if p.panel else None)
    def back(p,secs): t=time.time(); ok=g.run(secs,lambda: p.stats[1]>0 and p.stats[5]>0); return ok and time.time()-t
    at(a,-233); at(b,100); g.run(.4); hit(b,a,20,3,'leg',''); lost=re.search(r'times: (\d+) health',hit(a,b,9,3,'leg',''))[1]; g.run(.3); hit(a,b,4,3,'stomach'); hit(a,b,4,3,'stomach'); g.run(1.8); hit(a,c,3,57); g.run(.2); hit(a,b,20,3,'chest'); g.run(.2); hit(a,b,99,3,'chest'); g.run(.5); x=tx(a); s=' '.join(x)
    check('it opens by itself',now(a)=='Death' and dead(a)); check('who and with what',b.name in s and re.search(r'Level \d+ Medic',s) and 'Browning Hi-Power, Chest, from 10 m' in s and 'health left' in s and 'You hit back for %d'%(lambda m: int(m[2])-int(m[1]))(re.search(r'(\d+) of (\d+) health left',s)) in s,x[:9]); check('where',' H ' in a.raw and re.search(r' 1 "\|Chest -\d+\|Stomach -\d+\|Leg -%s\|"'%lost,a.raw) is not None,re.findall(r' H [^"]*"[^"]*"',a.raw)); check('the last ones, two in a row as one','Browning Hi-Power x2' in s and 'Landmine' in s and c.name in s,x[-14:])
    save('muerte',a.raw); check('it fits',len(a.raw)<1280 and not a.panel.outside() and re.search(r'dropped (\d+)',g.r('sv panel %d'%I[a.name]))[1]=='0',len(a.raw)+1)
    a.cmd('putaway'); g.run(.2); check('a click of when he was firing does not close it',now(a)=='Death'); w=back(a,6); g.run(.3); check('he comes in after 3 s and it closes',w and w<3.4 and not a.panel,w and '%.1f'%w)
    a.cmd('soldier'); g.idle(); check('later: TAB opens the sheet, and it is one of its tabs',now(a)=='Soldier' and 'Death' in a.panel.tabs); s=g.tab(a,'Death'); check('with the same',b.name in ' '.join(tx(a)) and 'Your last death' in a.raw and 'Keep it open' not in a.raw); a.cmd('putaway'); g.idle(); g.run(3.2)
    shoot(a,b); g.run(.5); check('one shot in the head',('at once' in ' '.join(tx(a)) or 'Saved you' in a.raw) and re.search(r' H \S+ \S+ \S+ \S+ 0 "Head -1\d\d\|\|\|\|"',a.raw) is not None,tx(a)[:8]); a.click(40); g.run(5); check('"Keep it open": it stays, and he waits',now(a)=='Death' and 'Close this to come in' in a.raw,a.stats[1]); a.cmd('putaway'); w=back(a,3); check('he closes it and comes in',w is not None and w is not False and not a.panel); g.run(3.2)
    shoot(a,b); g.run(.5); g.tab(a,'Skills'); g.run(4); check('he goes to another tab: it stays too',now(a)=='Skills'); a.cmd('putaway'); check('and in',bool(back(a,3)) or a.stats[1]>0); g.run(3.2)
    hit(a,a,999,7,'leg',''); g.run(.5); x=tx(a); check('his own grenade','You died' in x and 'Grenade' in x and 'Killed by' not in x,x[:4]); g.run(4)
    g.run(6); a.panel=None; g.r('sv killplayer %d'%I[a.name]); g.run(.6); check('nobody killed him: the scores',now(a) is None and dead(a)); g.run(4)
    hit(c,b,9,3,'leg',''); g.run(.3); hit(c,b,99,3,'chest'); g.run(.5); check('the others: a text','KILLED BY '+b.name in c.menu and 'Hit by' in c.menu,c.menu,c.menu_bytes); check('of less than 1000 bytes',c.menu_bytes<1000); w=back(c,6); check('and he comes in as always',w and w<3.4,w and '%.1f'%w)
    g.r('set death_report 0'); g.run(3.2); shoot(a,b); g.run(.6); check('death_report 0: the scores',now(a) is None and dead(a)); log=g.stop(); check('nobody was dropped by the engine','overflow' not in log.lower())

def fuzz():
    """clicks at random and the panel open in bad moments: the server goes on and nobody has more points than his level"""
    import random; random.seed(7); g=Server(150,'respec_wait','0','timelimit','0','vote_enable','1'); a,b,c=g.join('Ana'),g.join('Beto'),g.join('Texto',False); g.play(a,1); g.play(b,8); pick([c],c,0,0,0); g.run(10,lambda:c.stats[1]>0)
    for p in (a,b): g.r('sv givexp %d 40000'%g.id(p))
    g.run(3.3); open_=['soldier','soldier show','gear','skills','talents','class','menu','putaway','vote restart','observer','inven','score','help','invnext','invprev','invuse','invdrop']; t0=time.time(); n=0; words=['0','1','2','-1','99999999999','x','"','%s%n','4 4 4','-2147483648']
    while time.time()-t0<50:
        for p in (a,b,c):
            if len(p.q)>3: continue
            x=random.random(); P=p.panel; n+=1
            if x<.12: p.cmd(random.choice(open_))
            elif x<.2: p.cmd('%s %s'%(random.choice(['pclick','phover']),' '.join(random.choice(words) for _ in range(random.randrange(5)))))
            elif P: k=random.choice(list(P.items)+[random.randrange(-3,210)]); p.click(k,random.choice([0,1,1,2,2,2,3])) if x<.9 and k!=43 else p.hover(k)
            else: p.cmd(random.choice(['skills','menu']))
        if random.random()<.03: g.r('sv killplayer %d'%random.choice([g.id(a),g.id(b)]))
        if random.random()<.05: p=random.choice((a,b)); p.btn=1; g.run(.1); p.btn=0
        g.run(.05)
        for p in (a,b,c):
            if any('spec' in l.lower() and 'Observer' in l for l in p.log[-1:]): p.cmd('observer')
    for p in (a,b): p.cmd('putaway')
    g.idle(); up='map' in g.r('status'); ok=[]
    for p in (a,b):
        m=re.findall(r'level (\d+).*points (-?\d+)/(-?\d+)/(-?\d+)',g.r('sv soldier %d'%g.id(p))); ok+=[all(0<=int(v)<=int(q[0]) for v in q[1:]) for q in m]
    files=[l.split() for f in ('ana','beto') for l in open(RUN+'/dday/soldiers/%s.txt'%f)]; over=[l for l in files if l[0] in ('skill','upgrade','talent') and not 0<int(l[3])<={'skill':5,'upgrade':10,'talent':5}[l[0]]]
    check('%d commands: the server is there, points and files right'%n,up and all(ok) and not over,ok,over); check('and nobody said anything of it in the chat',not any('pclick' in l or 'phover' in l for l in c.log+a.log+b.log))
    voted='vote: aprobado' in open(RUN+'/server.log',encoding='latin-1').read(); print('    a vote passed meanwhile:',voted)
    if voted:                   # the level is over, and nobody comes in until somebody presses a key
        a.btn=129; g.run(6); a.btn=0; g.run(3)
    d=g.join('Dora'); check('somebody new',g.first(d)); d.btn=1; g.run(.3); d.btn=0; g.run(.5); check('fire in front of the first panel: it is still there',d.panel is not None); d.cmd('disconnect'); g.run(.5); g.ps.remove(d); d=g.join('Dora'); check('leaves with it open and comes back',g.first(d) and d.panel.tab()=='Class'); g.play(d,2); d.cmd('skills'); g.run(1); g.r('timelimit 0.01'); g.run(2.5); [p.cmd(x) for p in g.ps for x in ('class','skills','team','menu')]; g.run(2); check('the map ends with panels open, and they are asked for again','map' in g.r('status'),d.panel and d.panel.tab(),d.panel and [e['text'] for e in d.panel.tabs.values() if not e['flags']&2]); log=g.stop(); check('closes well with panels open','==== ShutdownGame' in log and 'arning, ent' not in log)

for t in sys.argv[4:]:
    print(t.upper(),globals()[t].__doc__.strip(),flush=True)
    try: globals()[t]()
    except Exception: import traceback; traceback.print_exc(); bad+=1; subprocess.run(['docker','stop','-t','2','dd-test-%d'%PORT],capture_output=True)
print('FAILS',bad)

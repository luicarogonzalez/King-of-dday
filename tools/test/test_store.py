"""Tests of p_store.c with the local database (scripts/setup-db.ps1) and headless players. They start their own server.

    python test_store.py <port> <gamex86_64.so> <run folder> <test> [<test> ...]

upgrade, progress, gear, respec, restart, passwords, ours, takeover, takemap, periodic, names, fight, refused, outage, frozen, spool, stale, lost, stop, limits, reload,
frames, files    see the function of each one
They use a database of their own, dday_zt, in the same container: it is made the first time from sql/schema.sql, and the one of the players is never touched.
The soldiers of the tests are called zt...: they are deleted at the start of each test.
"outage", "frozen", "spool", "stale", "lost" and "stop" stop the container dday-pg for some seconds.
"""
import sys,os,subprocess,glob; HERE=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,HERE)
from player import *
BASH=r'C:\Program Files\Git\bin\bash.exe'
PORT,SO,RUN=int(sys.argv[1]),sys.argv[2],sys.argv[3]
DB='dday_zt'; bad=0
def ok(what,cond,extra=''):
    global bad; bad+=not cond; print('  %s %s %s'%('ok  ' if cond else 'FAIL',what,extra),flush=True)
def psql(q,db=DB):
    p=subprocess.run(['docker','exec','-i','-e','PGOPTIONS=--client-min-messages=warning','dday-pg','psql','-U','postgres','-d',db,'-v','ON_ERROR_STOP=1','-1XAtq','-F',' '],input=q.encode(),capture_output=True)
    if p.returncode or p.stderr: print('psql:',p.stderr.decode())
    return p.stdout.decode().strip()
SCHEMA=open(HERE+'/../../sql/schema.sql',encoding='utf-8').read()
def docker(*a): return subprocess.run(['docker',*a],capture_output=True,text=True).stdout.strip()
def slow(secs):         # every write of a soldier takes that long; 0 = normal
    psql('DROP TRIGGER IF EXISTS zt_slow ON soldiers; DROP FUNCTION IF EXISTS zt_slow();')
    if secs: psql("CREATE FUNCTION zt_slow() RETURNS trigger LANGUAGE plpgsql AS $$ BEGIN PERFORM pg_sleep(%s); RETURN NEW; END $$;"
        "CREATE TRIGGER zt_slow BEFORE UPDATE OF credits ON soldiers FOR EACH ROW EXECUTE FUNCTION zt_slow();"%secs)

class Tap:              # everything a client receives, to look for what it should not
    def __init__(s,k): s.k=k; s.all=bytearray()
    def recv(s,n): d=s.k.recv(n); s.all+=d; return d
    def __getattr__(s,n): return getattr(s.k,n)
class Console(Rcon):    # an answer that came too late is not taken for the one of the next command
    def __call__(s,c):
        s.k.settimeout(0)
        try:
            while True: s.k.recv(65536)
        except OSError: s.k.settimeout(1.5)
        return Rcon.__call__(s,c)
class Server:
    def __init__(g,*extra,secs=170,db=True,options='',new='0'):
        docker('rm','-f','dd-test-%d'%PORT)
        env=dict(os.environ); env.pop('DDAY_DB',None)
        env['DDAY_DOCKER']=options; sets=('+set','db_name',DB,'+set','bots','0','+set','db_debug','1','+set','new_soldiers',new)+extra
        os.makedirs(RUN+'/dday',exist_ok=True)              # in a file: r1q2 does not start with more than 50 words in the command line
        open(RUN+'/dday/test.cfg','w',newline='\n').write(''.join('set %s "%s"\n'%sets[i+1:i+3] for i in range(0,len(sets),3)))
        if db: env['DDAY_DB']='1'
        g.p=subprocess.Popen([BASH,HERE.replace('\\','/')+'/server.sh',str(PORT),str(secs),SO,RUN,'+exec','test.cfg'],env=env)
        g.r=Console(PORT,'pocpoc'); g.ps=[]
        for _ in range(80):
            if 'map' in g.r('status'): return
            time.sleep(.25)
        raise SystemExit('the server does not start')
    def join(g,name,pw='',cls=1):
        old=g.slots(); p=Player(PORT,name,pw); p.k=Tap(p.k); p.connect(); g.ps.append(p)
        t=time.time()
        while 'Choose a Class' not in p.menu and time.time()-t<16: run(g.ps,.1)
        pick([p],p,0,0,cls-1); run(g.ps,16,lambda: any('Your class' in x for x in p.log) and p.stats[1]>0)
        p.said=' '.join(p.take()); run(g.ps,.3); p.slot=(g.slots()-old or {-1}).pop(); return p
    def leave(g,p): g.ps.remove(p); p.cmd('disconnect'); run([p],.3)
    def slots(g): return {int(x) for x in re.findall(r'^\s*(\d+)\s',g.r('sv listplayers'),re.M)}
    def xp(g,p,n): g.r('sv givexp %d %d'%(p.slot,n))
    def soldier(g,p):
        t=g.r('sv soldier %d'%p.slot); m=re.search(r'class (\d+) level (\d+) xp (\d+) points \S+ kills (\d+) deaths (\d+)( guest)?\n\s*(.*)',t)
        if not m: raise SystemExit('sv soldier: '+t)
        k=m.group(7).split(); return dict(level=int(m.group(2)),xp=int(m.group(3)),kills=int(m.group(4)),deaths=int(m.group(5)),
            guest=bool(m.group(6)),ranks={a:int(b) for a,b in zip(k[::2],k[1::2]) if b!='0'},credits=int(re.search(r'credits (\d+)',t).group(1)))
    def buy(g,p,rows):  # rows of the menu under the first skill
        p.cmd('skills'); run(g.ps,.6)
        cur=0
        for row in rows: pick(g.ps,p,0,0,row-cur); cur=row; run(g.ps,1)
        p.cmd('putaway'); p.menu=''; run(g.ps,.5)
    def quit(g,wait=15):        # SIGTERM. The log is complete only after this; with "rcon quit" what is said while closing is not in it
        t=time.time(); docker('stop','-t',str(wait),'dd-test-%d'%PORT); g.p.wait(20); g.took=time.time()-t; g.ps=[]
        return open(RUN+'/server.log',encoding='latin-1').read()
    def ghost(g,p): g.ps.remove(p)                      # his client crashed: it says nothing more
    def kill(g): docker('kill','dd-test-%d'%PORT); g.p.wait(20); g.ps=[]                 # as if it crashed
    def threads(g): return int(docker('exec','dd-test-%d'%PORT,'sh','-c','ls /proc/1/task | wc -l') or 0)
def spooled(): return sorted(os.path.basename(x) for x in glob.glob(RUN+'/db_spool/*'))
def one(key,cols='level,xp'): return psql("SELECT %s FROM soldiers s LEFT JOIN soldier_classes c ON s.id=c.soldier_id WHERE key='%s'"%(cols,key))
def until(cond,secs=15):
    t=time.time()
    while time.time()-t<secs:
        if cond(): return '%.1f s'%(time.time()-t)
        time.sleep(.2)
def pg(up):             # stops or starts the database and waits for it
    if not up: docker('stop','-t','5','dday-pg'); return
    docker('start','dday-pg'); until(lambda: 'accepting' in docker('exec','dday-pg','pg_isready','-h','127.0.0.1'))
def store_lines(log): return [l for l in log.split('\n') if l.startswith('Store')]
def times(log,what): return sorted(float(x) for x in re.findall(r'^Store: \S+ %s in ([\d.]+) ms'%what,log,re.M))

def upgrade():
    """a database of the version 2 with a soldier: the new schema.sql, twice, and nothing of him changes"""
    db='dday_ztold'; old=SCHEMA[:SCHEMA.index('-- what he wears and his backpack')]; ok('(the file ends with the version 3)',old.count('version = 2')==1 and 'soldier_gear' not in old)
    docker('exec','dday-pg','createdb','-U','postgres',db); psql(old,db); psql("INSERT INTO soldiers (key,name,password_hash,credits,seconds_played,session,revision) VALUES ('ztold','ztOld',crypt('x',gen_salt('bf',4)),77,1234,5,6); INSERT INTO soldier_classes VALUES (1,'medic',7,300,40,30); INSERT INTO soldier_ranks VALUES (1,'medic','skill','mines',3)",db)
    all_=lambda: [psql('SELECT * FROM %s ORDER BY 1,2'%x,db) for x in ('soldiers','soldier_classes','soldier_ranks','ranking')]; a=all_(); v=psql('SELECT max(version) FROM schema_version',db); psql(SCHEMA,db); psql(SCHEMA,db); ok('version 2 to 3, two times: the same soldier',v=='2' and psql('SELECT max(version) FROM schema_version',db)=='3' and all_()==a and 'ztOld' in a[0],a[1:3])
    ok('what the game can do there',psql("SELECT string_agg(privilege_type,' ' ORDER BY privilege_type) FROM information_schema.role_table_grants WHERE grantee='dday' AND table_name='soldier_gear'",db)=='DELETE INSERT SELECT UPDATE'); docker('exec','dday-pg','dropdb','-U','postgres',db)

def gear():
    """what he wears and his backpack: saved, changed, sold; without database it waits in the file; edited by hand"""
    rows=lambda: psql("SELECT place,kind,quality,affixes FROM soldier_gear g JOIN soldiers s ON s.id=g.soldier_id WHERE s.key='ztana' ORDER BY 1").split('\n'); see=lambda g,a: re.findall(r'^gear (.*)$',g.r('sv gear %d'%a.slot),re.M)
    g=Server(); a=g.join('ztAna','clave1'); ok('nothing',rows()==[''] and not see(g,a)); [g.r('sv gear %d %s 3'%(a.slot,k)) for k in ('helmet','armor','weapon','belt','boots','helmet','armor')]; g.r('sv gear %d boots 1'%a.slot); run(g.ps,.6); x=see(g,a); ok('eight pieces, in the database as in the game',len(x)==8 and rows()==x,rows())
    slow(1.5); a.cmd('gear'); run(g.ps,.4); [a.cmd('invnext') for _ in range(5)]; a.cmd('invuse'); a.cmd('invnext'); [a.cmd('invdrop') for _ in range(2)]; run(g.ps,1); y=see(g,a); ok('one goes on, another is sold',len(y)==7 and y[0][2:]==x[5][2:] and not any(l.startswith('6 ') for l in y),y); g.leave(a); a=g.join('ztAna','clave1'); ok('he comes back with the save on the way',see(g,a)==y); slow(0); run(g.ps,2); ok('and the one he sold is not in the database',rows()==y)
    pg(0); g.r('sv gear %d belt 2'%a.slot); run(g.ps,.5); z=see(g,a); g.quit(); f=spooled(); s=open(RUN+'/db_spool/'+f[0]).read(); ok('the server closes without database: it is in the file',len(z)==8 and s.count('gear ')==8,s.split('\n')[-5:]); pg(1); g=Server(); a=g.join('ztAna','clave1'); ok('and there with the next start',see(g,a)==z and rows()==z); g.leave(a); run(g.ps,.5)
    psql("UPDATE soldier_gear SET affixes='damage 5000 headshot 999 speed 8' WHERE place=0; UPDATE soldier_gear SET kind='boots' WHERE place=1; UPDATE soldier_gear SET kind='parachute' WHERE place=7; INSERT INTO soldier_gear SELECT id,500,'belt',1,'regen 3' FROM soldiers")
    a=g.join('ztAna','clave1'); w=see(g,a); ok('edited by hand: inside of the limits, and what is of no use out',w[0]=='0 helmet 3 damage 5 headshot 33' and not any(l[:2] in ('1 ','7 ') for l in w) and len(w)==6,w); log=g.quit(); print('  written ms',times(log,'written')); ok('no errors',not any('refused' in l or 'NOT' in l for l in store_lines(log)),store_lines(log)[-2:])

def progress():
    """new player, level, ranks, leaves with his save still on the way and comes back: finds all of it"""
    g=Server(); a=g.join('ztAna','clave1')
    ok('new soldier',"created" in a.said); g.xp(a,6500); g.buy(a,[0,1,10,17])       # 17: the last one of the weapon, Handling
    s=g.soldier(a); ok('bought',s['level']==3 and len(s['ranks'])==4 and not s['guest'],s)
    slow(2); g.xp(a,123); g.leave(a); t=time.time(); a=g.join('ztAna','clave1'); s2=g.soldier(a)
    ok('comes back with the save on the way: he finds it',s2==dict(s,xp=s['xp']+123),'%s, joined in %.1f s'%(s2,time.time()-t)); slow(0)
    ok('database',psql("SELECT class,level,xp FROM soldier_classes c JOIN soldiers s ON s.id=c.soldier_id WHERE s.key='ztana'")=='infantry 3 623',psql("SELECT kind,r.id,rank FROM soldier_ranks r JOIN soldiers s ON s.id=r.soldier_id WHERE s.key='ztana'").replace('\n',', '))
    log=g.quit(); print('  written ms',times(log,'written'),'read ms',times(log,'read'))
    for l in store_lines(log)[:4]: print('   ',l)

def respec():
    """points that are taken back: lower or gone in the database too, and they do not come back with him"""
    g=Server('+set','respec_wait','0','+set','respec_cost','0'); a=g.join('ztAna','clave1'); g.xp(a,45000)
    def do(cmd,row,n,with_): a.cmd(cmd); run(g.ps,.3); [a.cmd('invnext') for _ in range(row)]; [a.cmd(with_) for _ in range(n)]; a.cmd('putaway'); run(g.ps,.6+.12*(row+n))
    rows=lambda: psql("SELECT r.kind,r.id,r.rank FROM soldier_ranks r JOIN soldiers s ON s.id=r.soldier_id WHERE s.key='ztana' ORDER BY 1,2").split('\n')
    do('skills',0,3,'invuse'); do('skills',1,2,'invuse'); do('skills',13,4,'invuse'); do('talents',0,2,'invuse'); do('talents',1,1,'invuse'); s=g.soldier(a); run(g.ps,.5); before=rows(); ok('bought',len(s['ranks'])==5 and len(before)==5,before)
    slow(1.5); do('skills',0,1,'invdrop'); do('skills',1,2,'invdrop'); do('talents',1,1,'invdrop'); do('skills',20,1,'invuse'); s=g.soldier(a); ok('taken back: one of three, two of two, a talent, the weapon',s['ranks'].get('mines')==2 and len(s['ranks'])==2,s['ranks'])
    g.leave(a); a=g.join('ztAna','clave1'); ok('comes back with the save on the way',g.soldier(a)['ranks']==s['ranks'],g.soldier(a)['ranks']); slow(0); run(g.ps,2); now=rows(); ok('and in the database the others are gone',len(now)==2 and 'skill mines 2' in now,now)
    g.quit(); g=Server('+set','respec_wait','0','+set','respec_cost','0'); a=g.join('ztAna','clave1'); ok('after a restart',g.soldier(a)['ranks']==s['ranks'],g.soldier(a)['ranks']); do('skills',0,1,'invuse'); s=g.soldier(a); g.quit(); g=Server(); a=g.join('ztAna','clave1'); ok('and he goes on from there',g.soldier(a)['ranks']==s['ranks'] and s['ranks']['mines']==3,s['ranks']); g.quit()

def restart():
    """what was not saved yet is written when the server closes, and is there when it starts again"""
    g=Server(); a=g.join('ztAna','clave1',4); g.xp(a,1000); run(g.ps,.5); g.xp(a,77); s=g.soldier(a)
    before=psql('SELECT xp FROM soldier_classes'); g.quit(); ok('closing writes it',before=='0' and psql('SELECT class,xp FROM soldier_classes')=='heavy_gunner 77','quit in %.1f s'%g.took)
    g=Server(); a=g.join('ztAna','clave1',4); ok('after the restart',g.soldier(a)==s,s); ok('played time kept',int(psql('SELECT seconds_played FROM soldiers'))>=1)
    psql("INSERT INTO soldier_ranks SELECT id,'heavy_gunner','skill','future_skill',2 FROM soldiers"); g.xp(a,5000); g.quit()
    ok('a rank this build does not know is still there',psql("SELECT rank FROM soldier_ranks WHERE id='future_skill'")=='2')

def passwords():
    """wrong, missing, free names, the slot of somebody else, and that nobody sees the password"""
    g=Server(); a=g.join('ztAna','Clave-Secreta-77'); w=g.join('ztBeto','OtraClave88'); g.xp(a,6500); s=g.soldier(a)
    ok('dumpuser does not show it','soldier_pw' not in g.r('dumpuser 0') and 'Clave' not in g.r('dumpuser 0'))
    a.cmd('soldier_pw Clave-Secreta-77'); run(g.ps,.7); ok('typed without "set": only he gets an answer',any('Type it with' in x for x in a.take()) and not any('Type it' in x for x in w.take()))
    g.leave(a)
    for name,pw,why in (('ztAna','mala','WRONG PASSWORD'),('ztAna','','belongs to somebody'),('ZTANA','clave-secreta-77','WRONG PASSWORD'),('ztLibre','','is free')):
        p=g.join(name,pw); q=g.soldier(p)
        ok('%s with "%s": guest'%(name,pw),q['guest'] and q['level']==0 and why in p.said,'slot %d'%p.slot); g.xp(p,30000); run(g.ps,.5); g.leave(p)
    ok('nothing was written over',psql("SELECT level FROM soldier_classes c JOIN soldiers s ON s.id=c.soldier_id WHERE key='ztana'")=='3')
    ok('the free name is still free',psql("SELECT count(*) FROM soldiers WHERE key='ztlibre'")=='0')
    p=g.join('ZTANA','Clave-Secreta-77'); ok('the right one, in capitals',g.soldier(p)==s)
    a=g.join('ztCam','x1y2z3w4'); a.q.append(b'\x03\\name\\ztCam\\skin\\usa/usa\\fov\\77\\soldier_pw\\Nueva99Clave\\hand\\2\0'); run(g.ps,1)     # clc_userinfo in the middle of the game
    ok('userinfo sent during the game: not in dumpuser','Nueva99' not in g.r('dumpuser %d'%a.slot) and re.search(r'fov +77\s+hand +2',g.r('dumpuser %d'%a.slot)))
    seen=b''.join(bytes(x.k.all) for x in g.ps); seen+=bytes(w.k.all); log=g.quit().encode('latin-1')
    logs=subprocess.run(['docker','logs','dday-pg'],capture_output=True); logs=logs.stdout+logs.stderr
    for word in (b'Clave-Secreta-77',b'OtraClave88',b'Nueva99Clave',b'soldier_pw\\'):
        ok('%s: not in what the clients receive, the log or the log of the database'%word.decode(),word not in seen and word not in log and word not in logs)
    ok('hashes in the table',psql("SELECT bool_and(password_hash LIKE '$2a$08$%') FROM soldiers")=='t'); print('   ',[l for l in store_lines(log.decode('latin-1')) if 'wrong' in l])

def ours():
    """our own client (dday_client) has a page for the password: the messages send him there and not to the console"""
    g=Server(); said={}
    for i,(name,pw) in enumerate((('ztAna',''),('ztAna','clave1'),('ztAna',''),('ztAna','mala'))):
        p=Player(PORT,name,pw,panel=True); p.k=Tap(p.k); p.connect(); g.ps.append(p); run(g.ps,16,lambda:p.panel); said[i]=' '.join(p.take()); p.cmd('disconnect'); run(g.ps,.5); g.ps.remove(p)
    for i,word in enumerate(('is free','created','belongs to somebody','WRONG PASSWORD')): t=said[i]; ok(word,word in t and 'console' not in t and 'autoexec' not in t and (i==1 or 'ESC, Soldier' in t),t[:230])
    g.quit()

def takeover():
    """his client crashes and he comes back with the old connection still there: he goes on with all he had, saved or not"""
    g=Server('+set','save_interval','0','+set','mine_delay','0'); a=g.join('ztAna','clave1'); g.xp(a,1000); g.buy(a,[0]); g.leave(a); psql("UPDATE soldiers SET credits=50 WHERE key='ztana'")
    a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2',2); run(g.ps,4); g.r('sv tele %d -233 793 17'%a.slot); g.r('sv tele %d -133 793 17'%b.slot); run(g.ps,.5); a.cmd('mine'); run(g.ps,1); t=time.time()
    while g.soldier(a)['kills']<1 and time.time()-t<25: aim(a,b.org); a.btn=1; run(g.ps,.3); a.btn=0; run(g.ps,.2)
    g.r('sv tele %d %d %d %d'%(a.slot,b.org[0],b.org[1],b.org[2]+10)); run(g.ps,1.5); g.xp(a,77); s=g.soldier(a); traps=g.r('sv traps').count('landmine')
    ok('before: 10 credits of a bag, a kill and XP without saving, a mine',s['credits']==60 and s['kills']==1 and traps==1 and one('ztana','credits,kills,xp')=='50 0 0','%s, in the database: %s, traps %d'%(s,one('ztana','credits,kills,xp'),traps))
    g.ghost(a)
    for pw in ('otra',''):
        w=g.join('ztAna',pw); ok('with the password "%s": guest, and the old one goes on'%pw,g.soldier(w)['guest'] and g.soldier(a)==s); g.xp(w,5000); g.leave(w)
    n=g.join('ztAna','clave1'); run(g.ps,1); ok('with the right one: all of it',g.soldier(n)==s and n.slot!=a.slot,'slot %d -> %d, %s'%(a.slot,n.slot,g.soldier(n)))
    ok('the old connection and its mine are gone',a.slot not in g.slots() and 'landmine' not in g.r('sv traps'),sorted(g.slots())); ok('he is told','goes on here' in n.said)
    g.xp(n,23); g.leave(n); time.sleep(.5); ok('database: once, with what he did after',one('ztana','credits,kills,level,xp')=='60 1 1 %d'%(s['xp']+23) and psql("SELECT count(*) FROM soldiers")=='2',one('ztana','credits,kills,level,xp'))
    n=g.join('ztAna','clave1'); m=g.join('ztana','clave1'); run(g.ps,1); ok('two that answer: the last one has it',g.soldier(m)['xp']==s['xp']+23 and not g.soldier(m)['guest'] and n.slot not in g.slots()); g.ghost(n); g.xp(m,1); g.leave(m); time.sleep(.5)
    ok('and nothing twice',one('ztana','xp')==str(s['xp']+24)); log=g.quit()
    for l in log.split('\n'):
        if 'takes over' in l or 'kick issued' in l: print('   ',l)

def takemap():
    """the client crashes, the map changes, and he comes back in another slot: what he had is in a slot that nobody plays"""
    g=Server('+set','save_interval','0'); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2'); g.xp(a,1000); g.xp(a,42); g.ps=[]; g.r('gamemap dday1'); time.sleep(2)
    n=g.join('ztAna','clave1'); ok('all of it, also what was not saved',g.soldier(n)['xp']==42 and g.soldier(n)['level']==1 and n.slot!=a.slot,'slot %d -> %d'%(a.slot,n.slot)); g.xp(n,8); run(g.ps,3); g.leave(n); time.sleep(.5)
    ok('database',one('ztana')=='1 50',one('ztana')); g.quit()

def periodic():
    """save_interval: what changes gets to the database alone, one player in each frame, and nothing if nothing changes"""
    g=Server('+set','sv_iplimit','8','+set','save_interval','4'); p=[g.join('zt%d'%i,'clave%d'%i) for i in range(4)]; run(g.ps,5); rev=lambda: psql("SELECT string_agg(revision::text,',' ORDER BY key) FROM soldiers"); r0=rev(); run(g.ps,6); ok('nothing new: nothing is written',rev()==r0,r0)
    for i,x in enumerate(p[:3]): g.xp(x,10+i)
    t=time.time(); n=0
    while time.time()-t<8 and n<3: run(g.ps,.3); n=int(psql('SELECT count(*) FROM soldier_classes WHERE xp BETWEEN 10 AND 12'))
    ok('three with something new: in the database',n==3,'in %.1f s, saves of each one %s'%(time.time()-t,rev())); run(g.ps,6); r1=rev(); run(g.ps,5); ok('once each',rev()==r1 and r1.split(',')[3]==r0.split(',')[3],r1)
    g.xp(p[0],500); run(g.ps,5); g.kill(); ok('the server is killed: he has it',one('zt0','xp')=='510'); time.sleep(1)
    g=Server('+set','sv_iplimit','8','+set','save_interval','1'); p=[g.join('zt%d'%i,'clave%d'%i) for i in range(4)]; run(g.ps,2)
    for k in range(3):
        for x in p: g.xp(x,1)
        run(g.ps,1.5)
    log=g.quit(); f=[int(x) for x in re.findall(r'to save in frame (\d+)',log)]; f=[x for x in f if x<max(f)]; print('    frames of the saves:',f); ok('never two in the same frame',len(f)>=8 and len(set(f))==len(f))

def names():
    """names and passwords with quotes, SQL, formats, braces and bytes over 127, each one read again"""
    g=Server('+set','sv_strict_userinfo_check','0'); n=0
    for name,pw in (("zt' OR '1'='1","' OR 1=1 --"),("zt')--DROP","a'b$1{c}"),('zt{a,NULL}','{a,b}'),('zt$1 %s%n','%s%n%x'),('zt\xc1\xee\xe1','\xf1and\xfa'),('zt\xf1','\xfe\x80\xbf')):
        n+=1; p=g.join(name,pw); g.xp(p,1000+n); run(g.ps,.4); g.leave(p)
        p=g.join(name,pw); s=g.soldier(p); ok('%r'%name,s['level']==1 and s['xp']==n and not s['guest'],psql("SELECT key,'|',name FROM soldiers ORDER BY id DESC LIMIT 1")); g.leave(p)
        p=g.join(name,pw+'x'); ok('   with another password',g.soldier(p)['guest']); g.leave(p)
    ok('one row each, tables in place',psql('SELECT count(*) FROM soldiers')==str(n)); g.quit()

def fight():
    """kills and deaths of the class"""
    g=Server(); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2',2); run(g.ps,4)
    g.r('sv tele %d -233 793 17'%a.slot); g.r('sv tele %d -133 793 17'%b.slot); run(g.ps,.5); t=time.time()
    while g.soldier(a)['kills']<1 and time.time()-t<25: aim(a,b.org); a.btn=1; run(g.ps,.3); a.btn=0; run(g.ps,.2)
    s=g.soldier(a); ok('kill',s['kills']==1 and s['deaths']==0,s); q=g.soldier(b); ok('death',q['kills']==0 and q['deaths']==1,q)
    g.leave(a); g.leave(b); time.sleep(.5); print(psql("SELECT * FROM ranking ORDER BY place")); print(psql('SELECT * FROM ranking_classes ORDER BY class'))
    ok('in the database',psql('SELECT class,kills,deaths FROM soldier_classes ORDER BY class')=='infantry 1 0\nofficer 0 1'); g.quit()

def gaps(g,secs):       # longest time between two frames of the server, seen by the first player, and the average
    for x in g.ps: x.pump()
    p=g.ps[0]; last=p.frame; t0=t=time.time(); worst=0; n=0; first=p.frame
    while time.time()-t0<secs:
        for x in g.ps: x.pump()
        now=time.time()
        if p.frame!=last: worst=max(worst,now-t); t=now; last=p.frame; n+=1
        if int(now*40)!=getattr(p,'tick',0):
            p.tick=int(now*40)
            for x in g.ps: x.send()
        time.sleep(.001)
    return '%.0f ms the longest, %d frames in %.1f s'%(worst*1000,p.frame-first,secs),worst

def outage():
    """the database stops while they play and comes back"""
    g=Server(); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2'); g.xp(a,1000); g.xp(b,1000); run(g.ps,.5)
    subprocess.Popen(['docker','stop','-t','5','dday-pg'],stdout=subprocess.DEVNULL).wait()
    g.xp(a,2000); g.xp(b,5000); t,worst=gaps(g,5); ok('saves without database: frames',worst<.25,t)
    g.leave(b); t0=time.time(); b=g.join('ztBeto','clave2'); q=g.soldier(b); ok('comes in without database: guest',q['guest'] and 'could not be loaded' in b.said,'joined in %.1f s'%(time.time()-t0)); g.leave(b)
    ok('threads',True,g.threads()); docker('start','dday-pg'); t0=time.time()
    while time.time()-t0<30:
        run(g.ps,.5)
        if 'accepting' in docker('exec','dday-pg','pg_isready','-h','127.0.0.1') and psql('SELECT count(*) FROM soldier_classes WHERE level=2')=='1' and psql('SELECT count(*) FROM soldier_classes WHERE level=3')=='1': break
    ok('back: the last of both was written',psql('SELECT level,xp FROM soldier_classes ORDER BY level')=='2 0\n3 0','%.1f s after docker start'%(time.time()-t0))
    b=g.join('ztBeto','clave2'); ok('comes in again: his progress',g.soldier(b)['level']==3); 
    psql("SELECT pg_terminate_backend(pid) FROM pg_stat_activity WHERE usename='dday'"); g.leave(b); b=g.join('ztBeto','clave2'); ok('connection cut while idle: loads at once',g.soldier(b)['level']==3)
    for l in store_lines(g.quit()): print('   ',l)

def refused():
    """the database does not take the save of one: the others go on, and his next one is written"""
    g=Server(); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2'); level=lambda k: psql("SELECT level FROM soldier_classes c JOIN soldiers s ON s.id=c.soldier_id WHERE key='%s'"%k)
    psql("CREATE FUNCTION zt_slow() RETURNS trigger LANGUAGE plpgsql AS $$ BEGIN IF NEW.key='ztana' THEN RAISE EXCEPTION 'test' USING ERRCODE='23514'; END IF; RETURN NEW; END $$;"
        "CREATE TRIGGER zt_slow BEFORE UPDATE OF credits ON soldiers FOR EACH ROW EXECUTE FUNCTION zt_slow();")
    g.xp(a,1000); g.xp(b,1000); run(g.ps,1); ok('one refused, the other written',level('ztana')=='' and level('ztbeto')=='1'); slow(0); g.xp(a,2000); run(g.ps,1); ok('the next one is written',level('ztana')=='2')
    psql("DELETE FROM soldiers WHERE key='ztana'"); g.xp(a,3000); g.xp(b,2000); run(g.ps,1); ok('deleted from the database while he plays: does not come back',level('ztana')=='' and level('ztbeto')=='2')
    for l in store_lines(g.quit()): print('   ',l)

def frozen():
    """the database accepts connections and does not answer: the worst case for the one who comes in"""
    g=Server(); a=g.join('ztAna','clave1'); docker('pause','dday-pg')
    try:
        t0=time.time(); b=g.join('ztBeto','clave2'); ok('comes in: guest after a wait',g.soldier(b)['guest'],'joined in %.1f s'%(time.time()-t0)); run(g.ps,2)
        t0=time.time(); c=g.join('ztCam','clave3'); ok('the next one does not wait',g.soldier(c)['guest'],'joined in %.1f s'%(time.time()-t0)); g.xp(a,1000); t,worst=gaps(g,8); ok('frames',worst<.25,t)
        log=g.quit(); ok('closes, and what was waiting stays in a file',g.took<6 and 'waits in' in log and len(spooled())==1,'in %.1f s %s'%(g.took,spooled()))
    finally: docker('unpause','dday-pg')
    for l in store_lines(log): print('   ',l)

def spool():
    """the server closes without database: the progress waits in a file and gets there with the next start"""
    g=Server(); a=g.join('ztAna','Clave-Secreta-77'); g.xp(a,1000); run(g.ps,.5); pg(0); g.xp(a,2050); run(g.ps,.5); log=g.quit(); files=spooled(); text=open(RUN+'/db_spool/'+files[0]).read()
    ok('closes, one file',g.took<6 and len(files)==1 and files[0].endswith('.txt'),'in %.1f s'%g.took); ok('no password in it','Clave' not in text and '$2a$' not in text,text.replace('\n',' / '))
    g=Server(); print('    permissions:',docker('exec','dd-test-%d'%PORT,'sh','-c','stat -c "%a %n" /q2/db_spool /q2/db_spool/*').replace('\n',', ')); a=g.join('ztAna','Clave-Secreta-77'); ok('starts still without database: guest, the file waits',g.soldier(a)['guest'] and spooled()==files); g.xp(a,30000)
    g.r('set maxclients 12'); g.ps=[]; g.r('map dday2'); time.sleep(4.5); ok('the library is loaded again: the file waits',spooled()==files)
    pg(1); t=until(lambda: not spooled()); ok('the database comes back: written, no file',one('ztana')=='2 50' and t,t); a=g.join('ztAna','Clave-Secreta-77'); ok('his progress',g.soldier(a)['xp']==50 and not g.soldier(a)['guest'])
    pg(0); g.xp(a,3001); run(g.ps,.5); g.quit(); n=len(spooled()); pg(1); g=Server(); a=g.join('ztAna','Clave-Secreta-77'); s=g.soldier(a); ok('starts with database: he finds it when he comes in',n==1 and s['level']==3 and s['xp']==51 and not spooled(),s)
    g.xp(a,1); g.leave(a); time.sleep(.5); ok('and goes on from there',one('ztana')=='3 52'); log=g.quit()
    for l in store_lines(log)[:4]: print('   ',l)

def stale():
    """a file older than the database: it does not go over it"""
    g=Server(); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2'); c=g.join('ztCam','clave3'); [g.xp(x,1000) for x in (a,b,c)]; run(g.ps,.7); pg(0); [g.xp(x,2000) for x in (a,b,c)]; run(g.ps,.5); g.quit(); pg(1)
    ok('three files',len(spooled())==3); psql("UPDATE soldiers SET session=12345, revision=1, credits=700 WHERE key='ztana'"); psql("UPDATE soldiers SET revision=revision+5, credits=800 WHERE key='ztbeto'")
    f=sorted(glob.glob(RUN+'/db_spool/*.txt'))[2]; text=open(f).read(); open(f,'w',newline='\n').write(text[:-6]); g=Server(); t=until(lambda: len([x for x in spooled() if x.endswith('.old')])==2)
    ok('saved from another server since then: the database wins',one('ztana','level,credits')=='1 700'); ok('a later save of the same visit: the database wins',one('ztbeto','level,credits')=='1 800'); ok('a file cut in the middle: not used',one('ztcam','level')=='1')
    ok('the files are kept apart',t and [x[-3:] for x in spooled()].count('old')==2 and len(spooled())==3,spooled()); a=g.join('ztAna','clave1'); g.xp(a,2000); run(g.ps,.7); ok('he plays on and is saved',one('ztana','level,credits')=='2 700')
    psql("UPDATE soldiers SET session=999, revision=1, credits=900 WHERE key='ztana'"); g.xp(a,3000); run(g.ps,.7); ok('another server saves him while he plays here: this one does not go over it',one('ztana','level,credits')=='2 900')
    for l in store_lines(g.quit()): print('   ',l)

def lost():
    """the server closes without database and cannot write the file: it does not hang and says what was lost"""
    if os.path.isdir(RUN+'/db_spool'): os.rmdir(RUN+'/db_spool')
    open(RUN+'/db_spool','w').close(); g=Server(); a=g.join('ztAna','clave1'); g.xp(a,1000); run(g.ps,.5); pg(0); g.xp(a,2000); run(g.ps,1)
    log=g.quit(); pg(1); os.remove(RUN+'/db_spool'); ok('closes',g.took<6 and 'LOST' in log,'in %.1f s'%g.took)
    for l in store_lines(log)[-2:]: print('   ',l)

def stop():
    """the server is stopped in a hurry, with the database down in several ways: the progress is always in a file"""
    def next_start(what,xp):
        pg(1); g=Server(); a=g.join('ztAna','clave1'); ok('  '+what+': there at the next start',g.soldier(a)['xp']==xp and not spooled(),g.soldier(a)['xp']); return g,a
    g=Server(); a=g.join('ztAna','clave1'); g.xp(a,100); pg(0); run(g.ps,.5); log=g.quit(1); ok('database down, one second to close',len(spooled())==1,'in %.1f s, %s'%(g.took,'closed' if 'ShutdownGame' in log else 'killed')); g,a=next_start('one second',100); g.quit()
    g=Server(options='--dns 192.0.2.1'); a=g.join('ztAna','clave1'); g.xp(a,333)
    docker('exec','-u','root','dd-test-%d'%PORT,'sh','-c','grep -v host.docker.internal /etc/hosts > /tmp/h; cat /tmp/h > /etc/hosts'); pg(0); g.r('save_interval 1'); run(g.ps,6); t,worst=gaps(g,4); ok('the DNS does not answer either: frames',worst<.25,t); log=g.quit(10)
    ok('closes',len(spooled())==1 and 'ShutdownGame' in log and g.took<4,'in %.1f s'%g.took); print('   ',[l for l in store_lines(log) if 'no database' in l][:1]); g,a=next_start('without DNS',433); g.quit()
    g=Server(); a=g.join('ztAna','clave1'); g.xp(a,50); docker('pause','dday-pg')
    try:
        b=Player(PORT,'ztBeto','clave2').connect(); g.ps.append(b); run(g.ps,16,lambda: b.begun); f=a.frame; t=time.time()
        while time.time()-t<.25:                        # the frames stop: the game is waiting for the database
            run(g.ps,.05)
            if a.frame!=f: f=a.frame; t=time.time()
        docker('kill','-s','TERM','dd-test-%d'%PORT); t=time.time(); g.p.wait(20); took=time.time()-t
    finally: docker('unpause','dday-pg')
    log=open(RUN+'/server.log',encoding='latin-1').read(); waiting='too long to load ztbeto' in log and log.index('Got sig')>log.index('too long to load ztbeto')
    ok('SIGTERM while one is being loaded: closes',took<4 and 'ShutdownGame' in log and len(spooled())==1,'in %.1f s, %s'%(took,'in the middle of the wait' if waiting else 'NOT in the middle of the wait')); g.ps=[]; g,a=next_start('while loading',483); g.quit()

RELAY="""use Socket; socket(S,PF_INET,SOCK_DGRAM,17); bind(S,sockaddr_in(27910,INADDR_ANY)); my $to=sockaddr_in(27910,inet_aton($ARGV[0])); my $c;
while(1){ my $f=recv(S,my $d,65536,0) or next; if($f eq $to){ send(S,$d,0,$c) if $c } else { $c=$f; send(S,$d,0,$to) } }"""
def limits():
    """too many wrong passwords from an address, and too many new names"""
    g=Server(new='2'); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2'); g.xp(a,1000); g.leave(b); c=g.join('ztCam','clave3'); ok('the third new name in an hour: guest',g.soldier(c)['guest'] and 'Too many new names' in c.said and one('ztcam','count(*)')=='0'); g.leave(c); g.leave(a)
    n=0; said=[]
    for i in range(7): p=g.join('ztAna','mala%d'%i); said.append('too many WRONG' in p.said); n+=g.soldier(p)['guest']; g.leave(p); run([],.5)
    ok('seven wrong ones: after five they are not looked at',said==[False]*5+[True]*2 and n==7,said); p=g.join('ztAna','clave1'); ok('from there not even the right one, for a minute',g.soldier(p)['guest'] and 'too many WRONG' in p.said); g.leave(p)
    p=g.join('ztBeto','clave2'); ok('the other names go on from there',not g.soldier(p)['guest']); g.leave(p)
    ip=docker('inspect','-f','{{range .NetworkSettings.Networks}}{{.IPAddress}}{{end}}','dd-test-%d'%PORT)
    docker('rm','-f','dd-test-relay'); docker('run','-d','--rm','--name','dd-test-relay','-p','127.0.0.1:%d:27910/udp'%(PORT+100),'postgres:15','perl','-e',RELAY,ip); time.sleep(1)
    try:
        old=g.slots(); p=Player(PORT+100,'ztAna','clave1').connect(); g.ps.append(p); enter([p],[1]); p.slot=(g.slots()-old or {-1}).pop(); ok('from another address the owner comes in',not g.soldier(p)['guest'] and g.soldier(p)['level']==1,re.search(r'ip +(\S+)',g.r('dumpuser %d'%p.slot)).group(1)); g.leave(p)
    finally: docker('rm','-f','dd-test-relay')
    run([],50); p=g.join('ztAna','clave1'); ok('a minute later, from the first address',not g.soldier(p)['guest']); log=g.quit()
    ok('the database was not asked',log.count('ztana read in')==1+5+2,log.count('ztana read in')); print('    ','\n     '.join(l for l in store_lines(log) if 'password' in l or 'new name' in l))

def reload():
    """the server unloads the library and loads it again (a latched cvar and "map"): no connection or thread left"""
    pid=lambda: psql("SELECT pid FROM pg_stat_activity WHERE usename='dday'")       # one line per connection
    g=Server(); a=g.join('ztAna','clave1'); g.xp(a,6500); g.xp(a,10); s=g.soldier(a); n=g.threads(); pids=[pid()]; threads=[]
    for i in range(6): g.ps=[]; g.r('set maxclients %d'%(10+i)); g.r('map dday2'); time.sleep(2.5); pids.append(pid()); threads.append(g.threads())
    ok('six times: always one connection, a new one',len(set(pids))==7 and all(x.isdigit() for x in pids),pids); ok('threads',all(x==n for x in threads),'%d -> %s'%(n,threads))
    a=g.join('ztAna','clave1'); ok('progress',g.soldier(a)==s,s); g.xp(a,10)
    g.r('gamemap dday1'); time.sleep(2); a.pump(); a.begun=False; a.frame=-1; a.menu=''; a.log=[]; a.stats=[0]*32; a.cmd('new'); enter([a],[1],25)
    q=g.soldier(a); ok('normal change of map: he goes on, same connection',q==dict(s,xp=s['xp']+10) and pid()==pids[-1],q); ok('no crash','==== ShutdownGame' in g.quit())

def frames():
    """frames of the server while each save takes two seconds in the database"""
    g=Server(); a=g.join('ztAna','clave1'); b=g.join('ztBeto','clave2'); g.r('set rcon_x 1'); t,_=gaps(g,6); print('   without saves:',t)
    slow(2); g.xp(a,1000); g.xp(b,1000); t,worst=gaps(g,6); ok('two saves of 2 s in the database: frames',worst<.25,t); slow(0)
    n=time.time()
    for i in range(30): g.xp((a,b)[i%2],1000); run(g.ps,.05)
    g.buy(a,[0,1,2,3]); t,_=gaps(g,2); run(g.ps,1); log=g.quit(); w=times(log,'written'); print('   written ms: median %.1f, the longest %.1f, %d writes'%(w[len(w)//2],w[-1],len(w)))
    ok('all there',psql('SELECT count(*) FROM soldier_ranks')=='4')

def files():
    """without db_host: text files, also the ones of before (without kills)"""
    os.makedirs(RUN+'/dday/soldiers',exist_ok=True); open(RUN+'/dday/soldiers/ztana.txt','w').write('soldier 2\ncredits 25\nclass 1 40 4\nskill 1 mines 2\n')
    g=Server(db=False); a=g.join('ztAna'); s=g.soldier(a); ok('old file',s['level']==4 and s['credits']==25 and s['ranks']=={'mines':2},s); g.r('sv killplayer %d'%a.slot); run(g.ps,1); g.leave(a); a=g.join('ztAna'); ok('saved',g.soldier(a)['deaths']==1,g.soldier(a))
    b=g.join('ztAna'); ok('the same name twice, without passwords: guest',g.soldier(b)['guest'] and 'already playing' in b.said and not g.soldier(a)['guest']); g.quit()

if DB not in psql('SELECT datname FROM pg_database','postgres').split():
    docker('exec','dday-pg','createdb','-U','postgres',DB)
psql(SCHEMA)
for name in sys.argv[4:]:
    print(name,flush=True)
    for f in glob.glob(RUN+'/db_spool/*'): os.remove(f)
    if name!='files': slow(0); psql("DELETE FROM soldiers WHERE key LIKE 'zt%'")
    globals()[name]()
docker('rm','-f','dd-test-%d'%PORT); psql("DELETE FROM soldiers WHERE key LIKE 'zt%'"); print('FAILED: %d'%bad if bad else 'all ok'); sys.exit(bad>0)

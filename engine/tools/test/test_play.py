from game import *
import fake
F=FOLDER; cfg=os.path.join(F,'dday','config.cfg'); bad=[]; log=os.path.join(F,'dday','qconsole.log')
def check(what,got,want=True):
    print('%-56s %-18s %s'%(what,got,'ok' if got==want else 'WRONG, want %s'%(want,))); got==want or bad.append(what)
os.path.exists(cfg) and os.remove(cfg); os.path.exists(log) and os.remove(log)
P=[(12,34,b'Pepe'),(9,51,b'JuanCarlos'),(7,20,b'^1Raro\x82'),(3,88,b'ElGuaton')]
a=fake.serve(28001,fake.info('D-Day Chile #1 - Free for all, all welcome here','dday2',16,ffa=1,bots=1),P,.02)
b=fake.serve(28002,fake.info('Team server','dday1',4,tdm=1),P,.13); fake.serve(28003,fake.info('Search and destroy','inland1',24),[(i,30+i,b'Player%02i'%i) for i in range(20)],.19)
open(os.path.join(F,'dday','servers.txt'),'w').write('// servers of the mod\n127.0.0.1:28001\n127.0.0.1:28002 127.0.0.1:28003\n127.0.0.1:28009\nno.such.name.invalid:27910\n')
g=Game(F,1280,720); K=2; w,h=456,15+17*8+4+46+5+44+17; ox=(640-w)//2; oy=27+(360-(h+27+9))//2
def at(x,y): return (ox+x)*K,(oy+y)*K
g.click(200,300); g.shot('s0',.0); g.move(*at(200,24)); g.shot('s1',4); g.click(*at(200,24+17*2)); g.shot('s2')
g.click(*at(200,h-17-44+8)); g.type('bad address!'); g.click(*at(400,h-17-44+8)); g.shot('s3',.1)
for _ in range(14): g.key('BACK',wait=.02)
g.type('localhost:28001'); g.key('ENTER'); g.shot('s4',1.5)
g.click(*at(280,h-17-12)); g.shot('s5',.3)                      # remove it
g.click(*at(200,24)); g.click(*at(280,h-17-12)); g.shot('s6',.2)     # not mine
g.click(*at(420,24+17)); g.shot('s7',1.5); g.click(640,430); g.shot('s8',1)
g.click(*at(420,24+17*3)); g.shot('s9',6); g.key('ESC'); g.shot('s10',1); g.key('ESC'); g.shot('s11',.5)
g.key('`'); g.type('soldier_pw'); g.key('ENTER'); g.key('`'); g.quit(); c=g.config(); t=open(log,encoding='latin-1').read()
check('asked them',len([x for x in a if b'status' in x])>1); check('the list kept',c['set cl_servers'],''); check('the first closed the door',any(b'connect' in x for x in b)); u=[x for x in b if b'connect' in x][0]
check('dday_client sent',b'\\dday_client\\1' in u); check('no vrx_client',b'vrx' in u,False); print(u[:400]); os.remove(os.path.join(F,'dday','servers.txt')); print('BAD',bad)

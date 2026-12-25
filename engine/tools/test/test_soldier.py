"""The Soldier page with the mouse and with the keys only; the password never shows; everything with the keyboard alone"""
from game import *
F=FOLDER; cfg=os.path.join(F,'dday','config.cfg'); bad=[]; log=os.path.join(F,'dday','qconsole.log')
def check(what,got,want=True):
    print('%-56s %-18s %s'%(what,got,'ok' if got==want else 'WRONG, want %s'%(want,))); got==want or bad.append(what)
os.path.exists(cfg) and os.remove(cfg); os.path.exists(log) and os.remove(log)
g=Game(F,1280,720); K=2; w,h=360,171; ox=(640-w)//2; oy=27+(360-(h+27+9))//2
def at(x,y): return (ox+x)*K,(oy+y)*K
g.click(200,360); g.click(*at(330,12)); [g.key('BACK',wait=.02) for _ in range(16)]; g.type('Tio Lucho'); g.click(*at(200,32)); g.type('abc_123;"XYZ'); g.shot('q1')
g.click(*at(136,12)); g.type('El '); g.shot('q2'); g.click(*at(w/2-60,h-17-12)); g.shot('q3',.5)
g.key('`'); g.type('soldier_pw'); g.key('ENTER'); g.type('userinfo'); g.key('ENTER'); g.type('cvarlist soldier'); g.key('ENTER'); g.shot('q4'); g.key('`'); g.quit(); c=g.config(); t=open(log,encoding='latin-1').read()
check('name',c['set name'],'El Tio Lucho'); check('password, letters and numbers only',c['set soldier_pw'],'abc123XYZ'); check('not in the log','abc123' in t,False); check('stars in the console','"soldier_pw" is "***"' in t)
# only the keyboard: Play, Options (tabs, a slider, a check, a list), back, Quit
g=Game(F,1280,720); g.key('DOWN','DOWN','ENTER',wait=.3); g.shot('q5'); g.key('UP','RIGHT',wait=.3); g.shot('q6'); g.key('DOWN','RIGHT','RIGHT','RIGHT','DOWN','ENTER'); g.shot('q7')
g.key('UP','UP','RIGHT','RIGHT','DOWN','DOWN','RIGHT'); g.shot('q8'); g.key('ESC','DOWN','ENTER','TAB','TAB','RIGHT','RIGHT',wait=.2); g.shot('q9'); g.key('ESC','UP','UP','ENTER','DOWN',wait=.2)
g.key('END'); g.type('99'); g.shot('q10'); g.key('ENTER','DOWN','DOWN','ENTER',wait=.3); g.shot('q11'); g.key('ESC','ESC','LEFT',wait=.3); g.shot('q12'); g.key('ENTER',wait=1.5); check('Quit with the keys',g.alive(),False); c=g.config()
check('sensitivity 3 steps',c['set sensitivity'],'3.15'); check('inverted',c['set m_pitch'],'-0.022'); check('chat',c['set scr_minichat'],'2'); check('field of view',c['set fov'],'92'); check('password',c['set soldier_pw'],'abc123XYZ99'); print('BAD',bad)

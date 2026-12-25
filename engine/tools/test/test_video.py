"""Another size of the window: the question goes back by itself, keeps with a click, and is not saved if the game closes before the answer"""
from game import *
F=FOLDER; bad=[]
def check(what,got,want):
    print('%-50s %-16s %s'%(what,got,'ok' if got==want else 'WRONG, want %s'%(want,))); got==want or bad.append(what)
def at(x,y):
    W,H=g.client(); K=H/360; w,h=400,196; return ((W/K-w)//2+x)*K,(27+17+(360-(h+27+17+9))//2+y)*K
def button(x):      # of the question: 280 wide, two lines
    W,H=g.client(); K=H/360; h=23+50; return ((W/K-280)//2+140+x)*K,(27+(360-(h+27+9))//2+h-28+9)*K
def main(i):
    K=g.client()[1]/360; return 100*K,(136+31*i+13)*K
os.path.exists(F+r'\\dday\\config.cfg') and os.remove(F+r'\\dday\\config.cfg')
g=Game(F,1280,720); g.click(*main(3)); g.click(*at(210,14)); g.shot('v1'); check('nothing yet',g.client(),(1280,720))
g.click(*at(140,196-17-10)); time.sleep(2.5); g.find(); g.shot('v2'); check('applied',g.client(),(1152,864)); time.sleep(12); g.find(); g.shot('v3'); check('back by itself',g.client(),(1280,720))
g.click(*at(210,14)); g.click(*at(140,196-17-10)); time.sleep(2.5); g.find(); g.click(*button(-64)); time.sleep(1); g.shot('v4'); time.sleep(12); g.find(); check('kept',g.client(),(1152,864))
g.click(*at(210,14)); g.click(*at(140,196-17-10)); time.sleep(2.5); g.find(); check('a third one',g.client()!=(1152,864),True); print(g.client()); g.quit(); c=g.config(); check('not saved without an answer',c['set gl_mode'],'7')
g=Game(F,1152,864,set_size=False); check('opens as it was left',g.client(),(1152,864))
g.click(*main(3)); g.click(*at(200,-8)); g.click(*at(210+150,14)); g.shot('v5'); g.key('ESC'); time.sleep(3); g.find(); g.shot('v6'); check('antialiasing',g.client(),(1152,864)); g.quit(); c=g.config()
check('antialiasing saved',(c['set gl_ext_multisample'],c['set gl_ext_samples']),('1','2')); print('BAD',bad)

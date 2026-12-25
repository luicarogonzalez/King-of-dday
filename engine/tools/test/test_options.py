"""Changes one thing of each kind in every page with the mouse and with the keys, closes, opens again and looks at config.cfg"""
from game import *
import re
F=FOLDER; cfg=os.path.join(F,'dday','config.cfg'); bad=[]
def check(what,got,want):
    ok = got==want if not isinstance(want,tuple) else want[0]<=float(got)<=want[1]
    print('%-46s %-22s %s'%(what,got,'ok' if ok else 'WRONG, want %s'%(want,))); ok or bad.append(what)
if os.path.exists(cfg): os.remove(cfg)
g=Game(F,1280,720)
# canvas units: 2 pixels each; page Options is 430 x 265 of content
K=2; ow,oh=430,14*16+24+17; ox=(640-ow)//2; oy=27+17+(360-(oh+27+17+9))//2
def at(x,y): return (ox+x)*K,(oy+y)*K
g.click(200,430)                                        # Options
g.click(*at(ow-9-60-105,16+8)); g.key('t'); g.shot('o1') # forward: first key -> T (it was the chat)
g.click(*at(ow-9-60,16*5+8)); g.key('q')                 # jump: second key -> Q
g.press(*at(ow-9-60,16+8),right=True); g.release(right=True) # forward: right click clears the second one (UP)
g.wheel(-4); g.shot('o2')
g.drag(*(at(ow-3,40)+at(ow-3,230))); g.shot('o3')
g.click(*at(160,-8)); g.drag(*(at(430*.46+27,14)+at(430*.46+90,14))); g.click(*at(250,34)); g.click(*at(250,54)); g.shot('o4')  # mouse: speed, invert, smooth
g.click(*at(270,-8)); g.click(*at(430*.46+2,14)); g.click(*at(320,34)); g.shot('o5')              # sound: volume 0, quality
g.click(*at(380,-8)); g.click(*at(320,34),right=True); g.click(*at(250,14)); g.shot('o6')           # game: chat, run
g.click(10,700,right=True)                              # the right button goes back
g.shot('o7')
g.click(200,490); w,h=400,196; ox=(640-w)//2; oy=27+17+(360-(h+27+17+9))//2                          # Video
g.drag(*(at(200+3+76,60)+at(400-52,60))); g.click(*at(300,80)); g.click(*at(230,106)); g.shot('o8')
g.click(*at(160,-8)); g.click(*at(300,34)); g.click(*at(230,80)); g.shot('o9')
g.key('ESC'); g.shot('o10'); g.quit(); c=g.config()
check('still a window',c['set vid_fullscreen'],'0')
check('forward on T',c.get('bind t'),'+forward'); check('W free',c.get('bind w'),None); check('UP cleared with the right button',c.get('bind UPARROW'),None)
check('Q jumps',c.get('bind q'),'+moveup'); check('6 lays a mine',c.get('bind 6'),'mine')
check('sensitivity dragged',c['set sensitivity'],(5,14)); check('inverted',c['set m_pitch'],'-0.022'); check('smooth',c['set m_filter'],'1')
check('volume 0',c['set s_volume'],'0'); check('quality turned round',c['set s_khz'],'11'); check('chat turned back round',c['set scr_minichat'],'0'); check('walks',c['set cl_run'],'0')
check('field of view',c['set fov'],(100,110)); check('HUD size',c['set gl_hudscale'],'1'); check('vsync',c['set gl_swapinterval'],'0')
check('anisotropic',c['set gl_ext_max_anisotropy'],'16'); check('shadows',c['set gl_shadows'],'1')
before=dict(c)
g=Game(F,1280,720); g.click(200,430); ox=(640-ow)//2; oy=27+17+(360-(oh+27+17+9))//2; g.shot('o11'); g.click(*at(160,-8)); g.shot('o12'); g.quit(); c=g.config()
check('the same after opening again',str({k:(v,c.get(k)) for k,v in before.items() if c.get(k)!=v and not k.startswith('set vid_')}),'{}')
print('BAD:',bad)

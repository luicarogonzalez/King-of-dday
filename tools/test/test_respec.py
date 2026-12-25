"""Tests of the points that can be taken back and of the Medic who heals himself, with headless players and the text menus.
Start a server first, with a new run folder:

    tools/test/server.sh <port> 200 <so> <run> +set sv_iplimit 16 &       python tools/test/test_respec.py <port> [<test> ...]

menu, cost, wait, traps, ammo, stamina, bandage, regen, speed, medic, credit    see each one. Each line says OK or FAIL and what was seen.
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); r=Rcon(port,'pocpoc'); ARENA=(-233,793,17); fails=0
SKILL=dict(mines=0,wire=1,mud=2,hedgehog=3,charge=4,beartrap=5,fakebag=6,smoke=7,stamina=8,aid=9,ammo=10,regen=11,loot=12,damage=13,firerate=14,reload=15,noise=16,handling=17,way=19,allskills=20,allweapon=21)
def check(what,ok,*seen):
    global fails; fails+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear')        # the places of the test have to be free
for c in ('afk_time 0','respec_wait 3','respec_cost 0','mine_delay 30','level_health 2','medic_heal_wait 6'): r('set '+c)
A,M,B=[Player(port,n) for n in ('Ana','Medi','Beto')]; P=[]
for p in (A,M,B): p.connect(); P.append(p); run(P,.3)
if not enter(P,[1,8,1],30): raise SystemExit('no entran')
ID={A:0,M:1,B:2}
for p in P: r('sv givexp %d 210000'%ID[p])
run(P,3.5)
def idle(): run(P,15,lambda: all(not p.q and not p.buf for p in P)); run(P,.25)
def soldier(p):
    for _ in range(5):                      # the answer of a busy server can get lost
        t=r('sv soldier %d'%ID[p])
        if 'points' in t and ' noise ' in t: return t
        run(P,.2)
    return t
def st(p):
    t=soldier(p); m=re.search(r'health (-?\d+)/(\d+) wounds (\d+) stamina (-?\d+)/(\d+) credits (\d+) origin (-?\d+) (-?\d+) (-?\d+) speed (\d+) respec (\d+) heal (-?\d+) mags (\d+)',t); v=[int(x) for x in m.groups()]
    k=t.split('\n')[-1].split(); pts=re.search(r'points (-?\d+)/(-?\d+)/(-?\d+)',t); d={a:int(b) for a,b in zip(k[::2],k[1::2])}
    return dict(hp=v[0],max=v[1],wounds=v[2],stamina=v[3],smax=v[4],speed=v[9],wait=v[10],heal=v[11],mags=v[12],points=tuple(map(int,pts.groups())),credits=v[5],rank=d)
def menu(p,row,n=1,cmd='invuse'):       # n times cmd on a row of "skills"
    p.cmd('skills'); [p.cmd('invnext') for _ in range(SKILL[row])]; [p.cmd(cmd) for _ in range(n)]; p.cmd('putaway'); idle()
def talent(p,row,n=1,cmd='invuse'): p.cmd('talents'); [p.cmd('invnext') for _ in range(row)]; [p.cmd(cmd) for _ in range(n)]; p.cmd('putaway'); idle()
def tele(p,x,y,z,secs=.3): r('sv tele %d %d %d %d'%(ID[p],x,y,z)); run(P,secs)
def hurt(v,a,dmg,mod=58): r('sv hurt %d %d %d %d 1'%(ID[v],ID[a],dmg,mod)); run(P,.25)
def traps(p,kind='landmine'): return sorted(int(x) for x in re.findall(r'^%s \S+ at .* age (\d+)'%kind,r('sv traps %d'%ID[p]),re.M))
def free(p): return run(P,12,lambda: st(p)['wait']==0)
def respawn(p):
    p.take(); r('sv hurt %d %d 9999 58 1'%(ID[p],ID[p])); ok=run(P,25,lambda: any('Your class is' in l for l in p.log)); run(P,3.4); return ok

def t_menu():
    """add, take back with invdrop, with the other way of ENTER, all at once; nothing under 0 or over the maximum"""
    menu(A,'mines',7); s=st(A); check('5 of 7 go in',s['rank']['mines']==5 and s['points'][0]==15,s['points'],[x for x in A.take() if 'maximum' in x])
    menu(A,'mines',2,'invdrop'); s=st(A); check('invdrop takes 2',s['rank']['mines']==3 and s['points'][0]==17,s['points'])
    menu(A,'way'); menu(A,'mines',5); s=st(A); check('the other way: down to 0 and no less',s['rank']['mines']==0 and s['points'][0]==20,s['points'],[x for x in A.take() if 'no points' in x][:1]); menu(A,'way')
    menu(A,'damage',12); menu(A,'noise',3); menu(A,'wire',2); s=st(A); check('weapon',s['rank']['damage']==10 and s['points']==(18,7,10),s['points'])
    menu(A,'allweapon'); s=st(A); check('take back the weapon',s['points']==(18,20,10),s['points']); menu(A,'allskills'); s=st(A); check('take back all skills',s['points']==(20,20,10),s['points'])
    talent(A,0,7); talent(A,1,2); s=st(A); check('talents, 5 ranks at most',s['points'][2]==3,s['points']); talent(A,0,1,'invdrop'); s=st(A); check('one less',s['points'][2]==4,s['points'])
    for row in range(12):                    # the row of "Take back all talents": one more than the talents under the first one
        A.menu=''; A.cmd('talents'); [A.cmd('invnext') for _ in range(row)]; idle()
        if any(x.startswith('Take back all') for x in A.menu.split(' | ')) and re.search(r'\bTake back all talents',A.menu): break
    n=len([x for x in A.menu.split(' | ') if re.search(r'\d/\d',x)]); A.cmd('putaway'); talent(A,n+1); s=st(A); check('take back all talents',s['points'][2]==10,s['points'],n,'talents')
    print('   menu skills: %d letters'%0 if 0 else '')
def t_cost():
    """10 credits for each point of a skill or of the weapon, nothing for the one just put nor for the talents"""
    r('set respec_cost 10'); r('set respec_undo 6'); r('sv givecredits 0 -99999'); A.take()
    menu(A,'mines',2); menu(A,'mines',1,'invdrop'); s=st(A); check('one just put comes back for nothing',s['rank']['mines']==1 and s['credits']==0,s['rank']['mines'],s['credits'])
    run(P,6.5); A.take(); menu(A,'mines',1,'invdrop'); s=st(A); check('later, without credits: no',s['rank']['mines']==1 and s['credits']==0,[x for x in A.take() if 'cost' in x])
    r('sv givecredits 0 25'); menu(A,'mines',1,'invdrop'); s=st(A); check('with 25: yes, 15 left',s['rank']['mines']==0 and s['credits']==15,s['credits'])
    menu(A,'damage',3); run(P,6.5); menu(A,'damage',1); A.take(); menu(A,'allweapon'); s=st(A); check('all of the weapon, 3 old and 1 new, with 15: no',s['rank']['damage']==4 and s['credits']==15,[x for x in A.take() if 'cost' in x])
    run(P,6.5); r('sv givecredits 0 30'); menu(A,'damage',1); A.menu=''; A.cmd('skills'); idle(); t=[x for x in A.menu.split(' | ') if 'weapon back' in x]; A.cmd('putaway'); menu(A,'allweapon'); s=st(A); check('with 45: the 4 old ones are paid, not the new one',s['rank']['damage']==0 and s['credits']==5,s['credits'],t)
    menu(A,'damage',2); run(P,6.5); hurt(A,B,10); r('sv givecredits 0 100'); menu(A,'damage',1,'invdrop'); s=st(A); check('in a fight: no, and it is not charged',s['rank']['damage']==2 and s['credits']==105,s['credits']); free(A)
    talent(A,0,1); run(P,6.5); talent(A,0,1,'invdrop'); s=st(A); check('talents for nothing',s['points'][2]==10 and s['credits']==105,s['points'],s['credits'])
    menu(A,'allweapon'); s=st(A); check('and the rest',s['credits']==85 and s['points'][1]==20,s['credits']); r('set respec_cost 0'); r('set respec_undo 30')
def t_wait():
    """not after firing or losing health; dead, yes"""
    menu(A,'mines',2); hurt(A,B,25); s=st(A); A.take()     # "sv hurt" heals first: twice the same damage changes nothing
    menu(A,'mines',1,'invdrop'); s2=st(A); check('just hurt: no',s2['rank']['mines']==2 and s['wait']>0,s['wait'],[x for x in A.take() if 'Points back' in x])
    check('after the wait, yes',free(A)); menu(A,'mines',1,'invdrop'); check('one less',st(A)['rank']['mines']==1)
    A.ms=50; A.btn=1; run(P,.05); A.btn=0; run(P,.3); s=st(A); check('one short press of the button',s['wait']>0,s['wait'],'rounds',A.stats[3]); menu(A,'mines',1,'invdrop'); check('no',st(A)['rank']['mines']==1); menu(A,'allskills'); check('all at once: neither',st(A)['rank']['mines']==1)
    r('sv hurt 0 0 9999 58 1'); run(P,.5); menu(A,'mines',1,'invdrop'); s=st(A); check('dead: yes',s['rank']['mines']==0 and s['hp']<=0,s['hp']); run(P,25,lambda:A.stats[1]>0); run(P,3.4)
def t_traps():
    """the ones that no longer fit leave, the oldest first, and the wait does not get shorter"""
    menu(A,'mines',5); r('set mine_delay 0'); x,y,z=ARENA
    for i in range(3): tele(A,x,y+60*i,z); A.cmd('mine'); run(P,1.2)
    a=traps(A); r('set mine_delay 30'); free(A); menu(A,'mines',3,'invdrop'); b=traps(A); check('3 mines at rank 5, 2 at rank 2',len(a)==3 and len(b)==2 and max(b)<max(traps(A)+[99]),a,b)
    menu(A,'mines',2,'invdrop'); check('none without the skill',traps(A)==[],traps(A))
    menu(A,'wire',5); tele(A,x,y-60,z,1.2); A.take(); A.cmd('wire'); run(P,.4); t0=time.time(); A.cmd('wire'); run(P,.4); n5=A.take(); free(A); menu(A,'wire',5,'invdrop'); menu(A,'wire',5); A.take(); A.cmd('wire'); run(P,.4); n=A.take(); el=time.time()-t0
    w=[int(re.search(r'in (\d+) sec',' '.join(q)).group(1)) for q in (n5,n)]; check('out and in again: the wait is the one of rank 1 (25 s), not 15 and not over',14<=w[0]<=16 and 23<=w[1]+el<=27,'rank 5: %d, %.0f s later: %d'%(w[0],el,w[1]),'on the ground',len(traps(A,'barbwire'))); menu(A,'allskills'); r('set wire_delay 0'); run(P,26-el)
    for i,k in enumerate(('wire','mud','hedgehog')): menu(A,k,1); tele(A,x,y+80*i,z); A.cmd(k); run(P,.6)
    n=[len(traps(A,k)) for k in ('barbwire','mud','hedgehog')]; free(A); menu(A,'allskills'); check('take back all skills: the others too',n==[1,1,1] and not re.findall('Ana at',r('sv traps')),n,r('sv traps').split('\n')[-1])
def t_ammo():
    """the magazines of Ammo pouch cannot be filled again by taking the points out"""
    base=st(A)['mags']; menu(A,'ammo',5); check('nothing until he comes in',st(A)['mags']==base,base); respawn(A); s=st(A); full=s['mags']; check('5 more when he comes in',full>base,full)
    menu(A,'ammo',5,'invdrop'); a=st(A)['mags']; menu(A,'ammo',5); b=st(A)['mags']; check('5 out, 5 in: the same',a==full-5 and b==full,full,a,b)
    r('set respec_wait 0'); k=0
    while A.stats[5]>2 and k<40: A.cmd('drop ammo'); run(P,.12); k+=1           # what is on the ground stays there
    tele(A,ARENA[0]+300,ARENA[1],ARENA[2]); idle(); lo=st(A)['mags']; menu(A,'ammo',5,'invdrop'); a=st(A)['mags']; menu(A,'ammo',5); b=st(A)['mags']; check('with %d left: out gives them back, in gives the same ones'%lo,a==0 and b==lo,lo,a,b)
    menu(A,'allskills'); r('set respec_wait 3'); respawn(A); check('comes in with the ones of the class',st(A)['mags']==base,st(A)['mags'])
def t_stamina():
    menu(A,'stamina',5); a=st(A); run(P,6,lambda:st(A)['stamina']>=150); b=st(A); menu(A,'stamina',5,'invdrop'); c=st(A); menu(A,'stamina',5); d=st(A); check('goes down to the new maximum and is not filled',a['stamina']<=130 and b['stamina']>=149 and c['stamina']==c['smax']==100 and d['stamina']<125,[(x['stamina'],x['smax']) for x in (a,b,c,d)]); menu(A,'allskills')
def t_bandage():
    """First aid out in the middle of a bandage: it stops, with no health"""
    menu(A,'aid',5); r('set respec_wait 0'); hurt(A,B,30,4); s=st(A)
    if not s['wounds']: hurt(A,B,20,4)
    for add in ('invdrop','invuse'):
        s=st(A); A.take(); A.cmd('bandage'); run(P,.4); menu(A,'aid',1,add); run(P,2.5); t=st(A); check('First aid %s in the middle'%('out' if add=='invdrop' else 'in'),t['hp']<=s['hp'] and t['wounds']==s['wounds'],s['hp'],t['hp'],[x for x in A.take() if 'andag' in x])
    s=st(A); A.cmd('bandage'); run(P,2.2); t=st(A); check('and without touching it, it cures: +25',t['wounds']==0 and t['hp']==min(t['max'],s['hp']+25),s['hp'],t['hp'],[x for x in A.take() if 'andag' in x]); r('set respec_wait 3'); menu(A,'allskills')
def t_regen():
    """Recovery: 0.1 of health a second for each point, up to 10 of them; not over the maximum, and not while he bleeds"""
    r('set regen_health 0.1'); r('set respec_cost 0'); menu(A,'allskills'); free(A); menu(A,'regen',12); s=st(A); check('12 clicks: 10 points, and no more',s['rank']['regen']==10,s['rank']['regen'])
    respawn(A) if st(A)['hp']<=0 else None; m=st(A)['max']
    def lose(n): r('sv hurt %d %d 0 58 1'%(ID[A],ID[B])); run(P,.2); r('sv hurt %d %d %d 0 1'%(ID[A],ID[B],n)); run(P,.3); return st(A)
    def gain(secs): a=st(A); t=time.time(); run(P,secs); z=st(A); return (z['hp']-a['hp'])/(time.time()-t),a,z
    lose(40); g10,a,z=gain(12); check('10 points: 1 a second',.8<=g10<=1.2,'%.2f'%g10,a,z); free(A); menu(A,'regen',5,'invdrop'); s=st(A)['rank']['regen']; lose(40); g5,a,z=gain(12); check('5 points: half',s==5 and .35<=g5<=.62,s,'%.2f'%g5)
    free(A); menu(A,'regen',5,'invdrop'); lose(40); g0,a,z=gain(6); check('0 points: nothing',abs(g0)<.05,'%.2f'%g0); menu(A,'regen',10); lose(3); run(P,6); z=st(A); check('and not over the maximum',z['hp']==z['max']==m,z['hp'],m); menu(A,'allskills')

def t_speed():
    """Runner (Medic) in and out while he plays"""
    def lane(): tele(M,437,1191,16,.5); M.yaw=180; M.fwd=M.run; run(P,1.2); v=st(M)['speed']; M.fwd=0; run(P,.3); return v
    row=[i for i,x in enumerate(re.findall(r'(\w+) \d+',r('sv soldier 1').split('\n')[-1].split(' handling ')[1])) if x=='runner'][0]
    a=lane(); talent(M,row,5); b=lane(); talent(M,row,5,'invdrop'); c=lane(); check('speed without, with 5, without',b>a*1.08 and abs(c-a)<8,a,b,c)
def t_medic():
    """the bandage of the Medic, without a wound"""
    r('set class_medic "100 0"')       # what comes back by itself (test_classes.py) would not let count
    tele(M,437,1191,16,.5); M.yaw=180; M.take(); M.cmd('bandage'); run(P,.4); check('with all his health: nothing',any('not wounded' in x for x in M.take()))
    full=M.stats[11]; r('sv hurt 1 1 80 57 1'); run(P,.4); s=st(M); check('hurt without a wound, ready',s['hp']==s['max']-80 and s['wounds']==0 and s['heal']==0,s['hp'],'icon %d, with full health %d, timer %d'%(M.stats[11],full,M.stats[10]))
    M.cmd('bandage'); run(P,1); M.fwd=M.run; run(P,.5); M.fwd=0; run(P,4); t=st(M); check('he moves: stopped, without spending it',t['hp']==s['hp'] and t['heal']==0,[x for x in M.take() if 'andag' in x])
    M.cmd('bandage'); run(P,1); M.btn=1; run(P,.2); M.btn=0; run(P,4); t=st(M); check('he fires: the same',t['hp']==s['hp'] and t['heal']==0,[x for x in M.take() if 'andag' in x])
    t0=time.time(); M.cmd('bandage'); run(P,6,lambda:st(M)['hp']>s['hp']); t=st(M); check('+50 after the time of a bandage',t['hp']==s['hp']+50 and 3.5<time.time()-t0<5,'%.1f s'%(time.time()-t0),[x for x in M.take() if 'andag' in x],'icon %d timer %d'%(M.stats[11],M.stats[10]))
    M.cmd('bandage'); run(P,.4); check('not twice',any('again in' in x for x in M.take()) and st(M)['heal']>0,'wait',st(M)['heal'],'timer',M.stats[10])
    hurt(M,B,20,4); s=st(M); M.cmd('bandage'); run(P,.3); w=st(M)['heal']; run(P,6,lambda:st(M)['wounds']==0); t=st(M); print('    with a wound (%d) and %d s left: health %d -> %d'%(s['wounds'],w,s['hp'],t['hp']),[x for x in M.take() if 'andag' in x])
    run(P,8,lambda:st(M)['heal']==0); M.cmd('bandage'); run(P,5); t=st(M); check('up to his maximum and no more',t['hp']==t['max'],t['hp'],t['max'],[x for x in M.take() if 'andag' in x])
    A.take(); r('sv hurt 0 0 40 57 1'); run(P,.3); A.cmd('bandage'); run(P,.5); check('another class: no',any('not wounded' in x for x in A.take()))
    M.take(); r('set medic_heal 0'); r('sv hurt 1 1 40 57 1'); run(P,.3); M.cmd('bandage'); run(P,.5); check('medic_heal 0: no',any('not wounded' in x for x in M.take())); r('set medic_heal 50'); run(P,7); M.cmd('bandage'); run(P,5)
def t_credit():
    """who wounded him keeps his part until he has all his health back"""
    kills=lambda p:int(re.search(r'kills (\d+)',soldier(p)).group(1)); run(P,7)
    for dmg,full in ((90,False),(30,True)):
        respawn(M); run(P,8,lambda:st(M)['heal']==0); hurt(M,B,dmg,4); s=st(M); M.cmd('bandage'); run(P,6,lambda:st(M)['hp']>s['hp'] and st(M)['wounds']==0); t=st(M); k=kills(B); r('sv hurt 1 1 9999 57 1'); run(P,.6); k2=kills(B)
        check('cured %d -> %d of %d and he kills himself: the kill is %s'%(s['hp'],t['hp'],t['max'],'of nobody' if full else 'of who wounded him'),k2-k==(0 if full else 1),k,k2)
for t in sys.argv[2:] or [k[2:] for k in list(globals()) if k.startswith('t_')]:
    print(t.upper(),(globals()['t_'+t].__doc__ or '').strip())
    try: globals()['t_'+t]()
    except Exception as e: import traceback; traceback.print_exc(); fails+=1
for p in P: p.cmd('disconnect')
run(P,.4); print('FAILS',fails)

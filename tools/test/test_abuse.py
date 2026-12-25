import sys; sys.dont_write_bytecode=True
from test_tdm import *
import test_tdm as T
port=int(sys.argv[1]); g=Game(port); g.r('level_health 5')
def xp(n): return g.soldier(n)['xp']
def total(n):
    l,x=xp(n); return sum(1000+1000*i for i in range(l))+x
def show(*n): print('   ',{k:(v['team'],v['cls'],v['level'],v['hp'],v['kills'],v['deaths']) for k,v in g.st()['p'].items() if not n or k in n},g.st()['score'],flush=True)
def observer():
    print('OBSERVER: traps of who goes to observe'); a,b=g.match(4,minplayers=2,balance_time=0); own,mate=a; x,y,z=ARENA
    g.buy(own,'mines',3); m=g.lay(own,'mine'); g.run(2.3); print('  mine',m,'traps',len(g.traps())); g.tele(b[0],x-600,y,z); g.tele(b[1],x-650,y,z)
    h=g.soldier(mate)['hp']; g.tele(mate,m[0],m[1],m[2]+25,1.2); print('  before: mate on it loses',h-g.soldier(mate)['hp'],'traps',len(g.traps())); g.tele(mate,x-300,y,z)
    g.ps[own].cmd('observer'); g.run(1); print('  owner observes, traps left',len(g.traps()),[l for l in g.ps[own].log if 'bserver' in l][-2:]); g.ps[mate].take()
    h=g.soldier(mate)['hp']; g.tele(mate,m[0],m[1],m[2]+25,1.2); print('  after: mate on it',h,'->',g.soldier(mate)['hp'],'traps',len(g.traps()),g.ps[mate].take()[-3:]); show()
    # comes back
    p=g.ps[own]; p.cmd('observer'); g.run(2); p.menu=''
    for _ in range(40):
        if 'Choose a Class' in p.menu: pick([p],p,0,0,0); break
        g.run(.2)
    g.run(5); show()
def dodge():
    print('DODGE: observer / disconnect when nearly dead'); a,b=g.match(4,minplayers=2,balance_time=0); k,v=a[0],b[0]
    for how in ('observer','disconnect'):
        v=b[0] if how=='observer' else b[1]
        g.alive(v); t0=total(k); c0=g.st(); g.hurt(v,k,85,3); hp=g.soldier(v)['hp']
        d=g.soldier(v)['deaths']; g.ps[v].cmd(how); g.run(1.2)
        if how=='disconnect': g.ps.pop(v)
        s=g.st(); print('  %s with %d of health: XP of the attacker %d, team score %s -> %s, kills %d -> %d'%(how,hp,total(k)-t0,c0['score'],s['score'],c0['p'][k]['kills'],s['p'][k]['kills']),flush=True)
def farm():
    print('FARM: the same victim again and again'); a,b=g.match(4,minplayers=2,balance_time=0,fraglimit=0); k,v=a[0],b[0]; g.ps[k].take(); t=time.time(); n=0
    for _ in range(8): g.run(12,lambda:g.ps[v].stats[1]>0); g.run(3.2); g.hurt(v,k,5000,3); g.run(.3); n+=1; g.ps[v].btn=1; g.run(.2); g.ps[v].btn=0
    print('  %d kills in %.0f s:'%(n,time.time()-t),[l for l in g.ps[k].take() if 'XP' in l],xp(k))
    g.r('sv givexp %d 210000'%g.id(v)); g.run(3.5); g.alive(v); g.ps[k].take(); g.hurt(v,k,5000,3); g.run(.3); print('  a victim of level 20:',[l for l in g.ps[k].take() if 'XP' in l],xp(k))
def oldwound():
    print('OLD WOUND: cured to full, and later he kills himself'); a,b=g.match(4,minplayers=2,balance_time=0); k,v=a[0],b[0]
    g.r('sv givexp %d 210000'%g.id(v)); p=g.ps[v]; p.cmd('skills'); [p.cmd('invnext') for _ in range(5)]; [p.cmd('invuse') for _ in range(5)]; p.cmd('putaway'); g.run(2); g.kill(v,a[1]); g.alive(v)
    g.hurt(v,k,20,3); s=g.soldier(v); p.take(); p.cmd('bandage'); g.run(2.5); s2=g.soldier(v); print('  ',s['hp'],s['wounds'],'->',s2['hp'],s2['max'],s2['wounds'],[l for l in p.take() if 'band' in l.lower()]); g.run(5); t0=total(k); c0=g.soldier(k)['credits']; g.ps[k].take(); g.hurt(v,v,5000,57); g.run(.6); print('  he blows himself up: XP of the old attacker',total(k)-t0,[l for l in g.ps[k].take()][-3:])
def oldclass():
    print('CLASS: the mine of the class of before'); a,b=g.match(4,minplayers=2,balance_time=0); k,v=a[0],b[0]; x,y,z=ARENA
    g.buy(k,'mines',5); m=g.lay(k,'mine'); g.tele(k,x-300,y,z); p=g.ps[k]; p.cmd('class'); g.run(1); pick([p],p,0,0,6); g.run(1); g.kill(k,v); g.alive(k); show(k); print('   ',g.r('sv soldier %d'%g.id(k)).split('\n')[0]); g.tele(v,m[0],m[1],m[2]+25,1.2); g.run(.5); show(k,v); print('   ',g.r('sv soldier %d'%g.id(k)))
for t in sys.argv[2:]:
    try: globals()[t]()
    except Exception as e:
        import traceback; traceback.print_exc()
    g.empty()

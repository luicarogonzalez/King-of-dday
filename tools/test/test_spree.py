"""The flag of who kills several without dying (src/p_spree.c), with headless players. Start a server first, with a new run folder:

    tools/test/server.sh <port> 80 <so> <run> +set sv_iplimit 16 +set afk_time 0 [+set ffa 0 +set tdm 1] &       python tools/test/test_spree.py <port> ffa|tdm

"sv spree <id> [kills]" says how many he has and the model on his back, and may change the number.
"""
import sys,os; sys.dont_write_bytecode=True; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from player import *
port=int(sys.argv[1]); r=Rcon(port,'pocpoc'); bad=0; tdm=sys.argv[2]=='tdm'
def check(what,ok,*seen):
    global bad; bad+=not ok; print('  %s %s'%('OK  ' if ok else 'FAIL',what),*seen,flush=True)
for _ in range(60):
    if r('status'): break
    time.sleep(.5)
r('sv cover clear'); r('mine_delay 0'); names=['Ana','Beto','Ciro','Dora'][:4 if tdm else 3]; P=[]
for n in names: P.append(Player(port,n).connect()); run(P,.3)
if not enter(P,[1]*len(P)): raise SystemExit('they do not come in')
I={w[1].strip():int(w[0]) for w in (l.split(None,1) for l in r('sv listplayers').split('\n')) if len(w)==2 and w[0].isdigit()}; go=lambda t,u=None: run(P,t,u)
def spree(n,k=''): m=re.search(r'spree (\d+) flag (\d+) models (\d+) (\d+)',r('sv spree %d %s'%(I[n],k))); return tuple(map(int,m.groups()))
alive=lambda n: int(re.search(r'health (-?\d+)',r('sv soldier %d'%I[n]))[1])>0
def kill(v,a):          # when he is out of the protection of who comes in
    go(9,lambda: 'hurt 1 times' in r('sv hurt %d %d 9999 3 1'%(I[v],I[a])) and not alive(v)); go(.25)
def back(*ns):            # until they are playing again: in the wait they have health but are not there
    for n in ns: go(14,lambda: (spree(n,1),go(.15),spree(n))[2][0]==1); spree(n,0)
said=lambda p: [l for l in p.take() if 'flag' in l]
if tdm: go(25,lambda: r('sv tdm').startswith('match ')); go(3.5); print('  ',r('sv tdm').split('\n')[0])
else: go(3.5)
if tdm:
    team={n:int(re.search(r'%s team (\d)'%n,r('sv tdm'))[1]) for n in names}; a=names[0]; foe=[n for n in names if team[n]!=team[a]]; mate=[n for n in names if team[n]==team[a] and n!=a][0]
    spree(a,5); kill(foe[0],a); s=spree(a); check('the sixth: the flag of his country',s[0]==6 and s[1]==s[2+team[a]]!=0 and s[2]!=s[3],s,'team',team[a]); spree(foe[1],9); go(.3); t=spree(foe[1]); check('and an enemy has another one',t[1]==t[2+team[foe[1]]]!=s[1],t); kill(foe[1],a); check('the enemy dies: without it',spree(foe[1])[:2]==(0,0),spree(foe[1]))
else:
    a,b,c=names; A,B,C=P; spree(a,3); kill(b,a); kill(c,a); s=spree(a); [p.take() for p in P]; check('five kills: nothing yet',s[:2]==(5,0),s); kill(b,a); s=spree(a); check('more than five: the flag, and all of them are told',s[0]==6 and s[1] in s[2:] and s[1] and all(said(p) for p in (B,C)),s,A.log); check('he is told too',any('You carry' in l for l in A.take()))
    kill(c,a); check('the next one: no more messages',spree(a)[0]==7 and spree(a)[1] and not said(B),spree(a)); back(b,c); [p.take() for p in P]; kill(a,b); s=spree(a); check('he dies: it is gone, and they say who did it',s[:2]==(0,0) and any('Beto brought down the flag of Ana: 7 kills' in l for l in C.log),s,said(C)); check('and it counts for who killed him',spree(b)[0]==1,spree(b),said(B))
    go(14,lambda: any('Your class' in l for l in A.log)); go(.5); check('back in, without it',spree(a)[:2]==(0,0),spree(a)); go(3.2); spree(a,8); go(.3); check('again',spree(a)[1]>0); r('sv hurt %d %d 9999 58 1'%(I[a],I[a])); go(.4); check('he kills himself: gone',spree(a)[:2]==(0,0) and any('Ana lost the flag after 8 kills' in l for l in C.take()),spree(a))
    back(b,c); spree(c,6); go(.3); f=spree(c)[1]; C.cmd('observer'); go(1); check('he goes to watch: gone',f and spree(c)[:2]==(0,0),spree(c)); r('spree_kills 0'); spree(b,20); go(.3); check('spree_kills 0: no flags',spree(b)[1]==0); r('spree_kills 2'); go(.3); check('spree_kills 2: at once',spree(b)[1]>0)
for p in P: p.cmd('disconnect')
run(P,.4); print('FAILS',bad); sys.exit(bad>0)

# a new player who presses fire in front of the menu of the classes, without choosing any
import sys; sys.dont_write_bytecode=True
from player import *
P=int(sys.argv.pop(1)); r=Rcon(P,'pocpoc')
b=Player(P,'Otro'); b.connect(); print('other player in:',enter([b],[1]))
a=Player(P,'Nuevo'); a.connect()
ok=run([a,b],15,lambda:'Choose a Class' in a.menu); print('menu of the classes seen:',ok); run([a,b],1)
if len(sys.argv)>1: a.cmd(sys.argv[1]); run([a,b],1)
a.btn=1; run([a,b],.3); a.btn=0; run([a,b],2)
f=b.frame; run([b],2); print('frames of the other player in 2 s:',b.frame-f, '| status:',r('status')[:30].replace('\n',' ') or 'NO ANSWER')

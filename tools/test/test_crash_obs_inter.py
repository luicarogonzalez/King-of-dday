# plays, goes to observer, the map ends, types "class" while the scores are on the screen
import sys; sys.dont_write_bytecode=True
from player import *
P=int(sys.argv.pop(1)); r=Rcon(P,'pocpoc')
a=Player(P,'Uno'); a.connect(); print('in:',enter([a],[1])); run([a],1)
a.cmd('observer'); run([a],1); r('set timelimit 0.01'); run([a],2); print(a.take()[-4:])
a.cmd('class'); run([a],2)
print('status:',r('status')[:30].replace('\n',' ') or 'NO ANSWER')

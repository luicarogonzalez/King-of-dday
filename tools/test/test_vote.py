"""The menu to vote a map and how many bots: python test_vote.py <port> <gamex86_64.so> <run folder>. Starts its own server (free for all, two minutes)."""
import os, re, subprocess, sys, time
from player import *
PORT, SO, RUN = int(sys.argv[1]), sys.argv[2], os.path.abspath(sys.argv[3]); ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))); bad = 0


def check(what, ok, more=''):
    global bad
    bad += not ok; print('%s %s %s' % ('ok  ' if ok else 'FAIL', what, '' if ok else more), flush=True)


os.makedirs(RUN + '/dday', exist_ok=True); open(RUN + '/dday/v.cfg', 'w', newline='\n').write('set sv_iplimit 16\nset afk_time 0\nset cover 0\nset sv_allow_map 1\nset constant_play 1\nset vote_enable 1\nset bots 0\nset alliedlevel 0\nset axislevel 0\nset sv_maplist "ffa_juno,ffa_jungle,ffa_reactor,dday2"\n')
subprocess.Popen([r'C:\Program Files\Git\bin\bash.exe', os.path.join(ROOT, 'tools', 'test', 'server.sh').replace('\\', '/'), str(PORT), '150', SO.replace('\\', '/'), RUN.replace('\\', '/'), '+exec', 'v.cfg'], env=dict(os.environ, MAP='ffa_juno', MAPS='ffa_jungle ffa_reactor')); time.sleep(4); r = Rcon(PORT, 'pocpoc')
a = Player(PORT, 'Ana', panel=True).connect(); b = Player(PORT, 'Beto', panel=True).connect(); P = [a, b]
run(P, 12, lambda: a.panel and b.panel); a.click(1); b.click(2); run(P, 3); a.cmd('vote'); run(P, 1.5); t = a.panel.texts() if a.panel else []
check('vote opens its tab', a.panel and a.panel.tab() == 'Vote', a.panel and a.panel.tab()); check('with the maps of the list, in order', [x for x in t if x in ('ffa_juno', 'ffa_jungle', 'ffa_reactor', 'dday2')] == ['ffa_juno', 'ffa_jungle', 'ffa_reactor', 'dday2'], t); raw = a.raw
check('and what they are', '"now"' in raw and '"jungle"' in raw and '"reactor"' in raw, raw[:600]); check('buttons for the bots, none now', [x for x in t if x in ('None', '2', '4', '6', '8', '10')] == ['None', '2', '4', '6', '8', '10'], t); check('nothing goes out of the panel', not a.panel.outside(), a.panel.outside())
a.cmd('vote'); run(P, 1); check('again, it closes', not a.panel); a.cmd('vote'); run(P, 1); a.click(3); run(P, 1.5); b.cmd('vote'); run(P, 1.5); t = b.panel.texts() if b.panel else []
check('the other one sees who asks and Yes / No', any('Ana' in x for x in t) and 'Yes' in t and 'No' in t, t); b.click(41); t0 = time.time()
run(P, 25, lambda: 'ffa_reactor' in (r('status') or '')[:400]); s = r('status') or ''; check('Yes: it goes to the map', re.search(r'map\s*:\s*ffa_reactor', s), s[:200]); check('still free for all', '"1"' in (r('ffa') or ''), r('ffa'))


def many():          # bots in the game: who is there and is not one of us
    return len([n for n in re.findall(r'(?m)^\s*\d+   (.+?)\s*$', r('sv listplayers') or '') if n not in ('Ana', 'Beto')])


for q in (a, b): q.cmd('disconnect')
run(P, .5); time.sleep(1); a = Player(PORT, 'Ana', panel=True).connect(); P = [a]; run(P, 14, lambda: a.panel); a.click(1); run(P, 6)       # one of these does not follow a change of map
print('     told:', [x for x in a.take() if 'bots' in x]); a.cmd('vote bots 6'); t0 = time.time(); run(P, 15, lambda: many() >= 6)
check('alone, vote bots 6 brings them at once', many() == 6, '%d in %.0f s, %s' % (many(), time.time() - t0, r('sv listplayers'))); print('     in %.0f s' % (time.time() - t0)); run(P, 5); check('and no more', many() == 6, many()); a.cmd('vote'); run(P, 1.5); a.take(); a.click(44); t0 = time.time(); run(P, 6, lambda: many() == 0)
check('the button None takes them out', many() == 0, many()); print('     in %.1f s' % (time.time() - t0)); print('     said:', a.take()[:8]); a.cmd('vote bots 2'); run(P, 8, lambda: many() == 2); check('vote bots 2', many() == 2, many()); a.cmd('disconnect'); run(P, .5); t0 = time.time()
while time.time() - t0 < 45 and many(): time.sleep(1)
check('without people, back to the ones of the server (none)', many() == 0 and '"0"' in (r('bots') or ''), r('bots'))
subprocess.run(['docker', 'stop', '-t', '2', 'dd-test-%d' % PORT], capture_output=True); print('FAILS', bad)

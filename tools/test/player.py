"""Headless player for scratch servers (Quake 2 protocol 34), to test the mod as a real client. No window.

    from player import *
    r = Rcon(port, 'pocpoc'); a = Player(port, 'Ana').connect(); b = Player(port, 'Beto').connect()
    enter([a, b], [1, 5])            # class numbers of the menu: 1 Infantry ... 9 Flamethrower
    r('sv givexp 0 210000')          # ids of "sv listplayers"; level 20
    a.cmd('mine'); run([a, b], 2)    # run() moves the time for everybody: call it all the time
    a.stats[1] health, [2] credits, [3] rounds, [5] magazines, [12] level; a.org; a.take() = messages; a.menu
Connect one after the other: the server limits the connections of one address.

As our own client, that gets the panels of docs/PANELES.md and not the menus of text:
    c = Player(port, 'Caro', panel=True); c.panel (parsed, None without one); c.click(3) an element, c.click(3, 2) its +, c.hover(3) the pointer on it
    c.raw the text as it came; c.panels [(time, bytes)] of all that came
"""
import socket,struct,re,time,math,zlib
class Player:
    def __init__(s,port,name,pw='',panel=False):       # pw: the password of his soldier (soldier_pw)
        s.name=name; s.pw=pw; s.extra='\\dday_client\\6' if panel else ''; s.raw=''; s.panel=None; s.panels=[]; s.k=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.k.setblocking(False); s.A=('127.0.0.1',port)
        s.k.bind(('127.0.0.1',0)); s.qp=4000+(zlib.crc32(name.encode('latin-1'))+s.k.getsockname()[1])%28000; s.seq=1; s.inseq=s.inrel=s.rel=s.last=s.ackd=s.ackrel=0; s.buf=b''; s.q=[b'\x04new\0']
        s.frame=-1; s.begun=False; s.stats=[0]*32; s.org=[0,0,0]; s.delta=[0,0,0]; s.fwd=0; s.up=0; s.btn=0; s.yaw=0; s.pitch=0; s.menu=''; s.log=[]; s.hist=[]; s.cs={}  # cs: texts of the server that changed, by number (statusbar 5)
        s.ms=50; s.run=200  # milliseconds of each packet; forward speed of a real client that runs (fwd=p.run)
    def connect(s):
        t=time.time(); ch=None
        while time.time()-t<20:
            s.k.sendto(b'\xff\xff\xff\xffgetchallenge\n' if not ch else ('\xff\xff\xff\xffconnect 34 %d %s "\\name\\%s\\skin\\usa/usa\\rate\\25000\\msg\\0\\hand\\0\\fov\\90%s"\n'%(s.qp,ch,s.name,(s.pw and '\\soldier_pw\\'+s.pw)+s.extra)).encode('latin-1'),s.A); time.sleep(.25)
            try: d=s.k.recv(65536)
            except OSError: continue
            if d[4:].startswith(b'challenge'): ch=d.split()[1].decode()
            elif b'client_connect' in d: return s
        raise SystemExit(s.name+': no conecta')
    def cmd(s,c): s.q.append(b'\x04'+c.encode('latin-1')+b'\0')
    def ps(s,m,i):
        f,=struct.unpack_from('<H',m,i); i+=2
        def rd(fmt):
            nonlocal i
            v=struct.unpack_from('<'+fmt,m,i); i+=struct.calcsize('<'+fmt); return v
        if f&1: rd('B')
        if f&2: s.org=[x/8 for x in rd('3h')]
        if f&4: rd('3h')
        if f&8: rd('B')
        if f&16: rd('B')
        if f&32: rd('h')
        if f&64: s.delta=list(rd('3h'))
        if f&128: rd('3b')
        if f&256: rd('3h')
        if f&512: rd('3b')
        if f&4096: rd('B')
        if f&8192: rd('B6b')
        if f&1024: rd('4B')
        if f&2048: rd('B')
        if f&16384: rd('B')
        bits,=rd('I')
        for n in range(32):
            if bits>>n&1: s.stats[n],=rd('h')
    def pump(s):
        while True:
            try: d=s.k.recv(65536)
            except OSError: break
            if d[:4]==b'\xff\xff\xff\xff' or len(d)<8: continue
            a,b=struct.unpack_from('<II',d); m=d[8:]
            if (a&0x7fffffff)<=s.inseq: continue
            s.inseq=a&0x7fffffff; s.ackd=b&0x7fffffff; s.ackrel=b>>31
            if a>>31: s.inrel^=1
            if s.buf and s.ackrel==s.rel and s.ackd>=s.last: s.buf=b''
            if not a>>31 and m[:1]==b'\x14':
                s.frame,_,_,n=struct.unpack_from('<iiBB',m,1)
                if m[11+n:12+n]==b'\x11': s.ps(m,12+n); s.hist.append((s.frame,s.stats[1],s.stats[3],s.stats[5]))
                if s.panel and not s.stats[13]&1: s.panel=None
            for x in re.findall(rb'\x0b([\x20-\x7f\n]{3,}?)\x00',m):
                for l in x.decode('ascii').split('\n'):
                    if l.startswith('cmd '): s.cmd(l[4:].replace('$version','R1Q2 b8012 test').replace('$actoken','0'))
                    elif l.startswith('cl_forwardspeed'): s.run=2*int(l.split(';')[0].split()[1])
                    elif l.startswith('precache'): s.cmd('begin '+(l.split()+['1'])[1]); s.begun=True
            for x in re.findall(rb'(?:\x0a[\x00-\x03]|\x0f)([\x20-\x7e\n\xa0-\xfe]{3,}?)\x00',m):
                t=' '.join(bytes(c&127 for c in x).decode('ascii','replace').split()); s.log.append(t)
            for i,x in re.findall(rb'\x0d([\x00-\xff]{2})([\x09-\x7e\xa0-\xfe]*?)\x00',m): s.cs[i[0]+256*i[1]]=bytes(c&127 for c in x).decode('ascii','replace').strip()
            for x in re.findall(rb'\x04((?:x[lrv]|y[tbv]) [\x09-\x7e\x80-\xff]*?)\x00',m):
                s.menu_bytes=len(x)+1
                s.menu=' | '.join(z.strip('\r ') for z in re.findall(r'string2? "([^"]*)"',bytes(c&127 for c in x).decode('ascii')) if z.strip('\r '))
            if a>>31 and s.panel and re.search(rb'(?:^|\x00)\x04\x00',m[:m.find(b'\x14') if b'\x14' in m else None]): s.panel=None     # an empty layout: closed
            for x in re.findall(rb'\x04(dpanel [\x20-\x7e]*)\x00',m): s.raw=x.decode('ascii'); s.panel=Panel(s.raw); s.panels.append((time.time(),len(x)+1))
    def hover(s,n,id=None): s.cmd('phover %d %d'%(s.panel.id if id is None else id,n))
    def click(s,n,part=0,id=None): s.cmd('pclick %d %d %d'%(s.panel.id if id is None else id,n,part))
    def send(s):
        sr=False
        if s.buf and s.ackd>=s.last and s.ackrel!=s.rel: sr=True
        if not s.buf and s.q: s.buf=s.q.pop(0); s.rel^=1; sr=True
        p=struct.pack('<IIH',s.seq|(sr<<31),s.inseq|(s.inrel<<31),s.qp)
        if sr: p+=s.buf; s.last=s.seq
        s.seq+=1
        if s.begun:
            an=[int(s.pitch*65536/360)-s.delta[0],int(s.yaw*65536/360)-s.delta[1]]
            c=bytes([1|2|8|32|64])+struct.pack('<2H',an[0]&65535,an[1]&65535)+struct.pack('<2h',s.fwd,s.up)+bytes([s.btn,s.ms,0])
            p+=b'\x02\x00'+struct.pack('<i',s.frame)+c*3
        s.k.sendto(p,s.A)
    def take(s):
        l,s.log=s.log,[]; return l
class Panel:
    """a panel of docs/PANELES.md. Anything that is not exactly as it says there is an error"""
    FIELDS=dict(T='n flags "text"',B='n x y w h flags "text"',R='n x y w h flags "text" "right"',P='n x y w points max flags "text" "value"',C='n x y w h flags "text" "line" "model"',I='n x y columns size step flags "models" "cells"',
        t='x y color side "text"',w='x y w color "text"',b='x y w h value max color',i='x y w h "image"',m='x y w h flags "model"',l='x y w',g='x y w h',s='x y w h "skin" "hands"',v='x y w "text"',k='x y step color "text"',q='n "text"',H='x y w h part "body"')
    def __init__(s,raw):
        tok=re.findall(r'"[^"]*"|[^\s"]+',raw)
        if ' '.join(tok)!=raw: raise ValueError('not clean: '+raw)
        if tok[0]!='dpanel': raise ValueError('it does not begin with dpanel')
        s.id,s.w,s.h,s.sel=map(int,tok[1:5]); s.title,s.right=(x.strip('"') for x in tok[5:7]); s.pieces=[]; s.items={}; s.tabs={}; s.help={}; i=7
        if not tok[5].startswith('"') or not tok[6].startswith('"'): raise ValueError('title')
        while i<len(tok):
            k=tok[i]; f=s.FIELDS[k].split(); v=tok[i+1:i+1+len(f)]; e={'k':k}; i+=1+len(f)
            if len(v)!=len(f): raise ValueError('cut: '+k)
            for name,x in zip(f,v):
                if name[0]=='"':
                    if x[0]!='"': raise ValueError('%s without quotes: %s'%(k,x))
                    e[name.strip('"')]=x[1:-1]
                elif name in ('color','side'):
                    if x not in ('wndgryoba' if name=='color' else 'lcr') or len(x)!=1: raise ValueError('%s %s'%(name,x))
                    e[name]=x
                else: e[name]=int(x)
            if k=='I':                  # an element for each square that has something: 'cell' is model name, color, mark
                if e['models']: grid=[m.split('/')[-1] for m in e['models'].split('|')]
                c=e['cells']
                if len(c)%3 or e['size']>e['step']: raise ValueError('squares: '+c)
                for j in range(len(c)//3):
                    m,q,z=c[3*j:3*j+3]; d=dict(k='I',n=e['n']+j,x=e['x']+j%e['columns']*e['step'],y=e['y']+j//e['columns']*e['step'],w=e['size'],h=e['size'],flags=e['flags'],empty=m=='.',cell=None if m=='.' else (grid[int(m)],q,z)); s.pieces.append(d)
                    if not d['empty']:
                        if d['n'] in s.items: raise ValueError('element %d twice'%d['n'])
                        s.items[d['n']]=d
                continue
            s.pieces.append(e)
            if k=='q': s.help[e['n']]=e['text']
            elif 'n' in e:
                if e['n'] in s.items or not 0<=e['n']<200: raise ValueError('element %d twice or out of range'%e['n'])
                s.items[e['n']]=e
                if k=='T': s.tabs[e['text'].split()[0]]=e
        if set(s.help)-set(s.items): raise ValueError('help of nothing')
    def tab(s): return ([n for n,e in s.tabs.items() if e['flags']&1] or [''])[0]
    def texts(s): return [e['text'] for e in s.pieces if 'text' in e and e['k']!='T']
    def outside(s):          # what does not fit in the canvas, a letter being 4.5 wide (8 at most for the client)
        bad=[]
        for e in s.pieces:
            if 'x' not in e: continue
            n=len(e.get('text','')) if e['k']=='t' else 0; x0=e['x']-{'l':0,'c':n*4.5/2,'r':n*4.5}[e.get('side','l')]; x1=x0+n*4.5+e.get('w',0); y1=e['y']+e.get('h',14 if e['k']=='P' else 10*e['text'].count('\\n')+8 if e['k']=='v' else e['step']*e['text'].count('\\n')+8 if e['k']=='k' else 8)
            if x0<0 or e['y']<0 or x1>s.w+.5 or y1>s.h: bad.append((e['k'],x0,e['y'],x1,y1,e.get('text','')))
        return bad
def run(ps,secs,until=None):
    t=time.time()
    while time.time()-t<secs:
        for p in ps: p.pump(); p.send()
        if until and until(): return True
        time.sleep(.045)
    return False
def pick(ps,p,row0,rows,want):          # moves the cursor of an open menu down and selects
    for _ in range(want): p.cmd('invnext')
    p.cmd('invuse')
def aim(p,to):
    d=[to[i]-p.org[i] for i in range(3)]; p.yaw=math.degrees(math.atan2(d[1],d[0])); p.pitch=-math.degrees(math.atan2(d[2],math.hypot(d[0],d[1]))); return math.sqrt(sum(x*x for x in d))


class Rcon:
    def __init__(s,port,pw): s.k=socket.socket(socket.AF_INET,socket.SOCK_DGRAM); s.k.settimeout(.6); s.A=('127.0.0.1',port); s.pw=pw
    def __call__(s,c):
        s.k.setblocking(False)      # an answer that came late is not the one of this command
        try:
            while True: s.k.recv(65536)
        except OSError: s.k.settimeout(.6)
        s.k.sendto(b'\xff\xff\xff\xffrcon '+s.pw.encode()+b' '+c.encode('latin-1'),s.A)
        try: return s.k.recv(65536)[4:].decode('latin-1').replace('print\n','',1).strip()
        except OSError: return ''
def enter(ps,classes,secs=16):
    """picks the class of each player in the menu and waits until all of them are playing"""
    run(ps,secs,lambda: all('Choose a Class' in p.menu for p in ps))
    for p,c in zip(ps,classes): pick(ps,p,0,0,c-1)
    ok=run(ps,secs,lambda: all(any('Your class' in x for x in p.log) and p.stats[1]>0 for p in ps)); run(ps,1); return ok

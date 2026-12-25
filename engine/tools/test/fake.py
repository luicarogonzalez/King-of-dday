"""Pretend servers for the Play page: answers "status" and refuses who connects"""
import socket, threading, time
def serve(port, info=None, players=(), delay=0.0, refuse='Server is full.'):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.bind(('127.0.0.1', port)); log = []
    def go():
        while True:
            try: d, a = s.recvfrom(4096)
            except OSError: continue
            log.append(d)
            if not d.startswith(b'\xff\xff\xff\xff'): continue
            c = d[4:].split()[0]; time.sleep(delay)
            if c == b'status' and info: s.sendto(b'\xff\xff\xff\xffprint\n' + info.encode('latin-1') + b'\n' + b''.join(b'%i %i "%s"\n' % p for p in players), a)
            elif c == b'getchallenge': s.sendto(b'\xff\xff\xff\xffchallenge 1234 p=34,35', a)
            elif c == b'connect': s.sendto(b'\xff\xff\xff\xffprint\n' + refuse.encode() + b'\n', a)
    threading.Thread(target=go, daemon=True).start(); return log
def info(name, map, maxc, **k):
    return '\\hostname\\%s\\mapname\\%s\\maxclients\\%i\\gamedir\\dday' % (name, map, maxc) + ''.join('\\%s\\%s' % x for x in k.items())

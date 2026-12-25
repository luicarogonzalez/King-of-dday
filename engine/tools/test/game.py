"""Runs the client on a Windows desktop of its own and drives it with posted messages: it never takes the
screen, the mouse, the keyboard or the sound of whoever is at the PC.

The folder is the one of tools/client/make_client.py of the mod with an autoexec.cfg that has "bind F5 screenshot" and "set logfile 2":
the environment variable DDAY_CLIENT, or D:\\2022\\dday-test\\menu. The pictures go to the folder of the variable SHOTS.
Full screen only at the size of the desktop (set_size=False with no config): any other changes the real monitor.

    g = Game(FOLDER, 1280, 720); g.click(100, 200); g.key('ESC'); g.type('pepe'); g.shot('main'); g.quit()
"""
import ctypes, ctypes.wintypes as w, glob, os, shutil, sys, time, threading
from ctypes import byref

u, k = ctypes.WinDLL('user32', use_last_error=True), ctypes.WinDLL('kernel32', use_last_error=True)
u.CreateDesktopW.restype = w.HANDLE; u.CreateDesktopW.argtypes = [w.LPCWSTR, w.LPCWSTR, ctypes.c_void_p, w.DWORD, w.DWORD, ctypes.c_void_p]
u.SetThreadDesktop.argtypes = [w.HANDLE]; u.CloseDesktop.argtypes = [w.HANDLE]
ENUM = ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
u.EnumDesktopWindows.argtypes = [w.HANDLE, ENUM, w.LPARAM]
u.PostMessageW.argtypes = [w.HWND, w.UINT, w.WPARAM, w.LPARAM]
u.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]; u.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, ctypes.c_int]
u.GetWindowThreadProcessId.argtypes = [w.HWND, ctypes.POINTER(w.DWORD)]
u.EnumChildWindows.argtypes = [w.HWND, ENUM, w.LPARAM]; u.GetClientRect.argtypes = [w.HWND, ctypes.POINTER(w.RECT)]


FOLDER = os.environ.get('DDAY_CLIENT', r'D:\2022\dday-test\menu')


class STARTUPINFO(ctypes.Structure):
    _fields_ = [('cb', w.DWORD), ('r', w.LPWSTR), ('desktop', w.LPWSTR), ('title', w.LPWSTR)] + [(n, w.DWORD) for n in 'x y xs ys xc yc fa fl'.split()] + \
               [('show', w.WORD), ('cb2', w.WORD), ('r2', ctypes.c_void_p), ('i', w.HANDLE), ('o', w.HANDLE), ('e', w.HANDLE)]


class PROCINFO(ctypes.Structure):
    _fields_ = [('proc', w.HANDLE), ('thread', w.HANDLE), ('pid', w.DWORD), ('tid', w.DWORD)]


KEYS = {'ESC': (27, 1, 0), 'ENTER': (13, 28, 0), 'TAB': (9, 15, 0), 'BACK': (8, 14, 0), 'SPACE': (32, 57, 0), 'UP': (38, 72, 1), 'DOWN': (40, 80, 1),
        'LEFT': (37, 75, 1), 'RIGHT': (39, 77, 1), 'HOME': (36, 71, 1), 'END': (35, 79, 1), 'PGUP': (33, 73, 1), 'PGDN': (34, 81, 1), 'INS': (45, 82, 1),
        'DEL': (46, 83, 1), 'SHIFT': (16, 42, 0), 'CTRL': (17, 29, 0), '`': (192, 41, 0)}
KEYS.update({'F%i' % i: (111 + i, 58 + i, 0) for i in range(1, 11)}); KEYS.update({'F11': (122, 87, 0), 'F12': (123, 88, 0)})
for row, first in (('1234567890-=', 2), ('qwertyuiop[]', 16), ("asdfghjkl;'", 30), ('\\zxcvbnm,./', 43)):
    for n, c in enumerate(row):
        KEYS[c] = (ord(c.upper()), first + n, 0)
SHIFTED = {'_': '-', ':': ';', '!': '1', '?': '/', '"': "'"}


class Game:
    def __init__(self, folder, width=1280, height=720, args='', mode=None, desktop='ddmenu', exe='r1q2.exe', wait=4.0, set_size=True):
        self.folder, self.size = folder, (width, height)
        self.desk = u.CreateDesktopW(desktop, None, None, 0, 0x10000000, None)
        if not self.desk:
            raise SystemExit('no desktop: %i' % ctypes.get_last_error())
        modes = {(640, 480): 3, (800, 600): 4, (1024, 768): 6, (1280, 720): 16, (1366, 768): 17, (1600, 900): 18, (1920, 1080): 19, (2560, 1440): 21}
        size = '+set vid_fullscreen 0 +set gl_mode %i ' % modes[width, height] if set_size else ''
        si = STARTUPINFO(); si.cb = ctypes.sizeof(si); si.desktop = 'winsta0\\' + desktop; self.pi = PROCINFO()
        cmd = ctypes.create_unicode_buffer('"%s" %s+set s_initsound 0 %s' % (os.path.join(folder, exe), size, args))
        if not k.CreateProcessW(None, cmd, None, None, False, 0, None, folder, byref(si), byref(self.pi)):
            raise SystemExit('no process: %i' % ctypes.get_last_error())
        import atexit; atexit.register(lambda: self.alive() and self.kill())
        self.pid = self.pi.pid; self.hwnd = None; end = time.time() + 25
        while not self.hwnd and time.time() < end:
            time.sleep(0.3); self.find()
        if not self.hwnd:
            print('windows:', self.windows()); self.kill(); raise SystemExit('the game has no window')
        time.sleep(wait); self.find()
        print('pid', self.pid, 'client area', self.client())

    def each(self):
        out = []
        def cb(h, _):
            pid = w.DWORD(); u.GetWindowThreadProcessId(h, byref(pid))
            if pid.value == self.pid:
                t, c = ctypes.create_unicode_buffer(300), ctypes.create_unicode_buffer(100); u.GetWindowTextW(h, t, 300); u.GetClassNameW(h, c, 100)
                out.append((h, c.value, t.value))
            return True
        fn = ENUM(cb)
        def go():       # another thread: this one keeps its desktop
            u.SetThreadDesktop(self.desk); u.EnumDesktopWindows(self.desk, fn, 0)
        t = threading.Thread(target=go); t.start(); t.join()
        return out

    def windows(self):
        return [(c, t) for _, c, t in self.each() if c not in ('MSCTFIME UI', 'IME')]

    def find(self):
        for h, c, t in self.each():
            if c == 'DDayClient':
                self.hwnd = h; self.title = t

    def client(self):
        r = w.RECT(); u.GetClientRect(self.hwnd, byref(r)); return r.right, r.bottom

    def alive(self):
        code = w.DWORD(); k.GetExitCodeProcess(w.HANDLE(self.pi.proc), byref(code)); return code.value == 259

    def post(self, msg, wp, lp):
        if not u.PostMessageW(self.hwnd, msg, wp, lp):
            self.find(); u.PostMessageW(self.hwnd, msg, wp, lp)

    def down(self, key):
        vk, sc, ext = KEYS[key]; self.post(0x100, vk, 1 | sc << 16 | ext << 24)

    def up(self, key):
        vk, sc, ext = KEYS[key]; self.post(0x101, vk, 1 | sc << 16 | ext << 24 | 0xC0000000)

    def key(self, *names, wait=0.12):
        for n in names:
            self.down(n); time.sleep(0.03); self.up(n); time.sleep(wait)

    def type(self, text):
        for c in text:
            shift = c.isupper() or c in SHIFTED
            if shift:
                self.down('SHIFT')
            self.key(SHIFTED.get(c, c.lower()) if c != ' ' else 'SPACE', wait=0.03)
            if shift:
                self.up('SHIFT')
            time.sleep(0.02)

    def move(self, x, y, buttons=0):
        self.pos = int(x), int(y); self.post(0x200, buttons, self.pos[0] & 0xffff | (self.pos[1] & 0xffff) << 16); time.sleep(0.05)

    def press(self, x, y, right=False):
        self.move(x, y); self.post(0x204 if right else 0x201, 2 if right else 1, self.pos[0] | self.pos[1] << 16); time.sleep(0.06)

    def release(self, x=None, y=None, right=False):
        if x is not None:
            self.move(x, y, 2 if right else 1)
        self.post(0x205 if right else 0x202, 0, self.pos[0] | self.pos[1] << 16); time.sleep(0.15)

    def click(self, x, y, right=False):
        self.press(x, y, right); self.release(right=right)

    def drag(self, x0, y0, x1, y1, steps=8):
        self.press(x0, y0)
        for i in range(1, steps + 1):
            self.move(x0 + (x1 - x0) * i / steps, y0 + (y1 - y0) * i / steps, 1)
        self.release()

    def wheel(self, notches):
        for _ in range(abs(notches)):
            self.post(0x20A, ((120 if notches > 0 else -120) & 0xffff) << 16, 0); time.sleep(0.05)

    def shot(self, name=None, wait=0.4):
        """F5 must be bound to screenshot"""
        time.sleep(wait); pat = os.path.join(self.folder, 'dday', 'scrnshot', '*'); old = set(glob.glob(pat)); self.key('F5'); end = time.time() + 6
        while time.time() < end:
            new = set(glob.glob(pat)) - old
            if new:
                f = new.pop(); size = -1
                while size != os.path.getsize(f) or not size:
                    size = os.path.getsize(f); time.sleep(0.7)
                if name:
                    out = os.path.join(os.environ.get('SHOTS', '.'), name + '.png')
                    from PIL import Image
                    Image.open(f).convert('RGB').save(out); os.remove(f); return out
                return f
            time.sleep(0.1)
        print('no screenshot', name, self.windows()); return None

    def config(self):
        out = {}
        for l in open(os.path.join(self.folder, 'dday', 'config.cfg'), encoding='latin-1'):
            p = l.rstrip('\n').split(' ', 2)
            if len(p) == 3:
                out[p[0] + ' ' + p[1]] = p[2].strip('"')
        return out

    def quit(self):
        self.post(0x10, 0, 0); end = time.time() + 6
        while self.alive() and time.time() < end:
            time.sleep(0.1)
        if self.alive():
            print('it did not close:', self.windows()); self.kill()

    def kill(self):
        k.TerminateProcess(w.HANDLE(self.pi.proc), 1)

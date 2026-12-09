"""Operator-configured, per-session headless SymbOSVM. Linux only.

Private writable disk copy, no host folder mounts, atomic bounded frame file.
Executable, guest images and working directory never come from a client.
"""
import os
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time
import sys
from collections import deque
from desktop import PALETTE


class SymbosBackend:
    def __init__(self, binary, boot, image, root):
        self.temp = tempfile.TemporaryDirectory(prefix='vm-', dir=root)
        self.root = Path(self.temp.name)
        self.process = None
        self.socket = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
        self.socket.setblocking(False)
        self.target = None
        self.mouse_events=deque()
        self.requested_buttons=0
        self.mouse_after=0
        self.last_sent_mouse=None
        self.keys = deque()
        self.active_key = None
        self.stamp = None
        self.pixels = None
        self.pointer = (160, 100)
        try:
            for path in (binary, boot, self.root):
                if any(c in str(path) for c in '\r\n"'):
                    raise ValueError('invalid operator path')
            (self.root/'symbosvm.ini').write_text(f'''video.vmresx=320
video.vmresy=200
video.fullscreen=0
video.scale2x=0
audio.enabled=0
system.grabkeys=0
system.shutdown=""
system.bootfile="{boot}"
mount.image.0="{self.root}/disk.img"
mount.folder.0=""
debug.hostfs=0
''')
            env = dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy',
                       UNOS_FRAME=str(self.root/'frame.bin'), UNOS_INPUT=str(self.root/'input.sock'))
            def limits():
                import resource
                resource.setrlimit(resource.RLIMIT_CORE, (0, 0))
            self.process = subprocess.Popen([sys.executable,str(Path(__file__).with_name('symbos')/'launch.py'),str(image),str(self.root),str(binary)], cwd=self.root, env=env,
                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, close_fds=True,
                start_new_session=True, preexec_fn=limits)
        except BaseException:
            self.close()
            raise

    def send(self, kind, a, b, c=0):
        try:
            self.socket.sendto(struct.pack('<BBhhh', kind, 1, a, b, c), str(self.root/'input.sock'))
            return True
        except (FileNotFoundError, BlockingIOError, ConnectionRefusedError):
            return False

    def input(self, x, y, buttons, key):
        self.target = (x, y, buttons)
        if buttons!=self.requested_buttons:
            if len(self.mouse_events)>=64:raise ValueError('mouse input queue full')
            self.mouse_events.append(self.target)
            self.requested_buttons=buttons
        if key and len(self.keys) < 64:
            self.keys.append(key)
        self.tick()

    @staticmethod
    def keycode(key):
        if 97 <= key <= 122: return key-97+4, False
        if 65 <= key <= 90: return key-65+4, True
        if 49 <= key <= 57: return key-49+30, False
        if key == 48: return 39, False
        base = {13:40, 10:40, 27:41, 8:42, 127:42, 9:43, 32:44,
                45:45, 61:46, 91:47, 93:48, 92:49, 59:51, 39:52, 96:53, 44:54, 46:55, 47:56}
        shifted = '!@#$%^&*()_+{}|:"~<>?'
        plain = '1234567890-=[]\\;\'`,./'
        if chr(key) in shifted:
            code, _ = SymbosBackend.keycode(ord(plain[shifted.index(chr(key))]))
            return code, True
        return base.get(key, 0), False

    def tick(self):
        if not self.process or self.process.poll() is not None:
            return
        now = time.monotonic()
        if self.active_key and now >= self.active_key[2]:
            code, shift, _ = self.active_key
            if self.send(1, code, 0):
                if shift: self.send(1, 225, 0)
                self.active_key = None
                self.key_after = now + .04
        if not self.active_key and self.keys and now >= getattr(self, 'key_after', 0):
            code, shift = self.keycode(self.keys[0])
            if not code:
                self.keys.popleft()
            elif (not shift or self.send(1, 225, 1)) and self.send(1, code, 1):
                self.keys.popleft()
                self.active_key = (code, shift, now + .04)
        if self.target and now>=self.mouse_after:
            target=self.mouse_events[0] if self.mouse_events else self.target
            if not self.mouse_events and target==self.last_sent_mouse:return
            if self.send(4,*target):
                self.last_sent_mouse=target
                if self.mouse_events:self.mouse_events.popleft()
                self.mouse_after=now+.04

    def frame(self):
        if self.process.poll() is not None:raise RuntimeError('SymbOS session stopped')
        path = self.root/'frame.bin'
        try:
            stamp = path.stat().st_mtime_ns
            if stamp != self.stamp:
                data = path.read_bytes()
                if len(data) != 20+1024+64000:
                    raise ValueError('invalid SymbOS frame size')
                magic, _, w, h, mx, my, _ = struct.unpack_from('<4sIHHHHI', data)
                if magic != b'UFR1' or (w,h) != (320,200):
                    raise ValueError('invalid SymbOS frame header')
                palette = struct.unpack_from('<256I', data, 20)
                mapping = []
                for color in palette:
                    rgb=((color>>16)&255,(color>>8)&255,color&255)
                    mapping.append(min(range(4),key=lambda i:sum((rgb[j]-PALETTE[i][j])**2 for j in range(3))))
                self.pixels=data[1044:].translate(bytes(mapping))
                self.pointer=(mx,my)
                self.stamp=stamp
        except FileNotFoundError:
            pass
        self.tick()
        return self.pixels

    def close(self):
        if self.process and self.process.poll() is None:
            import signal
            try:os.killpg(self.process.pid,signal.SIGTERM)
            except ProcessLookupError:pass
            try: self.process.wait(timeout=2)
            except subprocess.TimeoutExpired:
                try:os.killpg(self.process.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                self.process.wait()
        self.socket.close()
        if hasattr(self, 'log'): self.log.close()
        self.temp.cleanup()

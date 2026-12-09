#!/usr/bin/env python3
"""UNOS remote application sidecar. No public listener; Room supplies identity.

Terminal and legacy GUI requests return bounded cached replies. The line GUI
uses a separate credit-limited graphics sequence. Input retries have exactly-once
effects. Sessions survive transport reconnects for a bounded idle period.
"""
from __future__ import annotations
import argparse
import ast
from collections import deque
import datetime
import errno
import os
import selectors
import socket
import struct
import subprocess
import time

VERSION, TUNNEL, COLS, ROWS = 1, 9, 60, 14
HELLO, POLL, RESYNC, CLOSE = 1, 2, 3, 4
GUI_HELLO, GUI_POLL = 5, 6
STREAM_HELLO, STREAM_POLL = 7, 8
GEOS128_HELLO = 9
NATIVE_HELLO = 10
LYNX_HELLO = 11
WINDOW_POLL = 12
SESSION, ROW, IDLE, HISTORY, ERROR = 0x81, 0x82, 0x83, 0x84, 0xff
HEADER = struct.Struct('<BBHI')
ENVELOPE = struct.Struct('>HBH')

class Screen:
    """Bounded ASCII VT100 subset: cursor, erase, scrolling, CR/LF and tabs."""
    def __init__(self):
        self.lines = [bytearray(b' '*COLS) for _ in range(ROWS)]
        self.x = self.y = 0
        self.dirty = set(range(ROWS))
        self.history = deque(maxlen=256)
        self.escape = bytearray()
        self.saved = (0, 0)

    def scroll(self):
        self.history.append(bytes(self.lines.pop(0)))
        self.lines.append(bytearray(b' '*COLS))
        self.y = ROWS-1
        self.dirty.update(range(ROWS))

    def feed(self, data):
        for c in data:
            if self.escape:
                self.escape.append(c)
                if len(self.escape) == 2 and c != ord('['):
                    self.escape.clear()
                elif len(self.escape) > 2 and 64 <= c <= 126:
                    self.csi(bytes(self.escape[2:-1]), chr(c))
                    self.escape.clear()
                elif len(self.escape) > 32:
                    self.escape.clear()
                continue
            if c == 27:
                self.escape.append(c)
            elif c == 13:
                self.x = 0
            elif c == 10:
                self.y += 1
                if self.y == ROWS: self.scroll()
            elif c in (8, 127):
                self.x = max(0, self.x-1)
            elif c == 9:
                self.x = min(COLS-1, (self.x//8+1)*8)
            elif c >= 32:
                if self.x == COLS:
                    self.x = 0; self.y += 1
                    if self.y == ROWS: self.scroll()
                self.lines[self.y][self.x] = c if c <= 126 else ord('?')
                self.dirty.add(self.y)
                self.x += 1

    def csi(self, body, final):
        try: args = [int(x or b'0') for x in body.split(b';')]
        except ValueError: return
        n = min(999, max(1, args[0]))
        if final in 'Hf':
            self.y = min(ROWS-1, max(0, args[0]-1))
            self.x = min(COLS-1, max(0, (args[1] if len(args)>1 else 1)-1))
        elif final == 'A': self.y = max(0, self.y-n)
        elif final == 'B': self.y = min(ROWS-1, self.y+n)
        elif final == 'C': self.x = min(COLS-1, self.x+n)
        elif final == 'D': self.x = max(0, self.x-n)
        elif final == 'G': self.x = min(COLS-1, n-1)
        elif final == 's': self.saved = (self.x, self.y)
        elif final == 'u': self.x, self.y = self.saved
        elif final == 'J':
            if args[0] == 2:
                self.lines = [bytearray(b' '*COLS) for _ in range(ROWS)]
                self.dirty.update(range(ROWS))
            elif args[0] == 0:
                self.lines[self.y][min(self.x,COLS):] = b' '*(COLS-min(self.x,COLS))
                for y in range(self.y+1,ROWS): self.lines[y][:] = b' '*COLS
                self.dirty.update(range(self.y,ROWS))
        elif final == 'K':
            x=min(self.x,COLS)
            if args[0]==0:self.lines[self.y][x:]=b' '*(COLS-x)
            elif args[0]==1:self.lines[self.y][:min(x+1,COLS)]=b' '*min(x+1,COLS)
            elif args[0]==2:self.lines[self.y][:]=b' '*COLS
            self.dirty.add(self.y)
        # SGR colors/styles are intentionally ignored by this monochrome proof.

def calculate(text):
    if len(text)>96: raise ValueError('expression too long')
    def evaluate(node, depth=0):
        if depth>16: raise ValueError('expression too deep')
        if isinstance(node,ast.Constant) and type(node.value) is int: result=node.value
        elif isinstance(node,ast.UnaryOp) and isinstance(node.op,(ast.UAdd,ast.USub)):
            result=evaluate(node.operand,depth+1)
            if isinstance(node.op,ast.USub):result=-result
        elif isinstance(node,ast.BinOp):
            a,b=evaluate(node.left,depth+1),evaluate(node.right,depth+1)
            if isinstance(node.op,ast.Add):result=a+b
            elif isinstance(node.op,ast.Sub):result=a-b
            elif isinstance(node.op,ast.Mult):result=a*b
            elif isinstance(node.op,ast.FloorDiv):result=a//b
            elif isinstance(node.op,ast.Mod):result=a%b
            else:raise ValueError('use + - * // % and parentheses')
        else:raise ValueError('integer expressions only')
        if abs(result).bit_length()>128:raise ValueError('result too large')
        return result
    return str(evaluate(ast.parse(text,mode='eval').body))

class Session:
    def __init__(self, uid, device, token, banks, command=None):
        self.uid,self.device,self.token,self.banks=uid,device,token,banks
        self.screen=Screen();self.last=time.monotonic()
        self.request=self.reply=None;self.sequence=None
        self.line=bytearray();self.master=None;self.process=None
        self.input=bytearray();self.history_turn=False
        if command:
            import pty, fcntl, termios
            self.master,slave=pty.openpty()
            fcntl.ioctl(slave,termios.TIOCSWINSZ,struct.pack('HHHH',ROWS,COLS,0,0))
            env=dict(os.environ,TERM='vt100',COLUMNS=str(COLS),LINES=str(ROWS))
            try:
                self.process=subprocess.Popen(command,stdin=slave,stdout=slave,stderr=slave,
                                              start_new_session=True,env=env,close_fds=True)
            except BaseException:
                os.close(self.master);self.master=None;raise
            finally:os.close(slave)
            os.set_blocking(self.master,False)
        else:
            self.screen.feed(b'UNOS REMOTE TERMINAL\r\nSERVER APPLICATION READY\r\nHELP FOR COMMANDS\r\n> ')

    def close(self):
        if getattr(self,'desktop',None):self.desktop.close()
        if self.process and self.process.poll() is None:
            import signal
            try:os.killpg(self.process.pid,signal.SIGTERM)
            except ProcessLookupError:pass
            try:self.process.wait(timeout=.3)
            except subprocess.TimeoutExpired:
                try:os.killpg(self.process.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                self.process.wait(timeout=1)
        if self.master is not None:os.close(self.master);self.master=None

    def tick(self):
        if getattr(self,'desktop',None):self.desktop.backend.tick();return
        if self.master is None:return
        if self.input:
            try:n=os.write(self.master,self.input);del self.input[:n]
            except BlockingIOError:pass
            except OSError:self.input.clear()
        # Stop reading the child when history is full: PTY supplies backpressure.
        if len(self.screen.history)>=240:return
        try:data=os.read(self.master,512)
        except BlockingIOError:return
        except OSError as e:
            if e.errno!=errno.EIO:raise
            data=b''
        if data:self.screen.feed(data)

    def key(self, value):
        if not value:return
        if self.master is not None:
            if len(self.input)<256:self.input.append(value)
            return
        if value in (8,127):
            if self.line:self.line.pop();self.screen.feed(b'\b \b')
        elif value in (10,13):
            command=self.line.decode('ascii');self.line.clear();self.screen.feed(b'\r\n')
            name,_,arg=command.partition(' ');name=name.upper()
            try:
                if name=='HELP':out='HELP INFO DATE CALC ECHO\r\nCALC (12345 * 6789) // 3'
                elif name=='INFO':out=f'SERVER {os.uname().sysname}\r\nCLIENT SPI RAM {self.banks*64} KIB'
                elif name=='DATE':out=datetime.datetime.now(datetime.timezone.utc).strftime('%Y-%m-%d %H:%M:%S UTC')
                elif name=='CALC':out=calculate(arg)
                elif name=='ECHO':out=arg
                elif not name:out=''
                else:out='UNKNOWN COMMAND - TYPE HELP'
            except (ValueError,SyntaxError,ZeroDivisionError) as e:out=str(e)
            if out:self.screen.feed(out.encode('ascii',errors='replace')+b'\r\n')
            self.screen.feed(b'> ')
        elif 32<=value<=126 and len(self.line)<96:
            self.line.append(value);self.screen.feed(bytes((value,)))

    def update(self):
        self.tick()
        if self.screen.history and (self.history_turn or not self.screen.dirty):
            self.history_turn=False
            return HISTORY,b'\0'+self.screen.history.popleft()
        if self.screen.dirty:
            y=min(self.screen.dirty);self.screen.dirty.remove(y);self.history_turn=True
            return ROW,bytes((y,))+bytes(self.screen.lines[y])
        return IDLE,b''

class Service:
    def __init__(self, command=None, limit=32, idle=300, desktop_factory=None, desktop_limit=2,geos128_factory=None,workspace_root=None,lynx_factory=None,lynx_limit=2):
        self.sessions={};self.command=command;self.limit=limit;self.idle=idle
        self.desktop_factory=desktop_factory
        self.desktop_limit=desktop_limit
        self.geos128_factory=geos128_factory
        self.workspace_root=workspace_root
        self.lynx_factory=lynx_factory;self.lynx_limit=lynx_limit

    def web(self):
        count=sum(bool(getattr(getattr(getattr(s,'desktop',None),'backend',None),'web',None)) for s in self.sessions.values())
        if count>=self.lynx_limit:raise ValueError('Web browser capacity reached')
        return self.lynx_factory()

    def tick(self):
        now=time.monotonic()
        for token,s in list(self.sessions.items()):
            if now-s.last>self.idle:s.close();del self.sessions[token]
            else:s.tick()

    def close(self):
        for s in self.sessions.values():s.close()
        self.sessions.clear()

    def stream_packets(self):
        now=time.monotonic()
        for s in self.sessions.values():
            if getattr(s,'stream',False) and getattr(s,'stream_active',True) and now-s.last<2:
                try:packets=s.desktop.chunks(s.token,now)
                except (ValueError,RuntimeError):continue
                for data in packets:yield s.uid,data

    def handle(self,uid,data):
        if len(data)<8 or len(data)>24:return None
        version,kind,seq,token=HEADER.unpack_from(data)
        if version!=VERSION:return None
        request_token=token
        def error(code):return HEADER.pack(VERSION,ERROR,seq,request_token)+bytes((code,))
        s=self.sessions.get(token)
        if kind in (HELLO,GUI_HELLO,STREAM_HELLO,GEOS128_HELLO,NATIVE_HELLO,LYNX_HELLO):
            gui=kind!=HELLO;stream=kind in (STREAM_HELLO,GEOS128_HELLO,NATIVE_HELLO,LYNX_HELLO)
            profile='native' if kind in (NATIVE_HELLO,LYNX_HELLO) else 'geos128' if kind==GEOS128_HELLO else 'symbos'
            factory=self.geos128_factory if profile=='geos128' else self.desktop_factory
            if profile=='native':
                from native_backend import NativeBackend
                factory=(lambda:NativeBackend(self.workspace_root,uid,device,self.web if self.lynx_factory else None)) if self.workspace_root else None
            if len(data)!=17 or data[8:10]!=bytes((31,20) if gui else (COLS,ROWS)) or not 2<=data[10]<=64:return error(1)
            device=data[11:17]
            if token and (not s or s.uid!=uid or s.device!=device or getattr(s,'profile','symbos')!=profile):return error(2)
            if not token:
                s=next((s for s in self.sessions.values() if s.uid==uid and s.device==device and
                    bool(getattr(s,'desktop',None))==gui and getattr(s,'profile','symbos')==profile),None)
            if s and gui and bool(getattr(s,'desktop',None)) and bool(getattr(s,'stream',False))!=stream:
                from desktop import Desktop
                from line_desktop import LineDesktop
                s.desktop=(LineDesktop if stream else Desktop)(s.desktop.backend);s.stream=stream
                s.request=s.reply=s.sequence=None
            if s and (bool(getattr(s,'desktop',None))!=gui or bool(getattr(s,'stream',False))!=stream):return error(1)
            if not s:
                if len(self.sessions)>=self.limit:return error(3)
                if gui and not factory:return error(5)
                if gui and profile!='native' and sum(bool(getattr(other,'desktop',None)) and getattr(other,'profile','symbos')!='native' for other in self.sessions.values())>=self.desktop_limit:return error(3)
                token=0
                while not token or token in self.sessions:token=int.from_bytes(os.urandom(4),'little')
                s=Session(uid,device,token,data[10],None if gui else self.command)
                if gui:
                    from desktop import Desktop
                    from line_desktop import LineDesktop
                    try:
                        backend=factory()
                        if profile=='native':
                            from native_desktop import NativeDesktop
                            s.desktop=NativeDesktop(backend)
                        else:s.desktop=LineDesktop(backend,640,True) if profile=='geos128' else (LineDesktop if stream else Desktop)(backend)
                        s.stream=stream;s.profile=profile
                    except (OSError,ValueError,subprocess.SubprocessError):s.close();return error(5)
                self.sessions[token]=s
            if s.request==data:s.last=time.monotonic();return s.reply
            if profile=='native':
                backend=s.desktop.backend
                if kind==LYNX_HELLO:
                    if not backend.web_factory:return error(5)
                    try:backend.action('web');backend.refresh()
                    except (OSError,ValueError,RuntimeError,subprocess.SubprocessError):return error(5)
                elif backend.mode in ('web','url'):
                    backend.web_action('workspace');backend.refresh()
            if gui:
                for other in self.sessions.values():
                    if other.uid==uid and other.device==device:other.stream_active=other is s
            s.screen.dirty.update(range(ROWS));s.banks=data[10]
            if gui:s.desktop.resync()
            reply=HEADER.pack(VERSION,SESSION,seq,s.token)+device
        else:
            if not s or s.uid!=uid:return error(2)
            if s.request==data:s.last=time.monotonic();return s.reply
            if s.sequence is not None and seq!=(s.sequence+1)&65535:return error(4)
            gui=bool(getattr(s,'desktop',None))
            if len(data)!=(22 if kind==WINDOW_POLL else 20 if kind==STREAM_POLL else 16 if kind==GUI_POLL else 9):return error(1)
            if kind in (GUI_POLL,STREAM_POLL,WINDOW_POLL) and gui:
                if kind==WINDOW_POLL and s.profile!='native':return error(1)
                if (kind in (STREAM_POLL,WINDOW_POLL))!=bool(getattr(s,'stream',False)):return error(1)
                try:reply_kind,body=s.desktop.poll(data[8:])
                except ValueError:return error(1)
                except RuntimeError:return error(6)
            elif kind==POLL and not gui:
                if data[8] not in (0,8,9,10,13,27,127) and not 32<=data[8]<=126:return error(1)
                s.key(data[8]);reply_kind,body=s.update()
            elif kind==RESYNC:
                s.screen.dirty.update(range(ROWS));reply_kind,body=IDLE,b''
                if gui:s.desktop.resync()
            elif kind==CLOSE:
                # Keep the closed state/cache until idle eviction, so retries of
                # CLOSE are idempotent too. A HELLO can resume the final screen.
                s.close();reply_kind,body=IDLE,b''
            else:return error(1)
            reply=HEADER.pack(VERSION,reply_kind,seq,s.token)+body
        s.request,s.reply,s.sequence,s.last=data,reply,seq,time.monotonic()
        return reply

def run(args):
    factory=None
    if args.symbos_binary:
        from pathlib import Path
        from symbos_backend import SymbosBackend
        binary,boot,image=[Path(p).resolve(strict=True) for p in (args.symbos_binary,args.symbos_boot,args.symbos_image)]
        root=Path(args.symbos_root).resolve(strict=True)
        factory=lambda:SymbosBackend(binary,boot,image,root)
    service=Service(args.command or None,args.max_sessions,args.idle,factory,args.max_desktops,workspace_root=args.workspace_root)
    if args.lynx_binary:
        from pathlib import Path
        from lynx_backend import LynxBackend
        lynx_binary=Path(args.lynx_binary).resolve(strict=True)
        lynx_root=Path(args.workspace_root).resolve();lynx_root.mkdir(mode=0o700,parents=True,exist_ok=True)
        lynx_runtime=lynx_root/'.web';lynx_runtime.mkdir(mode=0o700,exist_ok=True)
        service.lynx_factory=lambda:LynxBackend(lynx_binary,lynx_runtime,args.lynx_home,args.lynx_allow_loopback)
        service.lynx_limit=args.max_browsers
    if args.geos128_binary:
        from pathlib import Path
        from geos128_backend import Geos128Backend
        gb,gd,gi=[Path(p).resolve(strict=True) for p in (args.geos128_binary,args.geos128_data,args.geos128_image)]
        gr=Path(args.geos128_root).resolve(strict=True)
        service.geos128_factory=lambda:Geos128Backend(gb,gd,gi,gr)
    delay=1
    try:
        while True:
            sock=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
            try:
                sock.connect(args.room_socket);sock.setblocking(False);delay=1
                rx=bytearray();tx=bytearray()
                with selectors.DefaultSelector() as select:
                    select.register(sock,selectors.EVENT_READ)
                    while True:
                        service.tick()
                        select.modify(sock,selectors.EVENT_READ|(selectors.EVENT_WRITE if tx else 0))
                        for _,events in select.select(.002):
                            if events&selectors.EVENT_WRITE:
                                try:n=sock.send(tx);del tx[:n]
                                except BlockingIOError:pass
                            if events&selectors.EVENT_READ:
                                try:data=sock.recv(4096)
                                except BlockingIOError:continue
                                if not data:raise ConnectionError('Room closed')
                                rx.extend(data)
                        while len(rx)>=5:
                            uid,tid,size=ENVELOPE.unpack_from(rx)
                            if size>4096:raise ConnectionError('oversized sidecar frame')
                            if len(rx)<5+size:break
                            payload=bytes(rx[5:5+size]);del rx[:5+size]
                            if tid!=TUNNEL or uid in (0,65535):continue
                            reply=service.handle(uid,payload)
                            if reply:
                                if len(tx)>65536:raise ConnectionError('Room output stalled')
                                tx.extend(ENVELOPE.pack(uid,TUNNEL,len(reply))+reply)
                        for uid,reply in service.stream_packets():
                            if len(tx)>65536:raise ConnectionError('Room output stalled')
                            tx.extend(ENVELOPE.pack(uid,TUNNEL,len(reply))+reply)
            except (OSError,ConnectionError):
                # Sessions survive the Room transport reconnect.
                time.sleep(delay);delay=min(30,delay*2)
            finally:sock.close()
    finally:service.close()

if __name__=='__main__':
    import signal
    def stop(signum,frame):raise SystemExit(0)
    signal.signal(signal.SIGTERM,stop)
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--room-socket',default='/run/uzenet/room.sock')
    parser.add_argument('--max-sessions',type=int,default=32)
    parser.add_argument('--idle',type=int,default=300)
    parser.add_argument('--symbos-binary')
    parser.add_argument('--max-desktops',type=int,default=2)
    parser.add_argument('--symbos-boot')
    parser.add_argument('--symbos-image')
    parser.add_argument('--symbos-root',default='/run/uzenet-unos')
    parser.add_argument('--geos128-binary')
    parser.add_argument('--geos128-data')
    parser.add_argument('--geos128-image')
    parser.add_argument('--geos128-root',default='/var/lib/uzenet-unos')
    parser.add_argument('--workspace-root',help='Enable native UNOS apps with durable per-account text files in this directory')
    parser.add_argument('--lynx-binary',help='Custom Lynx binary with the UNOS raw TEXT output hook')
    parser.add_argument('--lynx-home',default='https://uzenet.us/try/unos/web.html')
    parser.add_argument('--max-browsers',type=int,default=2)
    parser.add_argument('--lynx-allow-loopback',action='store_true',help='Local disposable test fixtures only; never enable on a public server')
    parser.add_argument('--command',nargs=argparse.REMAINDER,
                        help='Optional fixed PTY application; runs as the service user')
    args=parser.parse_args()
    if args.lynx_binary and not args.workspace_root:parser.error('Lynx needs --workspace-root for private runtime files')
    if args.symbos_binary and not (args.symbos_boot and args.symbos_image):parser.error('SymbOS needs binary, boot and image paths')
    if args.geos128_binary and not (args.geos128_data and args.geos128_image):parser.error('GEOS128 needs binary, ROM data directory and private D81 image')
    run(args)

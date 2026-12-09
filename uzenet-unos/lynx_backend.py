"""Custom Lynx: direct TEXT snapshots, private PTY input, no ANSI decoding."""
from __future__ import annotations
from collections import deque
import fcntl
import os
from pathlib import Path
import pty
import signal
import socket
import struct
import subprocess
import tempfile
import termios
from urllib.parse import urlsplit

WIDTH,HEIGHT=31,15
HEAD=struct.Struct('<4sI4BHH')


def decode_frame(packet):
    if len(packet)<HEAD.size:raise ValueError('truncated Lynx text header')
    magic,serial,w,h,cx,cy,size,flags=HEAD.unpack_from(packet)
    if magic!=b'ULX1' or not 18<=w<=WIDTH or not 6<=h<=HEIGHT or cx>=w or cy>=h or flags or size!=len(packet)-HEAD.size:
        raise ValueError('invalid Lynx text header')
    cells=[None]*(w*h);p=HEAD.size
    while p<len(packet):
        if p+5>len(packet):raise ValueError('truncated Lynx text operation')
        op,y,x,colors,n=packet[p:p+5];p+=5
        if op!=4 or y>=h or not n or x+n>w or colors>15 or p+n>len(packet):raise ValueError('invalid Lynx text operation')
        for i,c in enumerate(packet[p:p+n]):
            index=y*w+x+i
            if not 32<=c<=126 or cells[index] is not None:raise ValueError('invalid/duplicate Lynx cell')
            cells[index]=(c,colors)
        p+=n
    if any(c is None for c in cells):raise ValueError('incomplete Lynx text snapshot')
    return serial,tuple(cells),(cx,cy),(w,h)


def validate_url(url):
    if len(url)>1024 or any(ord(c)<33 or ord(c)>126 for c in url):raise ValueError('Use an HTTP/HTTPS URL')
    parts=urlsplit(url)
    if parts.scheme.lower() not in ('http','https') or not parts.hostname or parts.username or parts.password:
        raise ValueError('Use an HTTP/HTTPS URL')
    try:parts.port
    except ValueError:raise ValueError('Invalid URL port')
    return url


class LynxBackend:
    def __init__(self,binary,root,start_url='https://uzenet.us/',allow_loopback=False):
        self.binary=Path(binary).resolve(strict=True)
        validate_url(start_url)
        self.temp=tempfile.TemporaryDirectory(prefix='lx-',dir=root)
        self.root=Path(self.temp.name);self.root.chmod(0o700)
        self.socket=socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM)
        self.master=None;self.process=None;self.pending=bytearray();self.frames=0;self.serial=None
        self._cells=tuple((32,4) for _ in range(WIDTH*HEIGHT));self.cursor=(0,0)
        self.width,self.height=WIDTH,HEIGHT
        self.start_url=start_url;self.bad_frames=0
        self.startup_output=bytearray()
        try:
            address=self.root/'cells.sock';self.socket.bind(str(address));address.chmod(0o600);self.socket.setblocking(False)
            cfg=self.root/'lynx.cfg'
            cfg.write_text('CHARACTER_SET:us-ascii\nASSUME_CHARSET:utf-8\nSET_COOKIES:TRUE\nSHOW_CURSOR:TRUE\n')
            self.master,slave=pty.openpty()
            fcntl.ioctl(slave,termios.TIOCSWINSZ,struct.pack('HHHH',HEIGHT,WIDTH,0,0))
            env={k:v for k,v in os.environ.items() if k not in ('LINES','COLUMNS','UNOS_LYNX_ALLOW_LOOPBACK','http_proxy','https_proxy','all_proxy','HTTP_PROXY','HTTPS_PROXY','ALL_PROXY')}
            env.update(TERM='vt100',LANG='C',LC_ALL='C',
                       UNOS_LYNX_SOCKET=str(address),LYNX_TEMP_SPACE=str(self.root)+'/',LYNX_CFG=str(cfg))
            if allow_loopback:env['UNOS_LYNX_ALLOW_LOOPBACK']='1'
            restrictions=('file_url,dired_support,disk_save,download,editor,exec,exec_frozen,shell,suspend,'
                          'mail,print,bookmark,bookmark_exec,change_exec_perms,option_save,multibook,jump,chdir,lynxcgi,lynxcfg_info,lynxcfg_xinfo,compileopts_info,'
                          'inside_ftp,outside_ftp,inside_telnet,outside_telnet,'
                          'inside_rlogin,outside_rlogin,telnet_port')
            command=[str(self.binary),'-cfg='+str(cfg),'-term=vt100','-nocolor','-nopause','-noprint',
                     '-restrictions='+restrictions,'-connect_timeout=10','-read_timeout=15',
                     '-accept_all_cookies','-display_charset=us-ascii',start_url]
            try:
                self.process=subprocess.Popen(command,stdin=slave,stdout=slave,stderr=slave,cwd=self.root,
                                              env=env,start_new_session=True,close_fds=True)
            finally:os.close(slave)
            os.set_blocking(self.master,False)
        except BaseException:self.close();raise

    def cells(self):return self._cells
    def resize(self,width,height):
        if not 18<=width<=WIDTH or not 6<=height<=HEIGHT:raise ValueError('Invalid browser dimensions')
        if (width,height)==(self.width,self.height):return False
        self.width,self.height=width,height
        self._cells=tuple((32,4) for _ in range(width*height));self.cursor=(0,0)
        fcntl.ioctl(self.master,termios.TIOCSWINSZ,struct.pack('HHHH',height,width,0,0))
        if self.process.poll() is None:os.killpg(self.process.pid,signal.SIGWINCH)
        self.key(12) # Wake a restarted blocking input read and repaint/reflow.
        return True
    def key(self,data):
        if isinstance(data,int):data=bytes((data,))
        if len(self.pending)+len(data)>2048:raise ValueError('Browser input busy')
        self.pending.extend(data)

    def go(self,url):
        url=validate_url(url)
        self.key(b'g\x15'+url.encode('ascii')+b'\r')

    def tick(self):
        if self.master is None:return False
        if self.pending:
            try:n=os.write(self.master,self.pending);del self.pending[:n]
            except BlockingIOError:pass
            except OSError:self.pending.clear()
        # Curses terminal bytes remain private and are discarded. Only the
        # custom C hook's validated TEXT operations reach the UNOS renderer.
        for _ in range(8):
            try:
                data=os.read(self.master,4096)
                if not data:break
                if not self.frames:self.startup_output.extend(data[-2048:]);del self.startup_output[:-2048]
            except (BlockingIOError,OSError):break
        changed=False
        for _ in range(16):
            try:packet=self.socket.recv(4096)
            except BlockingIOError:break
            try:serial,cells,cursor,dimensions=decode_frame(packet)
            except ValueError:self.bad_frames+=1;continue
            if self.serial is not None and not 0<(serial-self.serial)&0xffffffff<0x80000000:continue
            if dimensions!=(self.width,self.height):continue
            self.serial=serial;self.cursor=cursor;self.frames+=1
            if cells!=self._cells:self._cells=cells;changed=True
        if self.process.poll() is not None:raise RuntimeError('Lynx stopped')
        return changed

    def close(self):
        if self.process and self.process.poll() is None:
            try:os.killpg(self.process.pid,signal.SIGTERM)
            except ProcessLookupError:pass
            try:self.process.wait(timeout=.3)
            except subprocess.TimeoutExpired:
                try:os.killpg(self.process.pid,signal.SIGKILL)
                except ProcessLookupError:pass
                self.process.wait(timeout=1)
        if self.master is not None:os.close(self.master);self.master=None
        self.socket.close();self.temp.cleanup()

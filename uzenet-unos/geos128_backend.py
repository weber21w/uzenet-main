"""Private GEOS 128 guest running in the pinned custom VICE headless frontend."""
from collections import deque
from pathlib import Path
import os,re,shutil,socket,struct,subprocess,tempfile,time
from desktop import PALETTE

class Geos128Backend:
    width,height=640,200
    def __init__(self,binary,data,image,root,driver=None):
        self.temp=tempfile.TemporaryDirectory(prefix='geos128-',dir=root);self.root=Path(self.temp.name)
        self.process=None;self.socket=socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM);self.socket.setblocking(False)
        self.pointer=(0,0);self.pixels=None;self.stamp=None;self.serial=0;self.applied_input=0;self.ready=False
        self.target=None;self.last_mouse=None;self.mouse_events=deque();self.buttons=0;self.mouse_after=0
        self.keys=deque();self.active_key=None;self.key_after=0
        self.keymap={}
        for line in (Path(data)/'C128/sdl_sym.vkm').read_text().splitlines():
            m=re.match(r'\s*(-?\d+)\s+(\d+)\s+(\d+)\s+(\d+)',line)
            if not m:continue
            key,row,col,flags=map(int,m.groups())
            if 0<=key<=127 and row<11 and col<8 and flags<128:
                self.keymap.setdefault(key,(row,col,bool(flags&1)))
        self.keymap[27]=(7,7,False)
        try:
            shutil.copyfile(image,self.root/'disk.d81');(self.root/'disk.d81').chmod(0o600)
            from geos128.disk import install_driver
            driver=Path(driver) if driver else Path(binary).with_name('unos-input.bin')
            install_driver(self.root/'disk.d81',driver.read_bytes())
            env=dict(os.environ,UNOS_FRAME=str(self.root/'frame.bin'),UNOS_INPUT=str(self.root/'input.sock'),UNOS_VIDEO='vdc')
            for kind in ('cache','config','state'):
                path=self.root/kind;path.mkdir(mode=0o700)
                env['XDG_'+kind.upper()+'_HOME']=str(path)
            env.pop('UNOS_FULL_FRAME',None)
            self.log=(self.root/'guest.log').open('w')
            command=[str(binary),'-default','-directory',str(data),'-logfile',str(self.root/'vice.log'),
                '+sound','-80col','-VDC64KB','-drive8type','1581','-controlport1device','1','-controlport2device','1',
                '-devicebackend8','0','-devicebackend9','0','-devicebackend10','0','-devicebackend11','0',
                '-autostart',str(self.root/'disk.d81')]
            self.process=subprocess.Popen(command,cwd=self.root,env=env,stdin=subprocess.DEVNULL,stdout=self.log,stderr=self.log,start_new_session=True)
        except BaseException:self.close();raise

    def send(self,kind,a,b,c):
        serial=(self.serial+1)&0x3fffffff
        try:self.socket.sendto(struct.pack('<4sBBhhhI',b'UGI1',kind,0,a,b,c,serial),str(self.root/'input.sock'))
        except (BlockingIOError,FileNotFoundError,ConnectionRefusedError):return False
        self.serial=serial;return True

    def keycode(self,key):
        upper=65<=key<=90
        code=self.keymap.get(key+32 if upper else key)
        if code is None:return None
        row,col,shift=code;return row,col,shift or upper

    def input(self,x,y,buttons,key):
        if not 0<=x<640 or not 0<=y<200:raise ValueError('GEOS coordinates')
        buttons&=1
        self.target=(x,y,buttons)
        if buttons!=self.buttons:
            if len(self.mouse_events)>=64:raise ValueError('mouse queue full')
            self.mouse_events.append(self.target);self.buttons=buttons
        if key:
            if len(self.keys)>=64:raise ValueError('key queue full')
            self.keys.append(key)
        self.tick()

    def tick(self):
        if self.process is None or self.process.poll() is not None:return
        now=time.monotonic()
        if self.active_key and now>=self.key_after:
            row,col,shift=self.active_key
            if self.send(1,row,col,0):
                if shift:self.send(1,1,7,0)
                self.active_key=None;self.key_after=now+.06
        if self.keys and self.active_key is None and now>=self.key_after:
            code=self.keycode(self.keys[0])
            if code is None:self.keys.popleft()
            else:
                row,col,shift=code
                if (not shift or self.send(1,1,7,1)) and self.send(1,row,col,1):
                    self.active_key=code;self.keys.popleft();self.key_after=now+.08
        if self.target and now>=self.mouse_after:
            target=self.mouse_events[0] if self.mouse_events else self.target
            if not self.mouse_events and target==self.last_mouse:return
            if self.send(4,*target):
                self.last_mouse=target;self.mouse_after=now+.06
                if self.mouse_events:self.mouse_events.popleft()

    def frame(self):
        if self.process.poll() is not None:
            self.log.flush()
            raise RuntimeError('GEOS guest stopped: '+(self.root/'guest.log').read_text()[-1500:])
        path=self.root/'frame.bin'
        try:
            stamp=path.stat().st_mtime_ns
            if stamp!=self.stamp:
                data=path.read_bytes()
                if len(data)<1044:raise ValueError('GEOS frame size')
                magic,_,w,h,mx,my,flags=struct.unpack_from('<4sIHHHHI',data)
                if magic!=b'UGV1' or (w,h)!=(640,200) or len(data)!=1044+128000:raise ValueError('GEOS frame geometry')
                palette=struct.unpack_from('<256I',data,20)
                lookup=bytes(min(range(4),key=lambda i:sum((v-PALETTE[i][j])**2 for j,v in enumerate(((color>>16)&255,(color>>8)&255,color&255)))) for color in palette)
                self.pixels=data[1044:].translate(lookup);self.pointer=(mx,my);self.applied_input=flags&0x3fffffff;self.ready=bool(flags&0x40000000);self.stamp=stamp
        except FileNotFoundError:pass
        self.tick();return self.pixels

    def close(self):
        if self.process and self.process.poll() is None:
            import signal
            os.killpg(self.process.pid,signal.SIGTERM)
            try:self.process.wait(timeout=2)
            except subprocess.TimeoutExpired:os.killpg(self.process.pid,signal.SIGKILL);self.process.wait()
        self.socket.close()
        if hasattr(self,'log'):self.log.close()
        self.temp.cleanup()

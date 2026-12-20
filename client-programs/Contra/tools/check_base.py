"""Play level 2 (Base 1) in CUzeBoxEX from its own record: the same bot as
compare_base.py, screenshots, late pictures and a state check against the host core."""
import argparse,os,random,shutil,socket,subprocess,time
from emulator_api import Api
import build_jungle as B, build_bundle as U, build_base as X
import compare_base as N
R=B.ROOT;D=B.OUT/'base';E=D/os.environ.get('BASE_RUN','emulator')
UZ=[(1,0x80),(2,0x40),(4,0x20),(8,0x10),(16,8),(32,4),(64,1),(128,0x100)]   # NES order -> Uzebox pad bits
def pad_bits(p):return sum(u for n,u in UZ if p&n)
class Run:
    @staticmethod
    def sector():return next(int(l.split()[0],16) for l in (D/"BASE.sym").read_text().splitlines() if l.endswith(" bundle_level_sector"))
    """the base program alone, as record 0 of a file called CONTRA.UZE"""
    def __init__(self):
        if int(self.sector())!=121:raise SystemExit("Run tools/build_base.py first: this check boots the base program alone")
        record=U.pack(D,'BASE','name=Contra Base 1\nauthor=Lee Weber\nyear=2026\nspiram=2\ndesc=Level 2\n').ljust(U.RECORD,b'\xff')
        shutil.rmtree(E,ignore_errors=True);E.mkdir(parents=True);(E/'CONTRA.UZE').write_bytes(record+(D/'BASE.DAT').read_bytes())
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        (E/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
        self.p=subprocess.Popen([os.environ.get('CUZEBOX',str(B.UZEBOX/'tools/CUzeboxEX/cuzebox')),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(E/'user'),str(E/'CONTRA.UZE')],
            cwd=E,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(200):
            try:self.a=Api(port);break
            except OSError:time.sleep(.05)
        self.sym={f[-1]:int(f[0],16)&0xffff for l in (D/'BASE.sym').read_text().splitlines() if len(f:=l.split())==3}
        self.code={f[-1]:int(f[0],16) for l in (D/'BASE.sym').read_text().splitlines() if len(f:=l.split())==3}  # 'code'
        self.a.command('LOAD_ROM WAIT '+str(E/'CONTRA.UZE'))
        for _ in range(300):
            if self.ram('playing')==1 and self.ram('video_ready')==1:break
            self.a.frames(5)
        else:self.shot('timeout');raise AssertionError(self.a.command('READ_REGS'))
    def ram(self,n,k=1):return int.from_bytes(self.a.memory('SRAM',self.sym[n],k),'little')
    def pads(self,p1,p2=0):
        for n,v in enumerate((p1,p2)):self.a.command(f'SET_INPUT {n} {pad_bits(v)} 65535')
    def shot(self,n):self.a.screenshot(E/f'{n}.png')
    def close(self):
        try:self.a.command('QUIT');self.a.close()
        except Exception:pass
        self.p.terminate();self.p.wait(timeout=5)
if __name__=='__main__':
    q=argparse.ArgumentParser();q.add_argument('--fields',type=int,default=600);q.add_argument('--every',type=int,default=100);a=q.parse_args()
    r=Run()
    try:
        for k in range(0,a.fields,a.every):
            r.shot(f'{k:05d}');r.a.frames(a.every)
            print(k,{n:r.ram(n,2) for n in('base_fields','base_presented','base_late')},{n:r.ram(n) for n in('video_misses','pcm_underruns','nes_02c','nes_064','nes_065','object_count')})
    finally:r.close()

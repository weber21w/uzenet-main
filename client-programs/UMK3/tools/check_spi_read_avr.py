"""Execute both linked Read wrappers and compare physical SPI arguments.

Only the raster wait and SPI transfer are intercepted. The actual Read body,
zero-length guard, register moves, busy publication and restoration execute.
"""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_c_stack import CStack
from check_artifact_binding import identify

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr

class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v

class Reader:
    def __init__(self,path):
        self.binding=identify(path,diagnostic=True)
        avr.artifact=lambda profile,suffix:path/('MK'+suffix)
        self.cpu=CPU('spi-read')
        rom=(path/'MK.bin').read_bytes();self.cpu.flash[:len(rom)]=rom
        self.sym={re.split(r'\.(?:lto_priv|isra|constprop)\.',p[-1])[0]:int(p[0],16)&65535
                  for l in (path/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
        self.width=self.sym.get('mk_spi_address_bytes',4)
        assert self.width in (3,4)
        self.cpu.breakpoints={self.sym['AudioBusWait'],self.sym['SpiRamReadInto']}
    def call(self,address,length,busy,poison,corrupt=False):
        c=self.cpu;s=self.sym;c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.setsp(4351)
        c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.cycles=0
        for r in (*range(2,18),28,29):c.r[r]=(r*17+5)&255
        saved=c.r[:];c.mem[s['walk_busy']]=busy
        c.r[22:22+self.width]=list((address&((1<<(8*self.width))-1)).to_bytes(self.width,'little'))
        if self.width==3:c.r[25]=poison
        if corrupt:c.r[24]^=1
        c.r[20:22]=[0x34,0x02];c.r[18:20]=[length&255,length>>8]
        pc=s['Read'];waits=[];transfers=[]
        for _ in range(4):
            c.run(pc,-1)
            if c.pc==s['AudioBusWait']:waits.append(c.word(24))
            elif c.pc==s['SpiRamReadInto']:
                transfers.append((c.r[24],c.word(22),c.word(20),c.word(18),c.mem[s['walk_busy']]))
            else:break
            assert c.calls,'Read lost its caller while publishing the bus guard'
            c.pop();c.pop();pc=c.calls.pop()
        else:raise AssertionError('Read did not return')
        expected=[] if not length else [((address>>16)&255,address&65535,0x234,length,busy or 1)]
        assert transfers==expected,('Physical SPI arguments differ',address,length,busy,poison,transfers,expected)
        assert waits==([length] if length and not busy else []),('Wrong raster wait',length,busy,waits)
        assert c.mem[s['walk_busy']]==busy,'Read did not restore bus ownership'
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29)),'C ABI violation'
        return c.cycles,transfers,waits

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    old=Reader(a.baseline.resolve());new=Reader(a.artifacts.resolve())
    assert old.width==4 and new.width==3
    cases=0;deltas=[]
    for bank in range(256):
      for offset in (0,1,255,256,511,512,65534,65535):
       for length in (0,1,2,255,256,511,512,65535):
        for busy in (0,1,7,255):
         for high in (0,165):
            address=(high<<24)|(bank<<16)|offset;poison=(bank^offset^length^busy^high)&255
            x=old.call(address,length,busy,poison);y=new.call(address,length,busy,poison)
            assert x[1:]==y[1:];deltas.append(x[0]-y[0]);cases+=1
    try:new.call(0x123456,512,0,255,corrupt=True)
    except AssertionError as e:assert 'Physical SPI arguments differ' in str(e),e
    else:raise AssertionError('Corrupted bank argument escaped the oracle')
    report=dict(passed=True,**new.binding,baseline_program_sha256=old.binding['linked_program_sha256'],cases=cases,
                baseline_address_bytes=old.width,address_bytes=new.width,all_bank_values=256,unused_r25_poisoned=True,
                pointer=0x234,lengths=[0,1,2,255,256,511,512,65535],busy_states=[0,1,7,255],
                cycle_savings_min=min(deltas),cycle_savings_max=max(deltas),corrupted_bank_negative=True,
                checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                scope='Actual linked Read bodies and physical SPI call arguments, C ABI, zero-length guard and bus ownership. Raster wait/SPI byte transfer intercepted; live interrupts and loading require emulator gates.')
    a.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

if __name__=='__main__':main()

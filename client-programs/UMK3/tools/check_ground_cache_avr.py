"""Linked ground getters versus pre-cache code, exact flip bits and SPI reads."""
import hashlib,json,sys
from pathlib import Path
from avr_spi_address import read_address
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir();OLD=ROOT/'build/after-native-cast-roots'
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:(OLD if profile=='old' else OUT)/('MK'+suffix)
class CPU(avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
    def before_step(self):
        # avr-gcc reserves two stack bytes with `rcall .+0`; that is no call.
        while self.code[self.pc][1]=='rcall' and self.code[self.pc][3]==self.pc+self.code[self.pc][0]:
            self.stack+=[0,0];self.pc+=self.code[self.pc][0]
        # SpiLong keeps its result in a stack frame this model does not
        # have: return the fighter-table entry the way Read would fill it.
        if self.pc==self.sym.get('SpiLong'):
            address=read_address(self,self.sym)+self.word(20)*4
            assert address+4<=len(self.bank),(address,'unexpected table read')
            self.r[22:26]=list(self.bank[address:address+4]);self.reads+=1;self.read_bytes+=4
            self.pc=self.calls.pop();return False
        if self.pc==self.sym['Read']:
            address=read_address(self,self.sym);dst=self.word(20);n=self.word(18)
            assert n in (2,5) and address+n<=len(self.bank),(address,n,'unexpected ground read')
            self.mem[dst:dst+n]=self.bank[address:address+n];self.reads+=1;self.read_bytes+=n
            self.pc=self.calls.pop()
        return False

def load(profile,path):
    cpu=CPU(profile);cpu.sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (path/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
    b=(path/'MK.bin').read_bytes();cpu.flash[:len(b)]=b;cpu.bank=(path/'MK.DAT').read_bytes();cpu.reads=cpu.read_bytes=0
    from check_model_rules import seed
    seed(cpu,cpu.sym,path)
    return cpu
old=load('old',OLD) if (OLD/'MK.elf').exists() else None;new=load('new',OUT)
def call(cpu,f,p,state,age):
    cpu.mem[cpu.sym['mk_fighter']+p]=f;cpu.r[:]=[0]*32;cpu.r[24]=p;cpu.r[22]=state;cpu.r[20]=age;cpu.calls=[];cpu.stack=[];cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.c=cpu.z=cpu.t=cpu.s=0
    cpu.run(cpu.sym['NativeGroundFrame'],-1);return cpu.word(24)
meta=json.loads((OUT/'ground.json').read_text())['fighters'];cases=0
for order in (list(range(4)),list(reversed(range(4)))):
    for n in order:
        f=(1,2,3,5)[n]
        for p in (0,1):
            for state,r in meta[n]['states'].items():
                for age in (0,1,r['length']-1,r['length'],255):
                    expected=r['poses'][min(age,r['length']-1)]
                    for repeat in range(3):
                        before=new.reads;a=call(old,f,p,int(state),age) if old else expected;b=call(new,f,p,int(state),age)
                        assert a==b==expected,(f,p,state,age,repeat,'native ground pose/flip',a,b,expected)
                        if repeat:assert new.reads==before,'identical native snapshot still rereads SPI'
                        cases+=1
r=dict(passed=True,uze_sha256=hashlib.sha256((OUT/'UMK3.UZE').read_bytes()).hexdigest(),reference_uze_sha256=hashlib.sha256((OLD/'UMK3.UZE').read_bytes()).hexdigest() if old else None,cases=cases,spi_reads=dict(before=old.reads if old else None,after=new.reads),spi_bytes=dict(before=old.read_bytes if old else None,after=new.read_bytes))
(OUT/'ground-cache-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)

"""Linked CpuSnapshot versus original pad/stamp predicate; SPI-free model."""
import argparse,ctypes,hashlib,itertools,json,sys
from pathlib import Path
from avr_c_stack import CStack
from check_artifact_binding import identify
from check_model_rules import seed
from test_source_cpu_charge import NativeCharge
from test_source_cpu_attack import Input
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr

class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v

class Snapshot:
    def __init__(self,path):
        self.path=path;self.binding=identify(path,diagnostic=True)
        avr.artifact=lambda profile,suffix:path/('MK'+suffix)
        self.cpu=CPU('charge');rom=(path/'MK.bin').read_bytes();self.cpu.flash[:len(rom)]=rom
        self.sym={p[-1].split('.lto_priv.')[0]:int(p[0],16)&65535 for line in (path/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
        self.cpu.breakpoints={self.sym['Read']};assert self.sym['__bss_end']<=4096
        self.stage=json.loads((path/'world.json').read_text())['stages'][0]['physics']
    def put(self,name,data):a=self.sym[name];self.cpu.mem[a:a+len(data)]=data
    def run(self,own,other,mirror,raw_other,raw_own,clock,stamp,poison):
        c=self.cpu;c.mem[:]=bytes(len(c.mem));c.r[:]=[0]*32;seed(c,self.sym,self.path)
        self.put('mk_game_mode',b'\0');self.put('mk_fighter',bytes([other,own]));self.put('mk_timer',bytes([99]))
        self.put('attack_facing',bytes([int(not mirror),int(mirror)]))
        x=self.stage['left']+190;roots=(x+(-90 if mirror else 90),x)
        self.put('mk_x',b''.join(((r-48)//2).to_bytes(2,'little',signed=True) for r in roots))
        self.put('position_fraction',bytes([((r-48)&1)*8 for r in roots]))
        self.put('mk_input_raw',raw_other.to_bytes(2,'little')+raw_own.to_bytes(2,'little'))
        self.put('mk_lk_stamp',stamp.to_bytes(2,'little')+poison.to_bytes(2,'little'))
        self.put('mk_input_clock',clock.to_bytes(2,'little'));self.put('mk_game_ticks',(0xaaaa).to_bytes(2,'little'))
        c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.cycles=0;c.setsp(4351)
        for r in (*range(2,18),28,29):c.r[r]=r*37&255
        saved=c.r[:];c.r[24:26]=[0,16]
        c.run(self.sym['CpuSnapshot'],-1)
        assert c.pc!=self.sym['Read'],'Snapshot unexpectedly performed a SPI read'
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29)),'Snapshot broke AVR call ABI'
        value=Input.from_buffer_copy(bytes(c.mem[4096:4104]))
        return value,c.cycles

def main():
    p=argparse.ArgumentParser();p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--baseline',type=Path);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    game=Snapshot(a.artifacts.resolve());NativeCharge.setUpClass();cases=0;cycles=[];positive=negative=0
    roster=(1,2,3,5,6,4,7,8);ages=(0,1,71,72,73,65535,None);clocks=(0,1,65535,0x1234)
    try:
        for own,other,mirror,age,pad in itertools.product(roster,roster,(0,1),ages,(0,256,1)):
            clock=clocks[cases%4];stamp=(clock-age)&65535 if age is not None else 0
            effective=(clock-stamp)&65535 if stamp else 1920
            poison=(clock-(200 if effective<72 else 1))&65535
            other_pad=256 if cases&1 else 0
            expected=NativeCharge.lib.original_charge(1,0,0 if other==1 else 4,64 if other_pad else 0,64 if pad==256 else 128 if pad==1 else 0,clock,stamp,poison)
            value,time=game.run(own,other,mirror,other_pad,pad,clock,stamp,poison)
            assert (value.distance,value.difficulty,value.cornered,value.opponent_airborne,value.towards,value.clock_tens)==(90,4,0,0,0,9),bytes(value)
            assert value.kano_charging==expected,(own,other,mirror,age,pad,clock,stamp,poison,bytes(value),expected)
            cases+=1;cycles.append(time);positive+=bool(expected);negative+=not expected
        old_negative=False
        if a.baseline:
            old=Snapshot(a.baseline.resolve());value,_=old.run(1,1,0,0,256,1000,928,999)
            expected=NativeCharge.lib.original_charge(1,0,0,0,64,1000,928,999)
            assert expected==1 and value.kano_charging!=expected,'Prior classifier negative control did not distinguish this fix'
            old_negative=True
    finally:NativeCharge.tearDownClass()
    result=dict(passed=True,**game.binding,cases=cases,positive_cases=positive,negative_cases=negative,
        cycles_min=min(cycles),cycles_max=max(cycles),old_snapshot_negative_control=old_negative,
        scope='Full linked CpuSnapshot, eight CPU/opponent fighters, directions, own/other pad roles,71/72/73/zero/default/wrap ages and poisoned own timestamp. Original C is the predicate oracle; ABI and other input fields checked. No IRQ or whole-match timing claim.',
        checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    a.report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()

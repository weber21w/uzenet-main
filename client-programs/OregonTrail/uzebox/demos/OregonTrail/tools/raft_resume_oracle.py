"""Optional original-instruction loss-dialog resume clock, no guest patches."""
import ctypes as C,hashlib,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from probe_raft_interpreter import ROOT,PRELUDE,cpu_parts

@contextmanager
def resume_clock():
 cpu=ROOT.parent/'UzePOKEY/Pokey6502.c';prefix,body=cpu_parts(cpu.read_text())
 prelude=PRELUDE+'\nu16 resume_stop_line;u32 resume_phases[3],ml_clock,ml_start;u16 ml_return;u8 ml_pending;\n'
 body=body.replace('while (!quit) {','''while (!quit) {
        ProbeCycles=current_cycle;ProbePC=pc;
        if(ml_pending && pc==ml_return){ml_clock+=current_cycle-ml_start;ml_pending=0;}
        if(!ml_pending && (pc==0x37fau || pc==0x36ccu)){
            ml_return=(u16)(st_ram[(u8)(sp+1u)]|((u16)st_ram[(u8)(sp+2u)]<<8))+1u;
            ml_start=current_cycle;ml_pending=1;
        }
        if(pc==0xd805){
            u16 line=(u16)zp_ram[0x75]|((u16)zp_ram[0x76]<<8);
            if(line==750u && !resume_phases[0])resume_phases[0]=current_cycle;
            if(line==770u && !resume_phases[1])resume_phases[1]=current_cycle;
            if(line==1070u || line==33000u || (resume_stop_line && line==resume_stop_line)){resume_phases[2]=current_cycle;break;}
        }
''')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with tempfile.TemporaryDirectory(prefix='oregon-resume-oracle-') as d:
  src=Path(d)/'oracle.c';so=Path(d)/'oracle.so';src.write_text(prelude+prefix+body)
  subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC',str(src),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32]
  phases=(C.c_uint32*3).in_dll(lib,'resume_phases');output=(C.c_uint8*49152)();firmware=(C.c_uint8*len(rom)).from_buffer_copy(rom)
  def run(before,card,row,key=0,stop_line=0):
   C.c_uint16.in_dll(lib,'resume_stop_line').value=stop_line
   for i in range(3):phases[i]=0
   C.c_uint32.in_dll(lib,'ml_clock').value=0;C.c_uint8.in_dll(lib,'ml_pending').value=0
   lib.ProbeLoad((C.c_uint8*len(before)).from_buffer_copy(before),firmware,(C.c_uint8*len(card)).from_buffer_copy(card),key,int(row['sp']))
   lib.CPUExecute(int(row['pc']),int(row['a']),int(row['x']),int(row['y']),3000000);lib.ProbeSave(output)
   assert C.c_uint16.in_dll(lib,'ProbePC').value==0xd805 and phases[2],('resume did not complete',row,key,hex(C.c_uint16.in_dll(lib,'ProbePC').value))
   run.graphics_cycles=C.c_uint32.in_dll(lib,'ml_clock').value
   return bytes(output),list(phases)
  run.provenance=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),cpu_source_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest(),mode='Original complete instructions including actual HGR reads/writes;65C02 timing adjustments.')
  yield run

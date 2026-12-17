"""Optional original-code work oracle for native FLOAT timing development.

It executes original instructions, not a replay of recorded tick periods.
The original ROM/capture and sibling CPU source are development inputs only.
"""
import ctypes as C,hashlib,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from probe_raft_interpreter import ROOT,PRELUDE,cpu_parts
from analyze_reference_tas import variables

@contextmanager
def original_clock():
 cpu=ROOT.parent/'UzePOKEY/Pokey6502.c';prefix,body=cpu_parts(cpu.read_text())
 prelude=PRELUDE+'\nu32 phase_clock[4],ml_clock,ml_start;u16 ml_return;u8 ml_pending;u32 ml_hist[3072];\n'
 body=body.replace('u8 quit = 0;', 'u8 quit = 0,previous_pending=0;u16 previous_pc=0;u32 previous_cycle=0;')
 body=body.replace('while (!quit) {','''while (!quit) {
        if(previous_pending && previous_pc>=0x3000u && previous_pc<0x3c00u)ml_hist[previous_pc-0x3000u]+=current_cycle-previous_cycle;
        ProbeCycles=current_cycle;ProbePC=pc;
        if(ml_pending && pc==ml_return){ml_clock+=current_cycle-ml_start;ml_pending=0;}
        if(!ml_pending && (pc==0x37fau || pc==0x36ccu)){
            ml_return=(u16)(st_ram[(u8)(sp+1u)]|((u16)st_ram[(u8)(sp+2u)]<<8))+1u;
            ml_start=current_cycle;ml_pending=1;
        }
        previous_pending=ml_pending;previous_pc=pc;previous_cycle=current_cycle;
        if(pc==0xd805){
            u16 line=(u16)zp_ram[0x75]|((u16)zp_ram[0x76]<<8);
            u16 pointer=(u16)zp_ram[0xb8]|((u16)zp_ram[0xb9]<<8);
            if(pointer>=513u && pointer<0xc000u && memory[pointer-1u]==(u8)line && memory[pointer]==(u8)(line>>8)){
                if(line==1090u && !phase_clock[0])phase_clock[0]=current_cycle;
                if(line==1140u && !phase_clock[1])phase_clock[1]=current_cycle;
                if(line==1115u && !phase_clock[3])phase_clock[3]=current_cycle;
                if(line==1170u || line==900u || line==950u){phase_clock[2]=current_cycle;break;}
            }
        }
''')
 prelude=prelude.replace('if(address<256)return zp_ram[address];','if(address>=0x4000 && address<0x6000)return 0;\n if(address<256)return zp_ram[address];').replace('if(address<256){zp_ram[address]=value;return;}','if(address>=0x4000 && address<0x6000)return;\n if(address<256){zp_ram[address]=value;return;}')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with tempfile.TemporaryDirectory(prefix='oregon-work-oracle-') as d:
  src=Path(d)/'oracle.c';so=Path(d)/'oracle.so';src.write_text(prelude+prefix+body)
  subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC',str(src),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32]
  phases=(C.c_uint32*4).in_dll(lib,'phase_clock');output=(C.c_uint8*49152)();firmware=(C.c_uint8*len(rom)).from_buffer_copy(rom)
  def run(before,card,row,key):
   for i in range(4):phases[i]=0
   hist=(C.c_uint32*3072).in_dll(lib,'ml_hist');C.memset(C.addressof(hist),0,C.sizeof(hist))
   C.c_uint32.in_dll(lib,'ml_clock').value=0;C.c_uint8.in_dll(lib,'ml_pending').value=0
   lib.ProbeLoad((C.c_uint8*len(before)).from_buffer_copy(before),firmware,(C.c_uint8*len(card)).from_buffer_copy(card),key,int(row['sp']))
   lib.CPUExecute(0xd805,int(row['a']),int(row['x']),int(row['y']),2000000);lib.ProbeSave(output)
   assert C.c_uint16.in_dll(lib,'ProbePC').value==0xd805 and phases[2],('body did not complete',row,key)
   run.graphics_hist=list(hist)
   run.graphics_cycles=C.c_uint32.in_dll(lib,'ml_clock').value
   return bytes(output),list(phases)
  run.provenance=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),cpu_source_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest(),mode='Original full instructions,65C02 timing adjustments; elided HGR values already checked to preserve source work paths.')
  yield run

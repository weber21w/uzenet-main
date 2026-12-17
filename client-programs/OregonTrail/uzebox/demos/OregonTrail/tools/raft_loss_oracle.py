"""Development-only original FLOAT loss rolling and full player timing."""
import ctypes as C,hashlib,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from probe_raft_interpreter import ROOT,PRELUDE,cpu_parts
@contextmanager
def loss_clock():
 cpu=ROOT.parent/'UzePOKEY/Pokey6502.c';prefix,body=cpu_parts(cpu.read_text())
 prelude=PRELUDE+'\nu8 stop_at_740;u16 loss_random_calls;u32 loss_phase[3],note_start[96],note_end[96];u8 note_pitch[96],note_duration[96],note_count,note_pending;u16 note_return;\n'
 body=body.replace('while (!quit) {','''while (!quit) {
        ProbeCycles=current_cycle;ProbePC=pc;
        if(pc==0xefaeu)loss_random_calls++;
        if(note_pending && pc==note_return){note_end[note_count-1u]=current_cycle;note_pending=0;}
        if(pc==0x7f2bu && !note_pending && note_count<96u){
            note_return=(u16)(st_ram[(u8)(sp+1u)]|((u16)st_ram[(u8)(sp+2u)]<<8))+1u;
            note_start[note_count]=current_cycle;note_pitch[note_count]=a;note_duration[note_count]=y;note_count++;note_pending=1;
        }
        if(pc==0xd805){
            u16 line=(u16)zp_ram[0x75]|((u16)zp_ram[0x76]<<8);
            if(line==740u && !loss_phase[0]){loss_phase[0]=current_cycle;if(stop_at_740)break;}
            if(line==750u){loss_phase[1]=current_cycle;break;}
            if(line==960u || line==800u){loss_phase[2]=current_cycle;break;}
        }
''')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with tempfile.TemporaryDirectory(prefix='oregon-loss-oracle-') as d:
  src=Path(d)/'oracle.c';so=Path(d)/'oracle.so';src.write_text(prelude+prefix+body);subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC',str(src),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32];phases=(C.c_uint32*3).in_dll(lib,'loss_phase');out=(C.c_uint8*49152)();firmware=(C.c_uint8*len(rom)).from_buffer_copy(rom)
  def run(before,card,row,key=0,stop_roll=False):
   C.c_uint8.in_dll(lib,'stop_at_740').value=int(stop_roll)
   for i in range(3):phases[i]=0
   C.c_uint16.in_dll(lib,'loss_random_calls').value=0;C.c_uint8.in_dll(lib,'note_count').value=0;C.c_uint8.in_dll(lib,'note_pending').value=0
   lib.ProbeLoad((C.c_uint8*len(before)).from_buffer_copy(before),firmware,(C.c_uint8*len(card)).from_buffer_copy(card),key,int(row['sp']))
   lib.CPUExecute(int(row.get('pc',0xd805)),int(row['a']),int(row['x']),int(row['y']),8000000);lib.ProbeSave(out)
   assert C.c_uint16.in_dll(lib,'ProbePC').value==0xd805 and (phases[1] or phases[2] or (stop_roll and phases[0])),('loss did not finish',row,hex(C.c_uint16.in_dll(lib,'ProbePC').value))
   n=C.c_uint8.in_dll(lib,'note_count').value;starts=(C.c_uint32*96).in_dll(lib,'note_start');ends=(C.c_uint32*96).in_dll(lib,'note_end');pitches=(C.c_uint8*96).in_dll(lib,'note_pitch');durations=(C.c_uint8*96).in_dll(lib,'note_duration')
   run.random_calls=C.c_uint16.in_dll(lib,'loss_random_calls').value
   run.notes=[dict(start=starts[i],end=ends[i],pitch=pitches[i],duration=durations[i]) for i in range(n)]
   return bytes(out),list(phases)
  run.provenance=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),cpu_source_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest(),mode='Full original instructions/RNG/strings/player,65C02 timing adjustments, no guest code patches.')
  yield run

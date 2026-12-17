"""Development-only original900 final-picture and pre-disk observer."""
import ctypes as C,hashlib,subprocess,tempfile
from contextlib import contextmanager
from probe_raft_interpreter import ROOT,PRELUDE,cpu_parts
@contextmanager
def landing_clock():
 cpu=ROOT.parent/'UzePOKEY/Pokey6502.c';prefix,body=cpu_parts(cpu.read_text())
 prelude=PRELUDE+'''
typedef struct {u32 start,end;u16 x,y;u8 hgr[7680],dpb[48];} GlideStep;
GlideStep glide_steps[20];u8 glide_count,glide_active;u16 glide_return;u32 glide_terminal;
void GlideSaveCard(u8 *out){memcpy(out,lc,16384);}
'''
 body=body.replace('while (!quit) {','''while (!quit) {
        ProbeCycles=current_cycle;ProbePC=pc;
        if(glide_active && pc==glide_return){
            GlideStep *s=&glide_steps[glide_count-1u];s->end=current_cycle;
            for(u16 y=0;y<192;y++)for(u16 x=0;x<40;x++)s->hgr[y*40+x]=memory[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x];
            memcpy(s->dpb,memory+0x3a85,48);glide_active=0;
        }
        if(pc==0x37fau && !glide_active && glide_count<20u){
            GlideStep *s=&glide_steps[glide_count++];s->start=current_cycle;
            s->x=memory[0x3bcb]|((u16)memory[0x3bcc]<<8);s->y=memory[0x3bcd]|((u16)memory[0x3bce]<<8);
            glide_return=(u16)(st_ram[(u8)(sp+1u)]|((u16)st_ram[(u8)(sp+2u)]<<8))+1u;glide_active=1;
        }
        if(pc==0xd805 && zp_ram[0x75]==(33000u&255u) && zp_ram[0x76]==(33000u>>8)){glide_terminal=current_cycle;break;}
''')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with tempfile.TemporaryDirectory(prefix='oregon-landing-oracle-')as d:
  from pathlib import Path
  src=Path(d)/'oracle.c';so=Path(d)/'oracle.so';src.write_text(prelude+prefix+body);subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC',str(src),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32];lib.GlideSaveCard.argtypes=[B]
  output=(C.c_uint8*49152)();card_out=(C.c_uint8*16384)();firmware=(C.c_uint8*len(rom)).from_buffer_copy(rom)
  class Step(C.Structure):_fields_=[('start',C.c_uint32),('end',C.c_uint32),('x',C.c_uint16),('y',C.c_uint16),('hgr',C.c_uint8*7680),('dpb',C.c_uint8*48)]
  def run(before,card,row):
   C.c_uint8.in_dll(lib,'glide_count').value=0;C.c_uint8.in_dll(lib,'glide_active').value=0;C.c_uint32.in_dll(lib,'glide_terminal').value=0
   lib.ProbeLoad((C.c_uint8*len(before)).from_buffer_copy(before),firmware,(C.c_uint8*len(card)).from_buffer_copy(card),0,int(row['sp']));lib.CPUExecute(int(row.get('pc',0xd805)),int(row['a']),int(row['x']),int(row['y']),8000000);lib.ProbeSave(output)
   terminal=C.c_uint32.in_dll(lib,'glide_terminal').value;assert terminal and not C.c_uint8.in_dll(lib,'glide_active').value,('landing did not reach33000',hex(C.c_uint16.in_dll(lib,'ProbePC').value))
   steps=(Step*20).in_dll(lib,'glide_steps');run.steps=[dict(start=s.start,end=s.end,x=s.x,y=s.y,hgr=bytes(s.hgr).hex(),dpb=bytes(s.dpb).hex())for s in steps[:C.c_uint8.in_dll(lib,'glide_count').value]];lib.GlideSaveCard(card_out);run.card=bytes(card_out)
   return bytes(output),terminal
  run.provenance=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),cpu_source_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest(),scope='Original full900 instructions with actual HGR writes/DPB,65C02 timing adjustments; no guest-code patches or elided video.')
  yield run

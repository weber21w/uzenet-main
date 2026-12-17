"""Development-only original loss-window construction through input polling."""
import ctypes as C,hashlib,subprocess,tempfile
from contextlib import contextmanager
from pathlib import Path
from probe_raft_interpreter import ROOT,PRELUDE,cpu_parts
@contextmanager
def dialog_clock():
 cpu=ROOT.parent/'UzePOKEY/Pokey6502.c';prefix,body=cpu_parts(cpu.read_text())
 prelude=PRELUDE.replace('static u8 CPUPeekByte', 'u32 gui_ready_cycles,gui_phase[4];u16 gui_ready_pc,gui_stop_line;u8 gui_stop,gui_key,gui_clears,gui_accept,gui_a,gui_x,gui_y,gui_sp;\nstatic u8 CPUPeekByte')
 prelude=prelude.replace('if(address==0xc000)return keyboard;','if(address==0xc000){if(zp_ram[0x75]==(30000u&255u) && zp_ram[0x76]==(30000u>>8) && !gui_ready_pc){gui_ready_pc=ProbePC;gui_ready_cycles=ProbeCycles;gui_key=keyboard;gui_stop=1;}return keyboard;}')
 prelude=prelude.replace('if(address==0xc010){keyboard&=127;', 'if(address==0xc010){gui_clears++;keyboard&=127;')
 prelude+='\nvoid DialogSaveCard(u8 *out){memcpy(out,lc,16384); }\n'
 prelude+='''
typedef struct {u32 start,end,writes;u16 x,y,pc;u8 ch;} DialogCharacter;
DialogCharacter gui_chars[512];u16 gui_char_count,gui_char_return;u8 gui_char_active;
typedef struct {u32 start,end,writes;u16 pc;} DialogOperation;
DialogOperation gui_ops[64];u16 gui_op_count,gui_op_return;u8 gui_op_active;
typedef struct {u32 start,end;u16 pc;u8 hgr[7680];} DialogProgress;
DialogProgress gui_progress[64];u16 gui_progress_count;
static u8 gui_previous[7680];
void GuiReset(void){
 gui_progress_count=0;
 for(u16 y=0;y<192;y++)for(u16 x=0;x<40;x++)gui_previous[y*40+x]=memory[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x];
}
static void GuiRecord(u32 start,u32 end,u16 pc){
 if(gui_progress_count>=64)return;
 DialogProgress *c=&gui_progress[gui_progress_count];c->start=start;c->end=end;c->pc=pc;
 for(u16 y=0;y<192;y++)for(u16 x=0;x<40;x++)c->hgr[y*40+x]=memory[0x4000+((y&7)<<10)+(((y>>3)&7)<<7)+(y>>6)*40+x];
 if(memcmp(c->hgr,gui_previous,7680)){memcpy(gui_previous,c->hgr,7680);gui_progress_count++;}
}
'''
 prelude=prelude.replace('if(address<0xc000)memory[address]=value;', 'if(address>=0x4000 && address<0x6000)gui_hgr_writes++;if(address<0xc000)memory[address]=value;')
 # Declare the write counter before the memory callback that uses it.
 prelude=prelude.replace('static void CPUPokeByte', 'u32 gui_hgr_writes,gui_write_pc[65536];\nstatic void CPUPokeByte')
 prelude=prelude.replace('gui_hgr_writes++;', 'gui_hgr_writes++,gui_write_pc[ProbePC]++;')
 body=body.replace('while (!quit) {','''while (!quit) {
        ProbeCycles=current_cycle;ProbePC=pc;
        if(gui_accept && gui_ready_pc && pc==0xd823u){gui_a=a;gui_x=x;gui_y=y;gui_sp=sp;break;}
        if(gui_stop && gui_accept){gui_stop=0;keyboard=0xa0u;}
        if(gui_stop)break;
        if(gui_op_active && pc==gui_op_return){
            DialogOperation *c=&gui_ops[gui_op_count-1u];c->end=current_cycle;c->writes=gui_hgr_writes-c->writes;GuiRecord(c->start,c->end,c->pc);gui_op_active=0;
        }
        if((pc==0xf457u || pc==0xf53au || pc==0x76a9u) && !gui_op_active && gui_op_count<64u){
            DialogOperation *c=&gui_ops[gui_op_count++];c->start=current_cycle;c->writes=gui_hgr_writes;c->pc=pc;
            gui_op_return=(u16)(st_ram[(u8)(sp+1u)]|((u16)st_ram[(u8)(sp+2u)]<<8))+1u;gui_op_active=1;
        }
        if(gui_char_active && pc==gui_char_return){
            DialogCharacter *c=&gui_chars[gui_char_count-1u];c->end=current_cycle;c->writes=gui_hgr_writes-c->writes;if(c->writes)GuiRecord(c->start,c->end,c->pc);gui_char_active=0;
        }
        if(pc==0x6115u && !gui_char_active && gui_char_count<512u){
            DialogCharacter *c=&gui_chars[gui_char_count++];
            c->start=current_cycle;c->writes=gui_hgr_writes;c->ch=a&127u;
            c->x=memory[0x300]|((u16)memory[0x301]<<8);c->y=memory[0x302];c->pc=pc;
            gui_char_return=(u16)(st_ram[(u8)(sp+1u)]|((u16)st_ram[(u8)(sp+2u)]<<8))+1u;gui_char_active=1;
        }
        if(pc==0xd805){
            u16 line=(u16)zp_ram[0x75]|((u16)zp_ram[0x76]<<8);
            if(gui_stop_line && line==gui_stop_line){gui_ready_pc=pc;gui_ready_cycles=current_cycle;gui_stop=1;break;}
            if(line==800u && !gui_phase[0])gui_phase[0]=current_cycle;
            if(line==810u && !gui_phase[1])gui_phase[1]=current_cycle;
            if(line==41100u && !gui_phase[2])gui_phase[2]=current_cycle;
            if(line==30000u && !gui_phase[3])gui_phase[3]=current_cycle;
        }
''')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with tempfile.TemporaryDirectory(prefix='oregon-dialog-oracle-') as d:
  src=Path(d)/'oracle.c';so=Path(d)/'oracle.so';src.write_text(prelude+prefix+body);subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC',str(src),'-o',str(so)],check=True)
  lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32];out=(C.c_uint8*49152)();firmware=(C.c_uint8*len(rom)).from_buffer_copy(rom);phases=(C.c_uint32*4).in_dll(lib,'gui_phase')
  card_out=(C.c_uint8*16384)();lib.DialogSaveCard.argtypes=[B]
  def run(before,card,row,key=0,stop_line=0,accept=False):
   C.c_uint8.in_dll(lib,'gui_accept').value=int(accept)
   C.c_uint16.in_dll(lib,'gui_stop_line').value=stop_line
   for i in range(4):phases[i]=0
   for n,t in (('gui_ready_cycles',C.c_uint32),('gui_ready_pc',C.c_uint16),('gui_stop',C.c_uint8),('gui_key',C.c_uint8),('gui_clears',C.c_uint8)):t.in_dll(lib,n).value=0
   for n,t in (('gui_char_count',C.c_uint16),('gui_char_return',C.c_uint16),('gui_char_active',C.c_uint8),('gui_hgr_writes',C.c_uint32)):t.in_dll(lib,n).value=0
   for n,t in (('gui_op_count',C.c_uint16),('gui_op_return',C.c_uint16),('gui_op_active',C.c_uint8)):t.in_dll(lib,n).value=0
   write_pc=(C.c_uint32*65536).in_dll(lib,'gui_write_pc');C.memset(C.addressof(write_pc),0,C.sizeof(write_pc))
   lib.ProbeLoad((C.c_uint8*len(before)).from_buffer_copy(before),firmware,(C.c_uint8*len(card)).from_buffer_copy(card),key,int(row['sp']))
   lib.GuiReset()
   lib.CPUExecute(int(row.get('pc',0xd805)),int(row['a']),int(row['x']),int(row['y']),8000000);lib.ProbeSave(out)
   assert C.c_uint8.in_dll(lib,'gui_stop').value or (accept and C.c_uint16.in_dll(lib,'ProbePC').value==0xd823),('dialog did not reach keyboard poll',row,hex(C.c_uint16.in_dll(lib,'ProbePC').value))
   lib.DialogSaveCard(card_out);run.card=bytes(card_out)
   if accept:run.accepted_row=dict(pc=0xd823,**{n:C.c_uint8.in_dll(lib,'gui_'+n).value for n in ('a','x','y','sp')})
   run.poll_key=C.c_uint8.in_dll(lib,'gui_key').value;run.key_clears=C.c_uint8.in_dll(lib,'gui_clears').value
   run.poll_pc=C.c_uint16.in_dll(lib,'gui_ready_pc').value
   class Character(C.Structure):_fields_=[('start',C.c_uint32),('end',C.c_uint32),('writes',C.c_uint32),('x',C.c_uint16),('y',C.c_uint16),('pc',C.c_uint16),('ch',C.c_uint8)]
   chars=(Character*512).in_dll(lib,'gui_chars');run.characters=[{n:getattr(c,n) for n,_ in Character._fields_} for c in chars[:C.c_uint16.in_dll(lib,'gui_char_count').value]]
   run.write_pcs={hex(i):n for i,n in enumerate(write_pc) if n}
   class Operation(C.Structure):_fields_=[('start',C.c_uint32),('end',C.c_uint32),('writes',C.c_uint32),('pc',C.c_uint16)]
   ops=(Operation*64).in_dll(lib,'gui_ops');run.operations=[{n:getattr(c,n) for n,_ in Operation._fields_} for c in ops[:C.c_uint16.in_dll(lib,'gui_op_count').value]]
   class Progress(C.Structure):_fields_=[('start',C.c_uint32),('end',C.c_uint32),('pc',C.c_uint16),('hgr',C.c_uint8*7680)]
   ps=(Progress*64).in_dll(lib,'gui_progress');run.progress=[dict(start=c.start,end=c.end,pc=c.pc,hgr=bytes(c.hgr).hex()) for c in ps[:C.c_uint16.in_dll(lib,'gui_progress_count').value]]
   return bytes(out),list(phases)+[C.c_uint32.in_dll(lib,'gui_ready_cycles').value]
  run.provenance=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),cpu_source_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest(),scope='Full original GUI/text instructions and HGR reads/writes,65C02 timing adjustments; no guest code or I/O wait patches.')
  yield run

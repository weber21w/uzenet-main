"""Development-only execution of original END/WIN scoring statements."""
import ctypes as C,hashlib,subprocess,tempfile
from contextlib import contextmanager
from probe_raft_interpreter import ROOT,PRELUDE,cpu_parts

def line_address(raw,line):
 p=0x801
 for _ in range(2048):
  following=int.from_bytes(raw[p:p+2],'little');number=int.from_bytes(raw[p+2:p+4],'little')
  if number==line:return p
  assert p<following<0xc000,('missing source line',line,p,following)
  p=following
 raise AssertionError(('missing source line',line))

def enter_line(raw,line):
 b=bytearray(raw);p=line_address(b,line);b[0x75:0x77]=line.to_bytes(2,'little');b[0xb8:0xba]=(p+3).to_bytes(2,'little');return b

@contextmanager
def score_rules():
 cpu=ROOT.parent/'UzePOKEY/Pokey6502.c';prefix,body=cpu_parts(cpu.read_text());prelude=PRELUDE+'\nu16 score_stop1,score_stop2,score_stop_ptr;u8 score_stopped;\n'
 # Supply an actual SPACE latch response after the source clears its latch.
 prelude=prelude.replace('if(address==0xc000)return keyboard;', 'if(address==0xc000)return (zp_ram[0x75]==(30000u&255u)&&zp_ram[0x76]==(30000u>>8))?0xa0u:keyboard;')
 body=body.replace('while (!quit) {','''while (!quit) {
        ProbeCycles=current_cycle;ProbePC=pc;
        if(pc==0xd805){u16 line=zp_ram[0x75]|((u16)zp_ram[0x76]<<8);
            if(line==score_stop1 || (score_stop2 && line==score_stop2) || (score_stop_ptr && (zp_ram[0xb8]|((u16)zp_ram[0xb9]<<8))==score_stop_ptr)){score_stopped=1;break;}
        }
''')
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with tempfile.TemporaryDirectory(prefix='oregon-score-rules-')as d:
  from pathlib import Path
  src=Path(d)/'source.c';so=Path(d)/'source.so';src.write_text(prelude+prefix+body);subprocess.run(['cc','-O2','-std=c99','-shared','-fPIC',str(src),'-o',str(so)],check=True);lib=C.CDLL(str(so));B=C.POINTER(C.c_uint8);lib.ProbeLoad.argtypes=[B,B,B,C.c_uint8,C.c_uint8];lib.ProbeSave.argtypes=[B];lib.CPUExecute.argtypes=[C.c_uint16,C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint32];output=(C.c_uint8*49152)();firmware=(C.c_uint8*len(rom)).from_buffer_copy(rom)
  def run(raw,card,stop1,stop2=0,row=None,stop_ptr=0):
   row=row or dict(pc=0xd805,a=0,x=0,y=0,sp=248);C.c_uint16.in_dll(lib,'score_stop_ptr').value=stop_ptr;C.c_uint16.in_dll(lib,'score_stop1').value=stop1;C.c_uint16.in_dll(lib,'score_stop2').value=stop2;C.c_uint8.in_dll(lib,'score_stopped').value=0
   lib.ProbeLoad((C.c_uint8*len(raw)).from_buffer_copy(raw),firmware,(C.c_uint8*len(card)).from_buffer_copy(card),0,int(row['sp']));lib.CPUExecute(int(row.get('pc',0xd805)),int(row['a']),int(row['x']),int(row['y']),5000000);lib.ProbeSave(output);assert C.c_uint8.in_dll(lib,'score_stopped').value,('scoring source did not complete',hex(C.c_uint16.in_dll(lib,'ProbePC').value));return bytes(output)
  run.provenance=dict(cpu_source_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest(),rom_sha256=hashlib.sha256(rom).hexdigest(),scope='Unmodified original END50050 and WIN130/140/305/625 instructions; synthetic boundary inputs and source-line entry pointers, actual keyboard SPACE response, no guest opcode/math patches. No timing claims.')
  yield run

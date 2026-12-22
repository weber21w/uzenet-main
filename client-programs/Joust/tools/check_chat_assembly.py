"""Compare the actual AVR chat decoder against its retained C reference."""
import argparse,re,subprocess,json,os,socket,time
from emulator_api import Api
from stack_probe import StackProbe
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--build-dir',type=Path,required=True)
runners=p.add_mutually_exclusive_group(required=True)
runners.add_argument('--runner',type=Path)
runners.add_argument('--emulator',type=Path)
p.add_argument('--stack-guard',type=int,choices=range(1,129))
a=p.parse_args()
if a.emulator and a.stack_guard is None:p.error('--emulator requires --stack-guard')
b=a.build_dir;b.mkdir(parents=True,exist_ok=True)
front=(ROOT/'joust_frontend.c').read_text()
glyph=re.search(r'__attribute__\(\(noinline\)\) u8 JoustFrontendGlyph\(u8 c\)\{.*?\n\}',front,re.S)[0].replace('JoustFrontendGlyph','RefGlyph')
chat=(ROOT/'joust_chat.c').read_text()
receive=chat[chat.index('void JoustChat_Receive('):chat.index('\nvoid JoustChat_Frame')].replace('JoustChat_Receive','RefReceive').replace('JoustFrontendGlyph','RefGlyph')
frame=chat[chat.index('void JoustChat_Frame('):chat.rindex('\n#endif\n#endif')].replace('JoustChat_Frame','RefFrame')
op=chat[chat.index('u8 JoustChat_Op('):chat.index('\nvoid JoustChat_Receive')].replace('JoustChat_Op','RefOp')
ref=b/'chat_reference.c';ref.write_text('#include "joust_chat.h"\n#include <string.h>\n#include <avr/pgmspace.h>\nextern u8 joust_frontend_mode;\nextern u16 GetVsyncCounter(void);\nextern const u8 JoustUzeboxTileBankBgRemap[] PROGMEM;\n#define VISIBLE 128u\n#define COUNT 31u\n#define NEXT 128u\n#define READY 64u\n'+glyph+'\n'+receive+'\n'+frame+'\n'+op+'\n')
elf=b/'chat_check.elf';hx=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-I'+str(ROOT),'-I'+str(ROOT/'include'),str(ROOT/'tests/native_chat_avr.c'),str(ref),str(ROOT/'tools/native_chat_avr.S'),'-o',str(elf)],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hx)],check=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
report=dict(glyph_cases=256,decoder_cases=105472,frame_op_cases=131072,parity=True)
if a.runner:
 run=subprocess.run([str(a.runner),str(hx),str(sym['chat_result']),'critical',str(dump)],capture_output=True,text=True)
 print(run.stdout,end='',flush=True)
 if run.returncode:
  mem=dump.read_bytes() if dump.exists() else bytes(4096)
  raise AssertionError((run.stderr,mem[sym['chat_error']&4095],int.from_bytes(mem[sym['chat_cases']&4095:(sym['chat_cases']&4095)+4],'little')))
else:
 config=b/'config.cfg'
 config.write_text('ResidentBootloader=0\nAudioMasterVolume=0\n')
 with socket.socket() as sock:
  sock.bind(('127.0.0.1',0))
  port=sock.getsockname()[1]
 api=None
 with (b/'emulator.log').open('w') as log:
  proc=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(config.resolve()),
                         '--api-port',str(port),str(hx.resolve())],cwd=b,
                        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
  try:
   for _ in range(150):
    try:
     api=Api(port,False)
     break
    except OSError:
     time.sleep(.1)
   assert api is not None
   # Measure the same 177-byte stack window as the production ROM. The
   # fixture has a larger free region and cannot write it in one API request.
   assert max(sym['_end'],sym['joust_chat']+26)<=0x80104f
   sym['_end']=0x80104f
   probe=StackProbe(api,sym,a.stack_guard)
   result_addr=sym['chat_result']&4095
   api.command(f'WATCH SET 2 SRAM W {result_addr}')
   api.command('RESUME')
   api.wait()
   hit=api.command('WATCH HIT CLEAR')
   assert hit['hit'] and hit['slot']==2 and hit['addr']==result_addr,hit
   assert api.memory('SRAM',result_addr,1)==b'\xa5',api.memory('SRAM',sym['chat_error'],1)
   report['stack_probe']=probe.result()
  finally:
   if api is not None:api.close()
   proc.terminate()
   proc.wait(timeout=10)
(b/'chat-assembly.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)

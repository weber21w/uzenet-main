"""Execute the loader's assembled header guards against every real map header."""
from pathlib import Path
import argparse,hashlib,json,re,struct,subprocess,socket,time
from check import ROOT,TC,Emu
args=argparse.ArgumentParser();args.add_argument('--midi',action='store_true');args.add_argument('--pipeline',action='store_true');options=args.parse_args();pipeline=options.pipeline
workprefix='.resident-network-pipeline-map' if pipeline else '.resident-network-map'
if options.midi:workprefix='.resident-midi-network-pipeline-map'
slot=0x1400 if options.midi else 0x2000
database=0x0e16 if options.midi else 0x0e24
count=30 if options.midi else 29
out=ROOT/f'build/resident-network/header-native-{time.time_ns()}';out.mkdir()
cases=[]
for m in range(count):
 h=bytearray((ROOT/f'{workprefix}{m}/resident.bin').read_bytes()[slot+8:slot+24])
 cases.append((m,1,bytes(h)))
 for offset,value in [(0,0x25),(2,0),(6,0),(5,slot//256-1),(11,(slot//2)//256-1),(13,0x78),(14,(m+1)%count),(15,2)]:
  bad=h.copy();bad[offset]=value
  if bad!=h:cases.append((m,0,bytes(bad)))
 bad=h.copy();struct.pack_into('<H',bad,8,0x1041);cases.append((m,0,bytes(bad)))
 # Exact F000 end is legal; crossing by one byte is forbidden.
 size=struct.unpack_from('<H',h,2)[0]-struct.unpack_from('<H',h,0)[0]
 for extra,valid in [(0,1),(1,0)]:
  edge=h.copy();struct.pack_into('<H',edge,4,0xf000-size+extra);cases.append((m,valid,bytes(edge)))
source=(ROOT/'resident/loader.S').read_text()
body=source[source.index('MbResidentValidateHeader:'):source.index('\nMbResidentCompare:')]
# The actual routine returns no status; change only its success/error epilogues.
body=body[:body.rindex('\n ret')]
body=body+'\n ldi r24,1\n ret\n.Lbad_metadata:\n clr r24\n ret\n'
macro=source[source.index('.macro fail'):source.index('.section .mbresident.text')]
asm=f'#include <avr/io.h>\n.equ MB_DATA_BASE,{database}\n.equ SLOT,{slot}\n.set HEADER,header\n'+macro+'\n.text\n.global MbResidentValidateHeader\n'+body
(out/'guards.S').write_text(asm)
rows=',\n'.join('{'+str(m)+','+str(ok)+',{'+','.join(str(x)for x in h)+'}}'for m,ok,h in cases)
c='''#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
uint8_t header[16],mb_resident_target;
volatile uint16_t failed_case=65535,completed;
extern uint8_t MbResidentValidateHeader(void);
struct Test {uint8_t map,valid,h[16];};
static const struct Test tests[] PROGMEM={'''+rows+'''};
void __attribute__((noinline)) NativeDone(void){asm volatile("nop");}
int main(void){for(uint16_t i=0;i<sizeof(tests)/sizeof(tests[0]);i++){
 memcpy_P(header,tests[i].h,16);mb_resident_target=pgm_read_byte(&tests[i].map);
 if(MbResidentValidateHeader()!=pgm_read_byte(&tests[i].valid)){failed_case=i;break;}
 ++completed;
}NativeDone();for(;;){}}
'''
(out/'test.c').write_text(c)
subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-Os',out/'test.c',out/'guards.S','-o',out/'test.elf'],check=True)
subprocess.run([TC/'avr-objcopy','-O','ihex',out/'test.elf',out/'test.hex'],check=True)
nm=subprocess.check_output([TC/'avr-nm','-n',out/'test.elf'],text=True)
sy={n:int(v,16)for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
cfg=out/'guest.cfg';cfg.write_text('Version=1\nResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
with (out/'emulator.log').open('w')as log:
 child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],stdout=log,stderr=subprocess.STDOUT)
 e=None
 try:
  for _ in range(200):
   try:e=Emu(port);break
   except ConnectionRefusedError:time.sleep(.05)
  assert e is not None
  e.cmd('LOAD_ROM WAIT '+str(out/'test.hex'));e.cmd(f'RUN_TO {sy["NativeDone"]//2}');e.wait()
  failed=int.from_bytes(e.read(sy,'failed_case',2),'little');completed=int.from_bytes(e.read(sy,'completed',2),'little')
  report={'loader_sha256':hashlib.sha256(source.encode()).hexdigest(),'passed':failed==65535 and completed==len(cases),'cases':len(cases),'completed':completed,'failed_case':failed}
  (out/'verification.json').write_text(json.dumps(report,indent=2))
  assert report['passed'],report
  print('PASS actual AVR loader header guards:',completed,'valid/boundary/corrupt cases')
 finally:
  if e is not None:e.cmd('QUIT');e.s.close()
  else:child.terminate()
  child.wait(timeout=10)

"""Run the actual sprite-bank loader's guards/CRC/addresses in an owned AVR."""
from pathlib import Path
import binascii,hashlib,json,re,socket,subprocess,time
from check import ROOT,TC,Emu
out=ROOT/f'build/midi-sprite-guards-{time.time_ns()}';out.mkdir()
source=(ROOT/'resident/loader.S').read_text()
start=source.index('MbResidentLoadSprites:');body=source[start:source.index('\n#endif',start)]
assert body.rstrip().endswith('ret');body=body.rstrip()[:-3]+'ldi r24,1\n ret\n'
crc=source[source.index('MbResidentCrc:'):source.index('\n#if MB_NET_TEST',source.index('MbResidentCrc:'))]
macro=source[source.index('.macro fail'):source.index('.section .mbresident.text')]
asm='#include <avr/io.h>\n.set DATA,test_data\n.set META,test_meta\n.set FS,test_fs\n.set ORIGINAL,test_original\n'+macro+'\n.text\n'
asm+='''.global NativeCheck
NativeCheck:
.irp r,13,14,15,16,17
 push r\r
.endr
 call MbResidentLoadSprites
.irp r,17,16,15,14,13
 pop r\r
.endr
 ret
.Lbad_metadata:
 clr r24
 ret
.Lbad_crc:
 clr r24
 ret
MbResidentSetBuffer:
 ret
MbResidentSeek:
 sts seek_lo,r22
 sts seek_hi,r23
 ret
'''.replace('r\r','r\\r')+body+'\n'+crc
(out/'loader.S').write_text(asm)
payload=bytes((i*37+i//256+11)&255 for i in range(15*512))
cases=[]
for n in range(1,16):
 crc16=binascii.crc_hqx(payload[:n*512],0xffff)
 cases.extend([(n,1,crc16,1),(n,1,crc16^1,0)])
for count,fmt in [(0,1),(16,1),(255,1),(1,0),(1,2),(15,255)]:cases.append((count,fmt,0,0))
rows=','.join('{'+','.join(map(str,row))+'}'for row in cases)
c='''#include <stdint.h>
#include <avr/pgmspace.h>
#include <string.h>
uint8_t test_data[512],test_meta[512],test_fs[23],test_original[23];
uint8_t seek_lo,seek_hi,sector_no,write_calls,invalid_write;
volatile uint16_t completed,failed_case=65535;
extern uint8_t NativeCheck(void);
const uint8_t payload[] PROGMEM={PAYLOAD};
struct Case {uint8_t n,fmt;uint16_t crc;uint8_t valid;};
const struct Case cases[] PROGMEM={CASES};
void MbResidentRead(void){memcpy_P(test_data,payload+(uint16_t)sector_no*512,512);}
void MbResidentNext(void){++sector_no;}
void SpiRamWriteFrom(uint8_t bank,uint16_t addr,const void *src,uint16_t len){
 if(bank!=1 || addr!=(uint16_t)(0xd100+(uint16_t)sector_no*512) || len!=512 || src!=test_data) invalid_write=1;
 ++write_calls;
}
void __attribute__((noinline)) NativeDone(void){asm volatile("nop");}
int main(void){
 for(uint16_t i=0;i<sizeof(cases)/sizeof(cases[0]);i++){
  struct Case c;memcpy_P(&c,cases+i,sizeof c);
  memset(test_meta,0,sizeof test_meta);test_meta[8]=100;test_meta[10]=c.n;test_meta[11]=c.fmt;test_meta[12]=c.crc;test_meta[13]=c.crc>>8;
  sector_no=write_calls=invalid_write=seek_lo=seek_hi=0;
  uint8_t valid=NativeCheck();
  uint8_t expected_writes=(c.n>=1 && c.n<=15 && c.fmt==1)?c.n:0;
  if(valid!=c.valid || invalid_write || write_calls!=expected_writes || (expected_writes && (seek_lo!=100 || seek_hi))){failed_case=i;break;}
  ++completed;
 }
 NativeDone();for(;;){}
}
'''.replace('PAYLOAD',','.join(map(str,payload))).replace('CASES',rows)
(out/'test.c').write_text(c)
subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-Os',out/'test.c',out/'loader.S','-o',out/'test.elf'],check=True)
subprocess.run([TC/'avr-objcopy','-O','ihex',out/'test.elf',out/'test.hex'],check=True)
nm=subprocess.check_output([TC/'avr-nm','-n',out/'test.elf'],text=True);sy={n:int(v,16)for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
cfg=out/'guest.cfg';cfg.write_text('ResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
e=None
with(out/'emulator.log').open('w')as log:
 child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],stdout=log,stderr=subprocess.STDOUT)
 try:
  for _ in range(200):
   try:e=Emu(port);break
   except ConnectionRefusedError:time.sleep(.05)
  assert e is not None
  e.cmd('LOAD_ROM WAIT '+str(out/'test.hex'));e.stop(sy,'NativeDone')
  failed=int.from_bytes(e.read(sy,'failed_case',2),'little');completed=int.from_bytes(e.read(sy,'completed',2),'little')
  report={'passed':failed==65535 and completed==len(cases),'cases':len(cases),'completed':completed,'failed_case':failed,'source_sha256':hashlib.sha256(source.encode()).hexdigest(),'all_1_to_15_sector_sizes':True,'corrupt_bank_CRCs_rejected':True,'out_of_range_counts_and_formats_rejected':True,'SPI_destination_bounds_verified':True}
  (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');assert report['passed'],report;print('PASS native sprite bank guards',out,report,flush=True)
 finally:
  if e:e.cmd('QUIT');e.s.close()
  else:child.terminate()
  child.wait(timeout=10)

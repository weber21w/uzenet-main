"""Run the actual AVR boot-helper guard against both helpers and corruption."""
from pathlib import Path
import hashlib,json,re,socket,subprocess,time
from check import ROOT,TC,Emu

out=ROOT/f'build/resident-network/boot-native-{time.time_ns()}';out.mkdir()
source=(ROOT/'resident/loader.S').read_text()
guard=source[source.index(' /* Two known BL5'):source.index('\n#else',source.index(' /* Two known BL5'))]
crc=source[source.index('MbResidentBootCrc:'):source.index('\n#endif',source.index('MbResidentBootCrc:'))]
macro=source[source.index('.macro fail'):source.index('.section .mbresident.text')]
(out/'guards.S').write_text('#include <avr/io.h>\n'+macro+'\n.text\n.global NativeGuard\nNativeGuard:\n'+guard+'\n ldi r24,1\n ret\n.Lbad_boot:\n clr r24\n ret\n'+crc)
(out/'test.c').write_text('''#include <stdint.h>
volatile uint8_t accepted=255;
extern uint8_t NativeGuard(void);
void __attribute__((noinline)) NativeDone(void){asm volatile("nop");}
int main(void){accepted=NativeGuard();NativeDone();for(;;){}}
''')
subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-Os',out/'test.c',out/'guards.S','-o',out/'test.elf'],check=True)
subprocess.run([TC/'avr-objcopy','-O','ihex',out/'test.elf',out/'app.hex'],check=True)
nm=subprocess.check_output([TC/'avr-nm','-n',out/'test.elf'],text=True)
sy={n:int(v,16)for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
cases=[]
for address,name in [(0xff8c,'boot_contract.inc'),(0xffaa,'browser_boot_contract.inc')]:
    blob=bytes(int(v,16)for v in re.findall(r'0x([0-9a-f]+)',(ROOT/'resident'/name).read_text()))
    good=bytearray(b'\xff'*256);good[address-0xff00:address-0xff00+len(blob)]=blob
    cases.append((name,'valid',1,bytes(good)))
    for i in range(len(blob)):
        bad=good.copy();bad[address-0xff00+i]^=1
        cases.append((name,i,0,bytes(bad)))
cases.append(('unknown','blank',0,b'\xff'*256))

def record(address,kind,data):
    raw=bytes([len(data),address>>8,address&255,kind])+data
    return ':'+(raw+bytes([-sum(raw)&255])).hex().upper()+'\n'

with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
cfg=out/'guest.cfg';cfg.write_text('ResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
with (out/'emulator.log').open('w')as log:
    child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],stdout=log,stderr=subprocess.STDOUT)
    e=None
    try:
        for _ in range(200):
            try:e=Emu(port);break
            except ConnectionRefusedError:time.sleep(.05)
        assert e is not None
        base=(out/'app.hex').read_text().replace(':00000001FF\n','')
        for name,index,expected,boot in cases:
            (out/'test.hex').write_text(base+''.join(record(0xff00+i,0,boot[i:i+16])for i in range(0,256,16))+record(0,1,b''))
            e.cmd('LOAD_ROM WAIT '+str(out/'test.hex'));e.cmd(f'RUN_TO {sy["NativeDone"]//2}');e.wait()
            actual=e.read(sy,'accepted')[0]
            assert actual==expected,(name,index,actual,expected)
        report={'loader_sha256':hashlib.sha256(source.encode()).hexdigest(),'passed':True,'cases':len(cases),'both_complete_helpers_accepted':True,'every_single_byte_corruption_rejected':True,'unknown_helper_rejected':True}
        (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
        print('PASS actual AVR boot-helper guard:',len(cases),'valid/corrupt/unknown cases',out)
    finally:
        if e is not None:e.cmd('QUIT');e.s.close()
        else:child.terminate()
        child.wait(timeout=10)

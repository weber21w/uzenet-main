"""AVR comparisons for network policy and request/address assembly."""
from pathlib import Path
import subprocess,re,os
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/uzenet-default';out.mkdir(exist_ok=True)
source=(ROOT/'network/online.inc').read_text()
def function(name):
 start=source.index(name);a=source.index('{',start);depth=1;b=a+1
 while depth:
  depth+=(source[b]=='{')-(source[b]=='}');b+=1
 return source[start:b]
reference='\n'.join(function(n).replace(n,n.replace('(', 'Reference('),1) for n in ('static u32 StateAddress(', 'static void SendOperation(u8 op){'))
# SendOperation also has a forward declaration: select the definition exactly.
(ROOT/'tests/reference/net_requests.c').write_text(reference+'\n')
(ROOT/'tests/reference/net_bootstrap.c').write_text(function('static void Bootstrap(void){').replace('Bootstrap(', 'BootstrapReference(',1)+'\n')
policy=function('u8 LinkTick(').replace('u8 LinkTick(', 'static u8 LinkTickReference(',1)
assert (ROOT/'tests/reference/net_policy.c').read_text().strip()==policy.strip(), 'Policy reference drift'
base=str(ROOT)
for name,asm,count in [('net_policy','policy',8192),('net_requests','requests',69632),('net_bootstrap','bootstrap',8192)]:
 elf=base+'/build/uzenet-default/'+name+'-test.elf'
 subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-DGAUNTLET_UZENET=1','-I/home/datastream/dev/uzenet-master/custom-firmware/client','-I/home/datastream/dev/uzenet-master/custom-firmware/include',base+'/tests/'+name+'_test.c',base+'/network/'+asm+'.S','-o',elf],check=True)
 p=subprocess.run([os.environ.get('AVR_GDB','avr-gdb'),'-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %lu\\n",(unsigned char)passed,(unsigned short)failure,(unsigned long)cases'],capture_output=True,text=True,timeout=60)
 (out/(name+'-test.log')).write_text(p.stdout+p.stderr);p.check_returncode()
 assert re.search(r'RESULT 1 0 '+str(count)+r'\b',p.stdout),p.stdout+p.stderr
 print('PASS:',name,count,'cases')

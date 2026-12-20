"""Execute the actual inline AVR read loop against an SPI peripheral model."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
source=(root/'rcproam_spimap.c').read_text()
block=source.split('__asm__ volatile(',1)[1].split(': [count]',1)[0]
assembly=''.join(re.findall(r'"([^"\n]*)"',block)).replace('\\n','\n')
code=[];labels={}
for line in assembly.splitlines():
 if ':' in line:
  label,line=line.split(':',1);labels[label]=len(code)
 code.append(line.strip())
def run(n,shift):
 pc=cycles=0;remaining=n;register=0;ready=None;pending=None;seen_status=False
 incoming=[(i*71+n*13)&255 for i in range(n)];received=[];reads=launches=0;zero=False
 while pc<len(code):
  line=code[pc];pc+=1;op,args=line.split(None,1)
  cost=1
  if op=='out':
   assert pending is None and launches<n
   assert args=='%[data],%[dummy]'
   pending=incoming[launches];launches+=1;ready=cycles+shift;seen_status=False
  elif op=='in':
   if args.endswith('%[status]'):
    register=128 if cycles>=ready else 0;seen_status=bool(register&128)
   else:
    assert pending is not None and seen_status and cycles>=ready
    register=pending;pending=None;reads+=1
  elif op=='sbrs':
   if register&128:pc+=1;cost=2
  elif op=='rjmp':pc=labels[args[:-1]];cost=2
  elif op=='dec':remaining-=1;zero=remaining==0
  elif op=='breq':
   if zero:pc=labels[args[:-1]];cost=2
  elif op=='st':received.append(register);cost=2
  else:raise AssertionError(line)
  cycles+=cost
 assert reads==launches==n and received==incoming and remaining==0
 return cycles
for n in range(1,29):
 assert run(n,16)<=26*n
 for slow in (32,64,128):run(n,slow)
assert 'if(n){' in source.split('static void read_run',1)[1].split('static void write_run',1)[0]
assert '#define RCP_SPI_FIXED   200u' in source and '#define RCP_SPI_READ_PERBYTE 26u' in source
assert '[count] "+&r" (n), [dest] "+&e" (dst)' in source
print('PASS actual AVR SPI pipeline: lengths 1-28, byte-exact reads, SPIF handshake, bounded fast-clock duration and slower-clock polling')

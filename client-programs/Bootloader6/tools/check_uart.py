"""Execute linked HSYNC RX instructions to check cycles and ring behavior.

Checks the receive slot and complete update_sound sync service, including
both possible rising edges. It does not model the USART peripheral itself.
"""
import subprocess
import re
import sys
from uart_model import uart_registers

elf = sys.argv[1]
symbols={p[2]:int(p[0],16) for line in subprocess.check_output(['avr-nm','-n',elf],text=True).splitlines() if len(p:=line.split())==3}
uart = uart_registers(symbols)
ops={}
for line in subprocess.check_output(['avr-objdump','-d','-z',elf],text=True).splitlines():
 m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)',line)
 if m: ops[int(m[1],16)]=(len(m[2].split()),m[3],m[4])
def run(head,tail,status,errors,consumer=False,sync_flags=None):
 r=[0]*32;r[18]=0xa5; stack=[];z=False; cycles=0; reads=0; carry=True;edges=[]
 mem={symbols['uart_rx_head']&65535:head,symbols['uart_rx_tail']&65535:tail,symbols['uart_rx_errors']&65535:errors,uart.status:status,uart.data:0x59}
 if consumer:mem[(symbols['uart_rx_buf']&65535)+tail]=0x59
 pc=symbols['Uart_Read' if consumer else ('uart_rx_slot' if sync_flags is None else 'update_sound')]; end=symbols['uart_rx_slot_end'] if sync_flags is None else -1
 while pc!=end:
  size,op,arg=ops[pc];target=re.search(r'; 0x([0-9a-f]+)',arg);a=arg.split(';')[0].strip().split(', ');n=pc+size;cost=1
  reg=lambda s:int(s[1:]);val=lambda s:int(s,0)
  if op=='push':stack.append(r[reg(a[0])]);cost=2
  elif op=='pop':r[reg(a[0])]=stack.pop();cost=2
  elif op=='lds':
   addr=val(a[1]);r[reg(a[0])]=mem.get(addr,0);reads+=addr==uart.data;cost=2
  elif op=='sts':mem[val(a[0])]=r[reg(a[1])];cost=2
  elif op=='in':r[reg(a[0])]=mem.get(val(a[1])+0x20,0)
  elif op=='out':mem[val(a[0])+0x20]=r[reg(a[1])]
  elif op=='sbrs':
   if r[reg(a[0])]&(1<<val(a[1])):cost=1+ops[n][0]//2;n+=ops[n][0]
  elif op=='sbic':
   assert val(a[0])==0x1e and sync_flags is not None
   if not sync_flags&(1<<val(a[1])):cost=1+ops[n][0]//2;n+=ops[n][0]
  elif op=='sbi':
   assert (val(a[0]),val(a[1]))==(5,0)
   cost=2;edges.append(cycles+cost)
  elif op=='rjmp':n=int(target[1],16);cost=2
  elif op in ('breq','brne'):
   if z==(op=='breq'):n=int(target[1],16);cost=2
  elif op=='ldi':r[reg(a[0])]=val(a[1])
  elif op=='mov':r[reg(a[0])]=r[reg(a[1])]
  elif op=='cp':z=r[reg(a[0])]==r[reg(a[1])];carry=r[reg(a[0])]<r[reg(a[1])]
  elif op in ('sec','clc'):carry=op=='sec'
  elif op=='ld':
   assert a[1] in ('Z','Z+')
   addr=r[30]+256*r[31];r[reg(a[0])]=mem[addr];cost=2
   if a[1]=='Z+':
    addr=(addr+1)&65535;r[30],r[31]=addr&255,addr>>8
  elif op=='ret' and consumer:return r,carry,mem
  elif op=='ret' and sync_flags is not None:
   assert r[18]==0xa5 and not stack
   return cycles+4,edges,mem,reads
  elif op in ('inc','dec'):
   i=reg(a[0]);r[i]=(r[i]+(1 if op=='inc' else -1))&255;z=r[i]==0
  elif op in ('andi','ori','subi','or'):
   i=reg(a[0]);v=r[reg(a[1])] if op=='or' else val(a[1]);r[i]=({'andi':lambda:r[i]&v,'ori':lambda:r[i]|v,'or':lambda:r[i]|v,'subi':lambda:(r[i]-v)&255}[op])();z=r[i]==0
  elif op=='st':mem[r[30]+256*r[31]]=r[reg(a[1])];cost=2
  elif op!='nop':raise ValueError((pc,op,arg))
  pc=n;cycles+=cost
 assert r[18]==0xa5 and not stack
 return cycles,mem,reads

base = symbols['uart_rx_buf'] & 65535
head_addr = symbols['uart_rx_head'] & 65535
tail_addr = symbols['uart_rx_tail'] & 65535
error_addr = symbols['uart_rx_errors'] & 65535
assert base % 64 == 0
cases = 0
for head in range(64):
 for tail in range(64):
  for status in (0, 0x1c, 0x80, 0x9c):
   for errors in (0, 1, 0x1c):
    cycles, mem, reads = run(head, tail, status, errors)
    received = bool(status & 0x80)
    full = ((head + 1) & 63) == tail
    accepted = received and not full
    assert cycles == 66, (head, tail, status, cycles)
    assert reads == int(received)
    assert mem[head_addr] == (((head + 1) & 63) if accepted else head)
    assert mem[tail_addr] == tail
    expected_errors = errors | ((status & 0x1c) if received else 0)
    if received and full:
     expected_errors |= 1
    assert mem[error_addr] == expected_errors
    assert (base + head in mem) == accepted
    if accepted:
     assert mem[base + head] == 0x59
    cases += 1
print(f'HSYNC RX OK: {cases} cases; all paths 66 cycles, r18 preserved, ring/error behavior correct')

for head in range(64):
 for tail in range(64):
  r,carry,mem=run(head,tail,0,0,consumer=True)
  assert carry==(head!=tail), ('consumer carry',head,tail)
  assert mem[tail_addr]==((tail+1)&63 if head!=tail else tail)
  assert mem[head_addr]==head
  assert head==tail or r[24]==0x59
  assert r[18]==0xa5
print('Foreground UART OK: all 4096 head/tail combinations, empty carry clear, byte reads and wrap')

for flags in range(4):
 for head,tail in ((0,0),(63,0),(20,21),(63,5)):
  for status in (0,0x1c,0x80,0x9c):
   slot_cycles,slot_mem,slot_reads=run(head,tail,status,1)
   cycles,edges,mem,reads=run(head,tail,status,1,sync_flags=flags)
   first=bool(flags&1);second=bool(flags&2)
   assert cycles==132+first+second, (flags,status,cycles)
   assert edges==([61] if first else [])+([129+first] if second else []), (flags,status,edges)
   assert mem==slot_mem and reads==slot_reads
print('Sync service OK: original rising-edge cycles, 133-cycle normal HSYNC, all RX paths and sync modes')

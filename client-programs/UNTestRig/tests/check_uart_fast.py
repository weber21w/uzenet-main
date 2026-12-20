"""Execute linked uartFast.s instructions against a bounded USART/FIFO model."""
import re,subprocess,itertools,json,sys
from pathlib import Path
elf=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'default/UN_TEST.elf'
syms={l.split()[-1]:int(l.split()[0],16) for l in subprocess.check_output(['avr-nm',str(elf)],text=True).splitlines() if len(l.split())==3}
dump=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True)
code={}
for l in dump.splitlines():
 m=re.match(r'\s*([0-9a-f]+):\s*((?:[0-9a-f]{2} )+)\s*([a-z]+)\s*(.*)',l)
 if m:
  pc=int(m[1],16)
  if syms['uart_fast_begin']<=pc<syms['uart_fast_end']:
   code[pc]=(len(m[2].split()),m[3],m[4])
addr=lambda name:syms[name]&65535
rx_mask=int(next(a.split(';')[0].split(',')[1].strip() for _,op,a in code.values() if op=='andi' and 'r18' in a and '0x1C' not in a and '0x1c' not in a),0)
class Machine:
 def __init__(self,rx=(),head=0,tail=0,tx=(),txhead=0,txtail=0,ready=True):
  self.r=[0]*32;self.r[1]=173;self.mem={};self.rx=list(rx);self.tx=[];self.ready=ready;self.ready_sequence=[];self.source_next=None;self.source_period=0;self.source_count=0;self.base=0;self.c=0;self.z=False;self.carry=False
  for k,v in [('uart_rx_head',head),('uart_rx_tail',tail),('uart_tx_head',txhead),('uart_tx_tail',txtail),('uart_rx_faults',0)]:self.mem[addr(k)]=v
  for i,b in enumerate(tx):self.mem[addr('uart_tx_buf')+i]=b
 def read(self,a):
  if a==0xc0:
   ready=self.ready_sequence.pop(0) if self.ready_sequence else self.ready
   return (0x80|self.rx[0][1] if self.rx else 0)|(0x20 if ready else 0)
  if a==0xc6:return self.rx.pop(0)[0] if self.rx else 255
  return self.mem.get(a,0)
 def write(self,a,v):
  if a==0xc6:self.tx.append(v)
  else:self.mem[a]=v
 def run(self):
  pc=syms['uart_fast_begin']
  while pc!=syms['uart_fast_end']:
   if self.source_next is not None:
    while self.source_next<=self.base+self.c:
     assert len(self.rx)<2,'hardware FIFO overrun'
     self.rx.append((self.source_count&255,0));self.source_count+=1;self.source_next+=self.source_period
   size,op,args=code[pc];raw=args.split(';')[0].strip();parts=[p.strip() for p in raw.split(',')];nxt=pc+size;cy=1
   reg=lambda x: int(x[1:])
   if op=='lds':self.r[reg(parts[0])]=self.read(int(parts[1],0));cy=2
   elif op=='sts':self.write(int(parts[0],0),self.r[reg(parts[1])]);cy=2
   elif op=='ldi':self.r[reg(parts[0])]=int(parts[1],0)
   elif op in ('mov','or','eor','andi','subi','sbci','add','adc','cp'):
    d=reg(parts[0]);a=self.r[d];b=int(parts[1],0) if op in ('andi','subi','sbci') else self.r[reg(parts[1])]
    if op=='mov':v=b
    elif op=='or':v=a|b
    elif op=='eor':v=a^b
    elif op=='andi':v=a&b
    elif op in ('add','adc'):v=a+b+(self.carry if op=='adc' else 0);self.carry=v>255
    else:v=a-b-(self.carry if op=='sbci' else 0);self.carry=v<0
    if op!='mov':self.z=(v&255)==0
    if op!='cp':self.r[d]=v&255
   elif op in ('inc','dec'):
    d=reg(parts[0]);self.r[d]=(self.r[d]+(1 if op=='inc' else -1))&255;self.z=self.r[d]==0
   elif op=='sbrs':
    if self.r[reg(parts[0])]&(1<<int(parts[1])):cy=1+code[nxt][0]//2;nxt+=code[nxt][0]
   elif op in ('rjmp','breq','brne'):
    take=op=='rjmp' or (self.z if op=='breq' else not self.z)
    if take:nxt=int(re.search(r';\s*0x([0-9a-f]+)',args)[1],16);cy=2
   elif op in ('ld','st'):
    z=self.r[30]|self.r[31]<<8
    if op=='ld':self.r[reg(parts[0])]=self.read(z)
    else:self.write(z,self.r[reg(parts[1])])
    cy=2
   elif op=='lpm':self.r[reg(parts[0])]=0;cy=3
   elif op!='nop':raise AssertionError((pc,op,args))
   pc=nxt;self.c+=cy
   assert self.c<100,(pc,self.c)
  assert self.c==66,self.c
  return self
cases=0
for count,head,tail,txready,has_tx in itertools.product(range(3),(0,rx_mask-1,rx_mask),(0,1,rx_mask-1,rx_mask),(False,True),(False,True)):
 rx=[(91+i,0x1c if i==0 else 0) for i in range(count)]
 m=Machine(rx,head,tail,tx=(11,22),txhead=2 if has_tx else 0,ready=txready).run();cases+=1
 assert not m.rx
 h=head;accepted=[];full=False
 for byte,flags in rx:
  nh=(h+1)&rx_mask
  if nh==tail:full=True
  else:accepted.append((h,byte));h=nh
 assert m.read(addr('uart_rx_head'))==h
 assert all(m.read(addr('uart_rx_buf')+i)==b for i,b in accepted)
 assert m.read(addr('uart_rx_faults'))==((0x1c if count else 0)|(0x80 if full else 0))
 assert m.tx==([11,22] if not count and txready and has_tx else [])
for states,expected in [([False,True,False],[11]),([False,False,True],[11]),([False,True,True],[11,22])]:
 m=Machine(tx=(11,22),txhead=2);m.ready_sequence=states;m.run();assert m.tx==expected
# Continuous source at the ESP's actual custom rate, varying phase, consumer
# drains software RX after every scanline. Hardware FIFO depth is two bytes.
period=28636363*10/(80000000/357)
for phase in range(0,1277,71):
 m=Machine();m.source_next=phase;m.source_period=period;got=[]
 for line in range(3000):
  m.base=line*1820;m.c=0;m.run()
  h=m.read(addr('uart_rx_head'));t=m.read(addr('uart_rx_tail'))
  while t!=h:got.append(m.read(addr('uart_rx_buf')+t));t=(t+1)&rx_mask
  m.write(addr('uart_rx_tail'),t)
 expected_count=m.source_count;m.source_next=None
 m.c=0;m.run()
 h=m.read(addr('uart_rx_head'));t=m.read(addr('uart_rx_tail'))
 while t!=h:got.append(m.read(addr('uart_rx_buf')+t));t=(t+1)&rx_mask
 assert got==[i&255 for i in range(expected_count)]
 assert m.read(addr('uart_rx_faults'))==0
print(json.dumps(dict(passed=True,branch_cases=cases,cycles_per_path=66,phase_sweeps=18,hardware_tested=False)))

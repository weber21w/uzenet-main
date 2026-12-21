"""Verify timer-safe updates keep IRQs enabled and fit before either compare."""
from pathlib import Path
import hashlib,json,sys
R=Path(__file__).resolve().parents[1];sys.path.insert(0,str(R/'tests'))
import sfa_avr_model as avr
avr.artifact=lambda profile,suffix:R/'default'/('Barbarian'+suffix)
sym=avr.symbols('three');rom=(R/'default/BARBARIN.UZE').read_bytes()
class Slot(avr.AVR):
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei'),('IRQ masking',hex(self.pc))
  while True:
   event=min(self.next_a,self.next_b if self.next_b is not None else self.next_a)
   if self.cycles<event:break
   assert not getattr(self,'uart_work',False),'Timer deadline crossed inside UART slot'
   if self.next_b==event:
    self.cycles+=40;self.next_b=None
   else:
    self.next_a+=self.period;self.cycles+=400
    self.next_b=self.next_a-self.period+797 if self.use_b else None
   self.mem[0x85]=(self.cycles%self.period)>>8
  size,op,arg,target=self.code[self.pc]
  if getattr(self,'check_uart',False) and op=='lds' and arg=='r30, 0x00C1':self.uart_work=True
  if op=='lds' and arg=='r18, 0x0084':
   value=self.cycles%self.period;self.mem[0x84]=value&255;self.mem[0x85]=value>>8
  self.mem[0x6f]=2|(4 if self.next_b is not None else 0)
  return False
 def io_read(self,port):return self.mem[32+port]
 def io_write(self,port,value):self.mem[32+port]=value
c=Slot('three');c.flash[:61440]=rom[512:61952]
cases=0;minimum=65536;maximum_wait=0
for period,use_b in ((1820,False),(910,False),(910,True)):
 for phase in range(period):
  c.r[:]=list(range(32));c.r[1]=0;saved=c.r[:]
  c.mem[:]=bytes(65536);c.calls=[];c.stack=[];c.cycles=phase
  c.period=period;c.use_b=use_b;c.next_a=period
  c.next_b=797 if use_b and phase<797 else None
  c.mem[0x88:0x8a]=(period-1).to_bytes(2,'little');c.mem[0x8a:0x8c]=(797).to_bytes(2,'little')
  c.run(sym['BarbSyncSafe'],-1);returned=c.cycles+4
  deadline=min(c.next_a,c.next_b if c.next_b is not None else c.next_a)
  remaining=deadline-returned
  assert remaining>=150,(period,use_b,phase,remaining)
  assert c.r[2:18]==saved[2:18] and c.r[28:]==saved[28:]
  assert not c.calls and not c.stack
  minimum=min(minimum,remaining);maximum_wait=max(maximum_wait,returned-phase);cases+=1
# The IRQ-only UART slot never waits, checks the earlier compare, and returns
# to a 15-clock sync epilogue. Model late-but-reachable entries separately
# from the actual complete-raster emulator trace.
class Uart(avr.AVR):
 def before_step(self):
  size,op,arg,target=self.code[self.pc]
  assert op not in ('cli','sei')
  if op=='lds' and arg=='r30, 0x0084':
   self.sample=self.cycles
   self.mem[0x84:0x86]=self.cycles.to_bytes(2,'little')
  return False
 def io_read(self,port):return self.mem[32+port]
 def io_write(self,port,value):self.mem[32+port]=value
u=Uart('three');base=sym['un_uart'];request=sym['barbUartPause']
uart_cases=maximum_uart=maximum_reject=0
def slot(period,b,phase,status,head,tail,ready,forced,serial=6,reserve=15,enable=True):
 global uart_cases,maximum_uart,maximum_reject
 deadline=b if b else period
 u.r[:]=list(range(32));u.r[1]=113;saved=u.r[:]
 u.mem[:]=bytes(65536);u.calls=[];u.stack=[];u.cycles=phase;u.sample=None
 u.mem[0x88:0x8a]=(period-1).to_bytes(2,'little')
 u.mem[0x8a:0x8c]=(797).to_bytes(2,'little')
 u.mem[0x6f]=2|(4 if b else 0);u.mem[0xc1]=16 if enable else 0
 u.mem[0xc0]=status;u.mem[0xc6]=0x65;u.mem[0x21]=128 if ready else 0
 for offset,value in ((34,serial),(35,ready),(37,reserve),(42,head),(43,tail),(44,1),(45,0),(78,0x5a)):
  u.mem[base+offset]=value
 u.mem[request]=forced
 u.run(sym['NetworkUartBlank'],-1)
 elapsed=u.cycles+4-phase
 assert u.cycles+4+15<deadline,(period,b,phase,elapsed)
 assert u.r[2:30]==saved[2:30] and not u.calls and not u.stack
 work=enable and u.sample<(((b or period-1)>>8)-1)*256
 expected_head,expected_ready,expected_serial=head,ready,serial
 if work:
  if status&128:
   nxt=(head+1)&31
   if nxt==tail or status&28:expected_serial=7
   if nxt!=tail:expected_head=nxt
   if (tail-nxt-1)&31<=reserve:expected_ready=0
  expected_ready=int(expected_serial in (5,6) and not forced and
                     ((tail-expected_head-1)&31)>reserve+(not expected_ready))
  if status&32:assert u.mem[0xc6]==0x5a
  maximum_uart=max(maximum_uart,elapsed)
 else:
  maximum_reject=max(maximum_reject,elapsed)
 assert u.mem[base+42]==expected_head and u.mem[base+43]==tail
 assert u.mem[base+44]==1 and u.mem[base+45]==int(work and bool(status&32))
 assert u.mem[base+34]==expected_serial
 assert u.mem[base+35]==expected_ready and bool(u.mem[0x21]&128)==bool(expected_ready)
 assert not u.mem[0x22]&128 # PA7 pullup remains off.
 uart_cases+=1
for period,b in ((1820,0),(910,0),(910,797)):
 for phase in range((b or period)-48):
  slot(period,b,phase,160,0,0,1,0)
for head in range(32):
 for tail in range(32):
  for ready in (0,1):
   for forced in (0,1):
    for status in (0,128,160,180):
     slot(910,797,400,status,head,tail,ready,forced)
for phase in range(8):
 for reserve in (0,15,31,253):
  for enable in (False,True):
   slot(910,0,400,0,1,0,1,0,phase,reserve,enable)
assert maximum_uart+15<256
assert 'um_flow' not in sym and 'um_uart_flow' not in sym
assert 'um_uart_rx' not in sym
# SDK faults while RX is enabled may publish PHASE, but must leave PA7 and
# READY alone until the video slot runs. After disable, abort releases both.
for enabled in (0,16):
 u.r[:]=[0]*32;u.setword(24,base)
 u.mem[:]=bytes(65536);u.calls=[];u.stack=[];u.cycles=0
 u.mem[0xc1]=enabled;u.mem[0x21]=128;u.mem[base+35]=1
 u.run(sym['um_abort'],-1)
 assert u.mem[base+34]==7 and u.r[24]==0
 assert u.mem[base+35]==bool(enabled) and bool(u.mem[0x21]&128)==bool(enabled)
cancel=[(pc,op,arg,target) for pc,(_,op,arg,target) in u.code.items()
        if sym['BarbCancelUart']<=pc<sym['BarbarianNetworkClose']]
assert all(op not in ('cli','sei') and (target is None or
           not sym['__prologue_saves__']<=target<sym['__epilogue_restores__'])
           for _,op,_,target in cancel)
assert any(op=='sts' and arg=='0x00C1, r1' and
           pc<next(p for p,op,_,t in cancel if op in ('call','rcall') and t==sym['um_abort'])
           for pc,op,arg,_ in cancel)
# Only the non-nested sync tail calls UART. The callback path jumps past it.
assert [(pc,op) for pc,(_,op,_,t) in u.code.items()
        if t==sym['NetworkUartBlank'] and op in ('call','rcall')]==[(sym['sync_end'],'call')]
assert any(op=='rjmp' and t==sym['sync_restore_flags'] and pc<sym['sync_end']
           for pc,(_,op,_,t) in u.code.items())
assert u.code[sym['sync_end']-4][1:3]==('ori','r30, 0x80')
report=dict(passed=True,slot_phases=cases,minimum_foreground_remaining_clocks=minimum,
            maximum_foreground_wait_clocks=maximum_wait,uart_cases=uart_cases,
            maximum_uart_tail_clocks=maximum_uart,maximum_skip_clocks=maximum_reject,
            sync_epilogue_clocks=15,both_timer_compares=True,nested_exit_skips_uart=True,
            rom_sha256=hashlib.sha256(rom).hexdigest())
(R/'build/sync-slot-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))

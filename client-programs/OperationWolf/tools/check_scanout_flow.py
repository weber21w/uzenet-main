"""Linked UART receive-space pause fixtures; not gameplay or hardware testing."""
import hashlib,json
from pathlib import Path
from check_vertical_uart import UART
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port'
class FlowUART(UART):
 def io_bit(self,port,bit,value):
  if (port,bit)==(1,7):
   self.mem[0x21]=(self.mem[0x21]&127)|(int(value)<<7)
def foreground_poll(sym):
 # Stop before producer work or READY service to test guard selection itself.
 prototype=FlowUART(OUT/'OPWOLF.elf',[]);code=prototype.code
 start=sym['WolfNetPoll'];flow=sym['flow']
 full=min(pc for pc,(size,op,arg,target)in code.items()if pc>start and op=='push'and arg=='r14')
 original=code[full];count=0
 try:
  code[full]=(2,'ret','',None)
  for state in (0,3,5,6):
   for phase in (3,4,5):
    for age in (0,249,250,65535):
     for origin in (0,65520):
      for received in (0,1):
       for length in (0,1):
        for fault in (0,128):
         c=FlowUART(OUT/'OPWOLF.elf',[]);base=sym['wolf_serial'];now=(origin+age)&65535
         c.mem[sym['wolf_net_state']]=state;c.mem[sym['pad']]=phase
         c.mem[base+32:base+34]=origin.to_bytes(2,'little');c.mem[base+40]=length
         c.mem[sym['requested']:sym['requested']+2]=origin.to_bytes(2,'little')
         c.mem[sym['connection']]=6;c.mem[base+39]=1
         c.mem[sym['uart_rx_faults']]=fault
         c.mem[sym['uart_rx_tail']]=37;c.mem[sym['uart_rx_head']]=37+received
         c.r[24]=now&255;c.r[25]=now>>8
         saved={r:(r*7)&255 for r in (14,15,16,17,28,29)}
         for r,v in saved.items():c.r[r]=v
         c.run(start,flow)
         idle=state==5 and not length and not fault and (phase==5 or phase==3 and not received and age<250)
         assert c.pc==(flow if idle else full),(state,phase,age,origin,received,length,fault,c.pc)
         assert int.from_bytes(c.mem[base+32:base+34],'little')==(now if idle and phase==5 else origin)
         assert not c.stack and c.r[1]==0 and all(c.r[r]==v for r,v in saved.items())
         count+=1
 finally:code[full]=original
 cycles={}
 for timer in (0,32):
  c=FlowUART(OUT/'OPWOLF.elf',[]);base=sym['wolf_serial']
  c.mem[sym['wolf_net_state']]=5;c.mem[sym['pad']]=3;c.mem[sym['connection']]=6
  c.mem[sym['requested']:sym['requested']+2]=(90).to_bytes(2,'little')
  c.mem[base+32:base+34]=(90).to_bytes(2,'little');c.mem[base+34]=6
  c.mem[base+35]=1;c.mem[base+36]=13;c.mem[base+37]=15;c.mem[base+39]=1
  c.mem[sym['uart_rx_tail']]=c.mem[sym['uart_rx_head']]=37
  c.mem[sym['uart_tx_tail']]=c.mem[sym['uart_tx_head']]=5
  c.mem[132]=timer;c.r[24]=100;c.run(start,-1)
  assert c.r[1]==0 and c.mem[base+32]==90
  cycles[str(timer)]=c.cycles
 assert cycles=={'0':44,'32':93},cycles
 timeouts=0
 for now in (0,4,100,65520):
  for age in (5000,5001):
   c=FlowUART(OUT/'OPWOLF.elf',[]);base=sym['wolf_serial']
   c.mem[sym['wolf_net_state']]=5;c.mem[sym['pad']]=3;c.mem[sym['connection']]=6
   c.mem[sym['requested']:sym['requested']+2]=((now-age)&65535).to_bytes(2,'little')
   c.mem[base+32:base+34]=((now-10)&65535).to_bytes(2,'little')
   c.mem[base+34]=6;c.mem[base+35]=1;c.mem[base+36]=13;c.mem[base+37]=15;c.mem[base+39]=1
   c.mem[sym['uart_rx_tail']]=c.mem[sym['uart_rx_head']]=37
   c.mem[sym['uart_tx_tail']]=c.mem[sym['uart_tx_head']]=5
   c.r[24]=now&255;c.r[25]=now>>8;c.run(start,-1)
   assert c.mem[sym['wolf_net_state']]==6 and c.mem[sym['wolf_net_error']]==7,(now,age)
   assert c.mem[base+34]==7 and c.r[1]==0
   timeouts+=1
 return dict(guard_cases=count,pending_timeout_after_retry_cases=timeouts,
             pending_timeout_ms=5000,idle_cycles_by_timer_low=cycles,retry_deadline_ms=250,
             retry_wraparound_tested=True,nonempty_rx_tx_and_faults_use_full_path=True,
             cold_and_failed_states_use_full_path=True,zero_register_and_callee_registers_preserved=True,
             scope='Linked branch and complete empty-wait paths; no interrupts or physical hardware modeled')

def main():
 sym={f[2]:int(f[0],16)&65535 for l in (OUT/'OPWOLF.sym').read_text().splitlines()if len(f:=l.split())==3}
 count=0;cycles=set()
 for armed in (0,1):
  for ready in (0,1):
   for reserve in (15,57):
    for used in range(128):
     for received in (0,2):
      c=FlowUART(OUT/'OPWOLF.elf',[0x45,0xa6][:received]);base=sym['wolf_serial']
      c.mem[sym['wolf_net_flow_pause']]=armed;c.mem[base+35]=ready;c.mem[base+37]=reserve
      c.mem[0x21]=ready<<7;c.mem[sym['uart_rx_tail']]=37;c.mem[sym['uart_rx_head']]=(37+used)&127
      c.mem[sym['uart_tx_tail']]=5;c.mem[sym['uart_tx_head']]=7
      c.mem[sym['uart_tx_buf']+5:sym['uart_tx_buf']+7]=b'\x36\x92'
      c.run(sym['uart_fast_begin'],sym['uart_fast_end']);cycles.add(c.cycles)
      n=min(received,1 if armed else 2);occupied=min(127,used+n)
      pause=armed and 127-occupied<=reserve
      assert c.mem[0x21]>>7==(0 if pause else ready),(armed,ready,reserve,used,received)
      assert c.mem[base+35]==(0 if pause else ready)
      assert c.mem[sym['uart_rx_head']]==(37+occupied)&127
      assert len(c.rx)==received-n and c.r[1]==0
      assert c.tx==([]if received else list(b'\x36\x92'[:1 if armed else 2]))
      assert not c.syncs and not c.sync_rises
      if armed and received==2:
       before=c.cycles;c.run(sym['uart_fast_begin'],sym['uart_fast_end'])
       assert c.cycles-before==72 and not c.rx and c.r[1]==0
      count+=1
 assert cycles=={72},cycles
 report=dict(status='passed',uze_sha256=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
   scope=__doc__,foreground_idle_poll=foreground_poll(sym),cases=count,service_cycles=72,pause_only=True,legacy_slots=2,entered_slots=1,
   reserve_bytes_tested=[15,57],all_ring_occupancies=True,zero_register_restored=True,
   sync_pin_untouched=True,queued_second_byte_cases=512,physical_hardware_tested=False)
 (OUT/'scanout-flow-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()

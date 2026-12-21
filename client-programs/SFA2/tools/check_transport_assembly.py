"""Linked UART producer/consumer equivalence; no pin or READY writes allowed."""
import argparse,json,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/transport');O=p.parse_args().build.resolve();B=R/'build/spi18/final'
s=(R/'tools/check_kernel_assembly.py').read_text().split('old=Device(B)')[0]
g={'__file__':str(R/'tools/check_kernel_assembly.py')};oldargs=sys.argv;sys.argv=['check_kernel_assembly.py','--build',str(O)];exec(s,g);sys.argv=oldargs
Base=g['Device']
class UART(Base):
 def before_step(self):
  if self.pc==self.sym['um_byte']:
   assert self.word(24)==self.sym['un_uart']
   self.parsed.append(self.r[22]);self.r[24]=(self.r[22]^0x85)%29
   assert not self.calls and not self.stack
   return True
  return super().before_step()
old,new=UART(B),UART(O);tx=rx=0
for head in range(8):
 for tail in range(8):
  for byte in range(256):
   result=[]
   for c in (old,new):
    c.mem[:]=bytes(65536);c.r[:]=[0]*32;c.mem[0x21:0x24]=bytes([0x90,0x90,0])
    at=c.sym['un_uart'];c.mem[at+44:at+46]=bytes([head,tail]);c.mem[at+78:at+86]=bytes(range(8));c.r[24]=byte;c.run_fn('um_write')
    result.append((c.r[24],bytes(c.mem[at:at+98])))
    assert c.mem[0x21:0x24]==bytes([0x90,0x90,0])
   assert result[0]==result[1],('TX',head,tail,byte)
   assert result[1][0]==int((head+1)&7!=tail)
   tx+=1
for head in range(32):
 for tail in range(32):
  for byte in (0,125,126,255):
   result=[]
   for c in (old,new):
    c.mem[:]=bytes(65536);c.r[:]=[0]*32;c.mem[0x21:0x24]=bytes([0x90,0x90,0]);c.parsed=[]
    at=c.sym['un_uart'];c.mem[at+42:at+44]=bytes([head,tail]);c.mem[at+46:at+78]=bytes(range(32));c.mem[at+46+tail]=byte;c.run_fn('um_uart_read')
    result.append((c.r[24],bytes(c.mem[at:at+98]),c.parsed))
    assert c.mem[0x21:0x24]==bytes([0x90,0x90,0])
   assert result[0]==result[1],('RX',head,tail,byte)
   assert result[1][2]==([] if head==tail else [byte])
   rx+=1
report=dict(passed=True,tx_cases=tx,rx_cases=rx,head_tail_wrap=True,abi_preserved=True,pin_and_ready_untouched=True)
(O/'transport-assembly-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report))

"""Execute linked UART service: all paths have a fixed blank-time budget."""
from pathlib import Path
import json
import audio_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'build/adpcm'
avr.artifact=lambda profile,suffix:O/('Wolfenduino'+suffix)
S={p[-1].split('.lto_priv')[0]:int(p[0],16)&65535 for l in (O/'Wolfenduino.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'Wolfenduino.bin').read_bytes();count=0
for status in (0,32,128,160):
 for tail in range(16):
  for queued in (0,1,15):
   c=avr.AVR('uart');c.flash[:len(rom)]=rom;c.r=[(i*17+9)&255 for i in range(32)];before=c.r.copy()
   c.mem[0xc0]=status;c.mem[0xc6]=0xa7
   c.mem[S['uart_rx_head']]=63;c.mem[S['uart_rx_tail']]=15
   c.mem[S['uart_tx_tail']]=tail;c.mem[S['uart_tx_head']]=(tail+queued)&15
   c.mem[S['uart_tx_buf']+tail]=0x6e
   c.run(S['WolfUart_poll'],0xffff)
   assert c.cycles+4==33,(status,tail,queued,c.cycles)
   assert c.r[1]==0
   assert all(c.r[i]==before[i] for i in range(2,30) if i!=18)
   if status&128:
    assert c.mem[S['uart_rx_head']]==0 and c.mem[S['uart_rx_buf']+63]==0xa7
    assert c.mem[S['uart_tx_tail']]==tail
   elif status&32 and queued:
    assert c.mem[0xc6]==0x6e and c.mem[S['uart_tx_tail']]==(tail+1)&15
   else:assert c.mem[S['uart_tx_tail']]==tail and c.mem[0xc6]==0xa7
   count+=1
# The common ISR tail must restore the interrupted foreground registers.
for status in (0,32,128,160):
 c=avr.AVR('uart');c.flash[:len(rom)]=rom;c.r=[(i*13+7)&255 for i in range(32)];before=c.r.copy()
 c.mem[0xc0]=status;c.mem[0xc6]=0xa7
 c.mem[S['uart_tx_head']]=1;c.mem[S['uart_tx_buf']]=0x6e
 c.stack=[before[0],before[1],before[30],before[31],0x35]
 c.before_step=lambda:c.code[c.pc][1]=='reti'
 c.run(S['sync_end'],0xffff)
 assert c.r==before and not c.stack, 'ISR UART service corrupted foreground registers'
print(f'PASS: {count} linked UART cases, RX priority, TX/RX wrapping, dirty zero-register entry, 33 cycles including RET')

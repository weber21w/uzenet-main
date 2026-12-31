"""Exercise the linked UART slots in each sync/mixer path, without sockets."""
import hashlib
import json
from pathlib import Path
from avr_spi_model import AVR

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/port'

class UART(AVR):
    def __init__(self,elf,received):
        super().__init__(elf)
        self.rx=list(received)
        self.tx=[]

    def read_data(self,addr):
        if addr==0xc0:
            return (0x80 if self.rx else 0)|(0x20 if len(self.tx)<2 else 0)
        if addr==0xc6:
            return self.rx.pop(0)
        return self.mem[addr]

    def write_data(self,addr,value):
        if addr==0xc6:self.tx.append(value)
        else:self.mem[addr]=value

def main():
    sym={f[2]:int(f[0],16)&65535 for l in (OUT/'OPWOLF.sym').read_text().splitlines()if len(f:=l.split())==3}
    cases=[]
    for phase,total,edge in ((1,260,60),(2,208,127),(4,207,None)):
        for mode in (0,128):
            for divider in (1,2):
                for receive,transmit,full in ((0,0,False),(0,1,False),(0,2,False),(1,0,False),(2,0,False),(2,0,True)):
                    incoming=[0x45,0xa6][:receive]
                    c=UART(OUT/'OPWOLF.elf',incoming)
                    c.r[30]=phase;c.r[18]=0xa5
                    c.mem[sym['ApuNoiseLfsr']]=1
                    c.mem[sym['ApuNoiseMode']]=mode
                    c.mem[sym['ApuNoiseDivider8']]=divider
                    c.mem[sym['ApuNoiseReload8']]=7
                    c.mem[sym['ApuDac']]=96;c.mem[sym['ApuLastSample']]=77
                    c.mem[sym['ApuPulse1StepHi']]=3
                    c.mem[sym['uart_rx_tail']]=37
                    c.mem[sym['uart_rx_head']]=36 if full else 37
                    c.mem[sym['uart_tx_tail']]=5
                    c.mem[sym['uart_tx_head']]=5+transmit
                    c.mem[sym['uart_tx_buf']+5:sym['uart_tx_buf']+7]=b'\x36\x92'
                    c.run(sym['update_sound'],-1)
                    assert c.cycles+4==total,(phase,receive,transmit,full,c.cycles+4)
                    assert c.sync_rises==([]if edge is None else [edge])
                    # Every line plays the last sample and synthesizes the next one.
                    assert c.mem[0xb3]==77 and c.mem[sym['ApuLastSample']]!=77,'Sample held during sync'
                    assert c.mem[sym['ApuPulse1PhaseHi']]==3,'Oscillator stopped during sync'
                    assert c.r[18]==0xa5 and not c.rx,'Register save or RX slot regression'
                    assert c.r[1]==0,'UART scratch r1 leaked into scanout'
                    assert c.tx==list(b'\x36\x92'[:transmit])
                    assert c.mem[sym['uart_tx_tail']]==5+transmit
                    assert c.mem[sym['uart_rx_head']]==(36 if full else 37+receive)
                    if full:assert c.mem[sym['uart_rx_faults']]==128
                    else:
                        assert not c.mem[sym['uart_rx_faults']]
                        assert c.mem[sym['uart_rx_buf']+37:sym['uart_rx_buf']+37+receive]==bytes(incoming)
                    cases.append([phase,mode,divider,receive,transmit,full])
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'cases':len(cases),'hsync_cycles':208,'pre_post_sync_cycles':260,'equalization_cycles':207,
            'hsync_edge_cycle':127,'pre_post_sync_edge_cycle':60,
            'zero_register_preserved':True,'nonzero_ring_indices':True,
            'scope':'Linked AVR RX/TX/overflow and mixer-branch fixtures; hardware FIFO and complete networking tested separately'}
    (OUT/'vertical-uart-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()

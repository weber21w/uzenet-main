"""Interrupt every linked C publication instruction: no torn active tail or CLI."""
import runpy
from pathlib import Path
ns=runpy.run_path(str(Path(__file__).with_name('test_uart_cycles.py')))
AVR, symbols, code=ns['AVR'],ns['symbols'],ns['code']
RING_BYTES=ns['RING_BYTES']
base=symbols['radio_rx_buf']

def cpu():
    c=AVR(2,[],0,0)
    c.r[1]=0
    return c

def active(c):
    p=symbols['radio_rx_tail']+c.mem[symbols['radio_rx_tail_slot']]*2
    return int.from_bytes(c.mem[p:p+2],'little')

def word(c,name,value):c.word(name,value)

for slot in (0,1):
    for old,new in ((base+255,base+256),(base+(RING_BYTES-1),base),(base,base+1)):
        c=cpu();c.mem[symbols['radio_rx_tail_slot']]=slot
        p=symbols['radio_rx_tail']+slot*2;c.mem[p:p+2]=old.to_bytes(2,'little')
        p=symbols['radio_rx_tail']+(slot^1)*2;c.mem[p:p+2]=b'\xff\xff'
        c.r[24:26]=[new&255,new>>8]
        def interrupt(c,pc):
            assert code[pc][1] not in ('cli','out'), 'Publication masks interrupts'
            assert active(c) in (old,new), ('ISR observed torn tail',hex(pc),active(c))
        c.hook=interrupt;c.run('radio_publish_tail');assert active(c)==new

for start in (0,1,255,256,511,(RING_BYTES-1)):
    for advance in (1,2,284):
        for boundary in range(20):
            c=cpu();old=base+start;new=base+(start+advance)%RING_BYTES;word(c,'radio_rx_head',old)
            tick=[0]
            def interrupt(c,pc):
                assert code[pc][1] not in ('cli','out'), 'Snapshot masks interrupts'
                if tick[0]==boundary:
                    if start+advance>=RING_BYTES:c.mem[symbols['radio_rx_wrap_epoch']]+=1
                    word(c,'radio_rx_head',new)
                tick[0]+=1
            c.hook=interrupt;c.run('radio_head_snapshot')
            assert (c.r[24]|c.r[25]<<8) in (old,new), ('Torn head',start,advance,boundary)

for offset in (0,255,(RING_BYTES-1)):
    c=cpu();word(c,'radio_rx_read_tail',base+offset);word(c,'radio_rx_head',base+(offset+1)%RING_BYTES)
    c.mem[base+offset]=0x5a;c.run('RadioUartRead')
    assert (c.r[24]|c.r[25]<<8)==0x5a
    assert active(c) in (base,base+(offset+1)%RING_BYTES)
    word(c,'radio_rx_read_head',base+(offset+1)%RING_BYTES);c.run('RadioUartRead')
    assert (c.r[24]|c.r[25]<<8)==65535 and active(c)==base+(offset+1)%RING_BYTES
c=cpu();word(c,'radio_rx_head',base+511);c.run('RadioUartReset')
assert active(c)==base+511 and c.word('radio_rx_head')==base+511
print('PASS: linked lock-free UART publication, both slots, all interrupted stores/loads, wrap, reset and read')

for offset in range(RING_BYTES):
    available=(offset*7)%101
    for capacity in (0,1,17,79):
        c=cpu();tail=base+offset;word(c,'radio_rx_read_tail',tail);word(c,'radio_rx_read_head',tail)
        word(c,'radio_rx_head',base+(offset+available)%RING_BYTES)
        expected=bytes((i*13+7)&255 for i in range(min(available,capacity,RING_BYTES-offset)))
        for i in range(available):c.mem[base+(offset+i)%RING_BYTES]=(i*13+7)&255
        c.mem[6000:6080]=b'\xa5'*80;c.r[24:26]=[6000&255,6000>>8];c.r[22]=capacity
        c.run('RadioUartReadBlock');assert c.r[24]==len(expected),(offset,capacity,c.r[24])
        assert c.mem[6000:6000+len(expected)]==expected
        assert c.mem[6000+len(expected)]==0xa5
        assert active(c)==base+(offset+len(expected))%RING_BYTES
print('PASS: linked bulk reader, every ring position, bounded copies, canaries, empty and wrap')

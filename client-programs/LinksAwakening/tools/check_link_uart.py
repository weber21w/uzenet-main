"""Execute every path of the linked AVR UART service, including full RX."""
from test_scanout import AVR,symbols

def check():
    s=symbols('combat');results=[]
    for case in ('idle','tx_empty','tx','rx','rx_wrap','rx_full','rx_priority','net_tx','net_tx_wrap','net_rx_room','net_rx_pause'):
        c=AVR('combat')
        c.mem[0xc0]=0 if case=='idle' else 0x20 if case.startswith('tx') or case.startswith('net_tx') else 0xa0
        c.mem[0xc6]=0x67
        c.mem[s['link_tx_count']]=0 if case=='tx_empty' else 8
        c.mem[s['link_tx']]=0x42
        head=31 if case=='rx_wrap' else 0;tail=1 if case in ('rx_wrap','rx_full') else 0
        c.mem[s['link_rx_head']]=head;c.mem[s['link_rx_tail']]=tail
        if case.startswith('net_'):
            c.mem[s['link_role']]=3;c.mem[s['net_flow']]=1;c.mem[s['net_serial']+35]=1
            if case.startswith('net_tx'):
                c.mem[s['link_tx_tail']]=7 if case.endswith('wrap') else 1
                c.mem[s['net_tx_head']]=3
                c.mem[s['link_tx']+c.mem[s['link_tx_tail']]]=0x55
            else:c.mem[s['link_rx_tail']]=17 if case.endswith('pause') else 18
        c.run(s['link_uart_begin'],s['link_uart_end'])
        assert c.cycles==40,(case,c.cycles)
        if case.startswith('net_tx'):
            tail=0 if case.endswith('wrap') else 2
            assert c.mem[0xc6]==0x55 and c.mem[s['link_tx_tail']]==tail
            assert c.mem[s['link_tx_count']]==(3-tail)&7
        elif case.startswith('net_rx'):
            assert c.mem[s['net_serial']+35]==(0 if case.endswith('pause') else 1)
            assert c.mem[s['link_rx_head']]==1 and c.mem[s['link_rx']]==0x67
        elif case=='tx':
            assert c.mem[0xc6]==0x42 and c.mem[s['link_tx_count']]==7 and c.mem[s['link_tx_tail']]==1
        elif case=='rx_full':
            assert c.mem[s['link_overflow']]==1 and c.mem[s['link_rx_head']]==0
        elif case.startswith('rx'):
            assert c.mem[s['link_rx']+head]==0x67 and c.mem[s['link_rx_head']]==(head+1)&31
            assert c.mem[s['link_tx_count']]==8,'RX did not take priority'
        results.append((case,c.cycles))
    print(results)

if __name__=='__main__':check()

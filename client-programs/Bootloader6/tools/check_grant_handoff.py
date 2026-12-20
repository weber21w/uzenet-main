#!/usr/bin/env python3
"""Linked grant-build baud handoffs with modeled TXC, timer and UART replies."""
import argparse
import hashlib
import json
from pathlib import Path
from check_fast_frames import CPU as BaseCPU
from check_fast_rx import load


class CPU(BaseCPU):
    def __init__(self, program, line, slow=False):
        super().__init__(program, 29760 if slow else 80, line, 128)
        self.mem[self.uart.status] = 0 if slow else 2
        self.mem[self.uart.baud] = 185 if slow else 0
        self.transitions = []
        self.ready = 0x11

    def write(self, addr, value):
        old = self.tx_period
        # UBRR or U2X writes may change speed; ordinary TXC clearing does not.
        if addr == self.uart.baud or (addr == self.uart.status and (value & 2) != (self.mem[addr] & 2)):
            assert not self.tx_pending or self.cycles >= self.tx_pending[-1], 'baud changed before last stop bit'
        super().write(addr, value)
        self.tx_period = (8 if self.mem[self.uart.status] & 2 else 16) * (self.mem[self.uart.baud]+1) * 10
        if self.tx_period != old:
            self.transitions.append((self.cycles, self.tx_period))
        if addr == self.uart.status and self.tx_period != old:
            self.events.append((self.cycles + 85910 + self.tx_period, self.ready))


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('elf');ap.add_argument('--report')
    args=ap.parse_args();program=load(args.elf);count=0
    # Three release instructions precede CLI/vector/UART teardown. Execute
    # them with active video, including a previous byte still in the shifter.
    program[0]['game_disable']=program[0]['Prog_Uze_Boot_Game']+6
    for phase in (0,1720,1819):
        for line in (252,1,25):
            c=CPU(program,line,True);c.cycles=phase
            c.r[28:30]=[1,0];c.mem[c.address('res_sd_sector')]=3
            c.run('upload_block_reply')
            assert bytes(v for _,_,v in c.tx)==b'\6\3\x63\x30'
            c.run('upload_fast_start',stop='upload_command')
            assert c.tx_period==80 and c.rx_sent==1 and c.r[24]==0x11
            assert [rate for _,rate in c.transitions]==[160,80]
            assert c.irq and not c.read(0x48);count+=1
            c=CPU(program,line,True);c.cycles=phase
            c.r[24]=0x1e;c.run('upload_send')
            c.run('Prog_Uze_Boot_Game',stop='game_disable')
            assert bytes(v for _,_,v in c.tx)==b'\x1e\x1d'
            assert c.cycles>=c.tx[-1][1] and c.irq and c.tx_period==29760
            count+=1
            c=CPU(program,line);c.cycles=phase;c.r[2:4]=[43,43]
            c.run('upload_finish')
            assert bytes(v for _,_,v in c.tx)==b'\6++'
            assert c.tx_period==29760 and c.rx_sent==1 and c.r[24]==0x11
            assert [rate for _,rate in c.transitions]==[14880,29760]
            assert c.irq and not c.read(0x48);count+=1
    for slow in (True,False):
        c=CPU(program,25,slow);c.ready=0x55
        if slow:
            c.run('upload_fast_start',stop='upload_failed')
        else:
            c.run('upload_finish',stop='upload_failed')
        assert c.rx_sent==1 and c.r[24]==0x55
        count+=1
    print(f'Grant handoffs: {count} entry/exit/rejection cases; old TX drained, ready byte checked, sync retained')
    if args.report:
        Path(args.report).write_text(json.dumps(dict(
            elf_sha256=hashlib.sha256(Path(args.elf).read_bytes()).hexdigest(),cases=count,
            scope='linked AVR timing model; no ESP silicon or physical baud tolerance qualification'),indent=2)+'\n')


if __name__=='__main__':main()

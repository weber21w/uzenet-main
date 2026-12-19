#!/usr/bin/env python3
"""Run linked selector/discovery scheduling with stubbed SD and frame waits.

Checks foreground call order, not physical SD latency or ISR timing. The actual
Uart_Poll counter and status sender execute; hardware boundaries are explicit.
"""
import argparse
import json
from pathlib import Path
from check_fast_rx import CPU, load


class Finished(Exception):
    pass


class Selector(CPU):
    def __init__(self, program, *, initial=0, ready=False, outcome='card-fail',
                 recover=None, receive=None, fail_page=None, polls=120):
        super().__init__(program)
        self.poll = -1
        self.limit = polls
        self.fat, self.theme, self.messages, self.probes, self.ready = [], [], [], [], []
        self.page_loads, self.transmitted = [], []
        self.outcome, self.recover = outcome, recover
        self.receive, self.fail_page = receive or {}, fail_page
        self.pending = []
        self.entered = None
        self.r[7], self.r[9], self.r[11] = 16, 1, int(ready)
        self.put('unfs_poll_ticks', initial)
        self.hook = self.boundary

    def read(self, addr):
        if addr == self.uart.status:
            # Ready transmitter; execute the actual send/lock instructions.
            # Detailed peripheral timing is covered by the frame/grant models.
            return 0x60 | (self.mem.get(addr, 0) & 3)
        return super().read(addr)

    def write(self, addr, value):
        if addr == self.uart.data:
            self.transmitted.append((self.poll, value))
            if value == (0x1e if 'upload_finish' in self.symbols else ord('L')):
                self.probes.append(self.poll)
        return super().write(addr, value)

    def returned(self):
        self.pc = self.stack.pop() | (self.stack.pop() << 8)
        self.cycles += 4
        return True

    def boundary(self, cpu):
        s, pc = self.symbols, self.pc
        if pc == s['Game_Selector_loop']:
            self.poll += 1
            if self.poll == self.limit:
                raise Finished()
            self.pending.extend(self.receive.get(self.poll, b''))
            assert self.r[1] == 0 and self.r[9] == 1, 'selector damaged zero or boot preference'
        if pc == s['Uart_Read']:
            self.carry = bool(self.pending)
            if self.pending:
                self.r[24] = self.pending.pop(0)
            return self.returned()
        if pc == s['WaitVsync_One']:
            assert self.r[18] == self.mem[self.address('unfs_poll_ticks')]
            # Execute the real wait with a pending frame flag, not a stub.
            self.mem[0x3e] = self.mem.get(0x3e, 0) | 64
            return False
        if pc == s['Res_FAT_Init']:
            self.fat.append(self.poll)
            good = self.outcome != 'card-fail' or (self.recover is not None and self.poll >= self.recover)
            self.r[24], self.zero = (0, True) if good else (1, False)
            return self.returned()
        if pc == s['Tileset_SD']:
            self.theme.append(self.poll)
            good = self.outcome != 'theme-fail' or (self.recover is not None and self.poll >= self.recover)
            self.r[24], self.zero = (1, False) if good else (0, True)
            return self.returned()
        if pc == s['Graphics_Message']:
            self.messages.append((self.poll, self.r[21]))
            return self.returned()
        if pc == s['game_first_page']:
            self.page_loads.append(self.poll)
            assert self.r[11] == 1
            # Full page rendering is covered by font/video/navigation models.
            self.pc = s['Game_Selector_loop']
            return True
        if pc == s['game_card_ready']:
            self.ready.append(self.poll)
            self.pc = s['game_read_error'] if self.poll == self.fail_page else s['Game_Selector_loop']
            return True
        if pc == s['upload_begin']:
            self.entered = self.poll
            raise Finished()
        return False

    def execute(self):
        try:
            self.run('Game_Selector_loop')
        except Finished:
            return self
        raise AssertionError('selector returned unexpectedly')


def cadence(c):
    assert c.fat == c.probes, ('SD retries must share discovery polls', c.fat[:10], c.probes[:10])


def suite(program):
    count = 0
    for value in range(256):
        c = CPU(program)
        c.r[18] = value
        c.mem[0x3e] = 64
        c.run('WaitVsync_One')
        assert c.r[18] == value and c.r[24] == 0
    print('Real frame wait preserves all 256 discovery-counter values')
    # All normal/vertical-sync lines must preserve the counter. In browser
    # mode, exercise the actual wrapper while the rasterizer destroys every
    # register; its separate model checks pixels and instruction timing.
    fast = 'Uart_Service' in program[0]
    for value in (0, 1, 58, 59, 255):
        for line in (252, 1):
            c = CPU(program)
            c.r[18] = value
            c.mem.update({0x3e:2, 0x84:8})
            c.put('sync_pulse', line)
            c.run('__vector_13')
            assert c.r[18] == value and not c.stack
        c = CPU(program)
        c.r = [(i*17+3)&255 for i in range(32)]
        c.r[18] = value
        before = c.r[:]
        c.stack = [c.r[30]] + ([0] if fast else []) + [c.r[31], c.r[0], c.r[1]]
        c.mem[0x4b] = 0  # Non-fast SREG scratch.
        def rasterizer(cpu):
            if cpu.pc != cpu.symbols['sub_video_mode0']:
                return False
            cpu.pc = cpu.stack.pop() | (cpu.stack.pop()<<8)
            cpu.r = [0x5a]*32
            return True
        c.hook = rasterizer
        c.run('sync_vmode')
        assert c.r == before and not c.stack, 'browser ISR did not restore registers'
    print('HSYNC/VSYNC and destructive-rasterizer wrapper preserve the live counter')
    for initial in range(60):
        for outcome in ('card-fail', 'theme-fail'):
            c = Selector(program, initial=initial, outcome=outcome).execute()
            cadence(c)
            assert c.probes == [initial, initial+60]
            assert c.theme == (c.fat if outcome == 'theme-fail' else [])
            assert len(c.messages) == len(c.fat) and not c.ready and not c.page_loads
            count += 1
        c = Selector(program, initial=initial, ready=True).execute()
        assert not c.fat and not c.theme and not c.messages and len(c.ready) == 120
        assert c.probes == [initial, initial+60]
        count += 1
        # Input arriving at any counter phase gets service before an SD retry.
        c = Selector(program, initial=initial, receive={0:b'UNFS\x1b'}).execute()
        assert c.entered == 0 and not c.fat and not c.probes
        count += 1
    for outcome in ('card-fail', 'theme-fail'):
        for when in range(1, 61):
            c = Selector(program, outcome=outcome, recover=when, polls=181).execute()
            assert c.fat == [0, 60] and c.page_loads == [60] and len(c.ready) == 120
            assert c.probes == [0,60,120,180]
            count += 1
    c = Selector(program, ready=True, outcome='success', fail_page=17, polls=181).execute()
    assert c.fat == [60] and c.page_loads == [60] and c.messages[0][0] == 17
    count += 1
    c = Selector(program, receive={i:b'noise' for i in range(120)}).execute()
    cadence(c)
    assert c.probes == [0,60] and c.entered is None
    count += 1
    c = Selector(program, receive={23:b'\x1b'}).execute()
    assert c.entered == 23 and c.fat == [0]
    count += 1
    print(f'Retry scheduler: {count} phase/error/ready/recovery/service-entry cases passed')
    return count


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('elf'); ap.add_argument('--baseline'); ap.add_argument('--report')
    args = ap.parse_args()
    result = dict(cases=suite(load(args.elf)), scope=__doc__)
    if args.baseline:
        old = Selector(load(args.baseline)).execute()
        assert old.fat == list(range(120)) and old.probes == [0,60]
        try:
            cadence(old)
        except AssertionError as error:
            assert error.args[0][0] == 'SD retries must share discovery polls'
            result['legacy_negative_control_rejected'] = True
        else:
            raise AssertionError('legacy retry-every-pass image unexpectedly passed')
        print('Negative control: archived retry-every-pass image rejected')
    if args.report:
        Path(args.report).write_text(json.dumps(result, indent=2)+'\n')

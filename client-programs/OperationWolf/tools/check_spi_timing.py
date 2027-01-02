"""Audit linked RAM transfers with independent TX, RX and CS timing bounds.

The physical UNTestRig TX boundary is 18 instruction-start cycles. RX=17 and
CS-instruction-start=17 are conservative software-model bounds, not measured board guarantees.
This check does not replace a hardware SRAM/logic-analyzer qualification.
"""
import hashlib
import json
from pathlib import Path
import subprocess
import tempfile
from avr_spi_model import AVR

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/port'


class SPI(AVR):
    def __init__(self, elf):
        super().__init__(elf)
        self.ram = bytearray((i * 37 + i // 256) & 255 for i in range(131072))
        self.selected = False
        self.phase = 0
        self.address = 0
        self.last = None
        self.received = 255
        self.command = 0
        self.mode = 0
        self.gaps = {'tx': [], 'rx': [], 'release': []}
        self.io = {0x2c: 0x50, 0x2d: 1}

    def io_bit(self, port, bit, value):
        if (port, bit) != (2, 4):
            return
        if value:
            if not self.selected:
                return  # Initial CS-high configuration before the first byte.
            gap = self.cycles - self.last
            self.gaps['release'].append(gap)
            assert gap >= 17, ('CS released too soon', hex(self.pc), gap)
        self.selected = not value
        self.phase = self.address = 0
        self.last = None

    def io_write(self, port, value):
        self.io[port] = value
        if port != 0x2e:
            return
        assert self.selected, ('Unselected SPI transfer', hex(self.pc))
        assert self.io[0x2c] == 0x50 and self.io[0x2d] & 1, 'Unexpected SPI mode/rate'
        if self.last is not None:
            gap = self.cycles - self.last
            self.gaps['tx'].append(gap)
            assert gap >= 18, ('SPI write collision', hex(self.pc), gap)
        self.last = self.cycles
        if not self.phase:
            self.command = value
            assert value in (1, 2, 3), ('Unexpected SRAM opcode', value)
        elif self.command == 1:
            assert value == 0x40
            self.mode = value
        elif self.phase < 4:
            self.address = ((self.address << 8) | value) & 0x1ffff
        else:
            if self.command == 3:
                self.received = self.ram[self.address]
            else:
                self.ram[self.address] = value
            self.address = (self.address + 1) & 0x1ffff
        self.phase += 1

    def io_read(self, port):
        if port != 0x2e:
            return self.io.get(port, 0)
        assert self.selected and self.command == 3
        gap = self.cycles - self.last
        self.gaps['rx'].append(gap)
        assert gap >= 17, ('Early SPI receive read', hex(self.pc), gap)
        return self.received


class PolledSD(AVR):
    """SPIF is initially stale from a fixed-cycle RAM access, as on the board."""
    def __init__(self, elf):
        super().__init__(elf)
        self.last = None
        self.spif = True
        self.clear_seen = False
        self.gaps = []

    def io_read(self, port):
        if port == 0x2d:
            if self.last is not None and self.cycles-self.last >= 17:
                self.spif = True
            self.clear_seen = self.spif
            return 1 | (0x80 if self.spif else 0)
        assert port == 0x2e
        if self.last is not None:
            assert self.cycles-self.last >= 17, ('Polled SD read too early', hex(self.pc))
        if self.clear_seen:
            self.spif = self.clear_seen = False
        return 255

    def io_write(self, port, value):
        assert port == 0x2e
        if self.last is not None:
            gap = self.cycles-self.last
            assert gap >= 18, ('Polled SD collision / stale SPIF', hex(self.pc), gap)
            self.gaps.append(gap)
        if self.clear_seen:
            self.spif = self.clear_seen = False
        self.last = self.cycles


class Flow(AVR):
    def io_read(self, port):
        assert port == 0x3f
        return 0x80


class Pins(AVR):
    def __init__(self, elf):
        super().__init__(elf)
        self.pins = {}

    def io_bit(self, port, bit, value):
        self.pins[port, bit] = value


def main():
    elf = OUT / 'OPWOLF.elf'
    # Never stamp a timing result with an unrelated/stale UZE's hash.
    with tempfile.TemporaryDirectory(prefix='opwolf-spi-') as temp:
        program = Path(temp)/'program.bin'
        subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(program)],check=True)
        data = program.read_bytes()
    assert (OUT/'OPWOLF.UZE').read_bytes()[512:512+len(data)] == data
    sym = {f[2]: int(f[0], 16) & 65535 for l in
           subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines()
           if len(f := l.split()) == 3}
    ram_entries = {name for name in sym if name.startswith('SpiRam')}
    assert ram_entries == {'SpiRamInit','SpiRamReadU8','SpiRamWriteU8','SpiRamReadInto','SpiRamWriteFrom'}, ('Add coverage for changed linked RAM entry points',sorted(ram_entries))
    totals = {'tx': [], 'rx': [], 'release': []}
    cases = []
    def record(cpu, name):
        assert not cpu.selected, name
        for k, v in cpu.gaps.items():
            totals[k].extend(v)
        cases.append(name)
    for length in (1, 2, 3, 16, 19, 32, 64, 128, 255, 256, 512):
        for address in (0, 0xfff0, 0x10000, 0x1fff0):
            for name in ('SpiRamReadInto', 'SpiRamWriteFrom'):
                c = SPI(elf)
                c.r[24] = address >> 16
                c.setword(22, address & 65535)
                c.setword(20, 0x300)
                c.setword(18, length)
                pattern = bytes((i * 23 + 11) & 255 for i in range(length))
                if name == 'SpiRamWriteFrom':
                    c.mem[0x300:0x300+length] = pattern
                else:
                    pattern = bytes(c.ram[(address+i) & 0x1ffff] for i in range(length))
                c.run(sym[name], -1)
                result = (bytes(c.mem[0x300:0x300+length]) if name == 'SpiRamReadInto'
                          else bytes(c.ram[(address+i) & 0x1ffff] for i in range(length)))
                assert result == pattern, (name, address, length)
                record(c, f'{name}:{address:05x}:{length}')
    for name in ('SpiRamReadU8', 'SpiRamWriteU8', 'SpiRamInit'):
        c = SPI(elf)
        c.r[24] = 1
        c.setword(22, 0x1234)
        c.r[20] = 0xa5
        expected = c.ram[0x11234]
        c.run(sym[name], -1)
        if name == 'SpiRamReadU8':
            assert c.r[24] == expected
        elif name == 'SpiRamWriteU8':
            assert c.ram[0x11234] == 0xa5
        else:
            assert c.r[24] == 1 and c.mode == 0x40
        record(c, name)
    # Execute real linked scanout, audio and UART instructions. Stop before the
    # HUD/finish path; those paths perform no SPI. No fixed hsync stub is used.
    for bank, camera, lines in ((0, 0, 167), (1, 64, 144), (0, 191, 144)):
        c = SPI(elf)
        c.r[3] = bank
        c.r[7] = 16 if lines == 144 else 0
        c.r[6] = c.r[11] = camera
        c.r[4] = 160 if lines == 144 else 168
        c.r[5] = 16 if lines == 144 else 0
        c.r[8] = lines
        c.r[16] = 3
        c.mem[sym['ApuNoiseLfsr']] = c.mem[sym['ApuNoiseDivider8']] = 1
        c.mem[sym['ApuNoiseReload8']] = 1
        c.run(sym['wolf_line'], sym['wolf_video_end'])
        record(c, f'scanout:{bank}:{camera}:{lines}')
        assert len(c.gaps['rx']) == lines * 65
    sd_gaps = []
    for command in (0x40, 0x51, 0xc0+41):
        c = PolledSD(elf)
        c.r[24] = command
        c.run(sym['send_cmd'], -1)
        assert c.r[24] == 255
        sd_gaps.extend(c.gaps)
        cases.append(f'polled-SD-stale-SPIF:{command:02x}')
    # Exhaust both branch/skip successors and all direct call/jump targets in
    # the callbacks that run under the video interrupt. Fail on indirect code
    # flow rather than silently skipping an unverified path.
    irq_paths = {}
    prologue = sym['__prologue_saves__']
    prologue_end = sym['__epilogue_restores__'] - 2
    assert c.code[prologue_end][1] == 'ijmp'
    # GCC's shared stack prologue returns through a constant Z loaded at
    # each direct caller. Verify that Z survives the entire helper.
    for pc in range(prologue, prologue_end, 2):
        _, op, arg, _ = c.code[pc]
        assert op in ('push','in','sub','sbc','cli','out'), (hex(pc), op)
        assert op in ('push','cli','out') or arg.split(',')[0].strip() not in ('r30','r31')
    for root in ('field_tick', 'WolfAudioTick', 'hsync_pulse', 'WolfFinish'):
        seen = set()
        pending = [sym[root]]
        verified_prologue = False
        while pending:
            pc = pending.pop()
            if pc in seen:
                continue
            seen.add(pc)
            size, op, arg, target = c.code[pc]
            args = [x.strip() for x in arg.split(',')]
            assert not (op == 'in' and int(args[1], 0) == 0x2e), (root, hex(pc))
            assert not (op == 'out' and int(args[0], 0) == 0x2e), (root, hex(pc))
            assert not (op == 'lds' and int(args[1], 0) == 0x4e), (root, hex(pc))
            assert not (op == 'sts' and int(args[0], 0) == 0x4e), (root, hex(pc))
            if op == 'ijmp' and pc == prologue_end and verified_prologue:
                continue  # Continuations were checked and queued at callers.
            assert op not in ('ijmp', 'icall', 'eijmp', 'eicall'), (root, 'Unverified indirect control flow', hex(pc))
            if op in ('ret', 'reti'):
                continue
            following = pc + size
            if op in ('jmp', 'rjmp'):
                if prologue <= target < prologue_end:
                    assert (target-prologue) % 2 == 0
                    low, high = c.code[pc-4], c.code[pc-2]
                    assert low[1] == high[1] == 'ldi'
                    lr, lv = [a.strip() for a in low[2].split(',')]
                    hr, hv = [a.strip() for a in high[2].split(',')]
                    assert lr == 'r30' and hr == 'r31'
                    assert (int(lv,0) | int(hv,0)<<8)*2 == following
                    verified_prologue = True
                    pending.append(following)
                pending.append(target)
                continue
            if op in ('call', 'rcall') or op.startswith('br'):
                pending.append(target)
            if op in ('sbrs', 'sbrc', 'sbis', 'sbic', 'cpse'):
                pending.append(following + c.code[following][0])
            pending.append(following)
        irq_paths[root] = len(seen)
    # The flow decision must be atomic against the RX producer, but a long
    # CLI near a sync edge would exceed the kernel's jitter compensation.
    # Execute the linked guard and both READY paths, with all ring fills.
    flow_read_to_restore = []
    for timer_low in (0, 28, 31, 32, 63, 64, 142, 255):
        for phase in (0, 5, 6, 7):
            for ready in (0, 1):
                for occupied in range(128):
                    f = Flow(elf)
                    f.mem[0x84] = timer_low
                    base = sym['wolf_serial']
                    f.mem[base+34] = phase
                    f.mem[base+35] = ready
                    f.mem[base+37] = 15
                    f.mem[sym['uart_rx_head']] = occupied
                    f.run(sym['flow'], -1)
                    guarded = 32 <= timer_low < 64
                    assert bool(f.cli_times) == guarded
                    if guarded:
                        restore = [t+1 for t,p,v in f.outputs if p == 0x3f]
                        assert len(restore) == 1
                        # Conservatively count from function entry, before
                        # even the timer read, through SREG restoration.
                        flow_read_to_restore.append(restore[0])
    maximum_flow_cycles = max(flow_read_to_restore)
    room = min(period-t for period in (910, 1820) for t in range(period)
               if t & 0xe0 == 0x20)
    assert maximum_flow_cycles < room, (maximum_flow_cycles, room)
    init = Pins(elf)
    init.run(sym['InitializeVideoMode'], -1)
    assert init.pins[1, 7] == init.pins[2, 7] == 0, 'PA7 must release without a 5 V pull-up'
    assert init.pins[0x0b, 1] == 1, 'Disabled UART TX must idle high to avoid firmware BREAK/reset'
    assert init.mem[sym['ApuNoiseLfsr']] == 1
    report = {
        'status': 'passed', 'uze_sha256': hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
        'cases': len(cases), 'instruction_start_minimum_cycles': {k: min(v) for k, v in totals.items()},
        'linked_ram_entry_points': sorted(ram_entries),
        'events_checked': {k: len(v) for k, v in totals.items()},
        'polled_sd_write_minimum_cycles': min(sd_gaps),
        'stale_spif_handoff_checked': True,
        'interrupt_callback_instructions_without_spi': irq_paths,
        'atomic_flow_guard_cases': 8*4*2*128,
        'flow_entry_to_sreg_restore_max_cycles': maximum_flow_cycles,
        'guarded_timer_window_minimum_cycles_before_compare': room,
        'startup_pa7_released_and_tx_idle_high': True,
        'noise_lfsr_seeded': True,
        'tx_bound_cycles': 18, 'rx_model_bound_cycles': 17, 'cs_instruction_start_model_bound_cycles': 17,
        'hardware_qualified': False,
        'scope': 'Linked AVR RAM initialization, reads, writes, bank wrap and complete bitmap scanout; physical RX/CS limits remain unmeasured',
    }
    (OUT/'spi-timing-checks.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()

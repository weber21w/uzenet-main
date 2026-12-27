"""Execute linked poller with timed serial pins and independent decoder oracle.

No interrupts are inserted: this checks the shortest possible waits. GPIO
electrical delays and real Hyperkin hardware still require board qualification.
"""
import ctypes as C
import hashlib
import json
import random
import subprocess
from avr_spi_model import AVR
from check import ROOT, OUT, symbols
from check_input import Aim, Input


class Controller(AVR):
    def __init__(self, elf, buttons, motion):
        super().__init__(elf)
        self.buttons, self.motion = buttons, motion
        self.index = 0
        self.latch = False
        self.clock = True
        self.edges = []
        self.reads = []
        self.falls = []

    def io_bit(self, port, bit, value):
        assert port == 2 and bit in (2, 3), (port, bit)
        if bit == 2:
            self.latch = value
            self.edges.append((self.cycles, value))
            if not value:
                self.index = 0
        else:
            if not value:
                assert not self.latch
                self.falls.append(self.cycles)
            elif not self.clock:
                self.index += 1
            self.clock = value

    def io_read(self, port):
        assert port == 0 and not self.clock and not self.latch, port
        self.reads.append(self.cycles)
        assert self.index < 32
        value = 255
        for p in range(2):
            bit = ((self.buttons[p] >> self.index) & 1 if self.index < 16
                   else (self.motion[p] >> (31-self.index)) & 1)
            if bit:
                value &= ~(1 << p)
        return value


def main():
    sym = {k: v & 65535 for k, v in symbols().items()}
    elf = OUT/'OPWOLF.elf'
    uze = (OUT/'OPWOLF.UZE').read_bytes()
    program = (OUT/'OPWOLF.bin').read_bytes()
    assert uze[512:512+len(program)] == program
    library = OUT/'controller-reference.so'
    subprocess.run(['cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror',
                    '-shared', '-fPIC', str(ROOT/'src/input.c'), '-o', str(library)], check=True)
    lib = C.CDLL(str(library))
    lib.WolfInputProfile.argtypes = [C.POINTER(Aim), C.c_uint8]
    lib.WolfInputDecode.argtypes = [C.POINTER(Aim), C.c_uint16, C.c_uint16, C.POINTER(Input)]
    rand = random.Random(0x4d4f5553)
    timings = {k: [] for k in ('latch', 'first_clock', 'sample_spacing', 'motion_boundary', 'sample_setup')}
    cases = []
    for mice in range(4):
        for menu in (False, True):
            for profile in range(6):
                buttons = [((32768 | rand.choice((0, 256, 512, 768))) if mice & (1 << p)
                            else rand.randrange(4096)) for p in range(2)]
                motion = [rand.randrange(65536) for _ in range(2)]
                cpu = Controller(elf, buttons, motion)
                cpu.flash[:len(program)] = program
                cpu.mem[sym['wolf_scene']] = int(not menu)
                cpu.mem[sym['wolf_overlay']:sym['wolf_overlay']+128] = bytes([255])*128
                cpu.mem[sym['wolf_aim_speed']] = profile | ((5-profile) << 3)
                cpu.setword(24, 0x500)
                expected = bytearray()
                for p in range(2):
                    aim = Aim(96+64*p, 64, 32, 0, 0, 32, 88, 8)
                    start = sym['wolf_aim']+p*8
                    cpu.mem[start:start+8] = bytes(aim)
                    setting = profile if p == 0 else 5-profile
                    lib.WolfInputProfile(C.byref(aim), setting)
                    value = Input()
                    lib.WolfInputDecode(C.byref(aim), buttons[p], motion[p] if mice else 0, C.byref(value))
                    value.reserved = setting+1
                    expected.extend(bytes(value))
                cpu.run(sym['WolfInputPoll'], -1)
                assert cpu.mem[0x500:0x508] == expected, (mice, menu, profile, list(cpu.mem[0x500:0x508]), list(expected))
                assert cpu.mem[sym['wolf_mouse_ports']] == mice
                assert len(cpu.reads) == (32 if mice else 16)
                assert cpu.r[1] == 0
                assert cpu.mem[sym['wolf_overlay']:sym['wolf_overlay']+128] == bytes(128)
                latch = cpu.edges[1][0]-cpu.edges[0][0]
                first = cpu.falls[0]-cpu.edges[1][0]
                gaps = [b-a for a, b in zip(cpu.reads, cpu.reads[1:])]
                setup = [r-f for r, f in zip(cpu.reads, cpu.falls)]
                # Conservative 12/8/8/16 us floors at 28.63636 MHz; these
                # exceed the documented Hyperkin 170/336 SNES master cycles.
                assert latch >= 344, latch
                assert first >= 230, first
                assert min(gaps) >= 230, min(gaps)
                assert min(setup) >= 8, min(setup)
                timings['latch'].append(latch)
                timings['first_clock'].append(first)
                timings['sample_spacing'].extend(gaps)
                timings['sample_setup'].extend(setup)
                if mice:
                    assert gaps[15] >= 459, gaps[15]
                    timings['motion_boundary'].append(gaps[15])
                if menu:
                    wanted = ((buttons[0] >> 4) & 3) | (((buttons[1] >> 4) & 3) << 2)
                    assert cpu.mem[sym['wolf_menu_keys']] == wanted
                cases.append({'mouse_ports': mice, 'menu': menu, 'profiles': [profile+1, 6-profile], 'poll_cycles': cpu.cycles})
    report = {'status': 'passed', 'uze_sha256': hashlib.sha256(uze).hexdigest(),
              'scope': 'Linked AVR poller, timed synthetic serial pins and C decoder comparison; no interrupts or physical hardware',
              'hardware_tested': False, 'minimum_cycles': {k: min(v) for k, v in timings.items()},
              'minimum_microseconds': {k: min(v)/28.63636 for k, v in timings.items()},
              'timing_reference': 'https://snes.nesdev.org/wiki/Mouse#Hyperkin_Mouse', 'cases': cases}
    (OUT/'controller-timing-checks.json').write_text(json.dumps(report, indent=2)+'\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()

"""A clock-counting interpreter for short linked AVR routines (ATmega644)."""
import os, re, subprocess, tempfile

IO = dict(PORTB=0x05, DDRA=0x01, GPIOR0=0x1e, EEDR=0x20, EEARL=0x21, GPIOR1=0x2a, GPIOR2=0x2b, SREG=0x3f)
UCSR0A, UDR0, OCR2A = 0xc0, 0xc6, 0xb3


def flash_image(elf):
    with tempfile.TemporaryDirectory(prefix='jnb-flash-') as tmp:
        out = os.path.join(tmp, 'flash.bin')
        subprocess.run(['avr-objcopy', '-O', 'binary', '-R', '.eeprom', elf, out], check=True)
        return open(out, 'rb').read()


class Avr:
    def __init__(self, elf):
        self.code, self.sym = {}, {}
        for line in subprocess.check_output(['avr-objdump', '-d', elf], text=True).splitlines():
            m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\S+)\s*([^;]*)(?:;\s*(?:0x([0-9a-f]+))?)?', line)
            if m:
                args = [a.strip() for a in m[4].split(',')] if m[4].strip() else []
                self.code[int(m[1], 16)] = (len(m[2].split()), m[3], args, int(m[5], 16) if m[5] else None)
        for line in subprocess.check_output(['avr-nm', elf], text=True).splitlines():
            a = line.split()
            if len(a) == 3:
                self.sym[a[2]] = int(a[0], 16) & 0xffff
        self.flash = flash_image(elf)
        self.mem = bytearray(0x1100)
        self.r = [0] * 32
        self.z = self.c = self.t = 0
        self.uart = []      # received bytes waiting
        self.sent = []
        self.udre = True
        self.events = []    # (clock, address, value) for I/O writes

    def read(self, a):
        if a == UCSR0A:
            return (0x80 if self.uart else 0) | (0x20 if self.udre else 0)
        if a == UDR0:
            return self.uart.pop(0)
        return self.mem[a]

    def write(self, a, v):
        if a == UDR0:
            assert self.udre, 'transmit buffer overwritten'
            self.sent.append(v)
        self.events.append((self.clock, a, v))
        self.mem[a] = v

    def run(self, name, limit=4000):
        """CALL a routine; returns its clocks, RET included, CALL not."""
        pc, stack, sp0 = self.sym[name], [], None
        self.clock, self.events = 0, []
        r = self.r
        n = lambda s: int(s, 0)
        reg = lambda s: int(s[1:])
        while True:
            size, op, a, target = self.code[pc]
            nxt, cost = pc + size, 1
            skip = False
            if op in ('rjmp', 'jmp'): nxt, cost = target, 2 if op == 'rjmp' else 3
            elif op in ('rcall', 'call'):
                stack.append(nxt); nxt, cost = target, 3 if op == 'rcall' else 4
            elif op == 'ret':
                self.clock += 4
                if not stack:
                    return self.clock
                pc = stack.pop(); assert isinstance(pc, int); continue
            elif op == 'ijmp': nxt, cost = (r[31] << 8 | r[30]) * 2, 2
            elif op == 'push': stack.append(('r', r[reg(a[0])])); cost = 2
            elif op == 'pop':
                v = stack.pop(); assert v[0] == 'r'; r[reg(a[0])] = v[1]; cost = 2
            elif op == 'mov': r[reg(a[0])] = r[reg(a[1])]
            elif op == 'movw':
                d, s = reg(a[0]), reg(a[1]); r[d], r[d + 1] = r[s], r[s + 1]
            elif op == 'ldi': r[reg(a[0])] = n(a[1])
            elif op == 'in': r[reg(a[0])] = self.read(n(a[1]) + 0x20)
            elif op == 'out': self.write(n(a[0]) + 0x20, r[reg(a[1])])
            elif op == 'lds': r[reg(a[0])] = self.read(n(a[1]) & 0xffff); cost = 2
            elif op == 'sts': self.write(n(a[0]) & 0xffff, r[reg(a[1])]); cost = 2
            elif op == 'ld': assert a[1] == 'Z'; r[reg(a[0])] = self.read(r[31] << 8 | r[30]); cost = 2
            elif op == 'st': assert a[0] == 'Z'; self.write(r[31] << 8 | r[30], r[reg(a[1])]); cost = 2
            elif op == 'lpm':
                z = r[31] << 8 | r[30]; r[reg(a[0])] = self.flash[z] if z < len(self.flash) else 0xff; cost = 3
            elif op in ('sbi', 'cbi'):
                p, b = n(a[0]) + 0x20, 1 << n(a[1])
                self.write(p, self.mem[p] | b if op == 'sbi' else self.mem[p] & ~b); cost = 2
            elif op in ('sbrs', 'sbrc'): skip = bool(r[reg(a[0])] >> n(a[1]) & 1) == (op == 'sbrs')
            elif op == 'cpse': skip = r[reg(a[0])] == r[reg(a[1])]
            elif op in ('subi', 'cpi', 'sub', 'cp', 'sbci'):
                d = reg(a[0]); v = n(a[1]) if op in ('subi', 'cpi', 'sbci') else r[reg(a[1])]
                x = r[d] - v - (self.c if op == 'sbci' else 0)
                self.c = int(x < 0); z = int(x & 255 == 0)
                self.z = z & self.z if op == 'sbci' else z
                if op not in ('cpi', 'cp'): r[d] = x & 255
            elif op == 'add':
                d = reg(a[0]); x = r[d] + r[reg(a[1])]; self.c = x >> 8; r[d] = x & 255; self.z = int(not r[d])
            elif op in ('inc', 'dec'):
                d = reg(a[0]); r[d] = r[d] + (1 if op == 'inc' else -1) & 255; self.z = int(not r[d])
            elif op == 'andi': d = reg(a[0]); r[d] &= n(a[1]); self.z = int(not r[d])
            elif op in ('and', 'tst'): d = reg(a[0]); r[d] &= r[reg(a[-1])]; self.z = int(not r[d])
            elif op in ('eor', 'clr'): d = reg(a[0]); r[d] ^= r[reg(a[-1])]; self.z = int(not r[d])
            elif op == 'set': self.t = 1
            elif op == 'clt': self.t = 0
            elif op == 'nop': pass
            elif op in ('breq', 'brne', 'brcs', 'brcc', 'brts', 'brtc'):
                f, want = {'breq': (self.z, 1), 'brne': (self.z, 0), 'brcs': (self.c, 1), 'brcc': (self.c, 0),
                           'brts': (self.t, 1), 'brtc': (self.t, 0)}[op]
                if f == want: nxt, cost = target, 2
            else:
                raise AssertionError(f'unhandled {op} at {pc:#x}')
            if skip:
                words = self.code[nxt][0] // 2; nxt += words * 2; cost = 1 + words
            r[0:32] = [x & 255 for x in r]
            self.clock += cost
            assert self.clock < limit, 'runaway routine'
            pc = nxt

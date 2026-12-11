"""Execute linked AVR mixer instructions; verify every RX/sync branch's timing.

Usage: python3 test_uart_cycles.py default/radio.dis default/browser.sym
Generate inputs with avr-objdump -dz and avr-nm (not source-level estimates).
"""
import re
import sys
from pathlib import Path

RING_BYTES=int(re.search(r"#define RADIO_RX_BYTES\s+(\d+)", (Path(__file__).resolve().parents[1]/"radio_uart_config.h").read_text())[1])

code = {}
for line in Path(sys.argv[1]).read_text().splitlines():
    m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)', line)
    if m:
        addr, raw, op, operands = m.groups()
        target = re.search(r';\s*0x([0-9a-f]+)', operands)
        args = operands.split(';')[0].strip().replace(' ', '').split(',')
        code[int(addr, 16)] = (len(raw.split()), op, args,
                              int(target[1], 16) if target else None)
symbols = {}
for line in Path(sys.argv[2]).read_text().splitlines():
    parts = line.split()
    if len(parts) == 3:
        symbols[parts[2]] = int(parts[0], 16) & 0xffff

class AVR:
    def __init__(self, phase, data, head, tail, pcm_wrap=False, tail_slot=0):
        self.r = list(range(32))
        self.r[30] = phase
        self.mem = bytearray(65536)
        self.word('radio_rx_head', symbols['radio_rx_buf'] + head)
        self.mem[symbols['radio_rx_tail_slot']]=tail_slot
        ptr=symbols['radio_rx_tail']+tail_slot*2
        self.mem[ptr:ptr+2]=(symbols['radio_rx_buf']+tail).to_bytes(2,'little')
        other=symbols['radio_rx_tail']+(tail_slot^1)*2
        self.mem[other:other+2]=b'\xff\xff' # unfinished inactive publication
        self.word('mix_pos', symbols['mix_buf'] + ((1046 if phase==2 else 1046) if pcm_wrap else 0))
        self.fifo = list(data)
        self.cycles = 0
        self.edges = []
        self.reads = []
        self.polls = []
        self.spi_writes=[]
        self.pixel_writes=[]
        self.pcm_writes=[]
        self.flash=bytearray(65536)
        self.C = self.Z = 0

    def word(self, name, value=None):
        p = symbols[name]
        if value is None:
            return self.mem[p] | self.mem[p+1] << 8
        self.mem[p:p+2] = value.to_bytes(2, 'little')

    def run(self, entry):
        pc = symbols[entry]
        calls, stack = [], []
        for _ in range(50000):
            if getattr(self,'hook',None):self.hook(self,pc)
            size, op, a, target = code[pc]
            nextpc, cost = pc + size, 1
            reg = lambda s: int(s[1:])
            num = lambda s: int(s, 0)
            if op == 'push': stack.append(self.r[reg(a[0])]); cost = 2
            elif op == 'pop': self.r[reg(a[0])] = stack.pop(); cost = 2
            elif op == 'ldi': self.r[reg(a[0])] = num(a[1])
            elif op == 'lds':
                p = num(a[1]); cost = 2
                if p == 0xc0:
                    self.polls.append(self.cycles)
                    value = 0x80 if self.fifo else 0
                elif p == 0xc6:
                    assert self.fifo, 'UDR read without RXC'
                    value = self.fifo.pop(0)
                    self.reads.append(self.cycles)
                else: value = self.mem[p]
                self.r[reg(a[0])] = value
            elif op == 'sts':
                self.mem[num(a[0])] = self.r[reg(a[1])]; cost = 2
                if num(a[0])==0xb3:self.pcm_writes.append((self.cycles,self.r[reg(a[1])]))
            elif op=='lpm':
                p=self.r[30]|self.r[31]<<8
                self.r[reg(a[0])]=self.flash[p];cost=3
                if '+' in a[1]:p+=1;self.r[30:32]=[p&255,p>>8]
            elif op=='ldd':
                pair=28 if a[1].startswith('Y') else 30
                p=(self.r[pair]|self.r[pair+1]<<8)+int(a[1].split('+')[1],0)
                self.r[reg(a[0])]=self.mem[p];cost=2
            elif op=='mul':
                product=self.r[reg(a[0])]*self.r[reg(a[1])]
                self.r[:2]=[product&255,product>>8];self.C=product>>15;self.Z=int(product==0);cost=2
            elif op in ('ld', 'st', 'std'):
                operand=a[1] if op=='ld' else a[0]
                pair=28 if operand.startswith('Y') else 26 if operand.startswith('X') else 30
                p = self.r[pair] | self.r[pair+1] << 8
                if op == 'std':p+=int(a[0].split('+')[1],0)
                if op == 'ld': self.r[reg(a[0])] = self.mem[p]
                else: self.mem[p] = self.r[reg(a[1])]
                if op!='std' and '+' in ','.join(a):
                    p += 1; self.r[pair], self.r[pair+1] = p & 255, p >> 8
                cost = 2
            elif op in ('lsr','ror'):
                dst=reg(a[0]);v=self.r[dst];carry=self.C
                self.C=v&1;self.r[dst]=(v>>1)|((carry<<7) if op=='ror' else 0);self.Z=int(self.r[dst]==0)
            elif op=='swap':
                dst=reg(a[0]);v=self.r[dst];self.r[dst]=((v<<4)|(v>>4))&255
            elif op=='mov':self.r[reg(a[0])]=self.r[reg(a[1])]
            elif op=='eor':self.r[reg(a[0])]^=self.r[reg(a[1])]
            elif op in ('add','adc','subi','sbci','sub','sbc'):
                dst=reg(a[0]);rhs=num(a[1]) if op in ('subi','sbci') else self.r[reg(a[1])]
                result=self.r[dst]+rhs+(self.C if op=='adc' else 0) if op in ('add','adc') else self.r[dst]-rhs-(self.C if op in ('sbci','sbc') else 0)
                self.C=int(result>255 if op in ('add','adc') else result<0);self.r[dst]=result&255;self.Z=int((result&255)==0 and (self.Z if op in ('adc','sbc','sbci') else True))
            elif op in ('adiw','sbiw'):
                dst=reg(a[0]);result=(self.r[dst]|self.r[dst+1]<<8)+(num(a[1]) if op=='adiw' else -num(a[1]));self.C=int(result>65535 if op=='adiw' else result<0);result&=65535;self.r[dst:dst+2]=[result&255,result>>8];self.Z=int(result==0);cost=2
            elif op=='cpse':
                if self.r[reg(a[0])]==self.r[reg(a[1])]:
                    skipped=code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('cp', 'cpi', 'cpc'):
                rhs = num(a[1]) if op == 'cpi' else self.r[reg(a[1])]
                result = self.r[reg(a[0])] - rhs - (self.C if op == 'cpc' else 0)
                self.C = int(result < 0)
                self.Z = int((result & 255) == 0 and (self.Z if op == 'cpc' else True))
            elif op in ('brcs', 'brcc', 'brne', 'breq'):
                taken = self.C if op == 'brcs' else not self.C if op=='brcc' else (not self.Z if op == 'brne' else self.Z)
                if taken: nextpc, cost = target, 2
            elif op in ('sbrs', 'sbrc'):
                bit = bool(self.r[reg(a[0])] & (1 << num(a[1])))
                if bit == (op == 'sbrs'):
                    skipped = code[nextpc][0]; nextpc += skipped; cost += skipped // 2
            elif op == 'rjmp': nextpc, cost = target, 2
            elif op=='jmp':nextpc,cost=int(a[0],0),3
            elif op=='ijmp':nextpc,cost=(self.r[30]|self.r[31]<<8)*2,2
            elif op=='in':
                p=num(a[1]);sp=0x10ff-len(stack)
                self.r[reg(a[0])]=(sp&255) if p==0x3d else sp>>8 if p==0x3e else ((self.mem[0x5f]&~3)|self.C|(self.Z<<1)) if p==0x3f else self.mem[p+32]
            elif op=='out':
                p=num(a[0])+32;self.mem[p]=self.r[reg(a[1])]
                if p==0x5f:self.C=self.mem[p]&1;self.Z=(self.mem[p]>>1)&1
                if p==0x4e:self.spi_writes.append((self.cycles,self.mem[p]))
                if p==0x28:self.pixel_writes.append((self.cycles,self.mem[p]))
            elif op in ('rcall','call'):
                calls.append(nextpc);nextpc=int(a[0],0) if op=='call' else target;cost=4 if op=='call' else 3
            elif op in ('ret','reti'):
                self.cycles += 4
                if not calls:
                    assert not stack
                    return
                pc = calls.pop(); continue
            elif op == 'movw':
                dst, src = map(reg, a); self.r[dst:dst+2] = self.r[src:src+2]
            elif op=='andi':
                dst=reg(a[0]);self.r[dst]&=num(a[1]);self.Z=int(self.r[dst]==0)
            elif op=='and':
                dst=reg(a[0]);self.r[dst]&=self.r[reg(a[1])];self.Z=int(self.r[dst]==0)
            elif op in ('or', 'ori'):
                dst = reg(a[0]); rhs = num(a[1]) if op == 'ori' else self.r[reg(a[1])]
                self.r[dst] |= rhs; self.Z = int(self.r[dst] == 0)
            elif op == 'inc':
                dst=reg(a[0]);self.r[dst]=(self.r[dst]+1)&255;self.Z=int(self.r[dst]==0)
            elif op == 'dec':
                dst = reg(a[0]); self.r[dst] = (self.r[dst] - 1) & 255
                self.Z = int(self.r[dst] == 0)
            elif op in ('sbis','sbic'):
                bit=bool(self.mem[num(a[0])+32]&(1<<num(a[1])))
                if bit==(op=='sbis'):
                    skipped=code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('sbi','cbi'):
                cost=2;p=num(a[0])+32;mask=1<<num(a[1])
                if op=='sbi':self.mem[p]|=mask
                else:self.mem[p]&=~mask
                if p==0x25 and op=='sbi':self.edges.append(self.cycles+cost)
            elif op not in ('nop','sei'): raise AssertionError((hex(pc), op, a))
            self.cycles += cost
            pc = nextpc
        raise AssertionError('instruction limit')

if '#define RADIO_NATIVE47 1' in (Path(__file__).resolve().parents[1]/'radio_audio_config.h').read_text():
    exec(Path(__file__).with_name('test_uart_cycles47.inc').read_text())
else:
    exec(Path(__file__).with_name('test_uart_cycles_legacy.inc').read_text())

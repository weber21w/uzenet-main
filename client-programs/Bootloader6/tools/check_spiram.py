#!/usr/bin/env python3
"""Run linked SPI primitives against a small 23LC-compatible device model.

Checks addressing and probe decisions; does not validate physical bus timing.
"""
import re
import subprocess
import sys

elf = sys.argv[1]
symbols = {}
for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)
ops = {}
for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
    match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
    if match:
        ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])


class Device:
    def __init__(self, size, floating=255):
        self.size = size
        self.floating = floating
        self.memory = {}
        self.selected = False
        self.index = 0
        self.command = 0
        self.address = 0
        self.result = 0
        self.mode = None

    def select(self, selected):
        self.selected = selected
        self.index = 0
        self.address = 0

    def transfer(self, byte):
        self.result = self.floating
        if not self.selected or not self.size:
            return
        if self.index == 0:
            self.command = byte
        elif self.command == 1:
            self.mode = byte
        elif self.index <= 3:
            self.address = (self.address << 8) | byte
        else:
            address = self.address % self.size
            if self.command == 2:
                self.memory[address] = byte
            elif self.command == 3:
                self.result = self.memory.get(address, 0)
            self.address += 1
        self.index += 1


def execute(device, name, registers=None, ram=None):
    if ram is None: ram={}
    regs = [0] * 32
    if registers:
        for index, value in registers.items():
            regs[index] = value
    stack = []
    pc = symbols[name]
    zero = carry = False
    for _ in range(20000):
        size, op, argument = ops[pc]
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        args = argument.split(';')[0].strip().split(', ')
        next_pc = pc + size
        reg = lambda value: int(value[1:])
        value = lambda text: int(text, 0)
        if op == 'ldi':
            regs[reg(args[0])] = value(args[1])
        elif op in ('mov', 'movw'):
            dest, source = reg(args[0]), reg(args[1])
            width = 2 if op == 'movw' else 1
            regs[dest:dest+width] = regs[source:source+width]
        elif op in ('eor','and'):
            if op=='eor': regs[reg(args[0])] ^= regs[reg(args[1])]
            else: regs[reg(args[0])] &= regs[reg(args[1])]
            zero = regs[reg(args[0])] == 0
        elif op in ('inc','dec'):
            index = reg(args[0])
            regs[index] = (regs[index] + (1 if op=='inc' else -1)) & 255
            zero = regs[index] == 0
        elif op in ('cpi','add','adc','sub','sbc'):
            index=reg(args[0])
            operand=value(args[1]) if op=='cpi' else regs[reg(args[1])]
            operand+=int(carry) if op in ('adc','sbc') else 0
            result=regs[index]+operand if op in ('add','adc') else regs[index]-operand
            old_zero=zero
            carry,zero=not 0<=result<=255,(result&255)==0
            if op=='sbc': zero=zero and old_zero
            if op!='cpi':regs[index]=result&255
        elif op=='mul':
            result=regs[reg(args[0])]*regs[reg(args[1])]
            regs[0],regs[1]=result&255,result>>8
            zero,carry=result==0,bool(result&32768)
        elif op=='lds':regs[reg(args[0])]=ram.get(value(args[1]),0)
        elif op=='sts':ram[value(args[0])]=regs[reg(args[1])]
        elif op=='st':
            index={'X':26,'Y':28,'Z':30}[args[0][0]]
            address=regs[index]|regs[index+1]<<8
            ram[address]=regs[reg(args[1])]
            if args[0].endswith('+'):
                address=(address+1)&65535
                regs[index],regs[index+1]=address&255,address>>8
        elif op in ('brne', 'breq','brcc','brcs'):
            if (carry if op in ('brcc','brcs') else zero) == (op in ('breq','brcs')):
                next_pc = int(target[1], 16)
        elif op in ('sbrs', 'sbrc'):
            if bool(regs[reg(args[0])] & (1 << value(args[1]))) == (op == 'sbrs'):
                next_pc += ops[next_pc][0]
        elif op in ('sbi', 'cbi'):
            if (value(args[0]), value(args[1])) == (2, 4):
                device.select(op == 'cbi')
        elif op == 'out':
            if value(args[0]) == 0x2e:
                device.transfer(regs[reg(args[1])])
        elif op == 'in':
            regs[reg(args[0])] = 0x80 if value(args[1]) == 0x2d else device.result
        elif op in ('rcall', 'rjmp'):
            if op == 'rcall':
                stack.append(next_pc)
            next_pc = int(target[1], 16)
        elif op == 'ret':
            if not stack:
                return regs
            next_pc = stack.pop()
        else:
            raise AssertionError((hex(pc), op, argument))
        pc = next_pc
    raise AssertionError('SPI routine did not return')


for size, floating in ((0, 0), (0, 255), (32768, 255), (65536, 255),
                       (131072, 255), (262144, 255)):
    device = Device(size, floating)
    result = execute(device, 'SpiRam_Probe')[24]
    assert result == (0x55 if size >= 131072 else 0), (size, floating, result)
    assert not device.selected
    if size:
        assert device.mode == 0x40
for address in (0, 1, 255, 256, 65535, 65536, 131071):
    device = Device(131072)
    registers = {20: address >> 16, 23: (address >> 8) & 255, 22: address & 255, 24: 0x37}
    execute(device, 'SpiRam_Write', registers)
    assert device.memory == {address: 0x37}
    assert execute(device, 'SpiRam_Read', registers)[24] == 0x37
    assert not device.selected
for command in (2, 3):
    device = Device(131072)
    regs = execute(device, 'SpiRam_Start_Zero', {20: 1, 22: 0xAA, 23: 0x55, 24: command})
    assert device.selected and device.command == command and device.address == 0
    assert (regs[20], regs[22], regs[23]) == (0, 0, 0)
    execute(device, 'SpiRam_End')
    assert not device.selected
device = Device(131072)
regs = execute(device, 'SpiRam_Read_Zero', {20: 1, 21: 0xCC, 22: 0xAA, 23: 0x55, 24: 2})
assert device.selected and device.command == 3 and device.address == 0
assert regs[20:24] == [0, 0, 0, 0]
execute(device, 'SpiRam_End')
assert not device.selected
print('SPI RAM model OK: absent/32K/64K rejected, 128K/256K accepted, byte addressing and zero-address streams verified')

# The catalog retains SBIW's Z flag across a byte transfer. Verify the
# linked helper's complete body uses only SREG-preserving instructions,
# accesses only SPI I/O, and branches within the helper itself.
pending = [symbols['SpiRam_Transfer']]
seen = set()
while pending:
    pc = pending.pop()
    if pc in seen:
        continue
    seen.add(pc)
    size, op, argument = ops[pc]
    assert op in ('out', 'in', 'sbrs', 'sbrc', 'rcall', 'rjmp', 'ret'), ('SPI byte clobbers SREG', op)
    args = argument.split(';')[0].strip().split(', ')
    if op == 'out':
        assert int(args[0], 0) == 0x2E
    elif op == 'in':
        assert int(args[1], 0) in (0x2D, 0x2E)
    if op in ('rjmp', 'rcall'):
        pending.append(int(re.search(r'; 0x([0-9a-f]+)', argument)[1], 16))
    if op in ('sbrs', 'sbrc'):
        pending.append(pc + size + ops[pc + size][0])
    if op not in ('ret', 'rjmp'):
        pending.append(pc + size)
print('SPI byte contract OK: linked transfer and shared SD wait preserve all SREG flags')

if 'Bar_Request' in symbols:
    address=lambda name:symbols[name]&65535
    for name in ('res_sd_sector','res_file_list'):
        if name in symbols: assert not address(name)&255, f'{name} lost page alignment'
    initial={i:(i*17)&255 for i in range(2,18)}
    for row in range(24):
        for height in range(1,9):
            device=Device(131072)
            block=b'BR'+bytes([row,0x3F,9])+bytes([0xA8]*height+[0]*(8-height))+bytes([0xFC]*height+[0]*(8-height))+bytes([255]*height+[0]*(8-height))
            device.memory={0:0x53,65535:0x29,65536:0x55,**{0x1FF00+i:b for i,b in enumerate(block)}}
            before=device.memory.copy()
            ram={address('bar_pending'):1,address('bar_row'):23,address('linecol')+191:255}
            regs=execute(device,'Bar_Request',initial,ram)
            assert regs[1]==0 and all(regs[i]==b for i,b in initial.items())
            assert not device.selected and not ram[address('bar_pending')]
            assert ram[address('bar_row')]==row
            assert bytes(ram[address('progress_tile')+i] for i in range(16))==block[5:21]
            assert bytes(ram[address('linecol')+row*8+i] for i in range(8))==block[21:]
            assert ram[address('pal_fg')+15]==0x3F and ram[address('pal_bg')+15]==9
            before[0x1FF00]=0
            assert device.memory==before, 'mailbox consumed anything other than its marker'
            snapshot=ram.copy()
            execute(device,'Bar_Request',initial,ram)
            assert ram==snapshot, 'consumed mailbox reapplied'
        for width in range(39):
            ram={address('bar_row'):row,**{address('vram')+i:0x55 for i in range(912)}}
            execute(Device(131072),'Graphics_Progress',{24:width,22:38},ram)
            expected=bytearray([0x55]*912)
            expected[row*38:row*38+38]=bytes([123]*width+[124]*(38-width))
            assert bytes(ram[address('vram')+i] for i in range(912))==expected
    for block in (b'XX\0',b'BR\x18',b'BR\xff'):
        device=Device(131072);device.memory={0x1FF00+i:b for i,b in enumerate(block)}
        ram={address('bar_pending'):1,address('bar_row'):23}
        execute(device,'Bar_Request',initial,ram)
        assert ram=={address('bar_pending'):0,address('bar_row'):23}
        assert not device.selected
    for floating in (0,255):
        ram={address('bar_pending'):1,address('bar_row'):23}
        execute(Device(0,floating),'Bar_Request',initial,ram)
        assert ram=={address('bar_pending'):0,address('bar_row'):23}
    print('Bar model OK: 24 rows x 8 heights, all 39 widths, one-shot consumption, unchanged transfer staging/registers, absent RAM and invalid markers/rows fall back')

#!/usr/bin/env python3
"""Execute the linked background browser status state machine."""
import pathlib
import re
import subprocess
import sys
from uart_model import uart_registers
import tempfile

symbols, ops = {}, {}
elf = sys.argv[1]
for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)
for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
    match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
    if match:
        ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])
uart = uart_registers(symbols)
raw = 'upload_finish' in symbols
query = b'\x1f' if raw else b'?'
probe = b'\x1e' if raw else b'L'
pluses = b'+'*4 if raw else b'+\0'*4
origin = min(ops)
with tempfile.TemporaryDirectory() as directory:
    path = pathlib.Path(directory)/'text.bin'
    subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', elf, path], check=True)
    flash = path.read_bytes()

def address(name): return symbols[name] & 65535

class CPU:
    def __init__(self):
        self.r, self.m, self.sent = [0]*32, {}, []
        self.c = self.z = False
        self.irq = True
        self.m[uart.status] = 2
        self.r[11] = 1
        self.tx_delay = self.tx_busy = self.tx_waits = 0
    def run(self, name, stop=None):
        pc, stack = symbols[name], []
        r,m=self.r,self.m
        reg=lambda s:int(s[1:])
        for _ in range(20000):
            if stop is not None and pc == symbols[stop]:return
            if pc == symbols['ClearRAM']:
                start=r[26]|r[27]<<8; count=r[24]|r[25]<<8
                m.update({i:0 for i in range(start,start+count)})
                r[26],r[27]=(start+count)&255,(start+count)>>8
                r[24]=r[25]=0;self.z=True;self.c=False
                if not stack:return
                pc=stack.pop();continue
            size,op,arg=ops[pc]; args=arg.split(';')[0].strip().split(', ')
            target=re.search(r'; 0x([0-9a-f]+)',arg)
            nxt=pc+size
            if op=='ldi':r[reg(args[0])]=int(args[1],0)
            elif op=='in':r[reg(args[0])]=m.get(int(args[1],0)+32,0)
            elif op=='out':m[int(args[0],0)+32]=r[reg(args[1])]
            elif op in ('lds','sts'):
                if op=='lds':
                    loc=int(args[1],0)
                    if loc==uart.status:
                        r[reg(args[0])]=(m.get(loc,0)&3) | (0 if self.tx_busy else 0x60)
                        if self.tx_busy:self.tx_busy-=1;self.tx_waits+=1
                    else:r[reg(args[0])]=m.get(loc,0)
                else:
                    loc=int(args[0],0)
                    # Status flags are read-only/W1C, not stored UART config.
                    # Detailed TXC timing is checked by check_fast_frames.py.
                    m[loc]=r[reg(args[1])] & (3 if loc==uart.status else 255)
                    if loc==uart.status and r[reg(args[1])] & 0x40:assert not self.irq
                    if loc==uart.data:
                        if 'Uart_Service' in symbols:assert not self.irq
                        assert not self.tx_busy, 'transmitted while UDR was occupied'
                        self.sent.append(m[loc]);self.tx_busy=self.tx_delay
            elif op=='mov':r[reg(args[0])]=r[reg(args[1])]
            elif op=='movw':
                d,a=reg(args[0]),reg(args[1]);r[d:d+2]=r[a:a+2]
            elif op=='sbiw':
                d=reg(args[0]);v=(r[d]|r[d+1]<<8)-int(args[1],0)
                r[d],r[d+1]=v&255,(v>>8)&255;self.c=v<0;self.z=(v&65535)==0
            elif op=='swap':
                d=reg(args[0]);r[d]=((r[d]<<4)|(r[d]>>4))&255
            elif op=='neg':
                d=reg(args[0]);r[d]=(-r[d])&255;self.z=r[d]==0;self.c=r[d]!=0
            elif op in ('ld','st','lpm'):
                pointer=args[0] if op=='st' else (args[1] if len(args)>1 else 'Z')
                index={'X':26,'Y':28,'Z':30}[pointer[0]]
                loc=r[index]|r[index+1]<<8
                if op=='st':m[loc]=r[reg(args[1])]
                else:r[reg(args[0])]=flash[loc-origin] if op=='lpm' else m.get(loc,0)
                if pointer.endswith('+'):
                    loc+=1;r[index]=loc&255;r[index+1]=loc>>8
            elif op in ('cpi','cp','sub','subi','sbc','sbci','add','adc'):
                dst=reg(args[0]); rhs=int(args[1],0) if op in ('cpi','subi','sbci') else r[reg(args[1])]
                rhs += self.c if op in ('sbc','sbci','adc') else 0
                value=r[dst]+rhs if op in ('add','adc') else r[dst]-rhs
                self.c=value<0 or value>255
                self.z=(value&255)==0 and (self.z if op in ('sbc','sbci') else True)
                if op not in ('cp','cpi'):r[dst]=value&255
            elif op in ('eor','and','or','andi','ori'):
                dst=reg(args[0]);rhs=int(args[1],0) if op.endswith('i') else r[reg(args[1])]
                r[dst]=r[dst]^rhs if op=='eor' else r[dst]&rhs if op in ('and','andi') else r[dst]|rhs
                self.z=r[dst]==0
            elif op in ('inc','dec'):
                dst=reg(args[0]);r[dst]=(r[dst]+(1 if op=='inc' else -1))&255;self.z=r[dst]==0
            elif op=='mul':
                value=r[reg(args[0])]*r[reg(args[1])];r[0]=value&255;r[1]=value>>8
                self.z=value==0;self.c=bool(value&32768)
            elif op in ('sbrc','sbrs'):
                if bool(r[reg(args[0])]&(1<<int(args[1],0))) == (op=='sbrs'):nxt+=ops[nxt][0]
            elif op in ('breq','brne','brcs','brcc'):
                if {'breq':self.z,'brne':not self.z,'brcs':self.c,'brcc':not self.c}[op]:nxt=int(target[1],16)
            elif op in ('rjmp','rcall'):
                if op=='rcall':stack.append(nxt)
                nxt=int(target[1],16)
            elif op=='ret':
                if not stack:return
                nxt=stack.pop()
            elif op in ('sec','clc'):self.c=op=='sec'
            elif op in ('cli','sei'):self.irq=op=='sei'
            else:raise AssertionError((hex(pc),op,arg))
            pc=nxt
        raise AssertionError('unbounded state-machine call')
    def crc(self,row,value):
        self.r[8]=row
        following=address('vram')+(row+2)*38+1
        self.r[28],self.r[29]=following&255,following>>8
        start=address('res_sd_sector')+0x14e
        self.m.update({start+i:b for i,b in enumerate(value.to_bytes(4,'little'))})
        self.run('Status_Row')
    def page(self,base,count=16):
        self.r[16],self.r[17],self.r[7]=base&255,base>>8,count
        self.m.update({address('vram')+i:0 for i in range(912)})
        for row in range(count):self.crc(row,checksum(base,row))
    def receive(self,row,crc,status=1):
        for byte in reply(row,crc,status):
            self.r[24]=byte;self.run('Status_Byte');assert self.c
            assert self.r[1]==0, 'marker address calculation left r1 nonzero'
    def feed(self, packet):
        for byte in packet:
            self.r[24] = byte
            self.r[30:32] = [0xa5, 0x5a]
            self.run('Status_Byte')
            assert self.c and self.r[1] == 0
    def tiles(self):
        return [self.m.get(address('vram')+i, 0) for i in range(912)]

    def marked(self,row):return self.m.get(address('vram')+(row+1)*38+33,0)

def checksum(base,row):return 0x11220000+base+row
def reply(row,crc,status=1):return packet(row,crc,hint if status else [0]*5)

# Every aligned record stores exactly four CRC bytes and its two-byte title
# pointer. Guard the rest of the cache and both ends; scratch r20 is arbitrary.
for row in range(16):
    for scratch in (0,1,4,255):
        cpu=CPU();cache=address('res_flash_sector')
        guarded={cache+i:(i*37+0xA5)&255 for i in range(-8,264)}
        cpu.m.update(guarded);cpu.r[20]=scratch
        crc=0x2b00ff80^row;cpu.crc(row,crc)
        following=address('vram')+(row+2)*38+1
        record=crc.to_bytes(4,'little')+following.to_bytes(2,'little')
        expected=guarded|{cache+row*16+i:b for i,b in enumerate(record)}
        assert {loc:cpu.m[loc] for loc in guarded}==expected,(row,scratch)

# Cold starts and transfer exits must discard an arbitrary prior CRC/register
# value before it can be interpreted as a partial status-reply address.
for value in range(256):
    for entry,stop in (('main','Tileset_Load'),('Game_Selector','Game_Selector_loop')):
        cpu=CPU();cpu.r[address('status_rx_pos')]=value
        cpu.run(entry,stop=stop)
        assert cpu.r[address('status_rx_pos')]==0
        cpu.r[24]=0x1b;cpu.run('Status_Byte')
        assert not cpu.c, 'fresh service byte was consumed as a stale reply'

def packet(tag, crc, suffix):
    return b'=' + bytes([tag]) + crc.to_bytes(4, 'little') + bytes(suffix)

hint = [ord(c)-32 for c in '+~25m']
cases = 0
for count in (1, 7, 16):
    for tag in range(256):
        cpu = CPU()
        cpu.page(0, count)
        # Distinct nonblank title cells and guards reveal accidental overwrites.
        cpu.m.update({address('vram')+i: (i*17+9) % 95 for i in range(912)})
        expected = cpu.tiles()
        if tag < count:
            start = (tag+1)*38+33
            expected[start:start+5] = hint
        cpu.feed(packet(tag, checksum(0, tag & 15), hint))
        assert cpu.tiles() == expected, (count, tag)
        cases += 1

for base in (0, 16, 240, 256, 4096, 65520):
    cpu = CPU()
    cpu.page(base, 15 if base == 65520 else 16)
    for row in range(cpu.r[7]):
        start = (row+1)*38+33
        cpu.feed(packet(row, checksum(base, row), hint))
        assert cpu.tiles()[start:start+5] == hint
        cpu.feed(packet(row, checksum(base, row), [0]*5))
        assert cpu.tiles()[start:start+5] == [0]*5
        cases += 2
    # A page switch at any byte boundary must not apply the prior ROM's hint.
    reply = packet(2, checksum(base, 2), hint)
    for split in range(1, len(reply)):
        cpu = CPU()
        cpu.page(base)
        cpu.feed(reply[:split])
        cpu.page(base ^ 16)
        expected = cpu.tiles()
        cpu.feed(reply[split:])
        assert cpu.tiles() == expected
        cases += 1

# A valid CRC on the new page remains a useful hint, regardless of old index.
cpu = CPU()
cpu.page(16)
cpu.crc(2, checksum(0, 2))
cpu.feed(packet(2, checksum(0, 2), hint))
assert cpu.tiles()[3*38+33:4*38] == hint
cases += 1

for pos in range(5):
    for tile in range(256):
        cpu = CPU()
        cpu.page(0)
        suffix = list(hint)
        suffix[pos] = tile
        cpu.feed(packet(0, checksum(0, 0), suffix))
        expected = [0]*912
        # Invalid glyphs stop copying; earlier glyphs may already be visible.
        valid = suffix if tile < 95 else suffix[:pos]
        expected[71:71+len(valid)] = valid
        assert cpu.tiles() == expected and max(cpu.tiles()) < 95
        cases += 1

for error in range(1, 8):
    cpu = CPU()
    cpu.page(0)
    cpu.m[address('uart_rx_errors')] = error
    cpu.feed(packet(0, checksum(0, 0), hint))
    assert not any(cpu.tiles())
    cases += 1
cpu = CPU()
cpu.page(0)
cpu.r[11] = 0
cpu.feed(packet(0, checksum(0, 0), hint))
assert not any(cpu.tiles())
cases += 1


# Each query finishes before navigation can change the foreground page/cache.
# Escaped CRC bytes still use real upload_send, including local UDR waits.
cpu=CPU();cpu.page(32);cpu.crc(0,0x2b2b2b2b);cpu.tx_delay=3
cpu.run('Status_Poll')
assert not cpu.c and cpu.irq and bytes(cpu.sent)==query+b'\x00'+pluses and cpu.tx_waits==(15 if raw else 27)
cpu.page(256);cpu.tx_busy=0
before=len(cpu.sent);cpu.run('Status_Poll')
assert bytes(cpu.sent[before:])==query+b'\x01'+checksum(256,1).to_bytes(4,'little')
assert raw or b'++' not in bytes(cpu.sent)
cpu.tx_busy=5;before=len(cpu.sent);waits=cpu.tx_waits
cpu.run('Status_Poll')
assert len(cpu.sent)>before and cpu.tx_waits>=waits+5
before=bytes(cpu.sent);cpu.r[11]=0;cpu.run('Status_Poll')
assert not cpu.c and bytes(cpu.sent)==before

# Every visible row gets a complete request; a shorter page resets the index.
for count in (1,7,16):
    cpu=CPU();cpu.page(0,count)
    for row in range(count*2):
        before=len(cpu.sent);cpu.run('Status_Poll')
        assert bytes(cpu.sent[before:])==query+bytes([row%count])+checksum(0,row%count).to_bytes(4,'little')
    cpu.r[5]=255;cpu.run('Status_Poll');assert cpu.r[5]==1

# L can follow a whole query, but must wait until its final byte left UDR.
# It must never occur inside the six-byte request, including escaped CRCs.
cpu=CPU();cpu.page(0);cpu.crc(0,0x2b2b2b2b);cpu.tx_delay=3
cpu.run('upload_poll_ret')
assert bytes(cpu.sent)==query+b'\0'+pluses+probe and cpu.tx_waits==(18 if raw else 30)
print(f'ETA suffix cases: {cases}')
print('Page status OK: all rows/16-bit browser indices, CRC-keyed late/partial replies, ETA clear, '
      'all 256 row tags with arbitrary scratch pointers, UART errors, complete raw/quoted queries, '
      'local-TX waits and discovery between packets')

"""Execute the linked scanout instruction subset and check pixels/cycle spacing.

This focused AVR model is independent of the assembly macros. It is not a
hardware/emulator substitute; it verifies the actual linked loads, pointers,
branches and OUT cadence for all 144 lines of the non-scrolling 4bpp profile.
"""
import json
from pathlib import Path
import re
import unittest
from paths import artifact

ROOT = Path(__file__).resolve().parents[1]

def symbols(profile):
    return {name:int(addr,16)&65535 for addr,_,name in
            (line.split() for line in artifact(profile,'.sym').read_text().splitlines() if len(line.split())==3)}

class AVR:
    def __init__(self, profile):
        self.code={}
        for line in artifact(profile,'.lss').read_text().splitlines():
            m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
            if m:
                pc,raw,op,args=m.groups()
                target=re.search(r';\s*0x([0-9a-f]+)',args)
                self.code[int(pc,16)]=(len(raw.split()),op,args.split(';')[0].strip(),int(target[1],16) if target else None)
        self.r=[0]*32; self.mem=bytearray(65536); self.flash=bytearray(65536)
        self.pc=0; self.cycles=0; self.c=0; self.z=0; self.n=0; self.v=0; self.t=0
        self.stack=[]; self.calls=[]; self.outputs=[]; self.syncs=[]; self.sync_rises=[]
    def word(self,r): return self.r[r] | self.r[r+1]<<8
    def setword(self,r,v): self.r[r]=v&255; self.r[r+1]=(v>>8)&255
    def run(self,start,stop):
        self.pc=start
        for _ in range(1000000):
            if self.pc==stop: return
            size,op,arg,target=self.code[self.pc]
            nextpc=self.pc+size; cost=1
            a=[s.strip() for s in arg.split(',')] if arg else []
            reg=lambda s:int(s[1:])
            if op=='ldi': self.r[reg(a[0])]=int(a[1],0)
            elif op=='mov': self.r[reg(a[0])]=self.r[reg(a[1])]
            elif op=='movw': self.setword(reg(a[0]),self.word(reg(a[1])))
            elif op in ('add','adc','sub','sbc','cp','cpc','cpi','subi','sbci'):
                dst=reg(a[0]); rhs=int(a[1],0) if op in ('cpi','subi','sbci') else self.r[reg(a[1])]
                carry=self.c if op in ('adc','sbc','cpc','sbci') else 0
                lhs=self.r[dst];old_z=self.z
                v=lhs+rhs+carry if op in ('add','adc') else lhs-rhs-carry
                self.v=int(bool((~(lhs^rhs) if op in ('add','adc') else lhs^rhs)&(lhs^(v&255))&128))
                self.c=int(v<0 or v>255); self.z=int((v&255)==0 and (old_z if op in ('sbc','sbci','cpc') else 1)); self.n=(v>>7)&1
                if op not in ('cp','cpc','cpi'): self.r[dst]=v&255
            elif op in ('eor','and','andi','or','ori'):
                d=reg(a[0]); rhs=int(a[1],0) if op in ('andi','ori') else self.r[reg(a[1])]
                self.r[d]=self.r[d]^rhs if op=='eor' else (self.r[d]|rhs if op in ('or','ori') else self.r[d]&rhs)
                self.z=int(self.r[d]==0); self.n=self.r[d]>>7;self.v=0
            elif op=='swap':
                d=reg(a[0]);v=self.r[d];self.r[d]=((v<<4)|(v>>4))&255
            elif op=='neg':
                d=reg(a[0]);self.c=int(self.r[d]!=0);self.r[d]=(-self.r[d])&255
                self.z=int(self.r[d]==0);self.n=self.r[d]>>7;self.v=int(self.r[d]==128)
            elif op=='com':
                d=reg(a[0]);self.r[d]^=255;self.c=1;self.z=int(self.r[d]==0); self.n=self.r[d]>>7
            elif op=='in':self.r[reg(a[0])]=self.io_read(int(a[1],0))
            elif op=='mul':
                self.setword(0,self.r[reg(a[0])]*self.r[reg(a[1])]); cost=2
            elif op=='bst': self.t=(self.r[reg(a[0])]>>int(a[1]))&1
            elif op=='bld':
                d=reg(a[0]);bit=int(a[1]);self.r[d]=(self.r[d]&~(1<<bit))|(self.t<<bit)
            elif op in ('lsr','ror','asr'):
                d=reg(a[0]); v=self.r[d]
                self.r[d]=(v>>1)|((self.c<<7) if op=='ror' else (v&128) if op=='asr' else 0)
                self.c=v&1; self.z=int(self.r[d]==0); self.n=self.r[d]>>7
            elif op=='lpm' and not a:
                self.r[0]=self.flash[self.word(30)];cost=3
            elif op in ('ld','ldd','lpm','st','std'):
                store=op in ('st','std')
                pointer=a[0] if store else a[1]
                p={'X':26,'Y':28,'Z':30}[pointer[0]]
                addr=(self.word(p)+(int(pointer.split('+')[1],0) if op in ('ldd','std') else 0))&65535
                if store: self.mem[addr]=self.r[reg(a[1])]
                else: self.r[reg(a[0])]=(self.flash if op=='lpm' else self.mem)[addr]
                if pointer.endswith('+'): self.setword(p,addr+1)
                cost=3 if op=='lpm' else 2
            elif op=='lds': self.r[reg(a[0])]=self.mem[int(a[1],0)]; cost=2
            elif op=='sts': self.mem[int(a[0],0)]=self.r[reg(a[1])]; cost=2
            elif op=='out':
                port=int(a[0],0);value=self.r[reg(a[1])]
                self.outputs.append((self.cycles,port,value))
                if hasattr(self,'io_write'):self.io_write(port,value)
            elif op in ('push','pop'):
                if op=='push': self.stack.append(self.r[reg(a[0])])
                else: self.r[reg(a[0])]=self.stack.pop()
                cost=2
            elif op in ('inc','dec'):
                d=reg(a[0]); self.r[d]=(self.r[d]+(1 if op=='inc' else -1))&255; self.z=int(self.r[d]==0); self.n=self.r[d]>>7
            elif op in ('adiw','sbiw'):
                d=reg(a[0]);v=self.word(d)+(1 if op=='adiw' else -1)*int(a[1],0)
                self.setword(d,v);self.c=int(v<0 or v>65535);self.z=int((v&65535)==0);cost=2
            elif op=='ijmp':
                nextpc=self.word(30)*2; cost=2
            elif op in ('rjmp','jmp','call','rcall'):
                if op in ('call','rcall'): self.calls.append(nextpc)
                nextpc=target; cost={'rjmp':2,'jmp':3,'call':4,'rcall':3}[op]
            elif op=='ret':
                if not self.calls: return
                nextpc=self.calls.pop(); cost=4
            elif op in ('breq','brne','brcs','brcc','brpl','brmi','brge','brlt'):
                take={'breq':self.z,'brne':not self.z,'brcs':self.c,'brcc':not self.c,'brpl':not self.n,'brmi':self.n,'brge':not(self.n^self.v),'brlt':self.n^self.v}[op]
                if take: nextpc=target; cost=2
            elif op=='cpse':
                if self.r[reg(a[0])]==self.r[reg(a[1])]:
                    skipped=self.code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('sbrc','sbrs'):
                bit=(self.r[reg(a[0])]>>int(a[1]))&1
                if bit==(op=='sbrs'):
                    skipped=self.code[nextpc][0]; nextpc+=skipped; cost+=skipped//2
            elif op in ('sbic','sbis'):
                bit=(self.io_read(int(a[0],0))>>int(a[1]))&1
                if bit==(op=='sbis'):
                    skipped=self.code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('cbi','sbi'):
                cost=2
                if op=='cbi' and a==['0x05','0']: self.syncs.append(self.cycles)
                if op=='sbi' and a==['0x05','0']: self.sync_rises.append(self.cycles)
                if hasattr(self,'io_bit'):self.io_bit(int(a[0],0),int(a[1],0),op=='sbi')
            elif op=='nop': pass
            else: raise AssertionError(f'Unsupported instruction {self.pc:x}: {op} {arg}')
            self.cycles+=cost; self.pc=nextpc
        raise AssertionError('Instruction limit reached')

class ScanoutTests(unittest.TestCase):
    def test_4bpp_tile_copy(self):
        sym=symbols('ladx')
        for function,source in [('CopyRamTile','mem'),('CopyFlashTile','flash')]:
            cpu=AVR('ladx')
            data=bytes((i*29+17)&255 for i in range(32))
            if source=='mem':
                base=sym['ram_tiles']
            else:
                base=0x9000
                cpu.mem[sym['tile_table_lo']]=base&255
                cpu.mem[sym['tile_table_hi']]=base>>8
            getattr(cpu,source)[base+32:base+64]=data
            cpu.r[24]=1; cpu.r[22]=59
            cpu.run(sym[function],-1)
            self.assertEqual(cpu.mem[sym['ram_tiles']+59*32:sym['ram_tiles']+60*32],data)

    def test_4bpp_frame(self):
        cpu=AVR('ladx'); sym=symbols('ladx')
        palette=bytes((i*17)&255 for i in range(16))
        for page in range(2):
            for b in range(256): cpu.mem[sym['vm14_lut_ram']+page*256+b]=palette[(b>>(4 if page==0 else 0))&15]
        tiledata=bytes((i*73+19)&255 for i in range(60*32))
        cpu.mem[sym['ram_tiles']:sym['ram_tiles']+len(tiledata)]=tiledata
        tilemap=bytes((i*7)%60 for i in range(360))
        cpu.mem[sym['vram']:sym['vram']+360]=tilemap
        cpu.setword(28,sym['vram']); cpu.r[8]=144
        cpu.run(sym['next_tile_line'],sym['text_frame_end'])
        outputs=[(t,v) for t,p,v in cpu.outputs if p==8]
        self.assertEqual(len(outputs),144*161)
        self.assertEqual(outputs[0][0]-cpu.syncs[0],299,'Active video must fit the 1440-cycle capture window')
        for y in range(144):
            line=outputs[y*161:(y+1)*161]
            expected=[]
            for x in range(160):
                t=tilemap[y//8*20+x//8]
                b=tiledata[t*32+y%8*4+x%8//2]
                expected.append(palette[(b>>(4 if x%2==0 else 0))&15])
            self.assertEqual([v for _,v in line],expected+[0],f'line {y}')
            self.assertEqual({b[0]-a[0] for a,b in zip(line,line[1:])},{9})
        periods=[b-a for a,b in zip(cpu.syncs,cpu.syncs[1:])]
        print('4bpp HSYNC periods:',sorted(set(periods)))
        self.assertEqual(len(set(periods)),1,'Tile-row boundaries must not change line length')
        self.assertEqual(periods[0],1820)

    def test_2bpp_mixed_ram_rom(self):
        sym=symbols('m14test')
        for row in range(8):
            cpu=AVR('m14test')
            palette=[0xFF,0x25,0x92,0x00]
            for page in range(4):
                for b in range(256): cpu.mem[sym['vm14_lut_ram']+page*256+b]=palette[(b>>(6-page*2))&3]
            data=bytes((i*37+11)&255 for i in range(32*16))
            cpu.mem[sym['ram_tiles']:sym['ram_tiles']+len(data)]=data
            cpu.flash[0x9000:0x9000+len(data)]=data[::-1]
            ids=bytes(i if i%2==0 else 32+i for i in range(20))
            cpu.mem[sym['vram']:sym['vram']+20]=ids
            cpu.setword(28,sym['vram']); cpu.setword(2,0x9000-32*16+row*2)
            cpu.setword(4,sym['ram_tiles']+row*2)
            cpu.run(sym['render_tile_line_2bpp'],-1)
            expected=[]
            for t in ids:
                source=data if t<32 else data[::-1]
                for x in range(8):
                    b=source[(t%32)*16+row*2+x//4]
                    expected.append(palette[(b>>(6-(x%4)*2))&3])
            line=[(t,v) for t,p,v in cpu.outputs if p==8]
            self.assertEqual([v for _,v in line],expected+[0])
            self.assertEqual({b[0]-a[0] for a,b in zip(line,line[1:])},{9})

    def test_asset_pack(self):
        pack=(ROOT/'default/LADX.DAT').read_bytes()
        self.assertEqual(len(pack),3*4096)
        for offset in range(0,len(pack),4096):
            r=pack[offset:offset+4096]
            self.assertEqual(r[:5],b'LAR1\x02')
            count,sprite=r[6:8]
            self.assertEqual(sprite,count-4)
            self.assertLessEqual(count+9,60)
            length=int.from_bytes(r[8:10],'little')
            self.assertEqual(length,16+360+count*32+400+162)
            self.assertEqual(sum(r[12:12+length])&65535,int.from_bytes(r[10:12],'little'))
            self.assertLess(max(r[28:388]),sprite)

if __name__=='__main__': unittest.main(verbosity=2)

"""Run linked effect prefetch against every original offline-rendered frame."""
import json,unittest
from pathlib import Path
from unittest.mock import patch
from test_scanout import AVR,symbols
ROOT=Path(__file__).resolve().parents[1]

class SfxCodec(unittest.TestCase):
    def test_all_effect_frames_are_lossless_in_linked_boss_and_bottle_programs(self):
        for folder,assets,base in (('chain-tail','combat',0xf4e0),('chain-boss','boss',0xf500),('chain-bottle','combat',0xf4e0)):
            build=ROOT/'default'/folder;data=ROOT/'default'/assets
            program='boss' if assets=='boss' else 'combat'
            with patch('test_scanout.artifact',lambda profile,suffix:build/(program+suffix)):
                cpu=AVR('effects');s=symbols('effects')
            raw=(build/(program+'.bin')).read_bytes();cpu.flash[:len(raw)]=raw
            # The model's stack has byte pushes and separate call returns.
            # Lower avr-libc's register-save wrappers to the same ABI pushes.
            pro=s['__prologue_saves__'];epi=s['__epilogue_restores__']
            ep_end=next(a for a in sorted(cpu.code) if a>=epi and cpu.code[a][1]=='ret')
            next_stub=0xf400;wrappers={};registers=[*range(2,18),28,29]
            for address,(width,op,arg,target) in list(cpu.code.items()):
                kind='pro' if target is not None and pro<=target<epi else 'epi' if target is not None and epi<=target<=ep_end else None
                if op not in ('jmp','rjmp') or kind is None:continue
                key=(kind,target)
                if key not in wrappers:
                    wrappers[key]=next_stub
                    subset=registers[(target-(pro if kind=='pro' else epi))//2:]
                    ops=[('push' if kind=='pro' else 'pop',f'r{r}') for r in (subset if kind=='pro' else reversed(subset))]
                    ops.append(('ijmp' if kind=='pro' else 'ret',''))
                    for opcode,operand in ops:
                        cpu.code[next_stub]=(2,opcode,operand,None);next_stub+=2
                cpu.code[address]=(width,op,arg,wrappers[key])
            packed=(data/'SFX.DAT').read_bytes();reference=(data/'sfx-frames.bin').read_bytes()
            cpu.mem[base:base+len(packed)]=packed
            def unexpected_io(port):
                if port in (0x3d,0x3e):return 0 # Reloaded Y is consumed only by the ABI wrapper.
                raise AssertionError(('Unexpected IO',hex(cpu.pc),hex(port)))
            cpu.io_read=unexpected_io
            # Model only the SPI transport; Sfx/SfxFrame, metadata addressing,
            # wave-prefix copying, channel strides and release run as linked AVR.
            stub=[('movw','r30,r22'),('movw','r26,r20'),('ld','r0,Z+'),('st','X+,r0'),('dec','r18'),('brne','.-8'),('ret','')]
            pc=s['SpiRamReadInto']
            for i,(op,arg) in enumerate(stub):cpu.code[pc+i*2]=(2,op,arg,pc+4 if op=='brne' else None)
            for id,e in enumerate(json.loads((data/'sfx.json').read_text())):
                if e['name']=='SWITCH' and folder!='chain-bottle':continue
                cpu.r=[0]*32;cpu.stack=[];cpu.calls=[];cpu.run(s['SfxStop'],-1)
                cpu.r[24]=id;cpu.run(s['Sfx'],-1)
                ch=e['channel'];stride=(4,21,3)[ch];at=(0,4,25)[ch]
                for frame in range(e['frames']):
                    cpu.run(s['SfxFrame'],-1)
                    actual=bytearray(cpu.mem[s['sfx_buffer']+at:s['sfx_buffer']+at+stride])
                    if ch==1:actual[20]=int(bool(actual[2]&128));actual[2]&=3
                    start=e['reference_offset']+frame*stride
                    self.assertEqual(actual,reference[start:start+stride],(folder,e['name'],frame))
                    self.assertEqual(cpu.mem[s['sfx_left']+ch],e['frames']-frame-1)
                    self.assertEqual(cpu.mem[s['sfx_mask']],(1,4,8)[ch])
                    self.assertEqual(cpu.r[1],0)
                cpu.run(s['SfxFrame'],-1);self.assertEqual(cpu.mem[s['sfx_mask']],0)
            effects=json.loads((data/'sfx.json').read_text())
            self.assertEqual(next(e for e in effects if e['name']=='JUMP')['request'],13)
            self.assertEqual(next(e for e in effects if e['name']=='FALL')['request'],8)

if __name__=='__main__':unittest.main(verbosity=2)

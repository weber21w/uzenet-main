#!/usr/bin/env python3
"""Extract original idle/walk data and execute isolated GBC routine oracles.

These isolated locomotion vectors exclude collision, combat, AI, menus and
world services. Collision is checked by gbc_collision.py separately. No
complete gameplay/TAS qualification is claimed by these routine vectors.
"""
import json
from pathlib import Path
import struct
import sys
from gbc_port import ROOT,OUT,DEPS,ROM,EXPECTED,source,write,record,digest
from gbc_logic import listing
D=OUT/'logic'


def offset(bank,address):
    assert 0x4000<=address<0x8000
    return bank*16384+address-0x4000


class Original:
    def __init__(self):
        sys.path.insert(0,str(DEPS))
        from pyboy import PyBoy
        local=D/'source.gbc';write(local,source())
        self.p=PyBoy(str(local),window='null',sound_emulated=False,cgb=True);self.p.set_emulation_speed(0)
        with (OUT/'reference/demo-000.state').open('rb') as f:self.p.load_state(f)
        self.p.memory[0xffff]=0;self.p.memory[0xff0f]=0;self.p.memory[0xff40]=0
        # The saved VBlank can be inside the audio ISR with WRAM bank 7
        # selected. Isolated main-game routines require their caller's bank 1.
        self.p.memory[0xff70]=1
        self.result=None;self.buttons=0;self.call_actor_base=0xc200
        for pc in (0x1a41,0x1ac):self.p.hook_register(0,pc,self._return,pc)
    def _return(self,pc):
        p=self.p
        assert self.result is None,'Routine returned twice'
        base=self.call_actor_base
        self.result=dict(actor=bytes(p.memory[base:base+64]),held=p.memory[0xffb7],pressed=p.memory[0xffb8],reset=int(pc==0x1ac),
            a=p.register_file.A,f=p.register_file.F,hl=p.register_file.HL,return_pc=pc,
            room=bytes(p.memory[base+64:base+84]))
        p.register_file.HL=0xc0a1;p.memory[0xc0a1]|=16;p.register_file.PC=0x022d
    def buttons_to(self,value):
        for i,name in enumerate(('a','b','select','start','right','left','up','down')):
            if (self.buttons^value)&(1<<i):
                (self.p.button_press if value&(1<<i) else self.p.button_release)(name)
        self.buttons=value
    def call(self,entry,actor=None,held=None,buttons=None,hl=0xc222,de=0xc200):
        p=self.p;self.result=None
        self.call_actor_base=de&0xff00
        if actor is not None:p.memory[self.call_actor_base:self.call_actor_base+64]=actor
        if held is not None:p.memory[0xffb7]=held
        if buttons is not None:self.buttons_to(buttons)
        p.memory[0x2000]=1;p.memory[0xff8e]=1;p.memory[0xff8f]=0xfe
        p.memory[0xdff0]=0x41;p.memory[0xdff1]=0x1a
        p.register_file.SP=0xdff0;p.register_file.D=de>>8;p.register_file.E=de&255
        p.register_file.HL=hl;p.register_file.PC=entry
        for _ in range(4):
            p.tick(1,False,False)
            if self.result is not None:break
        assert self.result is not None,('Original did not return',hex(entry),hex(p.register_file.PC))
        return self.result
    def close(self):self.p.stop(save=False)


def main():
    rom=source();D.mkdir(parents=True,exist_ok=True)
    for bank,start,end in ((0,0x7d5,0x80d),(0,0x25d1,0x25e2),(0,0x2755,0x2797),(0,0x2977,0x2994),
        (0,0x3eb6,0x3f04),(1,0x4116,0x41c6),(0,0xfd1,0x1009),(0,0x1066,0x1071)):
        write(D/f'{bank:02x}-{start:04x}.asm.txt',listing(bank,start,end))
    words=lambda at,n:list(struct.unpack('<'+'H'*n,rom[at:at+n*2]))
    movement=rom[0x10155:0x10185]
    tables={};origins=[]
    for kind in (5,21):
        at=0x1f11+kind*3;bank=rom[at+2];h=offset(bank,int.from_bytes(rom[at:at+2],'little'))
        meta,anim,art=words(h,3);roots=words(offset(bank,anim),8)
        low=min(roots);high=max(roots)+11
        tables[kind]=dict(bank=bank,roots=roots,start=low,bytes=rom[offset(bank,low):offset(bank,high)],meta=meta,art=art)
        origins.append(dict(kind=kind,header_bank=bank,header_rom_offset=h,animation_table_cpu=anim,
            animation_range_cpu=[low,high],animation_range_rom_offset=offset(bank,low)))
    lines=['/* Generated from immutable cartridge data. */','.section .progmem.gbc_logic,"a",@progbits',
        '.global gbc_direction_table,gbc_move_roots,gbc_move_records',
        'gbc_direction_table: .byte '+','.join(map(str,rom[0x416f:0x417f])),
        'gbc_move_roots: .word '+','.join(map(str,words(0x10000,8))),
        'gbc_move_records: .byte '+','.join(map(str,movement))]
    for kind,t in tables.items():
        lines+= [f'.global gbc_gfx_roots_{kind},gbc_gfx_records_{kind}',
            f'gbc_gfx_roots_{kind}: .word '+','.join(map(str,t['roots'])),
            f'gbc_gfx_records_{kind}: .byte '+','.join(map(str,t['bytes']))]
    write(D/'tables.inc','\n'.join(lines)+'\n')
    write(D/'layout.inc','\n'.join(f'#define GBC_GFX_BASE_{k} {t["start"]}\n#define GBC_GFX_BANK_{k} {t["bank"]}' for k,t in tables.items())+'\n')
    o=Original();iv=[];vectors=[]
    try:
        for buttons in range(256):
            for old in (0,255,buttons,buttons^255):
                r=o.call(0x7d5,held=old,buttons=buttons)
                assert (r['held'],r['pressed'],r['reset'])==(buttons,(buttons^old)&buttons,int(buttons&15==15))
                iv.append((buttons,old,r['held'],r['pressed'],r['reset']))
        snapshot=(OUT/'reference/demo-000.wram').read_bytes()
        seeds=[]
        for who in range(2):
            a=bytearray(snapshot[0x200+who*256:0x240+who*256]);a[1]=who*2
            a[2]=1;a[3]=0;a[4]=0;a[0xc]=0;a[0xd]=0;a[0xb]=0
            a=o.call(0x4197,a)['actor'];a=o.call(0x27b0,a)['actor'];a=o.call(0x2137,a)['actor']
            seeds.append(a)
            for state in (0,1):
                for direction in range(16):
                    for olddirection in (0,3):
                        before=bytearray(a);before[2]=state;before[3]=direction<<4;before[5]=olddirection
                        tail=o.call(0x4116 if state==0 else 0x4197,before)['actor']
                        after=o.call(0x27b0,tail)['actor'];after=o.call(0x2137,after)['actor']
                        vectors.append(bytes(before)+after)
            for state in (0,1):
                for direction in range(16):
                    before=bytearray(a);before[0]|=32;before[2]=state;before[3]=direction<<4;before[5]=direction&3
                    tail=o.call(0x4116 if state==0 else 0x4197,before)['actor']
                    after=o.call(0x27b0,tail)['actor'];after=o.call(0x2137,after)['actor']
                    vectors.append(bytes(before)+after)
            for direction in (0x10,0x20,0x40,0x80):
                before=bytearray(a);before[2]=0;before[3]=direction
                before[0x12:0x14]=b'\xff\xff';before[0x16:0x18]=b'\x01\x00'
                tail=o.call(0x4116,before)['actor'];after=o.call(0x27b0,tail)['actor'];after=o.call(0x2137,after)['actor']
                vectors.append(bytes(before)+after)
        # Consecutive slices exercise countdowns, animated images and sign/wrap
        # arithmetic. Each expected step executes the original routine bodies.
        for who,a in enumerate(seeds):
            for n in range(96):
                before=bytearray(a);before[3]=[0x10,0x20,0x40,0x80,0,0x90,0x30][(n//12)%7]
                tail=o.call(0x4116 if before[2]==0 else 0x4197,before)['actor']
                a=o.call(0x27b0,tail)['actor'];a=o.call(0x2137,a)['actor']
                vectors.append(bytes(before)+a)
    finally:o.close()
    pad_vectors=[]
    snes_bits=(256,1,4,8,128,64,16,32)
    for buttons in range(256):
        raw=sum(mask for i,mask in enumerate(snes_bits) if buttons&(1<<i))
        for ignored in (0,2|512,1024|2048,2|512|1024|2048):
            pad_vectors.append(struct.pack('<HB',raw|ignored,iv[buttons*4][2]))
    write(D/'pad-vectors.bin',b''.join(pad_vectors))
    write(D/'input-vectors.bin',b''.join(bytes(v) for v in iv));write(D/'walk-vectors.bin',b''.join(vectors))
    write(D/'actor-seeds.bin',b''.join(seeds))
    write(D/'vectors.inc',f'#define GBC_INPUT_VECTORS {len(iv)}\n#define GBC_WALK_VECTORS {len(vectors)}\n#define GBC_PAD_VECTORS {len(pad_vectors)}\n')
    record(D/'source-report.json',dict(passed=True,scope=__doc__,rom_sha256=EXPECTED,input_vectors=len(iv),walk_vectors=len(vectors),pad_mapping_vectors=len(pad_vectors),
        source_gameplay_field_divisor=3,source_timing_evidence=['00:0FD1 frame counter reset','00:0FF9 CALL 1066','00:1066 wait C0B0 >= 3','00:029D increments C0B0 each VBlank'],
        routine_entries=['00:07D5','01:4116 (idle tail)','01:4197 (walk tail)','00:27B0','00:2137'],graphics=origins,
        exclusions=['Idle/walk dispatcher prefix services','Collision/doors','Actions/combat','AI','Menus','World services','Full-frame TAS equivalence'],
        sources={str(p):digest(p) for p in (ROM,Path(__file__),ROOT/'tools/gbc_logic.py',DEPS/'pyboy/core/opcodes.py',OUT/'reference/demo-000.state',OUT/'reference/demo-000.wram')},
        outputs={p.name:digest(p) for p in D.iterdir() if p.name in ('tables.inc','layout.inc','pad-vectors.bin','input-vectors.bin','walk-vectors.bin','actor-seeds.bin','vectors.inc')},native_gameplay_qualified=False))
    print('PASS: original-ROM input',len(iv),'vectors; idle/walk+movement+graphics',len(vectors),'vectors')


if __name__=='__main__':main()

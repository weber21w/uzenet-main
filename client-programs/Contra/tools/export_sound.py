"""Translate the NES sound driver (bank 1) and the sounds one level uses into
src/avr/<name>_sound.inc. Sounds stay in their original format."""
import sys
import recompile as R, recompile_avr as V
ROOT=R.ROOT
# zero page the driver uses -> AVR registers (nothing is kept between fields)
ZP={0xe0:'r20',0xe1:'r21',0xe4:'r22',0xe5:'r23',0xe6:'r2',0xe7:'r3',0xe8:'r4',0xe9:'r5',0xec:'r6',0xed:'r7',0xee:'r8',0xef:'r9',0xea:'r10',0xeb:'r11'}
FIRST,LAST=0x100,0x183          # driver state; its tables overlap, so the layout is kept
class Ram(V.Ram):
    def __init__(self):
        self.kinds={'S':dict(fields={a:a-0x100 for a in range(0x100,0x140)},count=1,stride=1),
                    'T':dict(fields={a:a-0x142 for a in range(0x142,0x182)},count=1,stride=1)};self.single={}
    def place(self,addr):
        if FIRST<=addr<=LAST:return f'nes_sound+{addr-FIRST}'
        return super().place(addr)
NOOP={'wait','load_bank_1','local_previous_1_bank'}
SOUNDS={'base':[0x02,0x03,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f,0x10,0x11,0x12,0x13,0x16,0x19,0x1c,0x1f,0x20,0x24,0x25,0x3e,0x42,0x46,0x52,0x54,0x57,0x5a,0x5b,0x5c,0x5d]}
def build(sounds):
    p=R.Program();facts={}
    stubs={k:'axyczn' for k in NOOP}
    r=R.Reach(p,['handle_sound_slots','play_sound'],facts,stubs,[],{'$e4':['sound_cmd_ptr_tbl','channel_init_ptr_tbl']})
    ram=Ram();old=V.ZP
    V.ZP=ZP
    g=V.Gen(p,r,ram,{},set(),{},{k:'axyczn' for k in NOOP},NOOP)
    # entries of the sound table, three bytes each: slot byte, address
    i=p.labels['sound_table_00'];cells=[]
    while i.kind=='data' and (i is p.labels['sound_table_00'] or not i.labels):
        cells+=[(i,a) if i.op=='.byte' else (i,a,0) for a in i.arg]+([] if i.op=='.byte' else [])
        i=i.nxt
    flat=[]                       # one element per byte; an address counts twice
    for c in cells:flat+=[c] if len(c)==2 else [c,None]
    keep=set()
    for s in sounds:
        if s>=0x5a:continue
        n=s*3;count=(int(flat[n][1].replace('$','0x'),0)>>3&3)+1
        for k in range(count):keep.add(flat[n+3*k+1][1])
    g.streams=True;g.unused={c[1] for c in flat if c and len(c)==3}-keep
    g.run();text=g.relax();V.ZP=ZP
    data=g.data(None);tables=g.tables();V.ZP=old
    return p,r,ram,g,text,data,tables
def export(name):
    p,r,ram,g,text,data,tables=build(SOUNDS[name])
    for root in ('handle_sound_slots','play_sound'):text.insert(text.index(g.lab(p.labels[root].index)+':'),f'S_{root}:')
    text=[t.replace('F_','G_',1) if t.startswith('F_') else t for t in text]
    bss=['.section .bss.sound,"aw",@nobits','.global nes_sound',f'nes_sound: .space {LAST-FIRST+1}']
    shared={0x25,0x194}        # pause flag and survivors belong to the game core
    for a in sorted(set(ram.single)-shared):bss+=[f'.global nes_s{a:03x}',f'nes_s{a:03x}: .space 1']
    body='\n'.join(text+['.section .progmem.sound_data,"a",@progbits']+tables+data+['.balign 2']+bss)
    for a in set(ram.single)-shared:body=body.replace(f'nes_{a:03x}',f'nes_s{a:03x}')
    (ROOT/f'src/avr/{name}_sound.inc').write_text('/* Translated from the NES disassembly by tools/export_sound.py; do not edit. */\n'+body+'\n')
    print('words',g.words,'data',g.databytes,'single',[hex(a) for a in ram.single])
if __name__=='__main__':export(sys.argv[1] if len(sys.argv)>1 else 'base')

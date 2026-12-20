#!/usr/bin/env python3
"""Execute the actual split porch's AVR operations for every fine-scroll phase."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
s=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
s=s[s.index('    lds  r19,rcproam_vm_fused_lines_left',s.index('call update_sound_rcproam')):s.index('.Lrcp_hud_porch_done:')]
code=[]; labels={}
for line in re.sub(r'/\*.*?\*/','',s,flags=re.S).splitlines():
    line=line.strip()
    if not line: continue
    if line.endswith(':'): labels[line[:-1]]=len(code)
    else: code.append(line)
labels['.Lrcp_hud_porch_done']=len(code)
def run(left,active,fx,fy):
    r=[0]*32; r[2]=0; r[3]=0x20; r[4]=0; r[5]=0x30
    r[26]=1; r[27]=0x40; r[14]=1; r[15]=0x50
    r[6]=18; r[7]=0x60; r[24]=15; r[25]=0x70; r[9]=32
    mem={'rcproam_vm_fused_lines_left':left,'rcproam_vm_hud_active':active,
         'rcproam_vm_hud_fine_x':fx,'rcproam_vm_hud_fine_y':fy}
    pc=cycles=0; z=c=False
    def reg(n): return {'ZL':30,'ZH':31}.get(n,int(n[1:]) if n.startswith('r') else 0)
    def imm(n): return 184 if n=='RCPROAM_VM_VISIBLE_LINES-8' else int(n,0)
    while pc<len(code):
        op,*rest=code[pc].split(None,1); args=rest[0].split(',') if rest else []
        pc+=1
        if op=='WAIT': cycles+=imm(args[1]); continue
        cycles+=2 if op in ('lds','sts','adiw','sbiw','ld','rjmp') else 1
        if op=='lds': r[reg(args[0])]=mem[args[1]]
        elif op=='sts': mem[args[0]]=r[reg(args[1])]
        elif op=='cpi': z=r[reg(args[0])]==imm(args[1]); c=r[reg(args[0])]<imm(args[1])
        elif op=='tst': z=r[reg(args[0])]==0
        elif op in ('breq','brne','brcc','brlo'):
            if {'breq':z,'brne':not z,'brcc':not c,'brlo':c}[op]: cycles+=1; pc=labels[args[0]]
        elif op=='rjmp': pc=labels[args[0]]
        elif op=='mov': r[reg(args[0])]=r[reg(args[1])]
        elif op=='movw':
            a,b=map(reg,args); r[a:a+2]=r[b:b+2]
        elif op in ('add','adc'):
            a,b=map(reg,args); v=r[a]+r[b]+(c if op=='adc' else 0)
            r[a]=v&255; c=v>255
        elif op in ('lsl','lsr'):
            a=reg(args[0]); v=r[a]; c=bool(v& (128 if op=='lsl' else 1))
            r[a]=(v*2&255) if op=='lsl' else v//2
        elif op=='ldi': r[reg(args[0])]=imm(args[1])
        elif op in ('adiw','sbiw'):
            a=reg(args[0]); v=r[a]+256*r[a+1]+imm(args[1])*(1 if op=='adiw' else -1)
            r[a]=v&255; r[a+1]=v>>8&255
        elif op=='ld':
            a=reg(args[0]); addr=r[30]+256*r[31]; r[a]=(addr-0x6000)&255
            if args[1]=='Z+': r[30]=(addr+1)&255; r[31]=(addr+1)>>8
        elif op!='nop': raise AssertionError(op)
    return r,mem,cycles
for left in (192,185,184,183,1):
    for active in (0,1,2):
        for fx in range(8):
            for fy in range(8):
                r,m,cycles=run(left,active,fx,fy)
                assert cycles==(56 if left>184 and active==2 else 76),(left,active,fx,fy,cycles)
                if left==184 and active:
                    assert r[8]==fx and m['rcproam_vm_scan_fine_x']==fx
                    assert r[9]==((fy+1)*32)&255
                    assert r[24]+256*r[25]==0x700f+(15 if fy==7 else 0)
                    for lo,base in ((2,0x2000),(4,0x3000),(26,0x4001),(14,0x5001)):
                        assert r[lo]+256*r[lo+1]==base+fy*8
                    assert r[16]==16+fy*2 and r[17]==17+fy*2
                    assert r[6]+256*r[7]==0x6012+fy*2
mixer=(ROOT/'scanlineMixer/soundMixerSpiRamAdpcm4Vram.s').read_text()
assert re.search(r'\.macro ADPCM_RETURN\s+rjmp rcproam_vram_finish_shared\s+\.endm',re.sub(r'/\*.*?\*/','',mixer,flags=re.S))
print('PASS actual HUD porch: all 64 scroll phases, row/edge pointers, wrap; 76 porch + 2 shared-tail clocks')

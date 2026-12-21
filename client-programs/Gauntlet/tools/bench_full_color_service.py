"""Native blank/error/loading raster with the real kernel and tagged pixels.
Uses the installed default/cuzebox.exe; does not modify the normal cartridge.
"""
import hashlib
import json
import random
import re
import struct
import subprocess
import zlib
from pathlib import Path

from emulator_calls import Calls

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/service-probe'


def check_pixels(listing,entry):
    code={}
    for line in listing.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s+(\w+)\s*(.*)',line)
        if m:
            at,_,op,args=m.groups();target=re.search(r'; 0x([0-9a-f]+)',args)
            code[int(at,16)]=(op,args.split(';')[0].strip().replace(' ','').split(','),int(target[1],16) if target else None)
    rng=random.Random(1414)
    rows=[bytes([i])*32 for i in range(256)]+[bytes(rng.randrange(256) for _ in range(32)) for _ in range(32)]
    for row in rows:
        r=[0]*32;r[28]=0;r[29]=5;memory=bytearray(4096);memory[0x500:0x520]=row
        cycle=0;pc=entry;carry=False;zero=False;outputs=[]
        def reg(s):return int(s[1:])
        while True:
            op,a,target=code[pc];pc+=2;cost=1
            if op=='ldi':r[reg(a[0])]=int(a[1],0)
            elif op=='ld':
                at=r[28]+r[29]*256;r[reg(a[0])]=memory[at];at+=1;r[28]=at&255;r[29]=at>>8;cost=2
            elif op=='sbrc':
                if not r[reg(a[0])]&(1<<int(a[1])):pc+=2;cost=2
            elif op in ('add','lsl'):
                d=reg(a[0]);v=r[d]*2;carry=v>255;r[d]=v&255;zero=r[d]==0
            elif op=='sbc':r[reg(a[0])]=255 if carry else 0
            elif op=='and':d=reg(a[0]);r[d]&=r[reg(a[1])]
            elif op=='out':outputs.append((cycle,r[reg(a[1])]))
            elif op=='dec':d=reg(a[0]);r[d]=(r[d]-1)&255;zero=r[d]==0
            elif op=='brne':
                if not zero:pc=target;cost=2
            elif op=='ret':cycle+=4;break
            else:assert op=='nop',op
            cycle+=cost
        expected=[(7 if c&1 else 255) if c&(128>>x) else 0 for c in row for x in range(6)]+[0]
        assert [v for _,v in outputs]==expected
        assert outputs[0][0]==9 and outputs[-2][0]==1403 and outputs[-1][0]==1409
        assert cycle==1414 and r[28]+r[29]*256==0x520
    return len(rows)


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes();symbols=(ROOT/'default/Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    source=f'''#include <avr/io.h>
.section .text
    jmp _start
.org 0x100
.global _start,LoadWorld,__bss_end,service_start,service_idle,service_gate,probe_prefix_end
.set __bss_end,0x800e00
.set fc_hsync_pulse,{sym['hsync_pulse']}
.set fc_sync_flags,{sym['sync_flags']}
.set fc_render_lines,{sym['render_lines_count']}
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
service_start:
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    sei
service_idle:
    rcall service_gate
    rjmp service_idle
service_gate:
    ret
service_dispatch:
    lds r24,{sym['s240_enabled']}
    cpi r24,2
    breq 1f
    cpi r24,3
    breq 2f
    nop
    jmp FullColorBlankFrame
1:  nop
    nop
    jmp FullColorTextFrame
2:  jmp FullColorHudFrame
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp service_dispatch
.org 0x1000
#define FC_SERVICE_ENTRY_WAIT 1312
#define FC_HUD_PIXELS_ONLY 1
#include "hud-line.S"
#include "service-frame.S"
#include "frame-finish.S"
'''
    (OUT/'probe.S').write_text(source)
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/service-probe/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0','-Wl,-e,_start',
        '-Iexperiments/full-color',stem+'probe.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    linked=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3}
    pixel_cases=check_pixels(avr('avr-objdump','-d','-z',stem+'probe.elf'),ps['FullColorTextPixels'])
    binary=(OUT/'probe.bin').read_bytes();rom=bytearray(original)
    assert len(binary)<sym['hsync_pulse']
    for lo,hi in ((0,4),(0x100,ps['probe_prefix_end']),(sym['sub_video_mode14'],sym['sub_video_mode14']+4),(0x1000,len(binary))):
        rom[512+lo:512+hi]=binary[lo:hi]
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    omitted=('BootFsAvailable','gauntlet_frontend_skip','gauntlet_boot_ready')
    (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines() if not any(n in line for n in omitted))+'\n'+linked)
    cases=[]
    with Calls(OUT,OUT/'emulator',resident_bootloader=False,spiram_pages_mode=4) as c:
        def run(name):
            c.api.command(f'RUN_TO {c.sym[name]//2}');c.api.wait();return c.api.command('READ_REGS')
        def timer():return int.from_bytes(c.api.memory('IO',0x84,2),'little')
        c.call('GameError',[(24,0,1)])
        error_bitmap=c.api.memory('SRAM',0x500,256)
        for index,(name,mode,lines,first) in enumerate([('blank1',0,1,100),('blank8',0,8,100),('blank192',0,192,36),
                                     ('blank224',0,224,20),('error',2,8,100),('tagged',2,8,100),('loading',2,1,100),
                                     ('hud',3,8,36)]):
            if index:
                run('service_idle');run('service_gate')
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            c.api.command('WRITE_MEM IO 95 0')
            c.api.command('WRITE_MEM IO 129 0')
            if name=='error':c.write('SRAM',0x500,error_bitmap)
            elif name=='loading':c.write('SRAM',0x500,bytes(224)+bytes([0xfe]*16+[0xff]*16))
            else:c.write('SRAM',0x500,bytes((i*73+1)&255 for i in range(256)))
            for n,v in {'s240_enabled':mode,'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,
                        'link_tx_left':0,'sync_phase':0,'sync_pulse':18,'sync_flags':0,
                        'first_render_line':first,'render_lines_count':lines,
                        'ApuPulse1Amp':0,'ApuPulse2Amp':0,'ApuTriAmp':0,'ApuNoiseAmp':0}.items():c.put(n,v)
            for n in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter'):c.put(n,0,2)
            c.api.commands(['WRITE_MEM IO 128 0','WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 0 0',
                            'WRITE_MEM IO 54 7','WRITE_MEM IO 39 255','WRITE_MEM IO 36 1',
                            f'WRITE_MEM IO 34 {16 if mode else 0}'])
            snapshot=c.api.memory('SRAM',0x100,3328)
            c.write('SRAM',c.sp+1,(c.sym['service_start']//2).to_bytes(2,'big'))
            c.api.command('STEP_INTO');idle=run('service_idle')
            driver='FullColorHudFrame' if mode==3 else 'FullColorTextFrame' if mode else 'FullColorBlankFrame'
            entry=run(driver)
            first_state=run('hsync_pulse');first_timer=timer()
            assert first_timer==47,(name,first_timer)
            c.api.command('STEP_INTO')
            if mode==3:
                first_pixels=run('fc_hud_pixels')
                assert first_pixels['regs'][28]+256*first_pixels['regs'][29]==0x501
            second=run('hsync_pulse')
            assert second['cycle']-first_state['cycle']==1820,(name,second['cycle']-first_state['cycle'])
            if mode==3:
                c.api.command('STEP_INTO');second_pixels=run('fc_hud_pixels')
                assert second_pixels['regs'][28]+256*second_pixels['regs'][29]==0x51f
                assert second_pixels['cycle']-first_pixels['cycle']==1820
            end=run('fc_frame_exit');returned=run('service_idle')
            assert returned['sp']==idle['sp'] and returned['regs'][1]==0
            assert all(returned['regs'][i]==idle['regs'][i] for i in (*range(2,18),28,29))
            after_video=c.api.memory('SRAM',0x100,3328)
            assert after_video==snapshot,(name,[(hex(0x100+i),a,b) for i,(a,b) in enumerate(zip(snapshot,after_video)) if a!=b][:16])
            assert c.api.memory('IO',0x22,1)[0]&16==(16 if mode else 0),'SPI ownership changed'
            next_entry=run(driver);period=next_entry['cycle']-entry['cycle']
            assert period==262*1820,(name,period)
            cases.append(dict(mode=name,lines=lines,first_hsync_timer=first_timer,field_cycles=period,
                              entry_to_exit_cycles=end['cycle']-entry['cycle']))
            if mode:
                c.api.frames(2);c.api.screenshot(OUT/f'{name}.png')
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,scope='Linked text instruction model and native real-kernel service modes; no whole-game mode dispatch',
                pixel_cases=pixel_cases,pixels_checked=pixel_cases*192,frames=cases,static_sram_added=0,
                normal_uze_sha256=hashlib.sha256(original).hexdigest())
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))


if __name__=='__main__':main()

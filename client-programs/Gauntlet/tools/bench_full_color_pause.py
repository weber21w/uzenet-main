"""Native pause conversion, cursor and 192-line kernel raster fixture.

Uses existing GPS2 assets and the single default/cuzebox.exe. No full game
mode-dispatch or SD-loader integration is claimed by this disposable probe.
"""
import hashlib
import json
import random
import struct
import subprocess
import zlib
from pathlib import Path

from emulator_calls import Calls
from generate_full_color_line import generate_all

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/pause-probe'


def main():
    OUT.mkdir(parents=True,exist_ok=True)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes()
    symbols=(ROOT/'default/Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    generate_all(OUT/'compact-all.S',runtime=True)
    aliases={'fc_hsync_pulse':'hsync_pulse','fc_sync_flags':'sync_flags',
             'fc_yfine':'s240_yfine','fc_xfine':'s240_fine',
             'fc_front_map_rows':'s240_map_rows','hud_valid':'hud_valid'}
    source='''#include <avr/io.h>
.section .text
    jmp _start
.org 0x100
.global _start,LoadWorld,__bss_end,pause_idle,pause_start,probe_prefix_end
.set __bss_end,0x800e00
'''+ '\n'.join(f'.set {a},{sym[b]}' for a,b in aliases.items())+f'''
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
pause_start:
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    sei
pause_idle:
    rjmp pause_idle
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp FullColorPauseFrame
.org 0x1000
#define FC_RUNTIME_ENTRY 1
#define FC_TIMED_ENTRY fc_frame_timed_line
#define FC_TAIL_PADDING 57
#define FC_LAST_MAP {sym['s240_last_map']&65535}
#include "timed-line.S"
#include "hud-line.S"
#include "hud-handoff.S"
#include "world-loop.S"
#define FC_ENTRY_WAIT 1327
#define FC_FLASH_TILES 0x4000
#include "frame-entry.S"
#define FC_PRIME_FIXED_ZERO 1
#include "prime-rows.S"
#include "compact-all.S"
#include "pause-convert.S"
#define FC_PAUSE_ENTRY_WAIT 1082
#include "pause-frame.S"
'''
    (OUT/'probe.S').write_text(source)

    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/pause-probe/'
    avr('avr-gcc','-mmcu=atmega644','-c','-DGAUNTLET_STREAM=1','-DGAUNTLET_FULL_COLOR=1',
        '-DGAUNTLET_TAS_COMPAT=0','-DGAUNTLET_PASSWORDS=0','menu.S','-o',stem+'menu.o')
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0','-Wl,-e,_start',
        '-Wl,--gc-sections','-Wl,-u,FullColorPauseConvert','-Wl,-u,PauseMenu',
        f'-Wl,--defsym,hud_valid={sym["hud_valid"]}',
        '-Iexperiments/full-color','-I'+stem,stem+'probe.S',stem+'menu.o','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    linked=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3}
    binary=(OUT/'probe.bin').read_bytes();rom=bytearray(original)
    assert len(binary)<sym['hsync_pulse']
    for lo,hi in ((0,4),(0x100,ps['probe_prefix_end']),
                  (sym['sub_video_mode14'],sym['sub_video_mode14']+4),(0x1000,len(binary))):
        rom[512+lo:512+hi]=binary[lo:hi]
    size=struct.unpack_from('<I',rom,8)[0]
    struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    omitted=('BootFsAvailable','gauntlet_frontend_skip','gauntlet_boot_ready')
    (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines()
        if not any(n in line for n in omitted))+'\n'+linked)

    def convert_reference(data):
        result=bytearray(data)
        rows=[data[1281+(y//3)*256+(y%3)*31:1312+(y//3)*256+(y%3)*31] for y in range(24)]
        result[:744]=bytes((d-96)//4 for row in rows for d in row)
        result[0x300:0x401]=data[1024:1281]
        for y in range(8):result[0x500+y*256:0x5a0+y*256]=data[1376+y*256:1536+y*256]
        return bytes(result)

    fixtures=[('normal',(ROOT/'default/PAUSE.DAT').read_bytes()[512:]),
              ('tas',(ROOT/'build/menu-effects/PAUSE-TAS.DAT').read_bytes()[512:])]
    rng=random.Random(40)
    random_data=bytearray(rng.randrange(256) for _ in range(3328))
    for y in range(24):
        at=1281+(y//3)*256+(y%3)*31
        random_data[at:at+31]=bytes(96+4*((y*31+x)%40) for x in range(31))
    fixtures.append(('all40',bytes(random_data)))
    with Calls(OUT,OUT/'emulator',resident_bootloader=False,spiram_pages_mode=4) as c:
        def run(name):
            c.api.command(f'RUN_TO {c.sym[name]//2}');c.api.wait()
            return c.api.command('READ_REGS')
        def timer():return int.from_bytes(c.api.memory('IO',0x84,2),'little')
        cases=[]
        for name,data in fixtures:
            assert len(data)==3328
            c.write('SRAM',0x100,data)
            _,cycles=c.call('FullColorPauseConvert')
            expected=convert_reference(data)
            actual=c.api.memory('SRAM',0x100,3328)
            assert actual==expected,(name,[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:8])
            cases.append(dict(fixture=name,cycles=cycles))
        expected=bytearray(convert_reference(fixtures[0][1]));c.write('SRAM',0x100,expected)
        cursor_cases=0
        for pressed in (64,128,0,8,1,256):
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            c.write('SRAM',c.sp+1,(c.sym['PauseMenu']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
            c.api.commands(['WRITE_MEM IO 95 0',f'WRITE_REG R24 {pressed&255}',f'WRITE_REG R25 {pressed>>8}'])
            before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
            c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
            assert after['sp']==c.sp+4 and after['regs'][1]==0
            assert all(before['regs'][i]==after['regs'][i] for i in (*range(2,18),28,29))
            assert after['regs'][24]=={64:0,128:0,0:0,8:2,1:1,256:2}[pressed]
            if pressed&192:
                for x in (6,11,18,23):expected[20*31+x]=8
                x=18 if pressed&128 else 6
                expected[20*31+x]=38;expected[20*31+x+5]=39
            assert c.api.memory('SRAM',0x100,3328)==expected
            cursor_cases+=1
        c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        for name,value in {'SpeechEnabled':0,'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,
                           'sync_phase':0,'sync_pulse':18,'sync_flags':0,'first_render_line':36,
                           'render_lines_count':192,'s240_fine':0,'s240_yfine':0,
                           'ApuPulse1Amp':0,'ApuPulse2Amp':0,'ApuTriAmp':0,'ApuNoiseAmp':0}.items():c.put(name,value)
        for name in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter'):c.put(name,0,2)
        c.api.commands(['WRITE_MEM IO 128 0','WRITE_MEM IO 129 0','WRITE_MEM IO 136 27 7',
                        'WRITE_MEM IO 132 0 0','WRITE_MEM IO 54 7','WRITE_MEM IO 39 255','WRITE_MEM IO 36 1'])
        c.write('SRAM',c.sp+1,(c.sym['pause_start']//2).to_bytes(2,'big'))
        c.api.command('STEP_INTO');idle=run('pause_idle');entry=run('FullColorPauseFrame')
        frames=[]
        for _ in range(3):
            first=run('hsync_pulse');first_timer=timer()
            assert first_timer==47,first_timer
            c.api.command('STEP_INTO');second=run('hsync_pulse')
            assert second['cycle']-first['cycle']==1820
            finish=run('fc_frame_exit');returned=run('pause_idle')
            assert returned['sp']==idle['sp'] and returned['regs'][1]==0
            assert all(returned['regs'][i]==idle['regs'][i] for i in (*range(2,18),28,29))
            assert c.api.memory('SRAM',0x100,744)==expected[:744]
            assert c.api.memory('SRAM',0x400,257)==expected[0x300:0x401]
            assert c.api.memory('SRAM',0x600,2048)==expected[0x500:0xd00]
            next_entry=run('FullColorPauseFrame')
            assert next_entry['cycle']-entry['cycle']==262*1820
            frames.append(dict(first_hsync_timer=first_timer,period_cycles=next_entry['cycle']-entry['cycle'],
                               entry_to_exit_cycles=finish['cycle']-entry['cycle']))
            entry=next_entry
        c.api.frames(2);c.api.screenshot(OUT/'pause.png')
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,scope='Native conversion/cursor and real kernel raster; SD loader/game mode dispatch not exercised',
                conversions=cases,cursor_cases=cursor_cases,frames=frames,static_sram_added=0,
                normal_uze_sha256=hashlib.sha256(original).hexdigest())
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()

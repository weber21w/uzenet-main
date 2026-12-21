"""Native full-color mode admission, busy SPI ownership and speech refill.
Host stages prepared layouts; no SD loaders, simulation or network session.
"""
import hashlib,json,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls
from full_color_fixture import preserve_logo

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/dispatch-probe'

def main():
    OUT.mkdir(parents=True,exist_ok=True)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes()
    symbols=(ROOT/'default/Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    module=ROOT/'build/full-color-256k/renderer-link'
    linked=(module/'renderer.sym').read_text()
    ls={v[2]:int(v[0],16) for line in linked.splitlines() if len(v:=line.split())==3}
    source=f'''#include <avr/io.h>
.section .text
    jmp _start
.org 0x100
.global _start,LoadWorld,__bss_end,dispatch_start,dispatch_idle,dispatch_gate,probe_prefix_end
.set __bss_end,0x800e00
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
dispatch_start:
    ldi r16,9
    sts _SFR_MEM_ADDR(TCCR1B),r16
    ldi r16,2
    sts _SFR_MEM_ADDR(TIMSK1),r16
    sei
dispatch_idle:
    rcall dispatch_gate
    rjmp dispatch_idle
dispatch_gate:
    ret
.global dispatch_open_read
dispatch_open_read:
    cbi _SFR_IO_ADDR(PORTA),4
    sbi _SFR_IO_ADDR(PORTA),4
    ldi r24,2
    ldi r22,52
    ldi r23,18
    jmp {ls['FullColorStreamBegin']}
.global fc_probe_logo
fc_probe_logo:
    ret
probe_prefix_end:
.org {sym['sub_video_mode14']}
    jmp {ls['FullColorRender']}
'''
    (OUT/'probe.S').write_text(source)
    def avr(*args):return subprocess.check_output(['wsl','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/dispatch-probe/'
    avr('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0',
        '-Wl,-e,_start',stem+'probe.S','-o',stem+'probe.elf')
    avr('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
    probe_symbols=avr('avr-nm',stem+'probe.elf')
    ps={v[2]:int(v[0],16) for line in probe_symbols.splitlines() if len(v:=line.split())==3}
    binary=(OUT/'probe.bin').read_bytes();rom=bytearray(original)
    for lo,hi in ((0,4),(0x100,ps['probe_prefix_end']),(sym['sub_video_mode14'],sym['sub_video_mode14']+4)):
        rom[512+lo:512+hi]=binary[lo:hi]
    code=(module/'renderer.bin').read_bytes();rom[512+ls['fc_terrain']:512+ls['fc_terrain']+len(code)]=code
    preserve_logo(rom,original,sym,ps['fc_probe_logo'])
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (OUT/'GAUNT128.UZE').write_bytes(rom)
    omitted=('BootFsAvailable','gauntlet_frontend_skip','gauntlet_boot_ready')
    (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines() if not any(n in line for n in omitted))+'\n'+probe_symbols+'\n'+linked)
    maps=[int.from_bytes(original[512+sym['s240_map_rows']+i*2:514+sym['s240_map_rows']+i*2],'little') for i in range(28)]
    # name, enabled, busy, lines, pause flag, speech state, expected entry
    cases=[('disabled',0,0,192,0,1,'FullColorBlankFrame'),
           ('busy',1,1,192,0,1,'FullColorBlankFrame'),
           ('partial-busy',1,2,192,0,1,'FullColorBlankFrame'),
           ('error-over-busy',2,1,8,128,1,'FullColorTextFrame'),
           ('loading',2,0,1,0,0,'FullColorTextFrame'),
           ('hud',1,0,8,0,2,'FullColorHudFrame'),
           ('panorama',1,0,224,0,2,'FullColorFrontFrame'),
           ('pause',1,0,192,128,2,'FullColorPauseFrame'),
           ('unknown-height',1,0,96,0,1,'FullColorBlankFrame'),
           ('world-silent',1,0,192,0,0,'fc_frame_entry'),
           ('world-speech',1,0,192,0,1,'fc_frame_entry'),
           ('world-speech-paused',1,0,192,0,2,'fc_frame_entry')]
    rows=[]
    with Calls(OUT,OUT/'emulator',resident_bootloader=False,spiram_pages_mode=4) as c:
        def run(name):
            c.api.command(f'RUN_TO {c.sym[name]//2}');c.api.wait();return c.api.command('READ_REGS')
        def get(name,n=1):return int.from_bytes(c.api.memory('SRAM',c.sym[name],n),'little')
        def write_sram(address,data):
            # The debugger exposes a 4 KiB wrapped SRAM window; a single
            # WRITE_MEM stops at its boundary, unlike sequential AVR ST.
            address&=4095
            n=min(len(data),4096-address)
            c.write('SRAM',address,data[:n])
            if n<len(data):c.write('SRAM',0,data[n:])
        def timer():return int.from_bytes(c.api.memory('IO',0x84,2),'little')
        for index,(name,enabled,busy,lines,pause,speech,target) in enumerate(cases):
            if index:run('dispatch_idle');run('dispatch_gate')
            c.api.commands([f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}',
                            'WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
            c.write('SRAM',0x100,bytes([0x55])*3328)
            c.write('SRAM',0x100,bytes([64])*744)
            c.write('SRAM',sym['s240_last_map'],bytes([64])*31)
            if target=='FullColorFrontFrame':
                data=(ROOT/'default/FRNT001.DAT').read_bytes()
                c.write('SRAM',0x100,data[16:1297])
                for row in range(8):
                    c.write('SRAM',0x660+row*256,b''.join(data[2165+slot*32+row*4:2169+slot*32+row*4] for slot in range(32)))
                for row in range(28):c.write('SRAM',maps[row],data[1297+row*31:1328+row*31])
                c.write('SPIRAM',0x1ff00,data[3189:17077])
                c.write('SRAM',sym['s240_address'],bytes((1,255,0)))
            blank=target=='FullColorBlankFrame'
            if blank:
                # Leave an actual READ transaction open, with one completed
                # byte pending in SPDR. Blank admission must not restart it.
                c.api.commands(['WRITE_MEM IO 76 80','WRITE_MEM IO 77 1',
                                'WRITE_MEM IO 33 16','WRITE_MEM IO 34 16'])
                c.write('SPIRAM',0x21234,bytes([182,109]))
                # Keep this setup outside Calls.call's artificial BSS guard:
                # it overlaps the imported game's high-address audio state.
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym['dispatch_open_read']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                c.api.command('STEP_INTO');run('LoadWorld')
                assert c.api.memory('IO',78,1)==bytes([182]),(name,'stream start',c.api.memory('IO',78,1).hex())
            before_buffer=bytes([0x81])*37;audio=bytes(129+2*(i%64) for i in range(128))
            write_sram(sym['SpeechBuffer'],before_buffer)
            c.write('SPIRAM',0x1fff0,audio)
            values={'s240_enabled':enabled,'s240_busy':busy,'s240_missed':255,'hud_valid':pause,
                    'SpeechEnabled':speech,'SpeechRead':5,'SpeechPacked':128,'SpeechLast':0,
                    'link_rx_large':0,'link_rx_head':0,'link_tx_left':0,'sync_phase':0,'sync_pulse':18,
                    'sync_flags':0,'first_render_line':20 if lines==224 else 36,'render_lines_count':lines,
                    's240_fine':0,'s240_yfine':0,'ApuPulse1Amp':0,'ApuPulse2Amp':0,'ApuTriAmp':0,'ApuNoiseAmp':0}
            for n,v in values.items():c.put(n,v)
            c.put('SpeechPosition',65520,2);c.put('s240_frames',65535,2)
            for n in ('pre_vsync_user_callback','post_vsync_user_callback','vsync_counter'):c.put(n,0,2)
            io=['WRITE_MEM IO 76 80','WRITE_MEM IO 77 1','WRITE_MEM IO 33 16','WRITE_MEM IO 128 0',
                            'WRITE_MEM IO 136 27 7','WRITE_MEM IO 132 0 0','WRITE_MEM IO 54 7',
                            'WRITE_MEM IO 39 255','WRITE_MEM IO 36 1',f'WRITE_MEM IO 34 {0 if blank else 16}']
            for at in range(0,len(io),8):c.api.commands(io[at:at+8])
            video=c.api.memory('SRAM',0x100,3328)
            c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
            c.write('SRAM',c.sp+1,(c.sym['dispatch_start']//2).to_bytes(2,'big'))
            c.api.command('STEP_INTO');idle=run('dispatch_idle');entry=run('FullColorRender')
            assert timer()==514,(name,'entry')
            # Ordinary kernel HSYNCs have already consumed some buffered
            # samples before the visible entry. Refill starts at that reader.
            reader=get('SpeechRead')
            admitted=run(target)
            assert admitted['cycle']-entry['cycle']==1024,(name,admitted['cycle']-entry['cycle'])
            active=target=='fc_frame_entry' and speech==1
            assert get('SpeechPosition',2)==(65520+reader if active else 65520),(name,'speech position')
            assert get('SpeechRead')==(0 if active else reader),(name,'speech reader')
            actual_buffer=c.api.memory('SRAM',c.sym['SpeechBuffer'],37)
            expected_buffer=audio[reader:reader+37] if active else before_buffer
            assert actual_buffer==expected_buffer,(name,'speech buffer',reader,actual_buffer.hex(),expected_buffer.hex())
            assert get('s240_frames',2)==(0 if enabled==1 and not busy else 65535),(name,'frame counter')
            assert get('s240_missed')==(0 if enabled==1 and busy else 255),(name,'miss counter')
            if blank:
                assert c.api.memory('IO',34,1)[0]&16==0,(name,'SPI CS before pixels')
                assert c.api.memory('IO',78,1)==bytes([182]),(name,'pending SPI byte before pixels')
            sync='s240_hsync_spi' if target=='FullColorFrontFrame' else 'hsync_pulse'
            first=run(sync);stamp=timer();assert stamp==(44 if target=='FullColorFrontFrame' else 47),(name,stamp)
            c.api.command('STEP_INTO');second=run(sync)
            assert second['cycle']-first['cycle']==1820,(name,'line period')
            run('fc_frame_exit');returned=run('dispatch_idle')
            assert returned['sp']==idle['sp'] and returned['regs'][1]==0,(name,'return')
            assert all(returned['regs'][i]==idle['regs'][i] for i in (*range(2,18),28,29)),(name,'ABI')
            if blank or enabled==2 or lines==8:
                assert c.api.memory('SRAM',0x100,3328)==video,(name,'video ownership')
            if blank:
                assert c.api.memory('IO',34,1)[0]&16==0,(name,'SPI CS after pixels')
                assert c.api.memory('IO',78,1)==bytes([182]),(name,'pending SPI byte after pixels')
            next_entry=run('FullColorRender');assert next_entry['cycle']-entry['cycle']==476840,(name,'field period')
            rows.append(dict(case=name,target=target,dispatch_cycles=1024,first_hsync=stamp,field_cycles=476840,speech_refilled=active))
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,scope='Real kernel automatic raster dispatch over host-prepared layouts; no SD loaders or gameplay/network logic',
                cases=rows,static_sram_added=0,normal_uze_sha256=hashlib.sha256(original).hexdigest())
    (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()

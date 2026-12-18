#!/usr/bin/env python3
"""Build and verify an original GBC picture on the reference Mode14 raster.

The AVR fixture initializes its own SPI picture from ROM-derived flash data.
It is an actual native scanout check, not a playable GBC port or timing proof
for future simulation/compositing work.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import struct
import zlib
from gbc_port import ROOT,OUT,M14,record,digest
from mainloop_oracle import WorkEmulator


def main(a):
    engine=a.engine.resolve();kernel=engine/'kernel';out=OUT/'mode14-raster';out.mkdir(parents=True,exist_ok=True)
    sources=[ROOT/'src/live_fast_platform.S',ROOT/'src/gbc_mode14_video.S',
        ROOT/'tests/gbc_mode14_frame.S',kernel/'soundMixerNull.s',kernel/'spiram.s']
    # Pin upstream files and adapt the timer-resume phase for this AVR-only
    # null-mixer profile. The original phase measured 477043 clocks/field,
    # including a 203-clock overlong post-render timer interval.
    adapted=out/'videoMode14';adapted.mkdir(exist_ok=True)
    upstream={}
    for path in (engine/'videoMode14').iterdir():
        if path.is_file():
            raw=path.read_bytes();upstream[str(path)]=digest(path)
            if path.name=='videoMode14core.s':
                assert raw.count(b'100 - TIMER1_DISPLACE')==2
                raw=raw.replace(b'100 - TIMER1_DISPLACE',b'303 - TIMER1_DISPLACE')
            (adapted/path.name).write_bytes(raw)
    options=dict(VIDEO_MODE=0,VIDEO_MODE_PATH=str(adapted),INTRO_LOGO=0,SOUND_MIXER=2,
        ENABLE_MIXER=0,VM14_SPI_SCANOUT=1,VM14_BPP=2,VM14_RUNTIME_PALETTE=0,
        SPRITES_AUTO_PROCESS=0,SPRITES_VSYNC_PROCESS=0,MAX_SPRITES=0,RAM_TILES_COUNT=1,
        SCROLLING=0,VRAM_TILES_H=20,VRAM_TILES_V=18,SCREEN_TILES_V=18,RTLIST_ENABLE=0,
        FG_AUTO_PROCESS=0,COMBAT=0,VM14_ACTIVE_SHIFT_RIGHT=0,SCAN_LINE_DOUBLE=0,
        AUDIO_OUT_HSYNC_CYCLES=141)
    flags=['-mmcu=atmega644','-Os','-g','-DF_CPU=28636360UL','-I'+str(kernel),'-I'+str(engine)]
    flags+=['-D'+k+'='+str(v) for k,v in options.items()]
    objects=[];bindings={str(Path(__file__).resolve()):digest(__file__),**upstream}
    for i,source in enumerate(sources):
        obj=out/f'{i}.o'
        subprocess.run(['avr-gcc',*flags,'-x','assembler-with-cpp','-MMD','-c',str(source),'-o',str(obj)],cwd=ROOT/'default',check=True)
        for n in obj.with_suffix('.d').read_text().replace('\\\n',' ').split(':',1)[1].split():
            p=(ROOT/'default'/n).resolve();bindings[str(p)]=digest(p)
        objects.append(str(obj))
    for n in ('demo-000.m14-frame.bin','demo-000.m14-attributes.bin','demo-000.m14-palette.bin'):
        p=OUT/'reference'/n;bindings[str(p)]=digest(p)
    elf=out/'SpyGbcFrame.elf'
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Wl,--no-relax,--gc-sections,--undefined=__do_clear_bss',*objects,'-o',str(elf)],check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    properties=out/'frame.properties'
    payload=b''.join((OUT/'reference'/n).read_bytes() for n in
        ('demo-000.m14-frame.bin','demo-000.m14-attributes.bin','demo-000.m14-palette.bin'))
    dependency=out/'frame-data.bin';dependency.write_bytes(payload)
    properties.write_text('name=Spy GBC - Mode14 frame test\nauthor=Uzebox port project\nyear=2026\ndescription=Original GBC picture. Native raster diagnostic; no gameplay.\nspiram=2\ndependency='+str(dependency)+'\n')
    subprocess.run([str(a.packrom.resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(properties)],check=True)
    packaged=elf.with_suffix('.uze').read_bytes();program_size=struct.unpack_from('<I',packaged,8)[0]
    assert packaged[0xf200:]==payload and len(packaged)==0xf200+len(payload)
    assert set(packaged[512+program_size:0xf200])<={255}
    assert struct.unpack_from('<I',packaged,0x14e)[0]==zlib.crc32(packaged[512:512+program_size])
    sy={s[2]:int(s[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(s:=line.split())==3}
    frame=(OUT/'reference/demo-000.m14-frame.bin').read_bytes()
    attrs=(OUT/'reference/demo-000.m14-attributes.bin').read_bytes()
    pal=(OUT/'reference/demo-000.m14-palette.bin').read_bytes()
    expected=bytes(pal[attrs[(y//8)*20+x//8]*16+((frame[(y*160+x)//2]&15) if x&1 else frame[(y*160+x)//2]>>4)] for y in range(144) for x in range(160))
    with WorkEmulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as e:
        e.command(f"RUN_TO {sy['gbc_m14_ready']//2}");e.wait()
        flash=e.memory('FLASH',0,65536)
        assert e.memory('SPIRAM',0x12000,len(frame))==frame,'Native SPI startup upload'
        assert e.memory('SRAM',sy['attributes']&65535,360)==attrs
        e.command('VIDEO_BEAM ENABLE')
        e.command(f"RUN_TO {sy['sub_video_mode14']//2}");e.wait()
        first_render=e.command('READ_REGS')['cycle']
        starts=[];pixel_start=None
        for y in range(144):
            e.command(f'RASTER_BREAK SET {y+39} 1800');e.wait();b=e.command('VIDEO_BEAM READ 0 1820')
            want=bytes(v for v in expected[y*160:(y+1)*160] for _ in range(9))
            candidates=[i for i in range(200,361) if bytes(b['pixels'][i:i+1440])==want]
            if not candidates:
                record(out/'beam-failure.json',dict(y=y,beam=b,expected=list(want),
                    palette=list(e.memory('SRAM',sy['live_palette']&65535,128)),
                    attributes=list(e.memory('SRAM',sy['attributes']&65535,360))))
            if pixel_start is None and len(candidates)==1:pixel_start=candidates[0]
            assert candidates and (pixel_start is None or pixel_start in candidates),(y,'pixel placement',candidates)
            if starts:assert b['line_start_abs']-starts[-1]==1820,(y,'physical line cadence',b['line_start_abs']-starts[-1])
            starts.append(b['line_start_abs'])
        e.command('RASTER_BREAK CLEAR')
        e.command(f"RUN_TO {sy['sub_video_mode14']//2}");e.wait()
        second_render=e.command('READ_REGS')['cycle']
        initial_capture_elapsed=second_render-first_render
        e.command('STEP_INTO');e.wait()
        e.command(f"RUN_TO {sy['text_frame_end']//2}");e.wait()
        raster_clocks=e.command('READ_REGS')['cycle']-second_render
        e.command(f"RUN_TO {sy['sub_video_mode14']//2}");e.wait()
        third_render=e.command('READ_REGS')['cycle']
        assert third_render-second_render==476840,('Repeated physical field duration',third_render-second_render)
        assert pixel_start is not None,'Undetermined pixel placement'
        assert e.memory('SRAM',sy['live_missed']&65535,1)==b'\0'
        assert e.memory('FLASH',0,65536)==flash,'Runtime executable flash mutation'
    assert all(digest(n)==h for n,h in bindings.items())
    result=dict(passed=True,scope=__doc__,sources=bindings,uze_sha256=digest(elf.with_suffix('.uze')),
        width=160,height=144,pixels=23040,pixel_clocks=9,line_clocks=1820,first_pixel_clock=pixel_start,
        physical_field_clocks=476840,continuous_raster_clocks=raster_clocks,
        clocks_outside_continuous_raster=476840-raster_clocks,
        budget_scope='Outside-raster clocks still include remaining kernel/mixer/input overhead; no gameplay cost is measured.',
        program_bytes=program_size,single_uze_bytes=len(packaged),appended_payload_bytes=len(payload),
        source_frame='data/gbc/reference/demo-000.rgb',source_frame_sha256=digest(OUT/'reference/demo-000.rgb'),
        mixer='Null; 141-cycle return budget for Mode14 SPI compatibility',
        mode14_timer_resume_phase=303,upstream_timer_resume_phase=100,
        flash_unchanged=True,single_uze_padded_dependency_verified=True,
        native_spi_upload_verified=True,native_gameplay_qualified=False,full_speed_gameplay_qualified=False)
    record(out/'report.json',result);print('PASS: native Mode14 GBC frame, 23,040 pixels, 144 physical lines.')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--engine',type=Path,default=M14)
    p.add_argument('--packrom',type=Path,default=Path('/home/datastream/dev/uzebox-master/bin/packrom'))
    p.add_argument('--emulator',default='/home/datastream/dev/cuzebox-ex/cuzebox');main(p.parse_args())

#!/usr/bin/env python3
"""Qualify native AVR OAM composition of a bounded original-GBC trace.

The source ROM supplies graphics commands, not framebuffer replay. This does
not execute native game logic or qualify unsampled gameplay scenes.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import struct
import subprocess
import zlib
from gbc_port import ROOT,OUT,M14,digest,record
from emulator import Emulator
from check_fat import write_memory


def build(a):
    engine=a.engine.resolve();kernel=engine/'kernel'
    live=getattr(a,'live_input',False)
    out=OUT/('live-runtime' if live else f'compositor-stress{a.cache_stress}' if a.cache_stress else 'compositor-runtime');out.mkdir(parents=True,exist_ok=True)
    (out/'report.json').unlink(missing_ok=True)
    adapted=out/'videoMode14';adapted.mkdir(exist_ok=True);bindings={str(Path(__file__).resolve()):digest(__file__)}
    for p in (engine/'videoMode14').iterdir():
        if not p.is_file():continue
        raw=p.read_bytes();bindings[str(p)]=digest(p)
        if p.name=='videoMode14core.s':
            assert raw.count(b'100 - TIMER1_DISPLACE')==2
            raw=raw.replace(b'100 - TIMER1_DISPLACE',b'303 - TIMER1_DISPLACE')
        (adapted/p.name).write_bytes(raw)
    # Preserve the upstream calibrated SPI publisher, changing only its cache
    # slot stride to include eight original BG-nonzero row masks per tile.
    p=engine/'tiles.s';bindings[str(p)]=digest(p)
    raw=p.read_text();begin=raw.index('#if COMBAT\n/* Flush eight rows');end=raw.index('.size FlushRows,.-FlushRows',begin)
    body=raw[begin:end]+'.size FlushRows,.-FlushRows\n#endif\n'
    assert body.count('ldi r19,32')==1
    body=body.replace('ldi r19,32','ldi r19,40')
    delay=raw[raw.index('.macro FLUSH_DELAY'):raw.index('.endm',raw.index('.macro FLUSH_DELAY'))+len('.endm')]
    flush=out/'flush.s';flush.write_text('#include <avr/io.h>\n'+delay+'\n'+body)
    options=dict(VIDEO_MODE=0,VIDEO_MODE_PATH=str(adapted),INTRO_LOGO=0,SOUND_MIXER=2,ENABLE_MIXER=0,
        VM14_SPI_SCANOUT=1,VM14_BPP=2,VM14_RUNTIME_PALETTE=0,SPRITES_AUTO_PROCESS=0,
        SPRITES_VSYNC_PROCESS=0,MAX_SPRITES=0,RAM_TILES_COUNT=1,SCROLLING=0,VRAM_TILES_H=20,
        VRAM_TILES_V=18,SCREEN_TILES_V=18,RTLIST_ENABLE=0,FG_AUTO_PROCESS=0,COMBAT=0,
        VM14_ACTIVE_SHIFT_RIGHT=0,SCAN_LINE_DOUBLE=0,AUDIO_OUT_HSYNC_CYCLES=141)
    flags=['-mmcu=atmega644','-Os','-g','-DF_CPU=28636360UL','-I'+str(kernel),'-I'+str(engine)]
    flags+=['-D'+k+'='+str(v) for k,v in options.items()]
    if live:flags+=['-DGBC_LIVE_INPUT=1']
    if a.cache_stress:
        assert 1<=a.cache_stress<=53
        flags+=['-DGBC_TEST_CACHE_COUNT='+str(a.cache_stress)]
    sources=[ROOT/'src/live_fast_platform.S',ROOT/'src/gbc_mode14_video.S',ROOT/('tests/gbc_live_fixture.S' if live else 'tests/gbc_compositor_fixture.S'),
             ROOT/'src/gbc_compositor.S',flush,kernel/'soundMixerNull.s',kernel/'spiram.s']
    if live:sources += [ROOT/'src/gbc_game_logic.S',ROOT/'src/gbc_live_input.S',ROOT/'src/gbc_collision.S',ROOT/'src/gbc_rooms.S',ROOT/'src/gbc_room_video.S']
    objects=[]
    for i,p in enumerate(sources):
        obj=out/f'{i}.o';extra=['-UCOMBAT','-DCOMBAT=1','-Dpixels=gbc_cache'] if p==flush else []
        subprocess.run(['avr-gcc',*flags,*extra,'-x','assembler-with-cpp','-MMD','-c',str(p),'-o',str(obj)],cwd=ROOT/'default',check=True)
        for n in obj.with_suffix('.d').read_text().replace('\\\n',' ').split(':',1)[1].split():
            path=(ROOT/'default'/n).resolve();bindings[str(path)]=digest(path)
        objects.append(str(obj))
    assetdir=OUT/('live' if live else 'compositor')
    names=('assets.bin','attributes.bin','palette.bin','static-commands.bin','assets.inc','config.inc','manifest.json','templates.json','bg-chr.bin','scene-map.bin','canonical-background.bin') if live else ('assets.bin','attributes.bin','config.inc','manifest.json','expected-frames.bin')
    for n in names:
        p=assetdir/n;bindings[str(p)]=digest(p)
    if live:
        for n in ('actor-seeds.bin','source-report.json'):
            p=OUT/'logic'/n;bindings[str(p)]=digest(p)
        for n in ('cells.bin','doors.bin','data.inc','source-report.json'):
            p=OUT/'collision'/n;bindings[str(p)]=digest(p)
    if live:
        for n in ('rectangles.bin','layout.bin','record-seeds.bin','door-seeds.bin','data.inc','config.inc','source-report.json'):
            p=OUT/'rooms'/n;bindings[str(p)]=digest(p)
    elf=out/('SpyGbcInput.elf' if live else 'SpyGbcSprites.elf')
    subprocess.run(['avr-gcc','-mmcu=atmega644','-Wl,--no-relax,--gc-sections,--undefined=__do_clear_bss',*objects,'-o',str(elf)],check=True)
    subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
    payload=b''.join((assetdir/n).read_bytes() for n in (('assets.bin','attributes.bin','palette.bin','static-commands.bin') if live else ('assets.bin','attributes.bin')))
    if live:
        payload+=(OUT/'collision/cells.bin').read_bytes()+(OUT/'collision/doors.bin').read_bytes()
        payload+=b''.join((assetdir/n).read_bytes() for n in ('bg-chr.bin','scene-map.bin'))
        payload+=b''.join((OUT/'rooms'/n).read_bytes() for n in ('rectangles.bin','layout.bin','record-seeds.bin','door-seeds.bin'))
    dependency=out/'scene-data.bin';dependency.write_bytes(payload)
    props=out/'scene.properties';props.write_text(('name=Spy GBC - native input\nauthor=Uzebox port project\nyear=2026\ndescription=Native walking/collision. Room changes and combat pending.\n' if live else 'name=Spy GBC - native sprites\nauthor=Uzebox port project\nyear=2026\ndescription=Native renderer trace diagnostic. No playable game logic.\n')+'spiram=2\ndependency='+str(dependency)+'\n')
    subprocess.run([str(a.packrom.resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),str(props)],check=True)
    uze=elf.with_suffix('.uze').read_bytes();size=struct.unpack_from('<I',uze,8)[0]
    assert size<=61440 and uze[0xf200:]==payload and len(uze)==0xf200+len(payload)
    assert set(uze[512+size:0xf200])<={255}
    assert struct.unpack_from('<I',uze,0x14e)[0]==zlib.crc32(uze[512:512+size])
    sy={s[2]:int(s[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(s:=line.split())==3}
    assert (sy['__bss_end']&65535)<0x1080,('SRAM headroom',hex(sy['__bss_end']))
    return out,elf,sy,bindings,dict(program_bytes=size,sram_end=sy['__bss_end']&65535,single_uze_bytes=len(uze),appended_payload_bytes=len(payload))


def main(a):
    out,elf,sy,bindings,package=build(a)
    if a.build_only:print('Built',elf);return
    manifest=json.loads((OUT/'compositor/manifest.json').read_text());count=manifest['frames']
    expected=(OUT/'compositor/expected-frames.bin').read_bytes();rows=[]
    with Emulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as e:
        def run(symbol):
            e.command(f'RUN_TO {sy[symbol]//2}');e.wait();return e.command('READ_REGS')['cycle']
        def step():e.command('STEP_INTO');e.wait()
        def byte(symbol):return e.memory('SRAM',sy[symbol]&65535,1)[0]
        def word(symbol):return int.from_bytes(e.memory('SRAM',sy[symbol]&65535,2),'little')
        run('main');guardstart=sy['__bss_end']&65535;guard=bytes([0xa7])*(0x10f0-guardstart)
        # Debug SRAM indexes wrap at 4 KiB; AVR data addresses start at $100.
        split=0x1000-guardstart
        write_memory(e,'SRAM',guardstart,guard[:split])
        write_memory(e,'SRAM',0,guard[split:])
        run('gbc_compositor_ready');flash=e.memory('FLASH',0,65536)
        def picture(i):
            actual=e.memory('SPIRAM',0x12000,11520);want=expected[i*11520:(i+1)*11520]
            if actual!=want:
                (out/'actual.bin').write_bytes(actual);(out/'expected.bin').write_bytes(want)
                diff=[j for j,(x,y) in enumerate(zip(actual,want)) if x!=y]
                record(out/'failure.json',dict(frame=i,differences=len(diff),first_offsets=diff[:64],cache=list(e.memory('SRAM',sy['vram']&65535,360))))
            assert actual==want,('Native composition',i,sum(x!=y for x,y in zip(actual,want)))
        picture(0)
        # Pause only command progression; AVR owns every displayed pixel.
        write_memory(e,'SRAM',sy['gbc_pause']&65535,b'\1')
        e.command('VIDEO_BEAM ENABLE');run('sub_video_mode14')
        header_base=manifest['header_base'];assets=(OUT/'compositor/assets.bin').read_bytes()
        palptr=struct.unpack_from('<H',assets,header_base+2)[0];pal=assets[palptr:palptr+16]
        packed=expected[:11520];dac=bytes(pal[(p&15) if x&1 else p>>4] for x,p in enumerate(v for b in packed for v in (b,b)))
        starts=[]
        for y in range(144):
            e.command(f'RASTER_BREAK SET {y+39} 1800');e.wait();beam=e.command('VIDEO_BEAM READ 0 1820')
            want=bytes(v for v in dac[y*160:(y+1)*160] for _ in range(9))
            assert bytes(beam['pixels'][296:1736])==want,('Native composed beam',y)
            if starts:assert beam['line_start_abs']-starts[-1]==1820
            starts.append(beam['line_start_abs'])
        e.command('RASTER_BREAK CLEAR');write_memory(e,'SRAM',sy['gbc_pause']&65535,b'\0')
        previous_field=None;previous_start=None
        if a.cache_stress:write_memory(e,'SRAM',sy['gbc_trace_loop']&65535,b'\1')
        updates=a.updates or (count+1 if a.cache_stress else count-1)
        assert a.cache_stress or updates<=count-1,'The speed-qualified trace ends at its last consecutive source picture.'
        for n in range(updates):
            started=run('gbc_compose_frame');field=word('live_frames')
            if previous_field is not None and not a.cache_stress:
                assert (field-previous_field)&65535==1,('Native renderer field cadence',previous_field,field)
                assert abs(started-previous_start-476840)<=8,('Physical field spacing',started-previous_start)
            previous_field=field;previous_start=started
            if a.profile and n==0:e.commands(['PROFILE CLEAR','PROFILE ON'])
            step();finished=run('gbc_compositor_done');i=byte('gbc_frame_index');picture(i)
            if a.profile and n==0:
                e.command('PROFILE OFF');counts=Counter()
                symbols=sorted((v//2,k) for k,v in sy.items() if v<65536)
                for lo in range(0,32768,64):
                    for sample in e.command(f'READ_PROFILE {lo} 64')['samples']:
                        if sample['hits']:
                            name=next((k for v,k in reversed(symbols) if v<=sample['pc']),'<startup>')
                            counts[name]+=sample['cycles']
                record(out/'profile.json',dict(wall_clocks=finished-started,functions=counts.most_common()))
            assert byte('live_busy')==0
            if not a.cache_stress:
                assert byte('live_missed')==0,('Missed raster',n,byte('live_missed'),finished-started,field,word('live_frames'))
            rows.append(dict(frame=i,clocks=finished-started,physical_fields_during_update=word('live_frames')-field,
                peak_slots=byte('gbc_peak'),evictions=word('gbc_evictions'),done_cycle=finished,
                missed_fields=byte('live_missed')))
            print('frame',i,'clocks',finished-started,'slots',rows[-1]['peak_slots'],flush=True);step()
        assert e.memory('FLASH',0,65536)==flash
        remaining=e.memory('SRAM',guardstart,split)+e.memory('SRAM',0,len(guard)-split)
        used=max((len(guard)-i for i,v in enumerate(remaining) if v!=0xa7),default=0)
        assert remaining[:64]==guard[:64],'Stack collided with compositor allocation'
        if not a.cache_stress:
            # The deliverable holds its last picture instead of repeatedly
            # teleporting the source scene to the trace's first frame.
            before=word('live_frames');e.frames(3)
            assert byte('gbc_pause')==1 and byte('live_missed')==0
            assert word('live_frames')-before>=2
            picture(count-1)
        assert all(digest(p)==h for p,h in bindings.items())
    record(out/'report.json',dict(passed=True,scope=__doc__,sources=bindings,package=package,updates=rows,
        max_update_clocks=max(r['clocks'] for r in rows),minimum_stack_headroom=len(guard)-used,
        physical_beam_pixels_verified=23040,scanline_clocks=1820,physical_field_clocks=476840,
        continuous_raster_clocks=263587,clocks_outside_continuous_raster=213253,
        flash_unchanged=True,single_uze_padded_dependency_verified=True,source_rgb_pixels_checked=manifest['source_rgb_pixels_checked'],
        cache_capacity=a.cache_stress or 53,forced_eviction_test=bool(a.cache_stress),
        trace_render_every_field_qualified=not bool(a.cache_stress),
        initial_frame_plus_updates_verified=1+len(rows),
        trace_end_behavior='Artificial rewind permitted only for cache correctness stress.' if a.cache_stress else 'Hold last complete picture; no artificial rewind deadline is qualified.',
        spi_allocations=[dict(name='Scene assets and canonical backgrounds',start=0,bytes=manifest['asset_bytes']),
            dict(name='Native packed scanout framebuffer',start=0x12000,bytes=11520)],
        spi_required_address_space_bytes=0x14d00,spi_installed_bytes=131072,
        native_gameplay_qualified=False,full_game_worst_case_qualified=False,uze_sha256=digest(elf.with_suffix('.uze'))))
    print('PASS: native source-trace sprite compositor; max',max(r['clocks'] for r in rows),'clocks.')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--engine',type=Path,default=M14)
    p.add_argument('--packrom',type=Path,default=Path('/home/datastream/dev/uzebox-master/bin/packrom'))
    p.add_argument('--emulator',default='/home/datastream/dev/cuzebox-ex/cuzebox')
    p.add_argument('--cache-stress',type=int,help='Force a smaller cache; pixel correctness only, deadline misses allowed in this diagnostic.')
    p.add_argument('--profile',action='store_true');p.add_argument('--build-only',action='store_true');p.add_argument('--updates',type=int);main(p.parse_args())

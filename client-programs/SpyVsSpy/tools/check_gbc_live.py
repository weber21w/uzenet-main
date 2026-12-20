#!/usr/bin/env python3
"""Qualify live local input with native source locomotion and 30 Hz rendering.

This slice includes original collision in the two initial room contexts.
Dispatcher prefix services, room changes, shared-room contact, actions/combat,
world progression, AI, audio and rollback remain unimplemented.
"""
import argparse
import json
from pathlib import Path
import subprocess
from gbc_port import ROOT,OUT,M14,record,digest
from gbc_logic_assets import Original
from check_gbc_compositor import build
from emulator import Emulator
from check_fat import write_memory


def source_pad(raw):
    return (raw>>8&1)|((raw&1)<<1)|(raw&12)|((raw&128)>>3)|((raw&64)>>1)|((raw&16)<<2)|((raw&32)<<2)


def emulator_latch(raw):
    # CUzeBox cu_ctr_mfilt keeps Up and Left for opposing D-pad inputs.
    # Original-ROM and native routine vectors separately cover all 256
    # GBC combinations, including both opposites held simultaneously.
    if raw&48==48:raw&=~32
    if raw&192==192:raw&=~128
    return raw


def expected_picture(actors,meta,asset,attrs):
    mapping={int(k):v for k,v in meta['mapping'].items()};bg=bytes(mapping[q] for q in meta['background']);pix=bytearray(bg);cmd=[]
    for who in range(2):
        actor=actors[who*64:(who+1)*64]
        for dy,dx,flags,ids in meta['templates'][who*20+actor[0x29]]:
            sy=(actor[0x16]+who*72+16+dy)&255;sx=(actor[0x12]+8+dx)&255
            if sy>=168 or sx>=176:continue
            cmd.append((sy,sx,flags,ids))
    cmd += [tuple(c) for c in meta['static']]
    for y in range(144):
        active=[c for c in cmd if c[0]-16<=y<c[0]-8][:10]
        for sy,sx,flags,ids in reversed(active):
            row=y-(sy-16)
            for dx in range(8):
                x=sx-8+dx
                if not 0<=x<160:continue
                color=ids[row*8+dx]
                if color is None:continue
                q=y*160+x;cell=y//8*20+x//8
                blocked=bool(asset[cell*40+32+y%8]&(128>>(x%8))) and bool((attrs[cell]|flags)&128)
                pix[q]=bg[q] if blocked else mapping[color]
    return bytes(a<<4|b for a,b in zip(pix[::2],pix[1::2]))


def main(a):
    a.live_input=True;a.cache_stress=None
    out,elf,sy,bindings,package=build(a)
    bindings.update({str(p):digest(p) for p in (Path(__file__).resolve(),ROOT/'tools/emulator.py',ROOT/'tools/gbc_logic_assets.py',Path(a.emulator).resolve())})
    if a.build_only:print('Built native live-input slice:',elf.with_suffix('.uze'));return
    meta=json.loads((OUT/'live/templates.json').read_text());asset=(OUT/'live/canonical-background.bin').read_bytes();attrs=(OUT/'live/attributes.bin').read_bytes()
    palette=(OUT/'live/palette.bin').read_bytes();shadow=bytearray((OUT/'logic/actor-seeds.bin').read_bytes());held=[0,0]
    reference=Original();rows=[];render=[];observed=set();contacts=[0,0]
    world=(OUT/'reference/demo-000.wram').read_bytes()
    try:
        with Emulator(a.emulator,elf.with_suffix('.uze'),out/'emulator') as e:
            def mem(symbol,n):return e.memory('SRAM',sy[symbol]&4095,n)
            def word(symbol):return int.from_bytes(mem(symbol,2),'little')
            def run(symbol):e.command(f'RUN_TO {sy[symbol]//2}');e.wait();return e.command('READ_REGS')['cycle']
            def step():e.command('STEP_INTO');e.wait()
            def picture():
                want=expected_picture(shadow,meta,asset,attrs);actual=e.memory('SPIRAM',0x12000,11520)
                if actual!=want:
                    (out/'actual.bin').write_bytes(actual);(out/'expected.bin').write_bytes(want)
                    record(out/'pixel-failure.json',dict(fields=word('gbc_logic_fields'),actors=list(shadow),difference=sum(a!=b for a,b in zip(actual,want)),commands=list(mem('gbc_commands',320))))
                assert actual==want,('Live native source-art pixels',word('gbc_logic_fields'),sum(a!=b for a,b in zip(actual,want)))
                return want
            def tick_reference(pads):
                pressed=[(held[i]^pads[i])&pads[i] for i in range(2)]
                for i in range(2):
                    reference.p.memory[0xffb7]=pads[0];reference.p.memory[0xffb8]=pressed[0]
                    reference.p.memory[0xffb9]=pads[1];reference.p.memory[0xffba]=pressed[1]
                    actor=reference.call(0x3ebf,shadow[i*64:(i+1)*64])['actor']
                    actor=reference.call(0x4116 if actor[2]==0 else 0x4197,actor)['actor']
                    actor=reference.call(0x27b0,actor)['actor']
                    reference.p.memory[0xc240:0xc300]=world[0x240+i*256:0x300+i*256]
                    actor=reference.call(0x455c,actor)['actor']
                    actor=reference.call(0x2137,actor)['actor']
                    shadow[i*64:(i+1)*64]=actor
                held[:]=pads
            run('main');guardstart=sy['__bss_end']&65535;guard=bytes([0xa7])*(0x10f0-guardstart)
            assert len(guard)>=128
            # Test SRAM addressing uses the emulator's physical 4 KiB ring.
            first=min(len(guard),max(0,0x1000-guardstart))
            if first:write_memory(e,'SRAM',guardstart,guard[:first])
            tailaddr=(guardstart+first)&4095
            if len(guard)>first:write_memory(e,'SRAM',tailaddr,guard[first:])
            run('gbc_room_video_maps_ready')
            assert mem('gbc_room_fault',1)==b'\0'
            assert e.memory('SRAM',(sy['gbc_cache']+1024)&4095,720)==(OUT/'live/scene-map.bin').read_bytes(), 'Native room tile/attribute reconstruction'
            run('gbc_live_ready');flash=e.memory('FLASH',0,65536)
            assert e.memory('SPIRAM',0,14400)==asset, 'Native background expansion'
            assert mem('attributes',360)==attrs, 'Native per-cell palettes/priority'
            assert e.memory('SPIRAM',0x6000,432)==(OUT/'rooms/door-seeds.bin').read_bytes()+(OUT/'rooms/record-seeds.bin').read_bytes()
            assert mem('gbc_actors',128)==shadow
            initial=picture();e.command('VIDEO_BEAM ENABLE');run('sub_video_mode14');starts=[]
            dac=bytes(palette[(attrs[(x//160//8)*20+(x%160//8)]&7)*16+((p&15) if x&1 else p>>4)] for x,p in enumerate(v for b in initial for v in (b,b)))
            for y in range(144):
                e.command(f'RASTER_BREAK SET {y+39} 1800');e.wait();beam=e.command('VIDEO_BEAM READ 0 1820')
                want=bytes(v for v in dac[y*160:(y+1)*160] for _ in range(9))
                assert bytes(beam['pixels'][296:1736])==want,('Live raster pixels',y)
                if starts:assert beam['line_start_abs']-starts[-1]==1820
                starts.append(beam['line_start_abs'])
            e.command('RASTER_BREAK CLEAR')
            base=word('gbc_logic_fields')
            for _ in range(base//3):tick_reference([0,0])
            assert mem('gbc_actors',128)==shadow
            previous=None
            # Both controllers move, turn, stop, and supply opposing direction
            # combinations. Buttons are recorded as pending source action edges;
            # this test does not claim their unimplemented dispatcher services.
            pattern=[(128,64),(32,16),(64,128),(16,32),(0,0),(144,80),(192,192),(0,0),(256,1),(0,0)]
            for n in range(a.fields):
                raw=pattern[(n//12)%len(pattern)] if n<120 else [(64,64),(32,32),(128,128),(16,16),(0,0)][min((n-120)//72,4)]
                e.command(f'SET_INPUT 0 {raw[0]} 1000000');e.command(f'SET_INPUT 1 {raw[1]} 1000000')
                started=run('gbc_live_service');step();finished=run('gbc_live_field_done')
                fields=word('gbc_logic_fields');ticks=word('gbc_logic_ticks')
                if previous is not None:assert abs(started-previous-476840)<=8,('Live physical field cadence',started-previous)
                previous=started
                assert fields==base+n+1 and ticks==fields//3
                pads=[mem('gbc_pad1',1)[0],mem('gbc_pad2',1)[0]]
                raw_sample=[word('joypad1_status_lo'),word('joypad2_status_lo')]
                assert pads==list(map(source_pad,raw_sample)),('SNES source mapping',raw_sample,pads)
                if n%12>=2:assert pads==[source_pad(emulator_latch(r)) for r in raw],('Live controller latch',n,raw,pads)
                observed.add(tuple(pads))
                if fields%3==0:tick_reference(pads)
                actual=mem('gbc_actors',128)
                if actual!=shadow:record(out/'state-failure.json',dict(fields=fields,pads=pads,actual=list(actual),expected=list(shadow)))
                assert actual==shadow,('Native live source actor boundary',fields)
                assert mem('gbc_logic_fault',1)==b'\0'
                assert mem('gbc_pending_exit',2)==b'\0\0','Initial closed doors must not request a room load'
                if fields%3==0:
                    for i in range(2):contacts[i]+=bool(actual[i*64+0xc]&8)
                assert mem('gbc_pending_actions',2)==bytes(v&15 for v in mem('gbc_pressed',2))
                if fields%2==0:
                    ended=run('gbc_live_present_done');picture()
                    render.append(dict(field=fields,total_work_clocks=ended-started,render_clocks=ended-finished,cache_slots=mem('gbc_peak',1)[0]))
                rows.append(dict(field=fields,source_ticks=ticks,source_pads=pads,service_clocks=finished-started))
                assert mem('live_missed',1)==b'\0',('Live raster deadline missed',fields)
                if (n+1)%60==0:print('Live fields',n+1,'collision contacts',contacts,flush=True)
                step()
            remaining=(e.memory('SRAM',guardstart,first) if first else b'')+(e.memory('SRAM',tailaddr,len(guard)-first) if len(guard)>first else b'')
            headroom=next((i for i,v in enumerate(remaining) if v!=0xa7),len(remaining));assert headroom>=64,('Live stack headroom',headroom)
            assert e.memory('FLASH',0,65536)==flash
            # At least one direction from each pad and a released state were
            # observed through the physical controller protocol.
            assert any(a and b for a,b in observed) and (0,0) in observed
            if a.fields>=408:assert all(c>=3 for c in contacts),('Missing live wall/furniture coverage',contacts)
    finally:reference.close()
    assert all(digest(p)==h for p,h in bindings.items())
    record(out/'report.json',dict(passed=True,scope=__doc__,sources=bindings,package=package,fields=rows,renders=render,
        source_gameplay_field_divisor=3,render_field_divisor=2,source_actor_bytes_compared=len(rows)*128,
        physical_field_clocks=476840,physical_beam_pixels_verified=23040,missed_rasters=0,
        max_total_work_clocks=max(r['total_work_clocks'] for r in render),minimum_stack_headroom=headroom,
        observed_source_pad_pairs=sorted(observed),native_locomotion_slice_qualified=True,
        initial_room_collision_qualified=True,collision_contacts=contacts,native_startup_room_maps_qualified=True,
        native_background_bytes_compared=14400,per_cell_background_palettes=8,room_loading_qualified=False,
        native_full_gameplay_qualified=False,flash_unchanged=True,single_uze_padded_dependency_verified=True,uze_sha256=digest(elf.with_suffix('.uze'))))
    print('PASS:',len(rows),'live fields;',len(render),'native presentations; max',max(r['total_work_clocks'] for r in render),'clocks; stack headroom',headroom)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--engine',type=Path,default=M14)
    p.add_argument('--packrom',type=Path,default=Path('/home/datastream/dev/uzebox-master/bin/packrom'))
    p.add_argument('--emulator',default='/home/datastream/dev/cuzebox-ex/cuzebox');p.add_argument('--fields',type=int,default=432)
    p.add_argument('--build-only',action='store_true');main(p.parse_args())

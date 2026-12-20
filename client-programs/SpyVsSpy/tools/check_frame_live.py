#!/usr/bin/env python3
"""Observe native frame scheduling, source-derived images and physical scanout.

This is an integration/deadline check. Original TAS frame-state equivalence is
separate and remains unqualified until capture inputs/expected states exist.
"""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import subprocess
from mainloop_oracle import WorkEmulator
from frame_state_view import logical_state
from check_fat import write_memory
from check_sparse import reference_line
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed
from title_assets import dac
from nes_colors import NES_REFERENCE_RGB


def main(a):
    ram13=getattr(a,'ram13',False);height=196 if ram13 else a.height;width=224 if ram13 else 256;suffix='-ram13' if ram13 else ('' if height==224 else str(height));target='SpyRam13' if ram13 else 'SpyFrame'+suffix
    bands=[[8,232]] if height==224 else [[16,112],[120,216]]
    source_lines=[y for start,end in bands for y in range(start,end)]
    elf=ROOT/'default'/(target+'.elf');uze=elf.with_suffix('.uze');d=ROOT/('data/tests/frame'+suffix+'-live')
    sy={p[2]:int(p[0],16) for line in subprocess.check_output([a.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3};address=lambda n:sy[n]&65535
    build='data/native/frame'+suffix+'-build.json'
    meta=json.loads((ROOT/build).read_text());assert meta['elf_sha256']==sha256(elf.read_bytes()).hexdigest()
    inputs={str(p):sha256((ROOT/p).read_bytes()).hexdigest() for p in ('tools/check_frame_live.py','tools/frame_state_view.py','tools/ram13_pixels.py',build,'data/SpyVsSpy.dat','default/'+target+'.elf','default/'+target+'.uze')}
    for obj in meta['objects']:
        for p,h in obj['dependencies'].items():assert sha256(Path(p).read_bytes()).hexdigest()==h,('build dependency',p);inputs[p]=h
    tiles=chr_pixels(Rom.read(source_rom()).chr);frames=[];fields=[];present=[];states=[];injections=[];logic=[]
    decoupled=ram13 and 'spy_frame_logic_done' in sy
    jobs='spy_r13_job_snapshot' in sy
    captures=[]
    def input_for_phase(phase):
        if not a.session:return (128,64) if 2<=phase<6 else (0,0)
        if 2<=phase<36:return 128,64
        if 36<=phase<65:return 16,32
        if 65<=phase<80:return 256,256
        if 84<=phase<95:return 1,1
        if phase in (100,110):return 8,8
        return 0,0
    with WorkEmulator(a.emulator,uze,d/'emulator',filename='SpyVsSpy.uze') as emu:
        def internal(p,n):
            data=b''
            while n:
                size=min(n,4096-(p&4095));data+=emu.memory('SRAM',p&4095,size);p+=size;n-=size
            return data
        def stop(name):
            while True:
                emu.command(f'RUN_TO {sy[name]//2}');emu.wait();r=emu.command('READ_REGS')
                r['pc'] &= 32767
                assert r['pc']!=sy['spy_frame_failed']//2,('native failure',emu.memory('SRAM',address('spy_frame_status'),1))
                if r['pc']==sy[name]//2:return r
                if jobs and r['pc']==sy['spy_r13_job_snapshot']//2:
                    # Preparation has committed the borrowed source cache.
                    # Compare against the immutable input epoch, not newer
                    # gameplay state that has advanced while the job yielded.
                    raw=bytearray(emu.memory('SPIRAM',0x10000,2048))
                    raw[0x7a0:0x7c0]=internal(0xf1c,32)
                    if internal(0xd99,1)==b'\x40':raw[0x440:0x480]=internal(0xedc,64)
                    raw=logical_state(raw,sy,internal)
                    video=emu.memory('SPIRAM',0x15000,2340)
                    captures.append(dict(cycle=r['cycle'],frame_counter=int.from_bytes(internal(address('spy_frame_number'),4),'little'),
                        raw=bytes(raw),video=video,
                        background_update=internal(address('spy_r13_bg_update'),1)[0] if 'spy_r13_bg_update' in sy else None))
                    emu.command(f"BREAK CLEAR {sy['spy_r13_job_snapshot']//2}");emu.command('STEP_INTO');emu.wait();emu.command(f"BREAK SET {sy['spy_r13_job_snapshot']//2}");continue
                if decoupled and r['pc']==sy['spy_frame_logic_done']//2:
                    logic.append(dict(cycle=r['cycle'],physical_field_index=len(fields),
                        frame_counter=int.from_bytes(internal(address('spy_frame_number'),4),'little'),
                        source_pads=list(internal(address('spy_frame_pads'),2))))
                    if jobs:
                        next_frame=logic[-1]['frame_counter']+1
                        pad0,pad1=input_for_phase(next_frame//2)
                        injections.append(dict(before_logic_frame=next_frame,pads=[pad0,pad1]))
                        emu.command(f'SET_INPUT 0 {pad0} 1000000');emu.command(f'SET_INPUT 1 {pad1} 1000000')
                    emu.command(f"BREAK CLEAR {sy['spy_frame_logic_done']//2}");emu.command('STEP_INTO');emu.wait();emu.command(f"BREAK SET {sy['spy_frame_logic_done']//2}");continue
                if r['pc']==sy['spy_frame_present']//2:
                    present.append((r['cycle'],len(fields)));emu.command(f"BREAK CLEAR {sy['spy_frame_present']//2}");emu.command('STEP_INTO');emu.wait();emu.command(f"BREAK SET {sy['spy_frame_present']//2}");continue
                assert r['pc']==sy['spy_video_13']//2,('unexpected stop',r)
                overlap=emu.memory('SRAM',address('spy_m13_commit_active'),1)!=b'\0'
                if overlap and not a.observe_deadlines:raise AssertionError('commit overlaps beam')
                context=internal(0xd9c,476);cs=emu.memory('IO',0x22,1)[0]&16
                emu.command(f"BREAK CLEAR {sy['spy_video_13']//2}");emu.command(f"RUN_TO {sy['spy_m13_field_finished']//2}");emu.wait();end=emu.command('READ_REGS')
                assert context==internal(0xd9c,476),'raster touched native game state'
                assert cs==(emu.memory('IO',0x22,1)[0]&16),'raster touched SPI selection'
                if fields:assert r['cycle']-fields[-1]['cycle']==476840,('field cadence',r['cycle']-fields[-1]['cycle'])
                fields.append(dict(cycle=r['cycle'],duration=end['cycle']-r['cycle'],spi_selected=(cs==0),publication_overlapped=overlap))
                emu.command(f"BREAK SET {sy['spy_video_13']//2}");emu.command('STEP_INTO');emu.wait()
        def state():
            raw=bytearray(emu.memory('SPIRAM',0x10000,2048));raw[:256]=internal(0xd9c,256);raw[0x400:0x480]=internal(0xe9c,128);raw[0x7a0:0x7c0]=internal(0xf1c,32);return logical_state(raw,sy,internal)
        def pixels():
            native=internal(0x100,3228);atlas=(ROOT/'data/mode13/rom-tiles.bin').read_bytes();lut=native[2048:2304];vram=bytearray(native[2304:]);out=bytearray()
            if ram13:
                prefix=internal(address('spy_m13_bg_count'),1)[0];count=internal(address('spy_r13_restore_count'),1)[0];restore=internal(address('spy_r13_restore'),3*count)
                from ram13_pixels import decode
                return decode(native,restore,prefix,address('vram'),internal(address('spy_r13_band_live'),2))
            for y in range(height):
                for x in range(width):
                    tile=vram[y//8*(29 if ram13 else 33)+x//8];off=y%8*4+x%8//2;code=atlas[(tile-64)*32+off] if tile>=64 else native[tile*32+off];out.append(lut[code+(x&1)])
            return bytes(out)
        stop('main');emu.command('SD_RESET');emu.command(f"BREAK SET {sy['spy_frame_failed']//2}")
        end=address('__bss_end');guard=bytes([0xa7])*(0x10e0-end)
        p=end;remaining=guard
        while remaining:
            count=min(len(remaining),4096-(p&4095));write_memory(emu,'SRAM',p&4095,remaining[:count]);p+=count;remaining=remaining[count:]
        flash=emu.memory('FLASH',0,65536);stop('spy_frame_initialized');print('Native game routines initialized',flush=True)
        if decoupled:emu.command(f"BREAK SET {sy['spy_frame_logic_done']//2}")
        if jobs:emu.command(f"BREAK SET {sy['spy_r13_job_snapshot']//2}")
        emu.command(f"BREAK SET {sy['spy_frame_present']//2}");emu.command('VIDEO_BEAM ENABLE')
        for i in range(a.frames):
            r=stop('spy_frame_published');raw=state();video=emu.memory('SPIRAM',0x15000,2340);cpu=bytearray(raw);cpu[0]=internal(0xf3c,1)[0];cpu[1]=video[2080];cpu[0x200:0x300]=raw[0x200:0x300]
            if jobs:
                assert captures,'publication without a captured input epoch'
                video=captures[-1]['video'];cpu=bytearray(captures[-1]['raw']);cpu[1]=video[2080]
            ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x2800:0x3000]=ppu[0x2000:0x2800];ppu[0x3f00:0x3f20]=video[2048:2080]
            left,right=(16,240) if ram13 else (0,256)
            expected=b''.join(bytes(dac(NES_REFERENCE_RGB[c&(48 if cpu[1]&1 else 63)]) for c in reference_line(tiles,cpu,ppu,y)[3][left:right]) for y in source_lines)
            if ram13:expected+=bytes(width*4)
            actual=pixels();assert actual==expected,('source image',i)
            assert emu.memory('SRAM',address('render_lines_count'),1)==bytes([192 if ram13 else height]),'scanout disabled'
            if i in (0,5,a.frames-1):
                from PIL import Image
                Image.frombytes('RGB',(width,height),bytes(c for code in actual for c in ((code&7)*255//7,((code>>3)&7)*255//7,((code>>6)&3)*255//3))).save(d/f'frame-{i:03d}.png')
            row=dict(index=i,cycle=r['cycle'],positions=list(raw[0x1e:0x20]+raw[0x3e:0x40]),source_pads=list(internal(address('spy_frame_pads'),2)),frame_counter=int.from_bytes(emu.memory('SRAM',address('spy_frame_number'),4),'little'),physical_field_index=len(fields),image_sha256=sha256(actual).hexdigest())
            if ram13:row['rom_hud_tiles']=internal(address('spy_r13_keep_hud'),1)[0]
            if jobs:row['picture_source_frame']=captures[-1]['frame_counter']
            if frames:
                row['publication_cycles']=r['cycle']-frames[-1]['cycle']
                row['fields_since_publication']=len(fields)-frames[-1]['physical_field_index']
            if present:
                pc=present[-1][0];row['render_foreground_upper_bound']=r['cycle']-pc-sum(f['duration'] for f in fields if pc<=f['cycle']<r['cycle'])
                if frames:row['game_foreground_upper_bound']=pc-frames[-1]['cycle']-sum(f['duration'] for f in fields if frames[-1]['cycle']<=f['cycle']<pc)
                if decoupled:
                    # These windows include pacing/waits and multiple logic
                    # ticks. Exclusive CPU costs come from the profiler.
                    row['render_window_nonvisible_clocks']=row.pop('render_foreground_upper_bound')
                    if frames:row['between_render_windows_nonvisible_clocks']=row.pop('game_foreground_upper_bound')
            frames.append(row);states.append(raw);print('PASS: native frame',row,flush=True)
            emu.command(f"BREAK SET {sy['spy_video_13']//2}")
            if not jobs:
                pad0,pad1=input_for_phase(i+1)
                injections.append(dict(after_publication=i,pads=[pad0,pad1]))
                emu.command(f'SET_INPUT 0 {pad0} 1000000');emu.command(f'SET_INPUT 1 {pad1} 1000000')
            emu.command('STEP_INTO');emu.wait()
        if a.frames>=8:
            assert states[5][0x1e]>states[1][0x1e] and states[5][0x3e]<states[1][0x3e],'both controllers movement'
            assert states[-1][0x1e]==states[-2][0x1e] and states[-1][0x3e]==states[-2][0x3e],'input release'
        if a.session and a.frames>=120:
            for mask,name in ((128,'A'),(64,'B'),(16,'Start')):
                assert any(all(pad&mask for pad in f['source_pads']) for f in (logic if jobs else frames)),(name,'never reached both original controllers')
        emu.command(f"BREAK CLEAR {sy['spy_video_13']//2}");emu.command(f"BREAK CLEAR {sy['spy_frame_present']//2}")
        if decoupled:emu.command(f"BREAK CLEAR {sy['spy_frame_logic_done']//2}")
        if jobs:emu.command(f"BREAK CLEAR {sy['spy_r13_job_snapshot']//2}")
        emu.command(f"RUN_TO {sy['spy_video_13']//2}");emu.wait();prior=None
        for y in range(height):
            emu.command(f'RASTER_BREAK SET {y+17+(224-height)//2} 1800');emu.wait();beam=emu.command('VIDEO_BEAM READ 0 1820');expanded=bytes(v for v in actual[y*width:(y+1)*width] for _ in range(6))
            assert bytes(beam['pixels'][331:1675] if ram13 else beam['pixels'][235:1771])==expanded and beam['pixels'][1675 if ram13 else 1771:1800]==[0]*(125 if ram13 else 29),('beam',y)
            if prior is not None:assert beam['line_start_abs']-prior==1820
            prior=beam['line_start_abs']
        emu.command('RASTER_BREAK CLEAR');assert emu.memory('FLASH',0,65536)==flash,'flash mutation'
        assert emu.memory('SPIRAM',0,len((ROOT/'data/SpyVsSpy.dat').read_bytes()))==(ROOT/'data/SpyVsSpy.dat').read_bytes(),'asset mutation'
        tail=internal(end,len(guard));minimum=next((j for j,v in enumerate(tail) if v!=0xa7),len(tail));assert minimum>=16,('stack guard',minimum)
    for p,h in inputs.items():assert sha256((ROOT/p).read_bytes()).hexdigest()==h,('input changed',p)
    intervals=[f['publication_cycles'] for f in frames if 'publication_cycles' in f]
    paced_logic=[l for l in logic if l['cycle']>=frames[0]['cycle']]
    logic_fields=[b['physical_field_index']-a['physical_field_index'] for a,b in zip(paced_logic,paced_logic[1:])]
    logic_ok=bool(logic_fields) and all(n==1 for n in logic_fields)
    render_ok=bool(intervals) and all(f['fields_since_publication']==2 for f in frames[1:])
    report=dict(passed=not any(f.get('publication_overlapped') for f in fields),continuous_publication_qualified=not any(f.get('publication_overlapped') for f in fields),scope=__doc__,sources=inputs,session=a.session,input_schedule_timing='logic_ticks' if jobs else 'publications',input_schedule=injections,frames=frames,physical_fields=fields,stack_guard=minimum,beam_pixels=width*height,pixels=width*height*len(frames),width=width,height=height,source_y_bands=bands,pixel_scale=[1,1],native_game_routines=True,instruction_timing=False,tas_qualified=False,full_speed_qualified=(logic_ok and render_ok) if decoupled else bool(intervals) and all(f['fields_since_publication']==1 for f in frames[1:]),publication_milliseconds=[c/28636.36 for c in intervals])
    if decoupled:report.update(logic_frames=logic,logic_field_intervals=logic_fields,
        logic_60hz_qualified=logic_ok,render_30fps_qualified=render_ok,
        requested_logic_hz=60,requested_render_fps=30,requested_schedule_qualified=logic_ok and render_ok,
        missed_logic_slots=sum(max(0,n-1) for n in logic_fields),
        catchup_logic_intervals=sum(n==0 for n in logic_fields),
        render_cadence_misses=sum(f['fields_since_publication']!=2 for f in frames[1:]))
    if jobs:report['render_snapshots']=[dict(cycle=c['cycle'],frame_counter=c['frame_counter'],
        source_ram_sha256=sha256(c['raw']).hexdigest(),video_sha256=sha256(c['video']).hexdigest(),
        background_update=c['background_update']) for c in captures]
    write_if_changed(d/'report.json',json.dumps(report,indent=2)+'\n')
    if decoupled:
        print('60 Hz logic qualified:',logic_ok,'30 fps rendering qualified:',render_ok,
            'missed logic slots:',report['missed_logic_slots'],'render cadence misses:',report['render_cadence_misses'],flush=True)
        if getattr(a,'require_cadence',False): assert logic_ok and render_ok,'Requested 60 Hz logic / 30 fps rendering deadline missed; see report.json'

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',required=True);p.add_argument('--avr-prefix',default='avr-');p.add_argument('--frames',type=int,default=12);p.add_argument('--height',type=int,choices=(224,192),default=224);p.add_argument('--ram13',action='store_true');p.add_argument('--observe-deadlines',action='store_true');p.add_argument('--require-cadence',action='store_true');p.add_argument('--session',action='store_true');main(p.parse_args())

"""Validate the retained renderer benchmark in the gameplay UZE, using 128 KiB SPI RAM."""
import argparse
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time
import hashlib
import statistics
from PIL import Image

from emulator_api import Api
from streaming_oracle import background

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--probe',action='store_true')
    parser.add_argument('--soak-frames',type=int,default=0,help='Additional emulator frames with eight actors over the full camera path')
    args=parser.parse_args()
    dest=OUT/'emulator';dest.mkdir(exist_ok=True)
    shutil.copy2(ROOT/'build/jungle/direct/CONTRA.UZE',dest/'CONTRA.UZE')
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (dest/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nResidentBootloader=1\nSpiRamPagesMode=3\n')
    emulator=Path(os.environ.get('CUZEBOX',str(ROOT.parents[2]/'tools/CUzeboxEX/cuzebox')))
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
    symbols={f[-1]:int(f[0],16) for l in (OUT/'CONTRA.sym').read_text().splitlines() if len(f:=l.split())==3}
    with (dest/'log.txt').open('w') as log:
        proc=subprocess.Popen([str(emulator),'--headless','--paused','--unthrottled','--api-port',str(port),
                               '--data-dir',str(dest/'user-data'),str(dest/'CONTRA.UZE')],cwd=dest,env=env,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+15
            while time.monotonic()<deadline:
                try:a=Api(port);break
                except OSError:
                    if proc.poll() is not None:raise RuntimeError((dest/'log.txt').read_text())
                    time.sleep(.1)
            else:raise TimeoutError('CUzeBox API startup')
            def read(name,n=1):return int.from_bytes(a.memory('SRAM',symbols[name],n),'little')
            def write(name,value):a.command(f'WRITE_MEM SRAM {symbols[name]&4095} {value}')
            def goto(name):
                a.command('STEP_INTO');a.command(f'RUN_TO {symbols[name]//2}');a.wait()
            a.command('LOAD_ROM WAIT '+str(dest/'CONTRA.UZE'))
            a.frames(900)
            state={n:read(n,2 if n in ('jungle_fields','jungle_presented') else 1) for n in
                   ('jungle_error','video_ready','video_misses','jungle_fields','jungle_presented','audio_underruns','pcm_underruns')}
            print(json.dumps(state),flush=True)
            a.screenshot(dest/'first.png')
            (OUT/'probe.json').write_text(json.dumps(state,indent=2)+'\n')
            assert state['jungle_error']==0,state
            assert state['video_ready']==1,state
            if args.probe:return
            write('jungle_benchmark',1);write('jungle_actor_count',8)
            write('jungle_camera',0);write('jungle_camera',0)
            a.frames(60)
            payload=(OUT/'JUNGLE.DAT').read_bytes()
            assert a.command('MEM_SIZE SPIRAM')['size']==131072
            # Front buffer contains actors; initial assets are checked by the
            # independent whole-level window/composition oracle below.
            print('Loaded the embedded assets into 128 KiB SPI RAM',flush=True)
            # Independent framebuffer oracle: compose each packed sprite over
            # the immutable stage, in object priority order; compare all bytes.
            composed=[]
            for scene in range(8):
                if scene<4:
                    a.frames(15);goto('JunglePresented')
                else:
                    write('jungle_actor_count',(scene-3)*4);a.frames(15)
                    goto('JungleComposeStart')
                    count=read('jungle_object_count')
                    data=bytearray(a.memory('SRAM',symbols['objects'],count*5))
                    for i in range(count):
                        w,h=data[i*5+2:i*5+4]
                        # Disperse actors and bullets across all 112 rows and
                        # the full stage, including first/last logical rows.
                        data[i*5]=(i*37+scene*29)%(256-w)
                        data[i*5+1]=(i*31+scene*17)%(113-h)
                        if data[i*5+4]==255:
                            data[i*5+1]=(0,111,1,110,13,97,47)[i%7]
                            if i%7==0:data[i*5]=(0 if i%2 else 255)
                    address=symbols['objects']&4095
                    a.command(f'WRITE_MEM SRAM {address} '+' '.join(map(str,data)))
                    goto('JunglePresented')
                count=read('jungle_object_count')
                objects=a.memory('SRAM',symbols['objects'],count*5)
                expected=background(a,symbols,(OUT/'LEVEL.4BPP').read_bytes())
                assets=json.loads((OUT/'assets.json').read_text())['sprites']
                for i in range(count):
                    x,y,w,h,pose=objects[i*5:i*5+5]
                    if pose==255:
                        expected[y*256+x]=0xee;continue
                    sprite=assets[pose];data=payload[sprite['address']:sprite['address']+sprite['bytes']]
                    for row in range(h):
                        for bx in range(w):
                            value=data[row*w+bx];at=(y+row)*256+x+bx
                            if value&240:expected[at]=(expected[at]&15)|(value&240)
                            if value&15:expected[at]=(expected[at]&240)|(value&15)
                address=(read('video_bank')<<16)|(read('video_high')<<8)
                actual=a.memory('SPIRAM',address,28672)
                xbyte=read('video_xbyte')
                for y in range(112):
                    assert actual[y*256+xbyte:y*256+xbyte+64]==expected[y*256+xbyte:y*256+xbyte+64],('Composition mismatch',scene,y)
                composed.append(dict(objects=count,camera=read('jungle_camera',2),scattered_fixture=scene>=4))
            write('jungle_actor_count',8);a.frames(60)
            print('Eight visible viewports match, including scattered actors/projectiles',flush=True)
            # Actual AVR beam output must match every pixel of both physical
            # copies of all 112 logical rows, at exactly 11 clocks per pixel.
            a.command('VIDEO_BEAM ENABLE');goto('JungleVideo')
            entry_beam=a.command('VIDEO_BEAM READ')
            base=(read('video_bank')<<16)|(read('video_high')<<8)
            xbyte=read('video_xbyte');palette=a.memory('SRAM',symbols['jungle_palette'],16)
            stage=a.memory('SPIRAM',base,28672)
            positions=set(range(240,360));starts=[]
            for physical in range(224):
                goto('jungle_line_end');beam=a.command('VIDEO_BEAM READ')
                pixels=beam['pixels'];row=physical//2
                packed=stage[row*256+xbyte:row*256+xbyte+64]
                colors=[palette[(b>>s)&15] for b in packed for s in (4,0)]
                expected=[c for i,c in enumerate(colors) for _ in range(6 if i==127 else 11)]
                matches=[offset for offset in range(240,360) if pixels[offset:offset+len(expected)]==expected]
                assert matches,('Beam mismatch',physical,beam.keys(),len(pixels))
                positions.intersection_update(matches);starts.append(beam['line_start_abs'])
            assert len(positions)==1,positions
            position=next(iter(positions))
            print('Entry timing:',entry_beam['cycle'],'first interval',starts[0]-entry_beam['line_start_abs'],flush=True)
            assert starts[0]-entry_beam['line_start_abs']==1820
            assert set(b-a for a,b in zip(starts,starts[1:]))=={1820},set(b-a for a,b in zip(starts,starts[1:]))
            goto('JungleFinish');finish_beam=a.command('VIDEO_BEAM READ')
            assert finish_beam['line_start_abs']-starts[-1]==1820,finish_beam['line_start_abs']-starts[-1]
            a.command('VIDEO_BEAM DISABLE')
            print(f'224 scanlines / 28672 pixels match; 1820 cycles per line; first pixel {position}',flush=True)
            # Guard the unused SRAM above static allocation, leaving the top
            # stack's active call frames untouched. Detect actual high water.
            memory=json.loads((OUT/'build.json').read_text())
            start=256+memory['sram_bytes'];end=0x1000
            for address in range(start,end,128):
                n=min(128,end-address)
                a.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(['165']*n))
            a.command('AUDIO_DEBUG ENABLE')
            benchmarks=[]
            for actors in (4,8,12,16):
                write('jungle_actor_count',actors);a.frames(45)
                fields=read('jungle_fields',2);frames=read('jungle_presented',2)
                logic=read('jungle_logic_ticks',2);late=read('jungle_late_draws',2)
                a.frames(360)
                fields=(read('jungle_fields',2)-fields)&65535
                frames=(read('jungle_presented',2)-frames)&65535
                logic=(read('jungle_logic_ticks',2)-logic)&65535
                late=(read('jungle_late_draws',2)-late)&65535
                assert logic==fields,('Simulation skipped a tick',actors,logic,fields)
                assert frames<=fields//2+1,('Draw rate exceeded the 30 Hz target',frames,fields)
                entry=dict(actors=actors,bullets=16,fields=fields,logic_ticks=logic,presented=frames,
                           late_draws=late,rendered_fps=frames*60/fields,
                           last_restore_bytes=read('jungle_last_restore_bytes',2),last_restore_runs=read('jungle_last_restore_runs',2))
                benchmarks.append(entry);print(json.dumps(entry),flush=True)
                assert read('video_misses')==0
                assert read('audio_underruns')==0
                assert read('pcm_underruns')==0,('PCM underrun',read('pcm_underruns'))
            soak=None
            if args.soak_frames:
                write('jungle_actor_count',8);a.frames(60)
                start_fields=read('jungle_fields',2);start_logic=read('jungle_logic_ticks',2)
                start_draws=read('jungle_presented',2);start_late=read('jungle_late_draws',2)
                start_cycles=a.command('SD_STATUS')['cpu_cycle']
                for done in range(0,args.soak_frames,300):
                    a.frames(min(300,args.soak_frames-done))
                    assert read('video_misses')==read('audio_underruns')==read('pcm_underruns')==0
                    print(f'Eight-actor soak: {min(done+300,args.soak_frames)}/{args.soak_frames} emulator frames',flush=True)
                elapsed_fields=(read('jungle_fields',2)-start_fields)&65535
                elapsed_logic=(read('jungle_logic_ticks',2)-start_logic)&65535
                draws=(read('jungle_presented',2)-start_draws)&65535
                late=(read('jungle_late_draws',2)-start_late)&65535
                cycles=a.command('SD_STATUS')['cpu_cycle']-start_cycles
                assert elapsed_logic==elapsed_fields
                soak=dict(fields=elapsed_fields,logic_ticks=elapsed_logic,draws=draws,late_draws=late,
                          rendered_fps=draws*60/elapsed_fields,logic_hz=elapsed_logic*28636360/cycles)
            trace=a.command('AUDIO_DEBUG READ')
            values=[e['value'] for e in trace['events']]
            assert values and min(values)<max(values)
            assert min(values)>0 and max(values)<255
            (OUT/'audio-debug.json').write_text(json.dumps(trace))
            # Exercise the physical controller path, then isolate player motion.
            write('jungle_actor_count',4)
            a.command('SET_INPUT 0 8 30');a.frames(35)
            assert read('jungle_auto')==0
            a.command(f'WRITE_MEM SRAM {symbols["player_x"]&4095} 100 0')
            a.frames(12)
            before=read('player_x',2)
            a.command('SET_INPUT 0 129 90');a.frames(95)
            after=read('player_x',2);assert after>before,(before,after)
            a.command('SET_INPUT 0 256 12');a.frames(15)
            assert read('player_lift',2)>0
            a.frames(60)
            assert read('player_lift',2)==0
            a.command('SET_INPUT 0 4 30');a.frames(35)
            assert read('jungle_actor_count')==8
            # Deliberately hold presentation to 7.5 Hz: input and simulation
            # must still consume every 60 Hz field, rather than multiplying
            # movement by the number of fields since the previous draw.
            write('jungle_draw_period',8);a.frames(16);goto('JungleLogicDone')
            fields=read('jungle_fields',2);logic=read('jungle_logic_ticks',2)
            frames=read('jungle_presented',2)
            before=read('player_x',2)
            a.command('SET_INPUT 0 128 65535')
            for _ in range(60):goto('JungleLogicDone')
            stepped=(read('jungle_logic_ticks',2)-logic)&65535
            field_delta=(read('jungle_fields',2)-fields)&65535
            draw_delta=(read('jungle_presented',2)-frames)&65535
            moved=read('player_x',2)-before
            assert stepped==field_delta==60,(stepped,field_delta)
            assert 7<=draw_delta<=8,draw_delta
            assert 58<=moved<=60,moved
            split_test=dict(fields=field_delta,logic_ticks=stepped,draws=draw_delta,movement=moved)
            write('jungle_draw_period',2)
            a.screenshot(dest/'controls.png')
            guard=a.memory('SRAM',start,end-start)
            untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=128,('Small stack margin',untouched)
            report=dict(passed=True,uze_sha256=hashlib.sha256((ROOT/'build/jungle/direct/CONTRA.UZE').read_bytes()).hexdigest(),
                        spiram_bytes=131072,composition_scenes=composed,
                        physical_lines=224,logical_rows=112,pixels_verified=28672,pixel_cycles=11,
                        line_cycles=1820,first_pixel_cycle=position,benchmarks=benchmarks,
                        video_misses=read('video_misses'),audio_underruns=read('audio_underruns'),
                        pcm_underruns=read('pcm_underruns'),
                        pwm_min=min(values),pwm_max=max(values),stack_guard_untouched=untouched,
                        controls=['Start auto/manual','Right+B','A jump and land','Select crowd'],hardware_tested=False)
            report['logic_render_separation']=split_test
            report['eight_actor_soak']=soak
            (OUT/'renderer-checks.json').write_text(json.dumps(report,indent=2)+'\n')
            print(json.dumps(report,indent=2),flush=True)
        finally:
            if 'a' in locals():a.close()
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()


if __name__=='__main__':main()

#!/usr/bin/env python3
"""Run the actual AVR build with the ESP8266 timing model in CUzeBoxEX."""
import argparse
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build',type=Path,required=True)
    parser.add_argument('--emulator',type=Path,default=Path('/home/datastream/dev/cuzebox-ex'))
    args=parser.parse_args();build=args.build.resolve();emu=args.emulator.resolve();out=build/'emulator';out.mkdir(exist_ok=True)
    shutil.copyfile(build/'NHL94.UZE',out/'NHL94.UZE');(out/'config.cfg').write_text('RenderPath=3\n')
    symbols={}
    for line in subprocess.check_output(['avr-nm','-S',str(build/'NHL94.elf')],text=True).splitlines():
        p=line.split()
        if len(p)==4 and p[2].lower() in ('b','d'):symbols[p[3]]=(int(p[0],16)-0x800000,int(p[1],16))
        elif len(p)==3 and p[1].lower() in ('b','d'):symbols[p[2]]=(int(p[0],16)-0x800000,1)
    sys.path.insert(0,str(emu/'tools'));from cuzebox_api import CUzeBoxApi
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    with (out/'run.log').open('w') as log:
        process=subprocess.Popen([str(emu/'cuzebox'),'--headless','--paused','--unthrottled','--no-update-check','--config',str(out/'config.cfg'),
            '--data-dir',str(out/'user-data'),'--api-port',str(port),str(out/'NHL94.UZE')],cwd=out,stdout=log,stderr=subprocess.STDOUT,
            env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
        api=CUzeBoxApi(port=port)
        try:
            api.wait_ready(20)
            def cmd(s):
                r=api.command(s)
                if not r.get('ok'):raise RuntimeError((s,r))
                return r
            def read(name):
                a,n=symbols[name];return b''.join(bytes(cmd(f'READ_MEM SRAM {a+at} {min(128,n-at)}')['values']) for at in range(0,n,128))
            def number(name):return int.from_bytes(read(name),'little')
            def frames(n):
                for at in range(0,n,240):cmd(f'RUN_FRAMES {min(240,n-at)}');api.wait_run_complete(60)
            def state():
                return {n:number(n) for n in ('nhl_scene','nhl_error','nhl_ready','nhl_running','nhl_fields','nhl_logic_ticks','nhl_vm_steps','nhl_presented','nhl_late_draws','video_misses','nhl_uart_faults','nhl_net_error')}
            frames(240)
            for attempt in range(2):
                if number('nhl_presented') or number('nhl_error'):break
                frames(240)
            menu=state();print('menu',json.dumps(menu),flush=True);cmd(f'SCREENSHOT {out/"menu.png"}')
            if not menu['nhl_presented']:
                for query in ('READ_REGS','SD_STATUS','STACK_PROBE STATUS'):
                    print(query,json.dumps(cmd(query)),flush=True)
                raise AssertionError('menu did not render')
            cmd('STACK_PROBE ON')
            bss_end=next(int(r.split()[0],16)-0x800000 for r in subprocess.check_output(['avr-nm',str(build/'NHL94.elf')],text=True).splitlines() if r.split()[-1]=='__bss_end')
            cmd(f'STACK_PROBE FLOOR {bss_end} BREAK')
            cmd('SET_INPUT 0 32 12');frames(18);cmd('CLEAR_INPUT 0');frames(8)
            cmd('SET_INPUT 0 8 4');frames(6);cmd('CLEAR_INPUT 0');frames(240)
            for attempt in range(8):
                if number('nhl_ready') or number('nhl_error'):break
                frames(240)
            started=state();print('start',json.dumps(started),flush=True)
            if not started['nhl_ready'] or started['nhl_error']:
                print('transport',json.dumps({n:list(read(n)) for n in ('inflight','pose_requested','pose_active','reply_op','reply_length','nhl_rx_head','nhl_rx_tail','nhl_model_fault')}),flush=True)
                print('registers',json.dumps(cmd('READ_REGS')),flush=True)
                raise AssertionError(started)
            before=read('nhl_snapshot')
            def current():
                raw=read('nhl_snapshot');index=number('nhl_latest');return raw[index*280:(index+1)*280]
            # Enter the same early live-play window for cold and warm cache
            # starts. A coarse 90-field wait could land after the next whistle.
            for attempt in range(240):
                if not current()[2]&2 and number('nhl_logic_ticks')>=128:break
                frames(2)
            # The camera scrolls and the new cadence changes where this test
            # begins. Move away from the right boards, then sample world X
            # while Right is held, before releasing it into ordinary gameplay.
            cmd('SET_INPUT 0 64 60');frames(60);cmd('CLEAR_INPUT 0');frames(8)
            def controlled_x():
                snap=current();o=snap[62]
                if o>=12:return None
                return (o,2*(snap[12+o*4]-64)+int.from_bytes(snap[256:258],'little',signed=True))
            first=controlled_x();maximum_right=0;movement_trace=[]
            cmd('SET_INPUT 0 128 120')
            for _ in range(20):
                frames(6);at=controlled_x();snap=current();movement_trace.append(dict(at=at,flags=snap[2],puck=snap[11],camera=int.from_bytes(snap[256:258],"little",signed=True)))
                if at and first and at[0]==first[0]:
                    if at[1]<first[1]:first=at
                    maximum_right=max(maximum_right,at[1]-first[1])
                elif at:first=at
            cmd('CLEAR_INPUT 0');frames(30)
            if maximum_right<8:print('movement_debug',movement_trace,flush=True)
            assert maximum_right>=8,('physical Right did not move the controlled player in world coordinates',maximum_right)
            cmd('SET_INPUT 0 256 12');frames(14);cmd('CLEAR_INPUT 0');frames(120)
            cmd('SET_INPUT 0 8 12');frames(14);cmd('CLEAR_INPUT 0');frames(14)
            paused=current();assert paused[2]&1
            frames(60);assert current()[12:62]==paused[12:62] and current()[9:11]==paused[9:11],'paused physics advanced'
            def tap(mask):
                cmd(f'SET_INPUT 0 {mask} 12');frames(14);cmd('CLEAR_INPUT 0');frames(14)
            tap(4);assert number('stats_mode')==1
            team_lines=read('lines').split(b'\0')
            tap(512);assert current()[2]&8
            tap(256);assert current()[18]==1,'manual goalie toggle did not apply'
            tap(512);assert not current()[2]&8
            tap(4);assert number('stats_mode')==2
            tap(32);tap(2);assert current()[1]&128
            roster_lines=read('lines').split(b'\0')
            tap(4);assert number('stats_mode')==3
            stats_result=dict(passed=True,team_stats=True,anonymous_roster=True,ratings=True,team_switch=True,manual_goalie_menu=True)
            (build/'stats-check.json').write_text(json.dumps(stats_result,indent=2)+'\n')
            tap(8);assert not current()[2]&1
            frames(30) # Allow the independent compositor to present resumed play.
            cmd(f'SCREENSHOT {out/"play.png"}')
            ended=state();print('play',json.dumps(ended),flush=True)
            assert ended['nhl_logic_ticks']>started['nhl_logic_ticks']+150
            assert not any(ended[n] for n in ('nhl_error','nhl_uart_faults','nhl_net_error','video_misses'))
            assert read('nhl_snapshot')!=before
            # Every original pose is resident in SPI RAM, including its
            # lossless crop index. Compare the complete image, not just poses
            # selected by this particular control sequence.
            from pose_codec import pack_poses
            import zlib
            layout=json.loads((build/'build.json').read_text())
            stride=layout['framebuffer_stride'];bank_bytes=layout['framebuffer_bank_bytes'];high_byte=layout['framebuffer_high_byte']
            source=(Path(__file__).resolve().parents[1]/('assets/allposes-b.4bpp' if layout.get('sprite_style')=='B' else 'assets/allposes.4bpp')).read_bytes();expected_image=pack_poses(source);base=layout['pose_image_spi_offset']
            image=b''.join(bytes(cmd(f'READ_MEM SPIRAM {base+at} {min(128,len(expected_image)-at)}')['values']) for at in range(0,len(expected_image),128))
            assert image==expected_image,'resident SPI pose image differs from the lossless source'
            (build/'pose-cache-check.json').write_text(json.dumps(dict(passed=True,resident_pose_frames=976,spi_image_bytes=len(image),index_bytes_checked=7808,pixel_mismatches=0,crc32=zlib.crc32(image)&0xffffffff),indent=2)+'\n')
            # Freeze the model after functional checks, then compare the
            # incremental framebuffer with an independent full compositor.
            for name in ['nhl_running','inflight']:
                cmd(f'WRITE_MEM SRAM {symbols[name][0]} 0')
            frames(60)
            import numpy as np
            def front_image():
                bank=number('video_high')//high_byte;base=bank*bank_bytes
                raw=b''.join(bytes(cmd(f'READ_MEM SPIRAM {base+y*stride} 64')['values']) for y in range(96))
                packed=np.frombuffer(raw,np.uint8).reshape(96,64);img=np.empty((96,128),np.uint8);img[:,::2]=packed>>4;img[:,1::2]=packed&15
                return bank,img
            bank,actual=front_image();top=int.from_bytes(read('old_top')[bank*2:bank*2+2],'little',signed=True);column=int.from_bytes(read('old_x')[bank*2:bank*2+2],'little',signed=True)
            rink=(Path(__file__).resolve().parents[1]/'assets/rink.4bpp').read_bytes();background=np.array([list(rink[(top+y)*96+column:(top+y)*96+column+64]) for y in range(96)],np.uint8)
            reference=np.empty((96,128),np.uint8);reference[:,::2]=background>>4;reference[:,1::2]=background&15
            hist=read('history')[bank*60:(bank+1)*60];lut=read('pose_lut')
            from presentation_reference import under,over
            snap=read('copy');phase=read('old_flash')[bank];pucks=[];under(reference,snap,phase)
            for i in range(read('old_count')[bank]):
                x,y=hist[i*4:i*4+2];key=int.from_bytes(hist[i*4+2:i*4+4],'little');x=x if x<128 else x-256;y=y if y<128 else y-256
                if key==65535:pucks.append((x,y));continue
                frame=key&1023;palette=(key>>10)&3;flip=(key>>12)&3;raw=source[(frame-1)*312:frame*312]
                for yy in range(24):
                    for xx in range(24):
                        sx=23-xx if flip&1 else xx;sy=23-yy if flip&2 else yy;b=raw[sy*13+sx//2];c=lut[palette*16+((b&15) if sx&1 else b>>4)]
                        if c and 0<=x+xx<128 and 0<=y+yy<96:reference[y+yy,x+xx]=c
            over(reference,snap,phase,Path(__file__).resolve().parents[1]/'assets',build,pucks)
            mismatches=int(np.count_nonzero(reference[9:]!=actual[9:]));full_mismatches=None
            if mismatches:
                cmd(f'WRITE_MEM SRAM {symbols["old_top"][0]} 25 252 25 252');frames(60);_,forced=front_image();full_mismatches=int(np.count_nonzero(reference[9:]!=forced[9:]))
            compositor=dict(passed=mismatches==0,pixels_checked=87*128,pixel_mismatches=mismatches,forced_full_mismatches=full_mismatches)
            (build/'compositor-check.json').write_text(json.dumps(compositor,indent=2)+'\n');assert compositor['passed'],compositor
            # Save the actual presented SPI framebuffer, independent of the
            # optional headless GUI screenshot path.
            import numpy as np
            from PIL import Image
            a,_=symbols['video_high'];base=cmd(f'READ_MEM SRAM {a} 1')['values'][0]<<8
            packed=b''.join(bytes(cmd(f'READ_MEM SPIRAM {base+y*stride} 64')['values']) for y in range(96))
            b=np.frombuffer(packed,np.uint8).reshape(96,64);pixels=np.empty((96,128),np.uint8);pixels[:,::2]=b>>4;pixels[:,1::2]=b&15
            a,_=symbols['nhl_palette'];palette=cmd(f'READ_MEM SRAM {a} 16')['values']
            rgb=np.array([(v&7,(v>>3)&7,v>>6) for v in palette])*255/np.array([7,7,3])
            assert len(np.unique(pixels))>8
            Image.fromarray(rgb[pixels].astype(np.uint8)).resize((512,384),Image.Resampling.NEAREST).save(out/'spi-frame.png')
            text_syms={p.split()[-1]:int(p.split()[0],16) for p in subprocess.check_output(['avr-nm','-n',str(build/'NHL94.elf')],text=True).splitlines() if len(p.split())==3}
            def goto(name):cmd('STEP_INTO');cmd(f'RUN_TO {text_syms[name]//2}');api.wait_run_complete(60)
            cmd('VIDEO_BEAM ENABLE');goto('NhlVideo')
            base=cmd(f'READ_MEM SRAM {symbols["video_high"][0]} 1')['values'][0]<<8
            stage=b''.join(bytes(cmd(f'READ_MEM SPIRAM {base+y*stride} 64')['values']) for y in range(96))
            candidates=set(range(240,370));starts=[]
            for physical in range(192):
                goto('nhl_line_end');beam=cmd('VIDEO_BEAM READ');row=physical//2
                colors=[palette[(byte>>shift)&15] for byte in stage[row*64:row*64+64] for shift in (4,0)]
                expected=[c for x,c in enumerate(colors) for _ in range(6 if x==127 else 11)]
                candidates={x for x in candidates if beam['pixels'][x:x+len(expected)]==expected}
                assert candidates,('raster mismatch',physical)
                starts.append(beam['line_start_abs'])
            assert len(candidates)==1 and all(b-a==1820 for a,b in zip(starts,starts[1:])),candidates
            result=dict(passed=True,menu=menu,started=started,ended=ended,physical_hardware_tested=False,
                raster=dict(physical_lines=192,logical_pixels=12288,cycles_per_scanline=1820,cycles_per_pixel=11,first_pixel_cycle=next(iter(candidates))),
                stack=cmd('STACK_PROBE STATUS'),native_delay_assumption_us=int(os.environ.get('CU_NHL94_NATIVE_US','1000')),scope='Actual AVR local match and compiled C profile; explicit ESP computation delay assumption, online separately tested.')
            (build/'emulator-check.json').write_text(json.dumps(result,indent=2)+'\n')
        finally:
            api.close();process.terminate()
            try:process.wait(timeout=5)
            except subprocess.TimeoutExpired:process.kill();process.wait()

if __name__=='__main__':main()

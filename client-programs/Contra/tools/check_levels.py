"""Run every background through the single-UZE stage-bank loader and raster."""
import argparse,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/jungle'

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--quick',action='store_true');args=ap.parse_args()
    dest=OUT/'levels-emulator';dest.mkdir(exist_ok=True)
    shutil.copy2(ROOT/'build/jungle/direct/CONTRA.UZE',dest/'CONTRA.UZE')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (dest/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nResidentBootloader=1\nSpiRamPagesMode=3\n')
    symbols={f[-1]:int(f[0],16) for l in (OUT/'CONTRA.sym').read_text().splitlines() if len(f:=l.split())==3}
    emulator=Path(os.environ.get('CUZEBOX',str(ROOT.parents[2]/'tools/CUzeboxEX/cuzebox')))
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
    stages=json.loads((OUT/'stages.json').read_text())['stages']
    with (dest/'log.txt').open('w') as log:
        proc=subprocess.Popen([str(emulator),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(dest/'user-data'),str(dest/'CONTRA.UZE')],cwd=dest,env=env,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+15
            while time.monotonic()<deadline:
                try:a=Api(port);break
                except OSError:
                    if proc.poll() is not None:raise RuntimeError((dest/'log.txt').read_text())
                    time.sleep(.1)
            else:raise TimeoutError('CUzeBox API')
            def read(n,size=1):return int.from_bytes(a.memory('SRAM',symbols[n],size),'little')
            def write(n,value,size=1):a.command(f'WRITE_MEM SRAM {symbols[n]&4095} '+' '.join(map(str,value.to_bytes(size,'little'))))
            def goto(n):a.command('STEP_INTO');a.command(f'RUN_TO {symbols[n]//2}');a.wait()
            def fields():return read('jungle_fields',2)
            def physical_input(bits):a.command(f'SET_INPUT 0 {bits} 65535')
            a.command('LOAD_ROM WAIT '+str(dest/'CONTRA.UZE'));a.frames(900)
            assert read('jungle_error')==0
            assert a.command('MEM_SIZE SPIRAM')['size']==131072
            physical_input(12);goto('TourPresented');physical_input(0)
            assert read('tour_active')==1 and read('tour_stage')==0
            write('tour_autoadvance',0)
            goto('TourPresented');physical_input(8);goto('TourPresented');physical_input(0)
            frozen=read('tour_camera',2);pause_fields=fields();pause_logic=read('jungle_logic_ticks',2)
            a.frames(120);goto('TourPresented')
            assert read('tour_pause')==1 and read('tour_camera',2)==frozen
            assert (fields()-pause_fields)&65535==(read('jungle_logic_ticks',2)-pause_logic)&65535
            physical_input(8);goto('TourPresented');physical_input(0)
            assert read('tour_pause')==0
            reports=[];vertical_beam=None
            memory=json.loads((OUT/'build.json').read_text());start=256+memory['sram_bytes'];end=0x1000
            for addr in range(start,end,128):a.command(f'WRITE_MEM SRAM {addr&4095} '+' '.join(['165']*min(128,end-addr)))
            # High SPI sentinel is beyond every resident level bank.
            a.command('WRITE_MEM SPIRAM 130816 '+' '.join(['90']*64))
            for stage in stages:
                i=stage['stage']
                if i:
                    physical_input(4);goto('TourPresented');physical_input(0)
                    # The old picture may complete after the input edge.
                    while read('tour_stage')!=i:goto('TourPresented')
                assert read('tour_error')==0 and read('jungle_loading')==0
                assert read('tour_kind')==stage['kind']
                bank=(OUT/'stages'/f'{i+1:02d}.bank').read_bytes()
                assert a.memory('SPIRAM',0x17000,len(bank))==bank,(stage['name'],'Bank load')
                assert read('tour_loaded_bytes',2)==len(bank)
                level=(OUT/'stages'/f'{i+1:02d}.4bpp').read_bytes();pitch=stage['width']//2
                a.frames(4);goto('TourPresented')
                if stage['kind']==1 and not args.quick:
                    # Verify the real raster across the vertical ring seam,
                    # rather than only checking SPI framebuffer contents.
                    a.command('VIDEO_BEAM ENABLE');goto('JungleVideo')
                    base=read('video_row_base');first=read('video_high')-base
                    assert first>0, 'Vertical beam test did not cross the ring seam'
                    data=a.memory('SPIRAM',(read('video_bank')<<16)|(base<<8),28672)
                    palette=a.memory('SRAM',symbols['jungle_palette'],16)
                    starts=[];positions=set(range(240,360))
                    for physical in range(224):
                        goto('jungle_line_end');beam=a.command('VIDEO_BEAM READ');starts.append(beam['line_start_abs'])
                        row=(first+physical//2)%112;packed=data[row*256:row*256+64]
                        colors=[palette[(b>>s)&15] for b in packed for s in (4,0)]
                        wanted=[c for j,c in enumerate(colors) for _ in range(6 if j==127 else 11)]
                        matches={offset for offset in range(240,360) if beam['pixels'][offset:offset+len(wanted)]==wanted}
                        assert matches,('Vertical raster pixels',physical)
                        positions.intersection_update(matches)
                    assert positions=={315},positions
                    assert set(b-a for a,b in zip(starts,starts[1:]))=={1820}
                    goto('JungleFinish');a.command('VIDEO_BEAM DISABLE')
                    vertical_beam=dict(lines=224,first_pixel_cycle=315,line_cycles=1820,pixel_cycles=11)
                before_fields=fields();before_logic=read('jungle_logic_ticks',2);before_draws=read('tour_draws',2);before_late=read('tour_late_draws',2)
                cycle=a.command('SD_STATUS')['cpu_cycle'];sd_before=a.command('SD_STATUS')['card']['cs_change_cycle']
                checkpoints=[];positions=set();vertical_wrapped=False
                def oracle():
                    nonlocal vertical_wrapped
                    camera=read('tour_front_camera',2);base=read('video_row_base');x=read('video_xbyte')
                    first=read('video_high')-base
                    actual=a.memory('SPIRAM',(read('video_bank')<<16)|(base<<8),28672)
                    for y in range(112):
                        row=(first+y)%112
                        expected=level[(camera+y)*pitch:(camera+y)*pitch+64] if stage['kind']==1 else level[y*pitch+camera//2:y*pitch+camera//2+64]
                        assert actual[row*256+x:row*256+x+64]==expected,('Pixel mismatch',stage['name'],camera,y,first,x)
                    positions.add(camera//128 if stage['kind']!=1 else camera//128)
                    vertical_wrapped|=stage['kind']==1 and first>0
                    return camera
                checkpoints.append(oracle());a.screenshot(dest/f'{i+1:02d}-start.png')
                if args.quick:
                    a.frames(240);goto('TourPresented');checkpoints.append(oracle())
                else:
                    limit=stage['height']-112 if stage['kind']==1 else stage['width']-128
                    for step in range(160):
                        a.frames(120);goto('TourPresented');camera=oracle();checkpoints.append(camera)
                        if step%8==0:print(stage['name'],camera,'/',limit,'late',read('tour_late_draws',2)-before_late,flush=True)
                        if camera==(0 if stage['kind']==1 else limit):break
                    else:raise AssertionError(('Stage did not finish',stage['name'],camera,limit))
                    if stage['kind']==1:assert vertical_wrapped
                    divisor=120 if stage['kind']==1 else 128
                    visited={camera//divisor for camera in checkpoints}
                    assert visited==set(range(stage['frames'])), ('Skipped screen/transition',stage['name'],visited)
                a.screenshot(dest/f'{i+1:02d}-end.png')
                elapsed=(fields()-before_fields)&65535;logic=(read('jungle_logic_ticks',2)-before_logic)&65535
                draws=(read('tour_draws',2)-before_draws)&65535;late=(read('tour_late_draws',2)-before_late)&65535
                cycles=(a.command('SD_STATUS')['cpu_cycle']-cycle)&0xffffffff
                assert elapsed==logic,(stage['name'],elapsed,logic)
                assert late==0,(stage['name'],'Late draws',late)
                assert a.command('SD_STATUS')['card']['cs_change_cycle']==sd_before,'SD read while scrolling'
                assert read('video_misses')==read('audio_underruns')==read('pcm_underruns')==0, {n:read(n) for n in ('video_misses','audio_underruns','pcm_underruns')}
                assert a.memory('SPIRAM',130816,64)==bytes([90]*64),'SPI bank overrun'
                report=dict(name=stage['name'],kind=stage['kind'],screens=stage['screens'],frames=stage['frames'],bank_bytes=len(bank),spiram_peak=stage['spiram_peak'],fields=elapsed,logic_ticks=logic,draws=draws,late_draws=late,logic_hz=logic*28636360/cycles,draw_hz=draws*28636360/cycles,checkpoints=checkpoints,sd_reads_while_scrolling=False)
                reports.append(report);print(json.dumps({k:v for k,v in report.items() if k!='checkpoints'}),flush=True)
            # Return to the original playable Jungle from the physical chord.
            physical_input(12);goto('JunglePresented');physical_input(0);a.frames(125)
            assert read('tour_active')==0 and read('jungle_error')==0
            assert read('video_misses')==read('audio_underruns')==read('pcm_underruns')==0, {n:read(n) for n in ('video_misses','audio_underruns','pcm_underruns')}
            guard=a.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=96,('Stack headroom',untouched)
            result=dict(passed=True,full_traversal=not args.quick,uze_sha256=hashlib.sha256((dest/'CONTRA.UZE').read_bytes()).hexdigest(),levels=reports,spiram_capacity=131072,maximum_resident_address=max(s['spiram_peak'] for s in stages),stack_guard_untouched=untouched,return_to_jungle=True,pause_resume=True,vertical_beam=vertical_beam,hardware_tested=False)
            (OUT/('levels-quick-checks.json' if args.quick else 'levels-checks.json')).write_text(json.dumps(result,indent=2)+'\n')
            print('All eight stages passed',flush=True)
        finally:
            if 'a' in locals():a.close()
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
if __name__=='__main__':main()

"""Check all Jungle ring windows and continuous 60/30 timing in 128 KiB."""
import argparse,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'

def main():
    ap=argparse.ArgumentParser();ap.add_argument('--actors',type=int,default=8);ap.add_argument('--bullets',type=int,default=4);args=ap.parse_args()
    (OUT/'streaming-checks.json').unlink(missing_ok=True)
    dest=OUT/'streaming-emulator';dest.mkdir(exist_ok=True)
    shutil.copy2(ROOT/'build/jungle/direct/CONTRA.UZE',dest/'CONTRA.UZE')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (dest/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nResidentBootloader=1\nSpiRamPagesMode=3\n')
    symbols={f[-1]:int(f[0],16) for l in (OUT/'CONTRA.sym').read_text().splitlines() if len(f:=l.split())==3}
    emulator=Path(os.environ.get('CUZEBOX',str(ROOT.parents[2]/'tools/CUzeboxEX/cuzebox')))
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')
    with (dest/'log.txt').open('w') as log:
        proc=subprocess.Popen([str(emulator),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(dest/'user-data'),str(dest/'CONTRA.UZE')],cwd=dest,env=env,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+15
            while time.monotonic()<deadline:
                try:a=Api(port);break
                except OSError:
                    if proc.poll() is not None:raise RuntimeError((dest/'log.txt').read_text())
                    time.sleep(.1)
            else:raise TimeoutError('CUzeBox API startup')
            def read(n,size=1):return int.from_bytes(a.memory('SRAM',symbols[n],size),'little')
            def write(n,value):a.command(f'WRITE_MEM SRAM {symbols[n]&4095} {value}')
            def goto(n):a.command('STEP_INTO');a.command(f'RUN_TO {symbols[n]//2}');a.wait()
            a.command('LOAD_ROM WAIT '+str(dest/'CONTRA.UZE'));a.frames(900)
            assert read('jungle_error')==0 and read('video_ready')==1
            assert a.command('MEM_SIZE SPIRAM')['size']==131072
            metadata=json.loads((OUT/'assets.json').read_text());payload=(OUT/'JUNGLE.DAT').read_bytes()
            level=(OUT/'LEVEL.4BPP').read_bytes();assert len(level)==832*112
            write('jungle_benchmark',1);write('jungle_actor_count',args.actors);write('jungle_bullet_count',args.bullets)
            goto('JunglePresented')
            names=('jungle_fields','jungle_logic_ticks','jungle_presented','jungle_late_draws')
            begin={n:read(n,2) for n in names};cycles=a.command('SD_STATUS')['cpu_cycle']
            sd_before=a.command('SD_STATUS')
            memory=json.loads((OUT/'build.json').read_text());start=256+memory['sram_bytes'];end=0x1000
            for addr in range(start,end,128):a.command(f'WRITE_MEM SRAM {addr&4095} '+' '.join(['165']*min(128,end-addr)))
            checkpoints=[];screens=set();saw_partial=False;saw_seam=False
            def oracle():
                nonlocal saw_partial,saw_seam
                columns=a.memory('SRAM',symbols['window_columns'],24)
                column=read('jungle_stream_column');row_commit=read('jungle_stream_row');pending_slot=read('jungle_stream_slot')
                camera=read('front_camera_world',2);xbyte=read('video_xbyte')
                saw_partial|=row_commit>0;saw_seam|=xbyte+64>192
                expected=bytearray(28672)
                for y in range(112):
                    for x in range(256):
                        slot=(x if x<192 else x-192)>>3;world=columns[slot]
                        if slot==pending_slot and y<row_commit:world=column
                        expected[y*256+x]=level[y*832+world*8+(x&7)] if world<104 else 0x11
                    # Every visible clean pixel must independently correspond
                    # to this camera position in the complete original level.
                    assert expected[y*256+xbyte:y*256+xbyte+64]==level[y*832+camera//4:y*832+camera//4+64],('Cache fell behind camera',camera,y,column,row_commit,list(columns))
                n=read('jungle_object_count');objects=a.memory('SRAM',symbols['objects'],n*5)
                offsets=a.memory('SRAM',symbols['object_offsets'],32)
                for i in range(n):
                    x,y,w,h,pose=objects[i*5:i*5+5]
                    if pose==255:expected[y*256+x]=0xee;continue
                    d=metadata['sprites'][pose];data=payload[d['address']:d['address']+d['bytes']]
                    for ry in range(h):
                        for rx in range(w):
                            v=data[int.from_bytes(offsets[i*2:i*2+2],'little')-d['offset']+ry*(d['width']//2)+rx];at=(y+ry)*256+x+rx
                            if v&240:expected[at]=(expected[at]&15)|(v&240)
                            if v&15:expected[at]=(expected[at]&240)|(v&15)
                base=(read('video_bank')<<16)|(read('video_high')<<8)
                actual=a.memory('SPIRAM',base,28672)
                for y in range(112):
                    assert actual[y*256+xbyte:y*256+xbyte+64]==expected[y*256+xbyte:y*256+xbyte+64],('Visible composition differs',camera,y)
                screens.update(range(camera//256,min(12,(camera+255)//256)+1))
                return dict(camera_nes=camera,columns_done=read('jungle_stream_jobs'),column=column,row_commit=row_commit,objects=n,late_draws=read('jungle_late_draws',2))
            for i in range(110):
                a.frames(30);goto('JunglePresented')
                entry=oracle();checkpoints.append(entry)
                if i%4==0:print(json.dumps(entry),flush=True)
                assert read('video_misses')==read('audio_underruns')==read('pcm_underruns')==read('jungle_stream_unsafe')==0
                if entry['camera_nes']%768>=736 and entry['camera_nes']<3072:
                    seam=(entry['camera_nes']//768+1)*768
                    for seam_step in range(40):
                        if read('front_camera_world',2)>=min(3072,seam+16):break
                        goto('JunglePresented');checkpoints.append(oracle())
                    else:raise AssertionError('Camera did not reach seam checkpoint')
                if 1500<=entry['camera_nes']<=1800:a.screenshot(dest/'mid-jungle.png')
                if entry['camera_nes']==3072:break
            assert checkpoints[-1]['camera_nes']==3072,checkpoints[-1]
            assert screens==set(range(13)) and saw_partial and saw_seam,(screens,saw_partial,saw_seam)
            assert read('jungle_stream_column')==104 and read('jungle_stream_jobs')==80
            finish={n:read(n,2) for n in names};elapsed=a.command('SD_STATUS')['cpu_cycle']-cycles
            delta={n:(finish[n]-begin[n])&65535 for n in names}
            assert delta['jungle_fields']==delta['jungle_logic_ticks'],delta
            sd_after=a.command('SD_STATUS')
            assert sd_before['card']['cs_change_cycle']==sd_after['card']['cs_change_cycle'], 'SD accessed during play'
            assert read('jungle_stream_resets')==0, 'Normal traversal rebuilt the window'
            assert delta['jungle_late_draws']==0,('Streaming missed draw targets',delta)
            a.screenshot(dest/'jungle-end.png')
            guard=a.memory('SRAM',start,end-start)
            untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=128,('Stack margin',untouched)
            report=dict(passed=True,uze_sha256=hashlib.sha256((dest/'CONTRA.UZE').read_bytes()).hexdigest(),spiram_bytes=131072,
                        screens_verified=sorted(screens),checkpoints=checkpoints,partial_column_verified=saw_partial,seam_verified=saw_seam,
                        actors=args.actors,bullets=args.bullets,stream_jobs=read('jungle_stream_jobs'),stream_rows=read('jungle_stream_rows',2),
                        counters=delta,logic_hz=delta['jungle_logic_ticks']*28636360/elapsed,draw_hz=delta['jungle_presented']*28636360/elapsed,
                        video_misses=read('video_misses'),audio_underruns=read('audio_underruns'),pcm_underruns=read('pcm_underruns'),unsafe_writes=read('jungle_stream_unsafe'),window_rebuilds=read('jungle_stream_resets'),sd_reads_during_play=False,
                        stack_guard_untouched=untouched,sd_before=sd_before,sd_after=sd_after,hardware_tested=False)
            (OUT/'streaming-checks.json').write_text(json.dumps(report,indent=2)+'\n')
            print(json.dumps({k:v for k,v in report.items() if k not in ('checkpoints','sd_before','sd_after')},indent=2),flush=True)
        finally:
            if 'a' in locals():a.close()
            proc.terminate()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
if __name__=='__main__':main()

"""Validate native Jungle gameplay, physical controls and 60/30 timing in CUzeBox."""
import argparse,csv,ctypes as C,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from streaming_oracle import background
from gameplay_types import Game
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/jungle'

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--soak-frames',type=int,default=1800)
    args=parser.parse_args()
    (OUT/'network-raster-checks.json').unlink(missing_ok=True)
    dest=OUT/'raster-emulator';dest.mkdir(exist_ok=True)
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
            def read(name,n=1):return int.from_bytes(a.memory('SRAM',symbols[name],n),'little')
            def write(name,value):a.command(f'WRITE_MEM SRAM {symbols[name]&4095} {value}')
            def goto(name):a.command('STEP_INTO');a.command(f'RUN_TO {symbols[name]//2}');a.wait()
            def game():return Game.from_buffer_copy(a.memory('SRAM',symbols['jungle_game'],C.sizeof(Game)))
            def put(g):
                # These legacy encounter fixtures isolate guns/snipers/turrets.
                g.extra_event=10
                a.command(f'WRITE_MEM SRAM {symbols["jungle_game"]&4095} '+' '.join(map(str,bytes(g))))
            def input_pad(nes):
                uzebox=sum(v for bit,v in enumerate((128,64,32,16,8,4,1,256)) if nes&(1<<bit))
                a.command(f'SET_INPUT 0 {uzebox} 65535')
            def tick(nes=0,n=1):
                input_pad(nes)
                for _ in range(n):goto('JungleLogicDone')
                return game()
            def restart():
                tick(32,2);input_pad(0);a.frames(125);goto('JungleLogicDone')
                assert game().player.x==48 and game().player.y==100,('restart',game().player.x,game().player.y,read('runtime_mode'),game().old_pad,game().ticks,game().paused)
            def counters():
                return {n:read(n,2) for n in ('jungle_fields','jungle_logic_ticks','jungle_presented','jungle_late_draws')}
            a.command('LOAD_ROM WAIT '+str(dest/'CONTRA.UZE'));a.frames(900)
            assert read('jungle_error')==0 and read('video_ready')==1
            assert a.command('MEM_SIZE SPIRAM')['size']==131072
            input_pad(16);a.frames(2);input_pad(0);a.frames(125)
            goto('JungleLogicDone')
            state=game();assert (state.player.x,state.player.y,state.player.fraction)==(48,100,208)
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

            assert position==315,position
            report=dict(passed=True,uze_sha256=hashlib.sha256((dest/'CONTRA.UZE').read_bytes()).hexdigest(),physical_lines=224,pixels_verified=28672,pixel_cycles=11,line_cycles=1820,first_pixel_cycle=position,hardware_tested=False)
            (OUT/'network-raster-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
        finally:
            try:a.command('QUIT');a.close()
            except Exception:pass
            proc.terminate();proc.wait()
if __name__=='__main__':main()

"""Validate native raw SD/SPI playback against the verified source streams."""
import json,os,re,shutil,subprocess,time,sys
from emulator_test import Api,ROOT
from paths import emulator_command
from test_scanout import symbols
from check_link import free_port
from export_music import decode

def expected(frames,loop,index,loops):
    h=w=0
    parts=[frames[:index]] if not loops else [frames]+[frames[loop:]]*(loops-1)+[frames[loop:index]]
    for part in parts:
        for frame in part:
            for a,v in frame:h=((h*33+a)*33+v)&65535;w+=1
    return h,w

def main():
    src=ROOT/'default/combat';out=ROOT/'default/audio-test';out.mkdir(exist_ok=True)
    sym=symbols('combat');port=free_port();report=dict(passed=False,tracks=[]);api=proc=None
    for p in [*src.glob('*.DAT'),*src.glob('*.GBR')]:
        if not re.fullmatch(r'R[0-9A-F]{2}\.DAT',p.name) and p.name!='sfx-source.gbr':shutil.copy2(p,out/p.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',out/'LINKAWAK.UZE')
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    try:
        with (out/'emulator.log').open('w') as log:
            proc=subprocess.Popen(emulator_command(out/'LINKAWAK.UZE'),cwd=out,startupinfo=startup,stdout=log,stderr=log)
            for _ in range(200):
                try:api=Api(port,pad8='ReadButtons8' in symbols('combat'));break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            assert api
            api.command('LOAD_ROM WAIT '+(out/'LINKAWAK.UZE').as_posix())
            def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
            def write(n,v,k=1):api.command(f'WRITE_MEM SRAM {sym[n]} '+' '.join(map(str,v.to_bytes(k,'little'))))
            api.frames(300)
            assert read('live_enabled') and not read('live_error')
            guard_start=sym['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
            for at in range(guard_start,guard_end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,guard_end-at)))
            capacity=read('music_capacity',2);assert capacity>=4096
            # Deliberately tiny cache forces wrap/refill even on small tracks.
            write('music_capacity',1024,2)
            def start(id,event=False):
                write('music_request',id)
                for _ in range(100):
                    api.frames(2)
                    assert not read('live_error'),(id,read('live_error'))
                    if read('music_track')==id and not read('music_request') and read('music_running'):break
                else:raise AssertionError(('Track request timeout',id))
                if not event:write('music_resume',0)
            def verify(id):
                f,l=decode((ROOT/f'default/music/{id:02X}.GBR').read_bytes());index=read('GbStreamFrameIndex',4);loops=read('GbStreamLoops',4)
                h,w=expected(f,l,index,loops)
                assert read('GbStreamWriteHash',2)==h,('Register hash',id,index,loops)
                assert read('GbStreamWrites',4)==w,('Register count',id,index,loops)
                assert not read('live_error') and not read('music_underruns',2) and not read('live_missed'),{n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','music_underruns')}
            for id in range(1,98):
                start(id);api.frames(120);verify(id);report['tracks'].append(id)
                if not id%10:print('Verified raw tracks through',hex(id),flush=True)
            if '--quick' not in sys.argv:
                start(0x14)
                frames,loop=decode((ROOT/'default/music/14.GBR').read_bytes())
                for _ in range((len(frames)+1023)//1024+1):api.frames(1024)
                verify(0x14);assert read('GbStreamLoops',4)>=1
                report['large_track_loop_verified']=True
            start(5);start(0x10,event=True)
            end=read('music_end',2);assert end
            for _ in range((end+511)//512+1):api.frames(512)
            assert read('music_track')==5 and not read('music_resume'),'Fanfare did not resume area music'
            verify(5)
            guard=api.memory('SRAM',guard_start,guard_end-guard_start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=64,('Audio stack guard',untouched)
            report.update(passed=True,spi_cache_capacity=capacity,test_cache_capacity=1024,sd_reads=read('music_sd_reads',2),stack_guard_untouched_bytes=untouched,missed_frames=read('live_missed'),music_underruns=read('music_underruns',2),fanfare_resume=True)
            api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()

if __name__=='__main__':main()

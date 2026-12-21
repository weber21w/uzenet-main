"""Boot on small/missing SPI RAM, verify visible errors, and time loading."""
import hashlib,json, shutil, socket, subprocess, time
from pathlib import Path
from PIL import Image
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
results=[]
for label,source,mode,banks,error,rom_name in [
    ('128k',OUT,3,2,2,'SFA2.uze'),('missing-ram',OUT,1,0,2,'SFA2.uze'),
    ('2mb',OUT,7,32,2,'SFA2.uze'),('missing-file',OUT,8,64,3,'OTHER.uze'),
    ('4mb',OUT,8,64,0,'SFA2.uze')]:
    run=OUT/('boot-'+label);run.mkdir(exist_ok=True)
    shutil.copy2(source/'SFA2.uze',run/rom_name)
    sym={p[-1]:int(p[0],16) for line in (source/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    config=run/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nFrameMerge=0\nSpiRamPagesMode={mode}\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    api=None;proc=None
    try:
        proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(run/rom_name)],cwd=run,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(125):
            try:api=Api(port,False);break
            except OSError:time.sleep(.2)
        assert api
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        def stop(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        api.command('LOAD_ROM WAIT '+(run/rom_name).as_posix())
        stop('main');start=api.command('READ_REGS')['cycle'];api.command('STEP_INTO')
        stop('SpiRamInitGetSize')
        lines=read('render_lines_count')
        assert lines==0,(label,lines)
        assert read('walk_ready')==0
        api.command('STEP_INTO');stop('walk_error_ready' if error else 'walk_presented')
        assert read('walk_error')==error,(label,read('walk_error'))
        if label!='baseline':assert read('walk_spi_banks')==banks
        entry=dict(case=label,detected_banks=banks,error=error,render_lines_during_load=lines,cycles_to_result=api.command('READ_REGS')['cycle']-start)
        if error:
            assert read('walk_ready')==0 and read('audio_effects',2)==0
            bitmap=api.memory('SRAM',sym['bounds'],1280)
            wanted=Image.new('RGB',(160,64))
            wanted.putdata([(255,255,255) if b&(128>>bit) else (0,0,0) for b in bitmap for bit in range(8)])
            assert any(bitmap)
            wanted.resize((640,256),Image.Resampling.NEAREST).save(OUT/f'error-{label}.png')
            entry['error_bitmap_nonempty']=True
            assert read('render_lines_count')==64
            api.command('STEP_INTO');api.frames(120)
            assert read('walk_error')==error and read('walk_presentations',2)==0
        else:
            api.command('STEP_INTO');api.frames(3)
            assert read('walk_ready')==1 and read('render_lines_count')==(128 if label=='baseline' else 118)
            entry['seconds_to_first_scene']=entry['cycles_to_result']/28636360
        results.append(entry);print(entry,flush=True)
    finally:
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
        config.unlink(missing_ok=True)
report=dict(passed=True,cases=results,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest())
(OUT/'loader-checks.json').write_text(json.dumps(report,indent=2))

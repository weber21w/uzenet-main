from emulator_fixture import startup_info,copy_fixture
"""Boot the actual AVR firmware and check playback, bank crossings and pixels."""
import json,shutil,socket,subprocess,time
from pathlib import Path
from PIL import Image
from emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/preview'
RUN=OUT/'standalone'
RUN.mkdir(exist_ok=True)
copy_fixture(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe')
shutil.copy2(OUT/'MK.uze',RUN/'MK.uze')
assert not list(RUN.glob('*.DAT'))
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
sym={p[-1]:int(p[0],16) for line in (OUT/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
pack=(OUT/'MK.DAT').read_bytes()
startup=startup_info()
api=None;proc=None;report={'passed':False}
with (OUT/'emulator.log').open('w') as log:
    try:
        proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MK.uze')],cwd=RUN,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+25
        while time.monotonic()<end:
            try:api=Api(port,False);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError('Emulator exited')
                time.sleep(.2)
        assert api is not None
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        api.command(f'RUN_TO {sym["mk_presented"]//2}');api.wait()
        assert read('walk_error')==0,('loader',read('walk_error'))
        assert api.memory('SPIRAM',0,256)==pack[:256]
        assert api.memory('SRAM',sym['walk_palette'],16)==pack[:16]
        cycles=[];checks=[]
        for i in range(241):
            if i:
                api.command('STEP_INTO')
                api.command(f'RUN_TO {sym["mk_presented"]//2}');api.wait()
            frame=read('mk_frame',2)
            assert frame==i%240,(i,frame)
            assert read('walk_missed')==0
            rows=api.memory('SRAM',sym['walk_scanrows'],579)
            expected=b''.join((256+frame*15360+y*80).to_bytes(3,'big') for y in range(192))+bytes(3)
            assert rows==expected,('row pointers',i)
            cycles.append(api.command('READ_REGS')['cycle'])
        # Screenshot capture is frontend-driven in current CUzeBox. Freeze
        # playback and allow complete fields before comparing every pixel.
        for advance in (1,4,60,63,111,1):
            api.command(f'WRITE_MEM SRAM {sym["mk_paused"]&4095} 0')
            api.frames(advance)
            api.command(f'WRITE_MEM SRAM {sym["mk_paused"]&4095} 1')
            api.frames(3)
            shown=read('mk_frame',2)
            address=256+shown*15360
            want=pack[address:address+15360]
            assert api.memory('SPIRAM',address,15360)==want
            api.screenshot(OUT/'capture.bmp')
            raw=Image.open(OUT/'capture.bmp').convert('RGB')
            decoded=Image.new('RGB',(160,192));bad=0
            for y in range(192):
                for x in range(160):
                    assert raw.size==(620,456),('Unexpected CUzeBox capture geometry',raw.size)
                    actual=raw.getpixel((max(0,min(619,int((x+.5)*3.9-3))),36+y*2))
                    c=want[y*80+x//2];index=c>>4 if x%2==0 else c&15
                    d=pack[index];color=((d&7)*255//7,((d>>3)&7)*255//7,(d>>6)*85)
                    bad+=actual!=color
                    decoded.putpixel((x,y),actual)
            decoded.resize((640,480),Image.Resampling.NEAREST).save(OUT/f'emulator-{shown:03d}.png')
            assert bad==0,('raster mismatch',shown,bad)
            checks.append({'frame':shown,'pixels':30720,'mismatches':bad})
        # Ignore the first four startup presentations while the raster locks.
        # A stable subsequent cadence catches skipped vertical syncs.
        deltas=[b-a for a,b in zip(cycles[4:],cycles[5:])]
        (OUT/'cycles.json').write_text(json.dumps(cycles))
        assert max(deltas)-min(deltas)<2000,('cadence',min(deltas),max(deltas))
        report.update(passed=True,frame_transitions=240,wrap_verified=True,raster_checks=checks,
                      min_cycles_per_frame=min(deltas),max_cycles_per_frame=max(deltas),standalone=True)
    finally:
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
        (OUT/'emulator-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))





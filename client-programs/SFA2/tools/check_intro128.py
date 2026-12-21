"""Run the entire 128 KB intro trial, checking queue wraps and deadlines."""
import json, os, socket, subprocess, time
from pathlib import Path
from emulator_api import Api

R = Path(__file__).resolve().parents[1]
O = R / 'build/intro128'
D = O / 'test'
D.mkdir(exist_ok=True)
# Use a hard link so this test does not retain another movie copy.
rom = D / 'INTRO128.uze'
rom.unlink(missing_ok=True)
os.link(R / 'default/INTRO128.uze', rom)
data = (O / 'FMV.DAT').read_bytes()
sym = {a[-1]: int(a[0],16) for line in (O/'FMV.sym').read_text().splitlines()
       if len(a:=line.split()) in (3,4)}
with socket.socket() as s:
    s.bind(('127.0.0.1',0)); port = s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\n')
exe = os.environ.get('CUZEBOX', '/mnt/c/cuzebox-ex-main/cuzebox')
report = {'passed': False, 'spi_ram_bytes': 131072, 'samples': []}
api = None
with (O/'emulator.log').open('w') as log:
    proc = subprocess.Popen([exe,str(rom)],cwd=D,stdout=log,stderr=log,
                            env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
    try:
        for _ in range(150):
            try: api=Api(port,False); break
            except OSError: time.sleep(.1)
        assert api, 'Emulator API did not start'
        def read(name,n=1): return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        api.command('LOAD_ROM WAIT '+rom.as_posix())
        api.command(f'RUN_TO {sym["fmv_started"]//2}'); api.wait()
        assert read('walk_ready') and read('fmv_loaded',2)==8
        report['startup_seconds']=api.command('READ_REGS')['cycle']/28636360
        guard=sym['__bss_end'] & 4095
        api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*128))
        # This hole must remain untouched, even when the audio producer wraps.
        api.command('WRITE_MEM SPIRAM 103000 '+' '.join(['165']*128))
        for step in range(60):
            api.command('STEP_INTO'); api.frames(60)
            row={n:read(n,k) for n,k in [('fmv_loaded',2),('fmv_shown',2),('fmv_ticks',2),
                 ('fmv_starved',2),('fmv_dropped',2),('fmv_audio_starved',1),
                 ('audio_music_underruns',1),('walk_missed',1),('walk_error',1),('fmv_done',1)]}
            report['samples'].append(row)
            assert not row['walk_error'],row
            frame=row['fmv_shown']; base=512+(frame%10)*10240
            raw=api.memory('SPIRAM',base,10240)
            assert raw==data[512+frame*12800:512+frame*12800+10240],('packet',frame)
            assert api.memory('SPIRAM',103000,128)==bytes([165])*128
            if row['fmv_done']: break
        assert row['fmv_done']==1 and row['fmv_loaded']==855 and row['fmv_shown']==854,row
        assert not any(row[n] for n in ('fmv_starved','fmv_dropped','fmv_audio_starved','audio_music_underruns','walk_missed','walk_error')),row
        assert read('fmv_presentations',2)==855
        assert api.memory('SRAM',guard,128)==bytes([165])*128
        report.update(passed=True,render_lines=read('render_lines_count'),presentations=read('fmv_presentations',2),
                      audio_bytes=read('fmv_audio_loaded',4),stack_guard_bytes=128)
    finally:
        if api: api.close()
        proc.terminate(); proc.wait(timeout=10)
        (O/'checks.json').write_text(json.dumps(report,indent=2)+'\n')
print({k:v for k,v in report.items() if k!='samples'})

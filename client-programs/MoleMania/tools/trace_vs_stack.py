"""Locate the first stack write below the SPI renderer's required headroom."""
from pathlib import Path
import argparse, hashlib, json, os, re, shutil, socket, subprocess, time
from spi_emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('emulator',type=Path)
    p.add_argument('--out',type=Path,default=ROOT/'build/vs-stack-trace')
    a=p.parse_args(); out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
    exe=a.emulator.resolve();rom=out/'MOLEMANI.UZE'
    shutil.copy2(ROOT/'default/spi/MOLEMANI.UZE',rom)
    symbols={}
    for line in (ROOT/'default/spi/MoleMania.sym').read_text().splitlines():
        v=line.split()
        if len(v)==3:symbols[re.sub(r'\.lto_priv\.\d+$','',v[2])]=int(v[0],16)&65535
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    (out/'config.cfg').write_text('ApiServer=0\nSpiRamPagesMode=3\nFrameRateLimiter=0\n')
    report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'emulator':str(exe)}
    api=None
    with (out/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(exe),'--headless','--paused','--api-port',str(port)],cwd=out,
            stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='invalid',SDL_AUDIODRIVER='invalid'),
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        try:
            deadline=time.monotonic()+20
            while time.monotonic()<deadline:
                try:api=Api(port);break
                except OSError:time.sleep(.1)
            assert api is not None
            def wait():
                deadline=time.monotonic()+90
                while time.monotonic()<deadline:
                    state=api.command('RUN_STATUS')
                    if state['paused']:return state
                    time.sleep(.01)
                raise TimeoutError('run control')
            api.command('LOAD_ROM WAIT '+rom.as_posix())
            api.command(f"RUN_TO {symbols['GuardInit']//2}");wait()
            api.command('STEP_OUT');wait()
            # GuardInit itself fills these bytes: watch only subsequent writes.
            guard=(symbols['__bss_end']+95)&4095
            api.command(f'WATCH SET 0 SRAM W {guard}')
            api.command('RUN_FRAMES 2000');wait()
            report['boot_stack_free']=list(api.memory('SRAM',symbols['live_stack_free']&4095,1))
            if not api.command('WATCH HIT')['hit']:
                # Same shared VS/bonus entry used by the rendering regression.
                api.command(f"WRITE_MEM SRAM {symbols['screen']&4095} 8 0")
                api.command('SET_INPUT 0 256 5')
                api.command('RUN_FRAMES 600');wait()
            if not api.command('WATCH HIT')['hit']:
                from vs_layout import layout
                fields=layout(out)
                for direction in range(4):
                    for state in (0,1,2,5):
                        api.command(f"RUN_TO {symbols['mole_prepare_begin']//2}");wait()
                        values={'phase':3,'stage':0,'under':0,'held':255,'seconds':90,'hurt':255,
                            'muddy.x':64,'muddy.y':48,'muddy.dir':direction,
                            'jinbe.x':80,'jinbe.y':48,'jinbe.dir':direction,'jinbe.stun':0,
                            'jinbe.cooldown':40,'hoe_state':state,'hoe_tick':12,'hoe_x':96,'hoe_y':64,'maggie_tick':0}
                        for name,value in values.items():
                            offset,size=fields[name]
                            api.command(f"WRITE_MEM SRAM {(symbols['vs']+offset)&4095} "+' '.join(map(str,value.to_bytes(size,'little'))))
                        for name in ('scene_id','live_enabled'):
                            api.command(f"WRITE_MEM SRAM {symbols[name]&4095} 0")
                        api.command('RUN_FRAMES 32');wait()
                        if api.command('WATCH HIT')['hit']:
                            report['case']={'direction':direction,'hoe_state':state};break
                    if api.command('WATCH HIT')['hit']:break
            report.update(hit=api.command('WATCH HIT'),regs=api.command('READ_REGS'),
                callstack=api.command('CALLSTACK 24'),disasm=api.command('DISASM PC 12'),
                guard_address=guard,stack_free=list(api.memory('SRAM',symbols['live_stack_free']&4095,1)))
            print(json.dumps(report,indent=2))
        finally:
            (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
            if api:api.close()
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=10)
if __name__=='__main__':main()

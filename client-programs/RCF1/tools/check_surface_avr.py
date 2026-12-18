"""Compare production assembly/C surface lookups against uncompressed artwork."""
from pathlib import Path
import json,os,socket,subprocess,time
from emulator_api import Api
R=Path(__file__).resolve().parents[1];D=R/'build/surface-probe';D.mkdir(parents=True,exist_ok=True)
def run(*args):return subprocess.check_output(list(map(str,args)),cwd=R,text=True,stderr=subprocess.STDOUT)
body=(R/'car_physics.c').read_text().split('uint8_t RcpTrackSurface(uint16_t x,uint16_t y){',1)[1].split('\n}\n',1)[0]
(D/'reference.c').write_text('#include <avr/pgmspace.h>\n#include "car_physics.h"\n#include "rcproam_spimap.h"\n'
    '#include "assets/track_surface.h"\nextern const RcpCar *rcp_surface_car;\n#define g_car rcp_surface_car\n'
    '__attribute__((noinline)) uint8_t RcpReferenceSurface(uint16_t x,uint16_t y){'+body+'\n}\n')
flags=['-mmcu=atmega644','-std=gnu99','-Os','-g','-mcall-prologues','-mrelax','-mstrict-X','-fno-tree-forwprop',
    '-fsigned-char','-ffunction-sections','-fdata-sections','-I'+str(R)]
try:
    for src,name in [(D/'reference.c','reference'),(R/'tools/surface_avr_test.c','test'),(R/'assets/track_surface.c','surfaces')]:
        run('avr-gcc',*flags,'-c',src,'-o',D/(name+'.o'))
    for src,name in [(R/'rcp_physics.s','physics'),(R/'tools/vm_builders_abi_test.s','abi')]:
        run('avr-gcc',*flags,'-DRCP_PHYSICS_ASM=1','-x','assembler-with-cpp','-Wa,-mno-link-relax','-c',src,'-o',D/(name+'.o'))
    run('avr-gcc','-mmcu=atmega644','-mrelax','-Wl,--gc-sections',*[D/(n+'.o') for n in ['test','reference','surfaces','physics','abi']],'-o',D/'test.elf')
    run('avr-objcopy','-O','ihex','-R','.eeprom',D/'test.elf',D/'test.hex')
    run(R.parents[2]/'uzebox-master/bin/packrom',D/'test.hex',D/'test.uze',R/'gameinfo.properties')
except subprocess.CalledProcessError as exc:print(exc.output);raise
symbols={v[-1]:int(v[0],16) for line in run('avr-nm','-S',D/'test.elf').splitlines() if len(v:=line.split())==4}
sizes={v[-1]:int(v[1],16) for line in run('avr-nm','-S',D/'test.elf').splitlines() if len(v:=line.split())==4}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\n')
with (D/'emulator.log').open('w') as log:
    process=subprocess.Popen([str(R/'build/emulator-sd/cuzebox'),str(D/'test.uze')],cwd=D,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
    api=None
    try:
        for _ in range(150):
            try:api=Api(port,False);break
            except OSError:assert process.poll() is None;time.sleep(.1)
        assert api is not None
        api.command('LOAD_ROM WAIT '+str(D/'test.uze'));api.command('STACK_PROBE CLEAR')
        api.command('RUN_TO '+str(symbols['test_done']//2))
        deadline=time.monotonic()+180;progress=time.monotonic()+20
        def value(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
        while not api.command('GET_STATE')['paused']:
            assert time.monotonic()<deadline,'Surface probe timed out'
            if time.monotonic()>=progress:print('Surface probe case',value('test_case',4),flush=True);progress+=20
            time.sleep(.02)
        report=dict(passed=bool(value('test_passed')),failure=value('test_failure'),cases=value('test_case',4),
                    function_bytes={n:sizes[n] for n in ['RcpReferenceSurface','RcpTrackSurface']},stack=api.command('STACK_PROBE'))
        for kind in ['cache','miss','wall']:
            row=report[kind]=dict(cases=value(kind+'_cases',4))
            for impl in ['c','asm']:
                row[impl+'_cycles']=value(kind+'_'+impl+'_cycles',4);row[impl+'_max']=value(kind+'_'+impl+'_max',2)
                row[impl+'_cycles_per_call']=row[impl+'_cycles']/row['cases']
            row['cycle_reduction_percent']=100*(1-row['asm_cycles']/row['c_cycles'])
        (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)
        assert report['passed'] and not report['failure']
    finally:
        if api:api.close()
        process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait()

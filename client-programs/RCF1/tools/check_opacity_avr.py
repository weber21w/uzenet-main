"""Validate opacity masks, atomic sparse claims, shared-cell blits and assembly helpers."""
from pathlib import Path
import json,os,socket,subprocess,time
from emulator_api import Api
R=Path(__file__).resolve().parents[1];D=R/'build/opacity-probe';D.mkdir(parents=True,exist_ok=True)
def run(*args):return subprocess.check_output(list(map(str,args)),cwd=R,text=True,stderr=subprocess.STDOUT)
app=(R/'RcProAm.c').read_text()
effects=app.split('static const uint8_t particle_px',1)[1].split(';',1)[0]
(D/'sprite_probe_effects.inc').write_text('static const uint8_t sprite_probe_effects'+effects.replace('RCP_PARTICLE_FRAMES','8')+';\n')
flags=['-mmcu=atmega644','-std=gnu99','-Os','-g','-mcall-prologues','-mrelax','-mstrict-X','-fno-tree-forwprop',
    '-fsigned-char','-ffunction-sections','-fdata-sections','-DRCPROAM_VM_RAM_TILES=32','-DRCP_SPRITE_OPACITY=1','-I'+str(R),'-I'+str(D)]
try:
    for src,name in [(R/'tools/opacity_avr_test.c','test'),(R/'assets/car_sprites.c','art'),(R/'assets/car_frames_compact.c','compact')]:
        run('avr-gcc',*flags,'-c',src,'-o',D/(name+'.o'))
    for src,name in [(R/'rcproam_sprite.s','sprites'),(R/'rcproam_car_blit.s','blit'),(R/'tools/vm_builders_abi_test.s','abi')]:
        run('avr-gcc',*flags,'-DRCP_PHYSICS_ASM=1','-x','assembler-with-cpp','-Wa,-mno-link-relax','-c',src,'-o',D/(name+'.o'))
    run('avr-gcc','-mmcu=atmega644','-mrelax','-Wl,--gc-sections','-Wl,--section-start=.rcp_aligned=0x800100','-Wl,--section-start=.rcp_palette=0x800900','-Wl,--section-start=.data=0x800910',*[D/(n+'.o') for n in ['test','art','compact','sprites','blit','abi']],'-o',D/'test.elf')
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
            assert time.monotonic()<deadline,'Opacity probe timed out'
            if time.monotonic()>=progress:print('Opacity probe case',value('test_case',4),flush=True);progress+=20
            time.sleep(.02)
        report=dict(passed=bool(value('test_passed')),failure=value('test_failure'),cases=value('test_case',4),
                    function_bytes={n:sizes[n] for n in ['RcpBuildSpriteOpacity','RcpClaimSpriteCells','RcpSpriteTileIndices','RcpProjectCar','RcpSeriesApply']},stack=api.command('STACK_PROBE'))
        for name in ['coverage_cases','claim_cases','project_cases','purchase_cases']:report[name]=value(name,2)
        for name in ['coverage_cycles','claim_cycles']:report[name]=value(name,4)
        (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)
        assert report['passed'] and not report['failure']
    finally:
        if api:api.close()
        process.terminate()
        try:process.wait(timeout=5)
        except subprocess.TimeoutExpired:process.kill();process.wait()

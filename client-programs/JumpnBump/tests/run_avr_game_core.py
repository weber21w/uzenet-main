"""Build/run production AVR core against its C reference in both player layouts.

Requires AVR GCC on PATH and CUZEBOX_SOURCE pointing to a local CUzeBox source
checkout with the normal CPU/SPI sources. No network or SDL runtime needed.
"""
from pathlib import Path
import json, os, shutil, subprocess, tempfile

root=Path(__file__).resolve().parents[1]
out=root/'tests/build/game-core'
out.mkdir(parents=True,exist_ok=True)
src=Path(os.environ['CUZEBOX_SOURCE'])
stub=out/'stub'
(stub/'SDL2').mkdir(parents=True,exist_ok=True)
(stub/'SDL2/SDL.h').write_text('/* CPU-only test; SDL is unused. */\n')
shutil.copyfile(root/'tests/stubs/uzebox.h',stub/'uzebox.h')
def run(args,**kw):
    try:
        return subprocess.check_output([str(a) for a in args],text=True,**kw)
    except subprocess.CalledProcessError as error:
        print(error.output,flush=True)
        raise
sources=['cu_avr.c','cu_avrc.c','cu_avrfg.c','cu_hfile.c',
         'cu_spi.c','cu_spir.c','cu_spisd.c','cu_vfat.c','filesys.c']
runner=out/'runner'
run(['cc','-O2','-w','-I'+str(stub),'-I'+str(src),root/'tests/avr_core_runner.c',
     *[src/n for n in sources],'-o',runner])
reports=[]
for audio in (0,1):
    stem=out/f'core-{audio}'
    flags=['-mmcu=atmega644','-Os','-fsigned-char','-mcall-prologues',
           '-ffunction-sections','-fdata-sections','-DJNB_REAL_BUTTONS=1',f'-DJNB_AUDIO={audio}',
           '-I'+str(stub),'-I'+str(root)]
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_core.S','-o',stem.with_suffix('.o')])
    motion=out/f'motion-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_motion.S','-o',motion])
    physics=out/f'physics-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_physics.S','-o',physics])
    collision=out/f'collision-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_collision.S','-o',collision])
    step=out/f'step-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_step.S','-o',step])
    bot=out/f'bot-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_bot.S','-o',bot])
    inputs=out/f'input-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_input.S','-o',inputs])
    dispatch=out/f'dispatch-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_dispatch.S','-o',dispatch])
    spawn=out/f'spawn-{audio}.o'
    run(['avr-gcc',*flags,'-c',root/'gameplay/jnb_spawn.S','-o',spawn])
    run(['avr-gcc',*flags,'-Wl,--gc-sections',root/'tests/avr_game_core_test.c',
         root/'tests/avr_core_abi.S',stem.with_suffix('.o'),motion,physics,collision,step,bot,inputs,dispatch,spawn,'-o',stem.with_suffix('.elf')])
    run(['avr-objcopy','-O','binary',stem.with_suffix('.elf'),stem.with_suffix('.bin')])
    symbols={a[2]:int(a[0],16) for l in run(['avr-nm',stem.with_suffix('.elf')]).splitlines()
             if len(a:=l.split())==3}
    # CPU-only carts do not use SD. Avoid importing the repository recursively
    # as the emulator's virtual SD card on reset (especially slow over /mnt/c).
    with tempfile.TemporaryDirectory(prefix='jnb-core-sd-') as sd_root:
        result=json.loads(run([runner,stem.with_suffix('.bin'),
                              *[hex(symbols[n]) for n in ('core_result','core_cases','core_clocks')]],cwd=sd_root))
    assert result['result']==165 and result['cases']>1300000,result
    result['audio_layout']=audio
    print(json.dumps(result),flush=True)
    for i,name in enumerate(('cell','pixel','animation','image','random','horizontal','integrate_x','jump','wall_collision','contacts')):
        asm,c=result['clocks'][2*i:2*i+2]
        assert asm<=c,(name,asm,c)
    for i,name in enumerate(('jump','wall_collision','contacts')):
        assert result['clocks'][14+2*i]<=result['clocks'][20+i],(name,'production terrain baseline',result['clocks'])
    assert result['clocks'][23]<=min(result['clocks'][24:26]),('vertical',result['clocks'])
    assert result['clocks'][26]<=result['clocks'][27],('pair',result['clocks'])
    assert result['clocks'][28]<=result['clocks'][29],('stomp',result['clocks'])
    assert result['clocks'][30]<=result['clocks'][31],('step',result['clocks'])
    assert result['clocks'][32]<=result['clocks'][33],('resolve',result['clocks'])
    for i,name in enumerate(('bot_random','bot_target','bot_hold','bot_input')):
        assert result['clocks'][34+i*2]<=result['clocks'][35+i*2],(name,result['clocks'])
    assert result['clocks'][42]<=result['clocks'][43],('bot_policy',result['clocks'])
    assert result['clocks'][44]<=result['clocks'][45],('local_input',result['clocks'])
    assert result['clocks'][46]<=result['clocks'][47],('network_input',result['clocks'])
    assert result['clocks'][48]<=result['clocks'][49],('spring_clock',result['clocks'])
    assert result['clocks'][50]<=result['clocks'][51],('player_dispatch',result['clocks'])
    reports.append(result)
(out/'results.json').write_text(json.dumps(reports,indent=2)+'\n')

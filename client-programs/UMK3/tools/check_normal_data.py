"""Exercise every resident native normal-rule view on the linked AVR.

The breakpoint is inside the real SPI rule loader. Compare its transient SRAM
view against the binary ABI and the independently recovered source parameters,
then finish the actual gameplay field. No additional game test path is linked.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=asset_dir();meta=json.loads((out/'combat.json').read_text());data=(out/'MK.DAT').read_bytes()
    scene=Scene(api,symbols);cases=[]
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    actions=(1,1,2,2,5,16,7,7,1,2,6,7)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f,r in zip((1,2,3,5,6,4,7,8),meta['fighters']):
        for kind,normal in enumerate(r['normals']):
            reset(f);scene.write('mk_x',[0,112]);scene.write('mk_no_combos',[1]);scene.write('mk_no_repell',[255])
            scene.write('mk_action',[actions[kind],14]);scene.write('mk_stun',[0,250]);scene.write('mk_launch_height',[0,180]);scene.write('mk_strike_kind',[kind,0]);scene.write('mk_punch_variant',[kind&1,0]);scene.write('mk_action_tick',[0,0])
            run('mk_normal_loaded');actual=scene.raw('mk_normal_rule',20)
            wanted=struct.pack('<3I8B',*normal['offsets'],*normal['lengths'],normal['startup_ticks'],normal['active_end'],normal.get('voice_base',normal['animation']),normal['damage'],normal['chip'])
            assert actual==wanted==data[normal['rule_address']:normal['rule_address']+20],(f,kind,'native normal-rule SRAM view',list(actual),list(wanted))
            run('mk_simulated')
            cases.append(dict(fighter=f,normal=normal['name'],test='real SPI normal-rule loader retains all three branches, contact window, animation, damage and chip'))
        print(f'Native resident normal-rule ABI passed for fighter {f}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'normal-rule stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)

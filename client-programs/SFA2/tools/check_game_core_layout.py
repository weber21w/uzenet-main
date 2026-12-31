"""Compile typed ASM core assertions and inspect actual linked alias extents."""
import argparse,hashlib,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve();net=R.parents[2]/'uzenet-master/custom-firmware'
cc=R/'build/toolchains/avr/bin/avr-gcc';flags=['-mmcu=atmega644','-std=gnu99','-fsyntax-only','-DSFA2_ASM_GAME_CORE=1','-DSFA2_ASM_MAIN=1','-DSFA2_ASM_SEQUENCE_DISPATCH=1','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
commands=any(x['path'].endswith('/motion_parser.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_COMMANDS='+str(int(commands))]
sequence=any(x['path'].endswith('/sequence_control.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_SEQUENCE_EXEC='+str(int(sequence))]
combat=any(x['path'].endswith('/combat_readers.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_COMBAT_SUPPORT='+str(int(combat))]
hit=any(x['path'].endswith('/hit_physics.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_HIT_RESOLUTION='+str(int(hit))]
throws=any(x['path'].endswith('/throws.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_THROWS='+str(int(throws))]
scheduler=any(x['path'].endswith('/game_scheduler.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_GAME_SCHEDULER='+str(int(scheduler))]
prepare=any(x['path'].endswith('/step_prepare.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_STEP_PREPARE='+str(int(prepare))]
finish=any(x['path'].endswith('/step_finish.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_STEP_FINISH='+str(int(finish))]
fighter=any(x['path'].endswith('/step_fighter.S')for x in json.loads((O/'build-sources.json').read_text())['inputs']);flags+=['-DSFA2_ASM_STEP_FIGHTER='+str(int(fighter))]
r=subprocess.run([str(cc),*flags,str(R/'fifo_display/game.c')],capture_output=True,text=True);(O/'game-core-layout-build.log').write_text(r.stdout+r.stderr);r.check_returncode()
sym={v[-1]:(int(v[0],16)&65535,int(v[1],16)if len(v)==4 else None)for l in(O/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)}
expected=dict(command_motion=(0,12),sequence_age_high=(12,2),sequence_air_bias=(14,2),roll_motion=(16,4),roll_buffer=(20,2),super_motion=(22,8),sequence_move=(30,2),sequence_action=(32,6),super_frame=(38,10),shot_wait=(48,2),shot_super=(50,1),ko_slow=(51,1),ko_divider=(52,1),cpu_due=(53,1),shot_released=(54,1),round_timeout=(55,1))
for n,(off,size)in expected.items():assert sym[n]==(sym['round_trackers'][0]+off,size),(n,sym[n],off,size)
assert sym['round_trackers'][1]==56 and sym['game'][1]==145 and sym['super_combat'][1]==62
for n,off,size in [('custom_timer',0,2),('custom_flags',2,1),('custom_pause',3,2),('custom_fraction',5,4),('custom_invulnerable',9,2)]:
    assert sym[n]==(sym['custom_combos'][0]+off,size),(n,sym[n])
assert sym['custom_combos'][1]==11
assert sym['net_state'][1]==150 and sym['net_state_count'][1]==1
files=['fifo_display/game.h','fifo_display/game_state.h','fifo_display/game_core_abi.h','fifo_display/game.c','fifo_display/game_state.S','fifo_display/commands_abi.h','fifo_display/sequence_exec_abi.h','fifo_display/combat_support_abi.h','fifo_display/hit_resolution_abi.h','fifo_display/throw_resolution_abi.h','fifo_display/game_scheduler_abi.h','fifo_display/simulation_abi.h','fifo_display/fighter_abi.h']
j=dict(passed=True,typed_layout_assertions_compiled=True,command_abi_assertions_compiled=commands,sequence_execution_abi_assertions_compiled=sequence,combat_support_abi_assertions_compiled=combat,hit_resolution_abi_assertions_compiled=hit,throw_resolution_abi_assertions_compiled=throws,game_scheduler_abi_assertions_compiled=scheduler,prepare_abi_assertions_compiled=prepare,finish_abi_assertions_compiled=finish,fighter_abi_assertions_compiled=fighter,syntax_only=True,tracker_size=56,game_size=145,super_combat_bytes=62,tracker_aliases={n:dict(offset=off,bytes=size)for n,(off,size)in expected.items()},canonical_ranges=50,canonical_bytes=326,source_sha256={f:hashlib.sha256((R/f).read_bytes()).hexdigest()for f in files},code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'game-core-layout-checks.json').write_text(json.dumps(j,indent=2)+'\n');print(json.dumps(j))

"""Reproduce isolated assembly checkpoint gates against its exact linked ROM.

Each group has a separate log; tests sharing an emulator configuration run in
sequence. This runs only local build/model/emulator tools, never hardware or
publication. Package the ROM and provide cuzebox-net before emulator groups.
"""
import argparse,concurrent.futures,os,shlex,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);p.add_argument('--group',action='append');p.add_argument('--workers',type=int,default=6);a=p.parse_args();O=a.build.resolve()
def c(script,*args,env=None):return ([sys.executable,'tools/'+script,*map(str,args)],env or{})
def b(script,*args):return c(script,'--build',O,*args)
net={'SFA2_NET_TEST_OUT':str(O),'SFA2_TEST_ROLLBACK':'1'}
groups={
 **{'fighter_'+g:[b('check_step_fighter_assembly.py','--group',g)]for g in ('fighter','lift')},
 'full_game_step':[b('check_full_game_step_assembly.py')],
 'simulation_prepare':[b('check_step_prepare_assembly.py','--group','prepare')],
 'simulation_finish':[b('check_step_finish_assembly.py','--group','finish')],
 **{'scheduler_'+g:[b('check_game_scheduler_assembly.py','--group',g)]for g in ('dispatch','menus','cpu')},
 **{'throw_'+g:[b('check_throw_resolution_assembly.py','--group',g)]for g in ('recovery','ordinary','advance','command','pose')},
 **{'hit_'+g:[b('check_hit_resolution_assembly.py','--group',g)]for g in ('physics','strike','melee','projectiles')},
 **{'combat_'+g:[b('check_combat_support_assembly.py','--group',g)]for g in ('readers','damage','predicates','geometry')},
 'sequence_readers':[b('check_sequence_exec_assembly.py','--group','readers')],
 'sequence_support':[b('check_sequence_exec_assembly.py','--group','support')],
 'sequence_control':[b('check_sequence_exec_assembly.py','--group','control')],
 'sequence_advance':[b('check_sequence_exec_assembly.py','--group','advance')],
 'command_engine':[b('check_commands_assembly.py','--engine-only')],
 'command_primitives':[b('check_commands_assembly.py','--primitive-only')],
 'core':[b('check_game_core_assembly.py'),b('check_game_core_layout.py'),b('check_linked_profile.py')]+([b('check_runtime_assembly.py')]if'"entire_runtime_assembly": true'in(O/'build-sources.json').read_text()else[]),
 'components':[b('check_'+n+'_assembly.py')for n in('kernel','table_cache','transport','audio_events','audio_producer','network_session','command_dispatch')],
 'storage':[b('check_'+n+'_assembly.py')for n in('sd_disk','fat_file','fat_mount','asset_loader')],
 'presentation':[b('check_presentation_assembly.py')],
 'scene':[b('check_scene_assembly.py')],
 'main':[b('check_main_assembly.py')],
 'bus':[c('check_spi_transfers.py','--rom-dir',O),c('check_network_scanout.py',env={'SFA2_NET_TEST_OUT':str(O)})],
 'pixels':[b('check_asm_compositor.py'),c('check_three_mixer.py',env={'SFA2_MIXER_TEST_OUT':str(O)})],
 'network':[c('check_network_game.py',env={**net,'SFA2_NET_TEST_WORST':'1','SFA2_NET_TEST_END':'1'}),c('check_network_game.py',env=net)],
 'scenes':[c('check_dialogue_emulator.py',env={'SFA2_DIALOGUE_TEST_OUT':str(O)}),c('check_ending_music.py',env={'SFA2_DIALOGUE_TEST_OUT':str(O)})],
 'intro':[b('check_streaming_intro_avr.py'),b('check_streaming_intro_avr.py','--skip-after','1'),b('check_streaming_intro_avr.py','--skip-after','0')],
 'startup':[c('check_sram_init_avr.py','--build',O,env={'PYTHONPATH':str(R/'tools')}),b('check_startup_reset_avr.py')],
 'voices':[c('check_voice_events_avr.py',env={'SFA2_NET_TEST_OUT':str(O),'CUZEBOX':str(O/'cuzebox-net')})],
}
manifest=(O/'build-sources.json').read_text()
selected=a.group or [g for g in groups if(not g.startswith('combat_')or '/combat_readers.S' in manifest)and(not g.startswith('hit_')or '/hit_physics.S' in manifest)and(not g.startswith('throw_')or '/throws.S' in manifest)and(not g.startswith('scheduler_')or '/game_scheduler.S' in manifest)and(g!='simulation_prepare'or'/step_prepare.S'in manifest)and(g!='simulation_finish'or'/step_finish.S'in manifest)and(not g.startswith('fighter_')or'/step_fighter.S'in manifest)and(g!='full_game_step'or'/step_fighter.S'in manifest)]
assert all(g in groups for g in selected),selected
# Environment overrides from a developer's shell must not turn normal tests
# into a second worst-case run. Explicit per-command values are applied last.
base=os.environ.copy()
for key in('SFA2_NET_TEST_WORST','SFA2_NET_TEST_END'):base.pop(key,None)
def run(group):
 log=O/('verified-'+group+'.log')
 with log.open('w')as f:
  for argv,env in groups[group]:
   print(shlex.join([*(k+'='+v for k,v in env.items()),*argv]),file=f,flush=True)
   r=subprocess.run(argv,cwd=R,env={**base,**env},stdout=f,stderr=subprocess.STDOUT)
   if r.returncode:raise RuntimeError(group+' failed; see '+str(log))
 print('Passed '+group,flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=a.workers)as pool:
 jobs={pool.submit(run,g):g for g in selected};failed=[]
 for job in concurrent.futures.as_completed(jobs):
  try:job.result()
  except Exception as e:failed.append(str(e));print(str(e),file=sys.stderr,flush=True)
if failed:raise SystemExit(1)

"""Verify the replacement title stays a chooser, preserving source trace metadata.

The historical SMS attract trace is retained as reference, not native gameplay.
"""
import hashlib,json
from check import Emulator,ROOT,OUT,choose_mode

def card(e):return 0 if e.read('wolf_scene')else e.api.memory('SRAM',e.sym['old_dirty'],1)[0]
def put_elapsed(e,n):e.api.command(f'WRITE_MEM SRAM {(e.sym["old_dirty"]+4)&4095} {n&255} {n>>8}')
def main():
 source=json.loads((ROOT/'assets/presentation/reference/attract/source.json').read_text())
 assert source['title_idle_calls']==1280 and source['attract_calls']==1025 and source['panel_durations']==[256]*4
 e=Emulator(OUT/'attract-check');a=e.api
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0])
  frozen=a.memory('SRAM',e.sym['wolf_game'],1449)
  for _ in range(15):
   a.frames(120)
   assert card(e)==0 and not e.read('wolf_scene') and not e.read('wolf_ticks',2)
   assert a.memory('SRAM',e.sym['wolf_game'],1449)==frozen
  assert e.read('video_row_base')==0 and e.read('video_row_limit')==168
  a.screenshot(e.folder/'chooser.png')
  press=choose_mode(e,0,1);assert e.read('wolf_players')==2
  press(1);assert card(e)==1 and e.read('wolf_players')==2
  assert not e.read('wolf_error')and not e.read('video_misses')and not e.read('wolf_lost_inputs')
  report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
   'scope':'Native chooser hold and input tests; historical SMS attract metadata only; not gameplay',
   'source':source,'chooser_hold_fields':1800,'no_automatic_attract':True,
   'no_world_or_pending_game_state_changes':True,'fresh_second_port_fire_starts_solo':True,'full_167_line_bitmap':True}
  (OUT/'attract-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
 finally:e.close()
if __name__=='__main__':main()

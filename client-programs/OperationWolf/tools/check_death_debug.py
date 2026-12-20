"""Check real debug input decoding and source-derived defeat presentation."""
import hashlib,json
from check import Emulator,OUT,skip_presentation
from check_campaign_avr import enter_stage,put
from check_game import Game

def main():
 e=Emulator(OUT/'death-debug');a=e.api;cases=[]
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
  a.command('SET_INPUT 0 8 4');a.frames(120);skip_presentation(e,True)
  put(e,0x105,[20]);a.command('SET_INPUT 0 512 2');a.frames(4)
  assert a.memory('SRAM',e.sym['wolf_game']+0x105,1)==b'\0','Physical X did not refill life'
  a.command('SET_INPUT 0 0 4');a.frames(4)
  for stage in (1,2,3,4,5,0):
   a.command('SET_INPUT 0 2 2');a.frames(120)
   assert a.memory('SRAM',e.sym['wolf_game']+0x102,1)[0]==stage,('Physical Y advance',stage)
   a.command('SET_INPUT 0 0 4');a.frames(4);cases.append(stage)
  # Defeat hides the live cursor before the fade completes.
  put(e,0x105,[27]);put(e,0x40,[2]);put(e,0x1f4,[0]);a.frames(2)
  assert list(a.memory('SRAM',e.sym['wolf_cursor_y'],2))==[255,255]
  put(e,0x1f4,[1]);a.frames(40)
  assert e.read('wolf_scene')==0 and not e.read('wolf_error')
  asset=(__import__('pathlib').Path(__file__).resolve().parents[1]/'assets/death/scenes.bin').read_bytes()
  image=b''.join(a.memory('SPIRAM',row*512,64)for row in range(112))
  assert image==asset[:7168],'Authentic defeat bitmap differs'
  assert e.read('video_row_base')==16 and e.read('video_row_limit')==160
  page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
  text=a.memory('SRAM',e.sym[page],84)
  packed=(__import__('pathlib').Path(__file__).resolve().parents[1]/'assets/presentation/scenes.bin').read_bytes()
  assert text==packed[25*7680+7192:25*7680+7276],'Defeat native caption map differs'
  a.screenshot(e.folder/'defeat.png')
  # X on the defeat screen retries the same mission; it does not reset to title.
  a.command('SET_INPUT 0 512 2');a.frames(120)
  assert e.read('wolf_scene')==1
  assert a.memory('SRAM',e.sym['wolf_game']+0x105,1)==b'\0'
  a.command('SET_INPUT 0 0 4');a.command('SET_INPUT 1 8 2');a.frames(6)
  assert e.read('wolf_players')==3
  put(e,Game.damage.offset,[27,0]);put(e,0x105,[0]);a.frames(2)
  cursors=list(a.memory('SRAM',e.sym['wolf_cursor_y'],2))
  assert cursors[0]==255 and cursors[1]!=255,('Individual co-op death cursor',cursors)
  a.command('SET_INPUT 0 512 2');a.frames(4)
  assert list(a.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2))==[0,0]
  for phase,expected in ((8,0),(16,27)):
   a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfAudioCommit"]//2}');a.wait()
   head=e.read('audio_head');e.write('wolf_audio_request',27);put(e,0x7c,[phase])
   a.command('STEP_OUT');a.wait()
   assert a.memory('SRAM',e.sym['audio_queue']+(head&3),1)[0]==expected
  put(e,0x118,[0,0]);put(e,Game.second_weapon.offset+1,[0,0])
  put(e,0x40,[2]);put(e,0x1f4,[1]);a.frames(40)
  image=b''.join(a.memory('SPIRAM',row*512,64)for row in range(112))
  assert image==asset[7680:7680+7168],'Out-of-supplies defeat variant differs'
  for _ in range(4):
   a.command('SET_INPUT 0 0 4');a.frames(4);a.command('SET_INPUT 0 8 2');a.frames(90)
  assert e.read('wolf_scene')==1 and e.read('wolf_players')==3,'Defeat retry lost co-op'
  report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),'physical_X_refill':True,'physical_Y_stage_sequence':cases,'dead_cursors_hidden_before_fade':True,'source_defeat_asset_exact':True,'X_retries_after_death':True,'individual_coop_dead_cursor_hidden':True,'X_heals_both_players':True,'critical_warning_alternate_requests_suppressed':True}
  (OUT/'death-debug-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:e.close()
if __name__=='__main__':main()

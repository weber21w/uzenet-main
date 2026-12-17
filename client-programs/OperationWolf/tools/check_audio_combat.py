"""Verify native combat events feed the audio queue for either player."""
import hashlib,json
from check import Emulator,OUT
from check_campaign_avr import enter_stage

def main():
 e=Emulator(OUT/'audio-combat');a=e.api;cases=[]
 try:
  sample=enter_stage(e,0,3)
  a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
  for player in (0,1):
   pair=bytearray([8,0,0,0,240,0,0,0]);pair[player*4+2]=1;e.write('wolf_test_inputs',pair);a.frames(12)
   cue=a.memory('SRAM',e.sym['audio_streams']+27,1)[0]
   assert cue==6,('Player gunfire cue',player,cue)
   cases.append({'player':player+1,'event':'gunfire','nes_cue':cue})
   pair[player*4+2]=0;e.write('wolf_test_inputs',pair);a.frames(30)
  pair=bytearray([8,0,0,0,240,0,2,0]);e.write('wolf_test_inputs',pair);a.frames(3)
  cue=a.memory('SRAM',e.sym['audio_streams']+27,1)[0]
  assert cue==1,('P2 grenade cue',cue)
  cases.append({'player':2,'event':'grenade','nes_cue':cue})
  assert not e.read('video_misses')and not e.read('wolf_lost_inputs')
  report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),'cases':cases,'scope':'Native co-op combat event to audio integration with supplied absolute aim/button inputs'}
  (OUT/'audio-combat-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:e.close()
if __name__=='__main__':main()

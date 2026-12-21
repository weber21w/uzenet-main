"""Execute shipping AVR entry/cue helpers against original-derived resources."""
import argparse,hashlib,json,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
scope={'__file__':str(R/'tools/check_sequence_exec_assembly.py')}
saved=sys.argv;sys.argv=['check_sequence_exec_assembly.py','--build',str(O)]
exec((R/'tools/check_sequence_exec_assembly.py').read_text().split('old,new=Device(oracle())')[0],scope)
sys.argv=saved
c=scope['Device'](O);c.fresh();scope['DEFAULT']={n:c.get(n,k)for n,k in scope['SIZES'].items()}
spi=scope['spi'];meta=scope['meta'];cases=entries=emissions=0;results=[]
for identity,name in [(9,'birdie'),(12,'dhalsim'),(15,'sakura'),(13,'adon')]:
 actions=json.loads((R/f'assets/{name}-actions.json').read_text())
 for slot in (0,1):
  state=dict(game_player=bytes([identity]),game_opponent=bytes([identity]),game_mode=b'\1')
  game=bytearray(145);game[5]=game[15]=144;game[135]=game[136]=144;state['game']=game
  cache=bytearray(256);at=meta['fighter_registry_offset']+identity*22;raw=spi[at:at+22]
  for s in(0,1):cache[200+s*18:218+s*18]=raw[:6]+raw[8:18]+raw[20:22]
  state['walk_cache']=cache
  for move in [*range(30,51),*range(78,82)]:
   action=actions[move]
   if action['cost']>144:continue
   c.setup(state,{'command':move});c.put('game_voice',[255,255])
   c.api('SequenceControl',(slot,0,0,0))
   assert c.num('sequence_move',off=slot)==move,(name,slot,move,'entry rejected')
   assert c.num('game_voice',off=slot)==action['voice'],(name,move,'entry voice')
   entries+=1
   expected={v['age']:v['event']for v in action.get('voice_cues',[])}
   for age in range(256):
    c.fresh();c.hooks={c.sym[n]:n for n in scope['SERVICES']};c.plan={}
    c.put('game_player',[identity]);c.put('game_opponent',[identity]);c.put('game_voice',[255,255])
    c.val('sequence_move',move,off=slot);c.val('game',age,off=slot*10+3)
    c.r[24]=slot;saved=c.r[:];c.run(c.sym['SequenceVoice'],-1);c.abi(saved)
    actual=c.num('game_voice',off=slot)
    assert actual==expected.get(age,255),(name,slot,move,age,actual,expected)
    emissions+=int(actual!=255);cases+=1
   results.append(dict(fighter=name,slot=slot,move=move,entry=action['voice'],cues=action.get('voice_cues',[])))
report=dict(passed=True,entry_cases=entries,all_byte_ages_tested=cases,scheduled_emissions=emissions,
  both_fighter_slots=True,uncued_ages_silent=True,real_SPI_cue_directory=True,callee_ABI=True,
  actions=results,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'restored-voice-cue-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items()if k!='actions'}))

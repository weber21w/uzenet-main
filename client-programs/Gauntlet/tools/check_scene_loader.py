"""All six orb panels and their native clue writes using the bundled assets."""
import json,re
from emulator_calls import Calls,ROOT,OUT
folder=ROOT/'build/dragon-finish/scenes'
header=(ROOT/'ending_data.h').read_text()
def constant(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
cases=[]
with Calls(OUT,folder) as c:
 c.call('SpiRamInitGetSize');c.put('s240_enabled',0);c.put('s240_busy',0)
 for count,mask in ((1,0),(1,1),(2,0),(2,1),(2,2),(2,3)):
  c.put('player_count',count);c.put('dead_players',((1<<count)-1)^mask)
  c.write('SRAM',c.sym['password_key'],bytes([3,11]))
  hint=7 if mask else 0;c.write('SPIRAM',97088+0xc5,bytes([32|hint]))
  c.call('HintScreen')
  assert c.api.memory('SRAM',c.sym['s240_error'],1)==b'\0'
  symbol=c.api.memory('SPIRAM',constant('HINT_SYMBOLS')+hint,1)[0]
  for who,key in enumerate((3,11)[:count]):
   if not mask&(1<<who):continue
   expected=c.api.memory('SPIRAM',constant('HINT_FONT')+((symbol^key)&31)*16,16)
   actual=b''.join(c.api.memory('SPIRAM',3189+(120+y)*62+2+who*40+hint*2,2) for y in range(8))
   assert actual==expected,(count,mask,who)
  cases.append(dict(players=count,eligible=mask,hint=hint))
 report=dict(passed=True,cases=cases,stack_guard=c.minimum_guard)
(folder/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

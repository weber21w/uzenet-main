"""Real controller leaping pursuits, per-victim audio and uniform AVR scanout."""
import json,re,subprocess,os
import check_samsho4 as checks
from samsho4_cpu_recovery import ROSTER
from samsho4_sync import SyncTrace

def exercise(api,symbols):
 layout=json.loads(subprocess.check_output([str(checks.OUT/'test-down-attack'),'layout'],text=True))
 recovery=json.loads((checks.OUT/'recovery-reference.json').read_text())
 text=(checks.OUT/'samsho4_combat_offset.h').read_text()+(checks.OUT/'samsho4_sound.h').read_text()+(checks.OUT/'audio_assets.h').read_text()
 def define(n):return int(re.search(r'#define '+n+r' (\d+)',text)[1])
 def read(n,size=1):return api.memory('SRAM',symbols[n],size)
 def write(n,data,off=0):api.command(f'WRITE_MEM SRAM {(symbols[n]&4095)+off} '+' '.join(map(str,data)))
 def pad(port,key,n=4):api.command(f'SET_INPUT {port} {key} {n}');api.frames(n)
 def tap(port,key):pad(port,0,5);pad(port,key,4);api.frames(4)
 def scene(menu):
  for _ in range(1000):
   api.frames(10)
   if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
  raise AssertionError(('Scene timeout',menu))
 def playback(port,clip):
  base=define('SS4_COMBAT_OFFSET')+port*define('SS4_COMBAT_STRIDE');desc=api.memory('SPIRAM',base+clip*define('SS4_DIRECTORY_BYTES'),define('SS4_DIRECTORY_BYTES'));off=int.from_bytes(desc[:3],'little');h=api.memory('SPIRAM',base+off,8);n=h[5]&7;boxes=api.memory('SPIRAM',base+define('SS4_BOX_POOL_OFFSET')+int.from_bytes(h[6:8],'little'),n*5)
  return h[:6]+boxes+bytes(35-len(boxes))+(base+off+8).to_bytes(4,'little')+bytes((clip,desc[3]-1,h[0],0,0,0,0,0))
 scene(2);tap(0,128);tap(0,8);scene(1);api.command('STACK_PROBE CLEAR');cases=[];sync=[]
 for identity,(name,_) in enumerate(ROSTER):
  if os.getenv("SAMSHO4_CASE_FIGHTERS") and str(identity) not in os.environ["SAMSHO4_CASE_FIGHTERS"].split(","):continue
  write('game_player',[identity]);write('game_opponent',[identity]);tap(0,256);tap(1,256);scene(0)
  for side in range(2):
   port=(identity+side)&1;victim=port^1;face=(identity+side)&1
   expected=json.loads(subprocess.check_output([str(checks.OUT/'test-leaping'),*map(str,(identity,identity,side,face,0,48,0,1,252,0))],text=True))
   damage=252-min(r[3] for r in expected);assert damage>0
   pad(0,0);pad(1,0);tap(0,8);write('game_prefight',[0,0]);api.frames(8)
   api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
   write('ss4',playback(victim,recovery[name][side][3]['clip']),victim*53)
   write('game',[160,0,0,0,face,252,0,0,0,0],port*10)
   target=160+(-24 if face else 24)
   write('game',list(target.to_bytes(2,'little'))+[15,0,face^1,252,0,0,0,0],victim*10)
   write('game',[face^1],layout['reaction']+victim*layout['reaction_size']+layout['forced'])
   for key in ('hit_age','air_guard'):write('game',[0,0],layout[key])
   write('game',[0]*4,layout['qcb']);write('game',[0]*4,layout['previous'])
   trace=SyncTrace(api);direction=16
   if side:
    api.command(f'SET_INPUT {port} {direction} 1');trace.frames(1)
   api.command(f'SET_INPUT {port} {direction|2} 4')
   seen=False;hit=False;rise=False;finished=False;health=[252];descriptor=False;cast=False;landed=False
   for field in range(180):
    trace.frames(1);g=read('game',20);seen|=g[port*10+2]==30;hp=g[victim*10+5]
    if hp!=health[-1]:health.append(hp);hit=True
    if seen:
     base=define('AUDIO_DESCRIPTOR_OFFSET');source=base+define('SS4_SYSTEM_SFX_OFFSET')+((port*128+72)*8 if 'SS4_EXTENDED_CUES' in text else 624+port*16)
     cast|=api.memory('SPIRAM',source,8)==api.memory('SPIRAM',base+(define('SS4_SOUND_ACTION_CAST0')+port)*8,8)
     if field>40:
      landed|=api.memory('SPIRAM',source+8,8)==api.memory('SPIRAM',base+(define('SS4_SOUND_ACTION_HIT0')+port)*8,8)
    if hit and not descriptor:
     base=define('AUDIO_DESCRIPTOR_OFFSET');source=base+define('SS4_SYSTEM_SFX_OFFSET')+((victim*128+64+side+1)*8 if 'SS4_EXTENDED_CUES' in text else 560+(victim*4+side+1)*8)
     immutable=api.memory('SPIRAM',source,8);mutable=api.memory('SPIRAM',base+(define('SS4_SOUND_ACTION_HIT0')+victim)*8,8)
     descriptor=immutable==mutable
    if hit and g[victim*10+2]==16:rise=True
    if hit and rise and g[victim*10+2]==0 and g[port*10+2]==0:finished=True;break
   assert seen and hit and finished and health==[252,252-damage],(name,side,seen,finished,health,damage,g[:20])
   assert descriptor and cast and landed,(name,side,'Wrong pursuit sound descriptor',descriptor,cast,landed)
   assert read('walk_error')==b'\0' and read('walk_missed')==b'\0'
   assert read('audio_music_underruns')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0'
   sync.append(trace.report(minimum_fields=20));row=dict(fighter=name,side=side,port=port,face=face,damage=damage,fields=field+6,correct_victim_audio=descriptor,correct_cast_and_landing_audio=cast and landed);cases.append(row);print('Verified AVR pursuit',row,flush=True)
  tap(0,4);scene(1)
 stack=api.command('STACK_PROBE');stack['gap_bytes']=stack['minimum_sp']+1-(symbols['__bss_end']&65535);assert stack['gap_bytes']>=32,stack
 return dict(passed=True,cases=cases,sync=sync,stack=stack,hardware_tested=False)
if __name__=='__main__':checks.exercise=exercise;checks.main('leaping-avr-checks.json')

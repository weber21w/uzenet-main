"""Native scenery fixtures and committed weapon hooks; no gameplay timing claim."""
import argparse,hashlib,json
from check import Emulator,OUT
from check_campaign_avr import enter_stage,put
from scenery_regions import REGIONS

def run_to(e,name):
 e.api.command('STEP_INTO');e.api.command(f'RUN_TO {e.sym[name]//2}');e.api.wait()

def immutable(x,y):
 return (65536 if x>=192 else 0)+(y<<9)+320+(x-192 if x>=192 else x)

def main():
 parser=argparse.ArgumentParser();parser.add_argument('--shots-only',action='store_true');args=parser.parse_args()
 e=Emulator(OUT/'scenery-check');a=e.api;cases=[]
 try:
  for stage in ([]if args.shots_only else sorted(set(r[0]for r in REGIONS))):
   sample=enter_stage(e,stage,1)
   a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
   for i,(s,x,y,w,h,kind)in enumerate(REGIONS):
    if s!=stage:continue
    bx=x//4;n=w//4;top=y//2+8;bottom=top+h//2
    assert not bx<192<bx+n and bx+n<=256
    run_to(e,'WolfSceneryDraw')
    # Frozen native patch fixture: no live sprite footprints at the target.
    for at in range(0,288,128):a.command('WRITE_MEM SRAM '+str((e.sym['old_dirty']+at)&4095)+' '+' '.join(['0']*min(128,288-at)))
    put(e,8,[1]);put(e,0x200,[192]*64)
    e.write('wolf_scenery_phase',0)
    e.write('wolf_scenery_pending',(1<<i).to_bytes(4,'little'))
    original=[a.memory('SPIRAM',immutable(bx,yy),n)for yy in range(top,bottom)]
    front=e.read('video_bank')
    assert e.read('back_buffer')!=front
    visible=[a.memory('SPIRAM',front*65536+(yy<<9)+bx,n)for yy in range(top,bottom)]
    game=a.memory('SRAM',e.sym['wolf_game'],1449)
    a.command('STEP_OUT');a.wait()
    assert [a.memory('SPIRAM',front*65536+(yy<<9)+bx,n)for yy in range(top,bottom)]==visible,'Damage wrote into the displayed buffer'
    assert e.read('wolf_scenery_pending',4)==1<<i and e.read('wolf_scenery_phase')&64
    run_to(e,'WolfSceneryDraw')
    game=a.memory('SRAM',e.sym['wolf_game'],1449)
    a.command('STEP_OUT');a.wait()
    assert a.memory('SRAM',e.sym['wolf_game'],1449)==game,'Cosmetic patch changed combat state'
    expected=[]
    for row,data in enumerate(original):
     pixels=bytearray(data)
     if row not in(0,len(original)-1):
      pixels[0]&=240;pixels[1:-1]=bytes(n-2);pixels[-1]&=15
     expected.append(bytes(pixels))
     yy=top+row
     assert a.memory('SPIRAM',immutable(bx,yy),n)==pixels,(i,'restoration source',row)
     for bank in (0,1):
      assert a.memory('SPIRAM',bank*65536+(yy<<9)+bx,n)==pixels,(i,'buffer',bank,row)
      if bx<64:assert a.memory('SPIRAM',bank*65536+(yy<<9)+256+bx,n)==pixels,(i,'seam copy')
    assert not e.read('wolf_scenery_pending',4) and not e.read('wolf_scenery_phase')
    print('Native scenery region',i,'passed',flush=True)
    cases.append({'region':i,'stage':stage,'material':kind,'pixel_changed':original!=expected})
  if cases:
   (OUT/'scenery-pixel-checks.json').write_text(json.dumps({'status':'passed','regions':cases,'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest()},indent=2)+'\n')
  # Real weapon-event hook, using each human shooter's confirmed inputs.
  shots=[]
  for players in (1,2,3):
   sample=enter_stage(e,0,players)
   a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
   for player in ([0,1]if players==3 else [players==2]):
    e.write('wolf_test_inputs',[120,56,0,0,120,56,0,0]);a.frames(8)
    cam=348;put(e,0x103,cam.to_bytes(2,'little'));put(e,0x1b0,[0]);put(e,0x116,[0x99])
    # Both initial views aim at source X=120 after the normal initializer.
    values=[120,56,0,0,120,56,0,0];values[int(player)*4+2]=1
    e.write('wolf_test_inputs',values)
    run_to(e,'WolfSceneryShot');shot_state={'camera':list(a.memory('SRAM',e.sym['wolf_game']+0x103,2)),'aim':list(a.memory('SRAM',e.sym['wolf_game']+0x1a2,2)),'regs':a.command('READ_REGS')};a.command('STEP_OUT');a.wait()
    assert e.read('wolf_scenery_pending',4)&1,('Committed shot missing scenery hit',players,player,shot_state)
    print('Committed scenery shot passed',players,player,flush=True)
    shots.append({'players':players,'shooter':int(player)+1})
    if players==1:
     e.write('wolf_test_inputs',[120,56,0,0,120,56,0,0]);a.frames(12);a.screenshot(e.folder/'broken-window.png')
    e.write('wolf_test_inputs',[120,56,0,0,120,56,0,0]);e.write('wolf_scenery_pending',bytes(4))
  # Grenade-only requests enter the same native hook with a larger radius.
  e.write('wolf_test_inputs',[120,56,0,0,120,56,0,0]);a.frames(8)
  put(e,0x103,(348).to_bytes(2,'little'));put(e,0x119,[9])
  e.write('wolf_test_inputs',[120,56,2,0,120,56,0,0])
  run_to(e,'WolfSceneryShot');radius=a.command('READ_REGS')['regs'][24]
  a.command('STEP_OUT');a.wait()
  assert radius==12 and e.read('wolf_scenery_pending',4)&1,'Missing committed grenade scenery event'
  # An empty gun changes neither the gunfire count nor intact pane pixels.
  sample=enter_stage(e,0,1)
  a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
  e.write('wolf_test_inputs',[120,56,0,0,120,56,0,0]);a.frames(8)
  put(e,0x103,(380).to_bytes(2,'little'));put(e,0x116,[0,0,0]);put(e,0x1a8,[0]);put(e,0x1b0,[0])
  pane=b''.join(a.memory('SPIRAM',immutable(122,y),6)for y in range(32,40))
  count=a.memory('SRAM',e.sym['wolf_game']+0x180,3)
  e.write('wolf_test_inputs',[120,56,1,0,120,56,0,0]);a.frames(24)
  assert a.memory('SRAM',e.sym['wolf_game']+0x180,3)==count,'Empty gun recorded a shot'
  assert b''.join(a.memory('SPIRAM',immutable(122,y),6)for y in range(32,40))==pane,'Empty gun broke scenery'
  r={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
     'scope':'Frozen native patch fixtures plus actual committed weapon-event hooks; performance checked separately.',
     'regions':cases,'committed_shots':shots,'static_combat_state_unchanged':True,'front_buffer_untouched_until_publication':True,'committed_grenade':True,'empty_gun_cannot_break_scenery':True}
  (OUT/('scenery-shot-checks.json'if args.shots_only else'scenery-checks.json')).write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
 finally:e.close()
if __name__=='__main__':main()

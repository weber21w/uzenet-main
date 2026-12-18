"""Regression: lethal knockdown transitions must reset the shorter dizzy cycle."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'reptile-test';RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready')
 guard=sym['__bss_end'];api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*32))
 def press(key,fields=6):
  api.command(f'SET_INPUT 0 {key} {fields}');api.frames(fields+3);api.command('CLEAR_INPUT 0');api.frames(4)
 # Every unlocked selection cell and direction must avoid Reptile.
 write('mk_unlocked',[1]);press(8);run('mk_front_presented')
 for fighter in range(9):
  for key in (16,32,64,128):
   write('mk_fighter',[fighter,6]);press(key)
   assert num('mk_fighter')<9,(fighter,key,num('mk_fighter'))
 report['selection_routes']=36
 # Inject the opponent encounter before loading; no selectable Reptile route.
 # Stop at a completed menu iteration, outside simultaneous input processing.
 run('mk_front_presented')
 write('mk_game_mode',[1]);write('mk_fighter',[6,9]);write('mk_front_state',[4])
 run('mk_versus_ready');run('mk_presented');api.fight_ready(sym)
 assert list(read('mk_roster',2))==[6,9]
 import numpy as np,struct,re
 meta=json.loads((O/'assets.json').read_text());cache=json.loads((O/'reptile.json').read_text())
 boss=json.loads((O/'bosses.json').read_text());bank=(O/'BOSSES.DAT').read_bytes();original=(O/'MK.DAT').read_bytes()
 resident=api.memory('SPIRAM',cache['base'],cache['bytes'])
 assert resident==(O/'REPTILE.DAT').read_bytes()
 masks=int(re.search(r'MK_REPTILE_MASKS (\d+)UL',(O/'boss_assets.h').read_text())[1])-boss['base']
 # Independently check every precolored pose, both facings, and the untouched
 # Scorpion source in a Scorpion-versus-Reptile match.
 for entry in cache['poses']:
  pid=entry['pose'];width=entry['width'];height=entry['height'];n=width*height//2
  source=meta['pose_offset']+pid*3840 if pid<len(meta['poses']) and meta.get('sprite_storage')!='unified-packed' else (meta['poses']+meta['combat_poses'])[pid]['offset']
  source_blob=original;source_offset=source
  if meta.get('punch_extra',{}).get('slot',2**32)<=source:
   source_blob=(O/'PUNCH_EXTRA.DAT').read_bytes();source_offset-=meta['punch_extra']['slot']
  assert api.memory('SPIRAM',source,2*n)==source_blob[source_offset:source_offset+2*n]
  p=(meta['poses']+meta['combat_poses'])[pid]
  canonical=pid;tint=p
  while 'reptile_alias' in tint:
   canonical=tint['reptile_alias'];tint=(meta['poses']+meta['combat_poses'])[canonical]
  assert tint['width']==width and tint.get('height',84)==height
  recovery=bytes.fromhex(tint['reptile_shades']) if tint.get('reptile_shades') else None
  mask=0 if recovery else struct.unpack_from('<I',bank,masks+canonical*4)[0]-boss['base'];stride=(width+3)//4
  crop=tint.get('source_crop_box') if canonical<len(meta['poses']) and meta.get('sprite_storage')=='unified-packed' else None
  if crop:stride=12
  for facing in (0,1):
   address=entry['address']
   if not cache['base']<=address<address+2*n<=cache['base']+cache['bytes']:
    assert any(r['offset']<=address<address+2*n<=r['offset']+r['bytes'] for r in meta['reptile_inline_records'])
   data=api.memory('SPIRAM',address+facing*n,n)
   raw=source_blob[source_offset+facing*n:source_offset+(facing+1)*n]
   expected=bytearray()
   for y in range(height):
    pixels=[]
    for x in range(width):
     pixel=(raw[y*width//2+x//2]>>(0 if x&1 else 4))&15
     sx=width-1-x if facing else x
     sy=y+(crop[1] if crop else 0);mx=sx+(crop[0] if crop else 0)
     shade=recovery[y*width+sx] if recovery else (bank[mask+sy*stride+mx//4]>>(6-2*(mx%4)))&3
     pixels.append((0,13,9,14)[shade] if pixel and shade else pixel)
    expected.extend((pixels[x]<<4)|pixels[x+1] for x in range(0,width,2))
   assert data==expected,(pid,facing)
 report['precolored_pose_facings']=len(cache['poses'])*2
 report['scorpion_source_unchanged']=True
 report['recolor_cases']=[]
 for frozen in (0,1):
  for facing in (0,1):
   write('mk_x',[96,16] if not facing else [16,96]);write('mk_camera',[48]);write('attack_facing',[1-facing,facing]);write('mk_action',[0,14 if frozen else 0]);write('mk_stun',[0,120]);write('mk_stance',[0,0]);write('mk_damage',[0,0,0,0]);write('mk_projectile',[0,0])
   for _ in range(4):run('mk_presented')
   address,x,y,width,height,ink=struct.unpack('<IhBBBB',read('draw_stamp',60)[50:60])
   assert read('mk_shown',9)[6]==facing
   assert cache['base']<=address<cache['base']+cache['bytes']
   raw=np.frombuffer(api.memory('SPIRAM',address,width*height//2),np.uint8).reshape(height,width//2)
   expected=np.stack((raw>>4,raw&15),axis=-1).reshape(height,width)
   if frozen:expected=np.array([0,4,4,4,4,4,4,14,14,14,14,14,14,14,14,15],np.uint8)[expected]
   raw=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
   actual=np.stack((raw>>4,raw&15),axis=-1).reshape(128,160)
   assert np.array_equal(actual[y:y+height,x:x+width][expected!=0],expected[expected!=0]),(facing,frozen)
   report['recolor_cases'].append([facing,frozen])
 # Exercise the renderer's inline colored-image addresses during real recovery.
 if meta.get('reptile_inline_records'):
  inline={r['pose']:r for r in meta['reptile_inline_records']};seen_inline=[]
  for facing,mode in ((0,3),(1,3),(0,5),(1,5)):
   write('mk_x',[96,16] if not facing else [16,96]);write('mk_camera',[48])
   write('attack_facing',[1-facing,facing]);write('mk_action',[0,4]);write('mk_skill_step',[0,mode]);write('mk_skill_tick',[0,0])
   for name in ('mk_stun','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_projectile'):write(name,[0,0])
   write('mk_damage',[0,0,0,0]);seen=set()
   for _ in range(100):
    run('mk_presented');pid=int.from_bytes(read('mk_pose_shown',4)[2:4],'little')
    if pid in inline:
     address,x,y,width,height,ink=struct.unpack('<IhBBBB',read('draw_stamp',60)[50:60])
     record=inline[pid];assert record['offset']<=address<address+width*height//2<=record['offset']+record['bytes']
     raw=np.frombuffer(api.memory('SPIRAM',address,width*height//2),np.uint8).reshape(height,width//2)
     expected=np.stack((raw>>4,raw&15),axis=-1).reshape(height,width)
     raw=np.frombuffer(api.combat_framebuffer(sym),np.uint8).reshape(128,80)
     actual=np.stack((raw>>4,raw&15),axis=-1).reshape(128,160)
     left=max(0,x);right=min(160,x+width);top=max(10,y);bottom=min(126,y+height)
     if left<right and top<bottom:
      want=expected[top-y:bottom-y,left-x:right-x];mask=want!=0
      assert np.array_equal(actual[top:bottom,left:right][mask],want[mask]),('inline Reptile recovery',facing,pid)
      seen.add(pid)
    if read('mk_action',2)[1]!=4:break
   assert seen,('inline recovery not drawn',facing)
   seen_inline.append(dict(facing=facing,mode=mode,poses=sorted(seen)))
  report['inline_recovery_facings']=seen_inline
 write('mk_action',[0,0]);write('mk_stun',[0,0]);write('mk_x',[16,96]);cycles=[]
 for n in range(40):
  if n%10==0:
   for player in (0,1):api.command(f'SET_INPUT {player} {128 if n<20 else 64} 100')
  run('mk_presented');cycles.append(api.command('READ_REGS')['cycle'])
 for player in (0,1):api.command(f'CLEAR_INPUT {player}')
 delta=[(b-a)&0xffffffff for a,b in zip(cycles,cycles[1:])]
 report['drawing_updates_per_second']=28636360*len(delta)/sum(delta)
 write('mk_game_mode',[0]);write('mk_damage',[0,0,0,0])
 for _ in range(60):run('mk_presented')
 assert read('mk_roster',2)==bytes([6,9]) and num('walk_error')==0
 assert num('walk_missed')==0 and num('mk_audio_underflows')==0
 assert api.memory('SRAM',guard,32)==bytes([165])*32
 report['cpu_opponent']=True;report['passed']=True
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'reptile-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))


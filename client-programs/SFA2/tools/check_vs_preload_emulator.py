"""Real AVR: exact VS scanout, preloaded banks, SD-free handoff and idle restore."""
import argparse,collections,hashlib,json,os,socket,struct,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from campaign_order import opponent_index
from video_layout import SOURCE_ROWS

R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
m=json.loads((O/'assets.json').read_text());blob=(O/'SFA2.DAT').read_bytes()
sym={s[-1]:int(s[0],16)for line in(O/'SFA2-walk.sym').read_text().splitlines()if len(s:=line.split())in(3,4)}
with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
D=O/'vs-preload-test';D.mkdir(exist_ok=True)
(D/'config.cfg').write_text(f'ResidentBootloader=0\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log=(D/'emulator.log').open('w')
proc=subprocess.Popen([str(O/'cuzebox-net'),str(O/'SFA2.uze')],cwd=D,env=dict(os.environ,SDL_VIDEODRIVER='offscreen',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=None;intervals=collections.Counter();widths=collections.Counter();cases=[]
def unpack(raw,width):
 a=np.frombuffer(raw,np.uint8).reshape(-1,width//2);b=np.empty((len(a),width),np.uint8);b[:,::2]=a>>4;b[:,1::2]=a&15;return b
try:
 for _ in range(150):
  try:api=Api(port,False);break
  except OSError:assert proc.poll()is None;time.sleep(.05)
 assert api
 def get(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def put(n,v,k=1,off=0):api.command(f'WRITE_MEM SRAM {sym[n]+off} '+' '.join(map(str,v.to_bytes(k,'little'))))
 def run(n='walk_presented',guard=False):
  api.command('BREAK CLEAR ALL')
  if guard:api.command('BREAK SET '+str(sym['pf_read']//2))
  api.command('STEP_INTO');api.command('RUN_TO '+str(sym[n]//2));api.wait(180)
  pc=api.command('READ_REGS')['pc']&0x7fff
  assert pc==sym[n]//2,('unexpected SD read after VS',n,pc,sym['pf_read']//2)
 def trace():
  st=api.command('LOGIC_TRACE STATUS');seq=st['first_seq'];events=[]
  while seq<st['first_seq']+st['count']:
   page=api.command(f'LOGIC_TRACE READ {seq} 300');seq=page['next_seq'];events+=page['events']
  falls=[e['abs_cycle']for e in events if e['value']==0]
  intervals.update((y-x)&0xffffffff for x,y in zip(falls,falls[1:]))
  widths.update((y['abs_cycle']-x['abs_cycle'])&0xffffffff for x,y in zip(events,events[1:])if x['value']==0 and y['value']==1)
  assert set(intervals)<={910,1820}and set(widths)<={68,136,774},(intervals,widths)
 def ready(menu):
  for _ in range(40):
   run()
   assert get('walk_error')in(0,254,255),get('walk_error')
   if get('loaded_menu')==menu and get('walk_ready'):
    if 'sd_cache_state'in sym:assert get('sd_cache_state')==0,('cache still owns gameplay memory',menu)
    return
  raise AssertionError(('menu did not load',menu,get('loaded_menu')))
 def raster():
  pointers=api.memory('SRAM',sym['walk_scanrows'],118*3)
  addresses=[int.from_bytes(pointers[i:i+3],'big')for i in range(0,len(pointers),3)]
  rows=[api.memory('SPIRAM',v,80)for v in addresses]
  return unpack(b''.join(rows),160),addresses
 def edges(source,dest,size):
  assert api.memory('SPIRAM',dest,32)==blob[source:source+32]
  assert api.memory('SPIRAM',dest+size-32,32)==blob[source+size-32:source+size]
 api.combat_boot(sym);api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE ENABLE');api.command('LOGIC_TRACE CLEAR');run();trace()
 for player,opponent,mode in((0,1,1),(0,15,0),(11,11,1),(6,12,0)):
  run('GameTickPair')
  api.command(f'WRITE_MEM SRAM {sym["game"]} '+' '.join(['0']*145))
  put('game_player',player);put('game_opponent',opponent_index(player,opponent,mode))
  put('game_mode',mode);put('game_campaign',int(not mode));put('game_menu',3);put('game_prefight',423,2);put('loaded_menu',255);put('loaded_versus',65535,2)
  before=get('walk_load_count',2);api.command('STACK_PROBE CLEAR');api.command('LOGIC_TRACE CLEAR');ready(3);trace()
  loaded=get('walk_load_count',2);amount=get('walk_load_bytes',4)
  assert loaded==before+1 and amount>25600
  if 'menu_preload' in m:
   assert get('boot_loaded',4)==m['menu_preload']['original_resident_bytes']
   if not cases:
    for source,dest,n in m['boot_plan'][4:]:
     assert api.memory('SPIRAM',dest,n)==blob[source:source+n],('full pre-VS resident bank',dest)
  assert api.memory('SRAM',sym['loaded_fighters'],2)==bytes([player,opponent])
  assert get('loaded_stage')==opponent and get('loaded_alternate')==int(player==opponent)
  for slot,fighter in enumerate((player,opponent)):
   normal,alternate,size=m['archive_fighters'][fighter]
   edges(alternate if slot and player==opponent else normal,m['sprite_offset']+slot*524288,size)
  music,size=m['archive_music'][opponent];edges(music,m['audio_music_slot'],size)
  pages=get('dialogue_pages')
  if pages:
   assert pages<=4 and pages*25600<=m['menu_idle_bytes'] and get('menu_idle_dirty')==1
   case=next(v for v in m['dialogue_cases']if v['player']==player and v['opponent']==opponent)
   from scene_codec import pages as scene_pages
   assert api.memory('SPIRAM',m['menu_idle_slot'],pages*25600)==scene_pages(blob,case)
  run('GameSnapshot');put('game',100,2,20);put('game_prefight',423+pages*300,2);run()
  # Shared HUD storage must not leak into the VS display, even during updates.
  api.command(f'WRITE_MEM SPIRAM {m["hud_offset"]} '+' '.join(['165']*480))
  run('GameSnapshot');put('game',100,2,20);put('game_prefight',423+pages*300,2);run()
  assert get('super_bg')==254
  actual,addresses=raster();pair=player*18+opponent;src=m['archive_versus'][pair]
  expected=unpack(blob[src:src+25600],400)[SOURCE_ROWS,120:280]
  assert np.array_equal(actual,expected),(player,opponent,'VS scanout',int(np.count_nonzero(actual!=expected)))
  assert addresses[:6]==[0x380000+y*200+60 for y in range(6)]
  colors=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16)
  rgb=np.stack(((colors&7)*255//7,((colors>>3)&7)*255//7,(colors>>6)*85),axis=1).astype('uint8')
  Image.fromarray(rgb[actual]).resize((640,472),Image.Resampling.NEAREST).save(O/f'vs-clean-{player}-{opponent}.png')
  run('GameTickPair');put('game_prefight',1,2);api.command('LOGIC_TRACE CLEAR')
  for _ in range(30):
   run(guard=True)
   if get('game_menu')==0 and get('loaded_menu')==0 and get('walk_ready'):break
  assert get('game_menu')==get('loaded_menu')==0 and get('walk_ready')
  assert get('walk_load_count',2)==loaded and get('walk_load_bytes',4)==0
  trace();stack=api.command('STACK_PROBE');gap=stack['minimum_sp']+1-(sym['__bss_end']&65535);assert gap>=32,stack
  if not cases:
   run('GameSnapshot');put('game_display_wins',0x0201,2);put('hud_opponent',255);put('hud_defer',0)
   put('game',0,1,5);put('game',0,1,15)
   for _ in range(3):run(guard=True)
   hud=unpack(api.memory('SPIRAM',m['hud_offset'],480),160)
   assert np.all(hud[:3,4:66]==2) and np.all(hud[:3,94:156]==2)
   assert np.all(hud[:3,[3,66,93,156]]==14)
   assert np.all(hud[:3,[68,70,91,89]]==np.array([2,1,2,2]))
   screen,_=raster();palette=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16)
   colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=1).astype('uint8')
   Image.fromarray(colors[screen]).resize((640,472),Image.Resampling.NEAREST).save(O/'hud-win-markers.png')
  if pages:
   run('GameTickPair');put('game_menu',1);put('loaded_menu',255);ready(1)
   assert get('menu_idle_dirty')==0
   assert api.memory('SPIRAM',m['menu_idle_slot'],m['menu_idle_bytes'])==blob[m['archive_menu_idle']:m['archive_menu_idle']+m['menu_idle_bytes']]
  cases.append(dict(player=player,opponent=opponent,dialogue_pages=pages,pre_vs_bytes=amount,
                    load_screens=1,post_vs_disk_reads=0,stack_gap=gap))
  print('Verified',cases[-1],flush=True)
 report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,
             exact_VS_pixels=True,HUD_poison_does_not_affect_VS=True,idle_bank_restored=True,
             win_markers_clear_of_life_bars=True,
             sync_intervals=dict(intervals),sync_widths=dict(widths),hardware_tested=False)
 (O/'vs-preload-emulator-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
 if api:api.close()
 if proc.poll()is None:proc.terminate();proc.wait(timeout=10)
 log.close()

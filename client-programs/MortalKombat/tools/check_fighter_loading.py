"""Exercise the real match loader, with no synthetic roster injection."""
import hashlib,json,shutil,socket,subprocess,time,struct
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'fighter-loading-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
data=(O/'MK.DAT').read_bytes();mapping=json.loads((O/'fighter-load-map.json').read_text())
audio_meta=json.loads((O/'audio.json').read_text());audio_data=(O/'AUDIO.DAT').read_bytes()
endurance=json.loads((O/'endurance-reference.json').read_text()) if (O/'endurance-reference.json').exists() else None
for src,name in [(R/'default/cuzebox-sfa2.exe','cuzebox.exe'),(O/'MORTALK1.UZE','MORTALK1.UZE')]:copy_fixture(src,D/name)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
proc=api=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def run(n):
  api.command('STEP_INTO');api.wait();api.command(f'RUN_TO {sym[n]//2}');api.wait()
  assert api.command('READ_REGS')['pc']&0x7fff==sym[n]//2,n
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def num(n,size=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,size),'little')
 masks=[]
 for count,mask in mapping['runs']:masks.extend([mask]*count)
 # Include all regular fighters, a mirror, both sides of Shang, hidden fighters,
 # and each endurance round. Each case restarts with frontend-overwritten RAM.
 cases=[(0,6,0),(1,2,0),(3,4,0),(5,5,0),(2,2,0),(8,3,0),(4,8,0),(7,0,0),(1,9,0),(0,1,7),(3,4,8),(6,0,9)]
 for index,(left,right,ladder) in enumerate(cases):
  if index:api.command('LOAD_ROM WAIT '+str(D/'MORTALK1.UZE'))
  run('mk_front_ready');write('mk_game_mode',[1]);write('mk_front_state',[4]);run('mk_loading_ready')
  # The first load caches presentation art; mutate this fixture only after
  # BossEnter, at the subsequent combat load, as a real selection would.
  run('mk_loading_ready')
  fighters=[1 if f==7 else 0 if f==8 else 6 if f==9 else f for f in (left,right)]
  write('mk_roster',[left,right]);write('mk_fighter',fighters);write('mk_game_mode',[0 if ladder else 1]);write('mk_ladder_match',[ladder])
  expected=128|(1<<fighters[0])|(1<<fighters[1])
  if 8 in (left,right):expected=255
  if ladder:
   # Read the actual native reference table (not the loader's reported mask).
   address=sym['mk_endurance_opponents']+(left%7)*6+(ladder-7)*2
   opponents=api.memory('FLASH',address,2)
   expected|=sum(1<<f for f in set(opponents))
  before=api.memory('SPIRAM',0,len(data));start=api.command('READ_REGS')['cycle']
  run('mk_graphics_loaded');graphics_cycles=(api.command('READ_REGS')['cycle']-start)&0xffffffff
  actual_mask=num('mk_load_fighters');assert actual_mask==expected,(left,right,ladder,actual_mask,expected)
  after=api.memory('SPIRAM',0,len(data));loaded=skipped=0
  for sector,mask in enumerate(masks):
   a=sector*512;b=min(a+512,len(data))
   if mask&expected:
    assert after[a:b]==data[a:b],('missing sector',left,right,ladder,sector);loaded+=b-a
   else:
    assert after[a:b]==before[a:b],('unneeded sector transferred',left,right,ladder,sector);skipped+=b-a
  assert loaded==num('mk_load_graphics_bytes',4)==mapping['selected_bytes'][expected&127]
  run('mk_assets_loaded');elapsed=(api.command('READ_REGS')['cycle']-start)&0xffffffff
  a=audio_meta['cues_disk'];n=audio_meta['cues_bytes']
  assert api.memory('SPIRAM',audio_meta['cues_slot'],n)==audio_data[a:a+n],('combat sound cache',left,right,ladder)
  for ident in audio_meta.get('resident_clip_ids',[]):
   clip=audio_meta['clips'][ident];a=clip['disk_offset'];n=clip['bytes']
   assert api.memory('SPIRAM',clip['offset'],n)==audio_data[a:a+n],('permanent sound clip',left,right,ladder,ident)
  a=audio_meta['effect_table_disk'];n=audio_meta['effect_record_bytes']*len(audio_meta['clips'])
  assert api.memory('SPIRAM',audio_meta['effect_table_address'],n)==audio_data[a:a+n],('sound descriptor table',left,right,ladder)
  if left<7 and right<7:
   bundle_id=49+left*3+ladder-7 if ladder else left*7+right
   bundle=json.loads((O/'fatal-cache.json').read_text())['bundles'][bundle_id]
   with (O/'FATAL.DAT').open('rb') as f:f.seek(bundle['offset']);cached=f.read(bundle['bytes'])
   pages=struct.unpack('<'+'H'*(len(cached)//512),api.memory('SPIRAM',63*65536+16384,len(cached)//256))
   final=api.memory('SPIRAM',0,len(data))
   for page,sector in enumerate(pages):
    assert not masks[sector]&expected,('fatal cache overwrites fighter',sector)
    assert final[sector*512:sector*512+512]==cached[page*512:page*512+512],('fatal cache data',bundle_id,page)
   for sector,mask in enumerate(masks):
    if mask&expected:assert final[sector*512:min(sector*512+512,len(data))]==data[sector*512:min(sector*512+512,len(data))]
  run('mk_presented');assert num('walk_error')==0
  case=dict(fighters=[left,right],ladder=ladder,mask=expected,loaded_bytes=loaded,skipped_bytes=skipped,graphics_and_setup_seconds=graphics_cycles/28636360,match_load_seconds=elapsed/28636360)
  report['cases'].append(case);print(case,flush=True)
 report['passed']=True;report['all_selected_bytes_verified']=True;report['skipped_bytes_unchanged']=True;report['fatal_cache_verified']=True;report['combat_sound_cache_verified']=True
 (O/'fighter-loading-checks.json').write_text(json.dumps(report,indent=2))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)

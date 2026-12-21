"""Replay Ultimate, wait for ending music, then restart through the actual player menu."""
from pathlib import Path
import argparse,ctypes as C,hashlib,json,os,struct,subprocess,time
from PIL import Image
os.environ.update(MM_WORLD_BLACK='1',MM_WORLD_HAZARD40='1',MM_TERRAIN_READY='1',MM_CAMPAIGN_BANNERS='1',MM_ACTOR_PAIR_ART='1',MM_HAZARD40_ART='1')
from marble_effects_reference_v1 import reference
from marble_complete_console_v1 import Console
import marble_online_picture_v1 as picture
from marble_effects_hud_v1 import overlay
import raster_compare_mode3_176_v1 as raster176
import raster_compare_mode3_160_v1 as raster160
import raster_compare_mode3_152_v1 as raster152
import raster_compare_mode3_144_v1 as raster144
import raster_compare_mode3_140_v1 as raster140
import raster_compare_mode3_192_v2 as raster192
HEIGHT=int(os.environ.get('MM_VIEW_HEIGHT','192'));raster={140:raster140,144:raster144,152:raster152,160:raster160,176:raster176,192:raster192}[HEIGHT]
def view_top(s):return s.camera+min(s.camera,(192-HEIGHT)//2)
ROOT=Path(__file__).resolve().parents[1];PROJECT=ROOT/os.environ.get('MM_ONLINE_PROJECT','experiments/online_v1')
def symbols(course):return {v[2]:int(v[0],16)&65535 for line in subprocess.check_output(['avr-nm',str(PROJECT/f'build/course-{course}/MarbleMadness.elf')],text=True).splitlines()if len(v:=line.split())==3}
def boot(c,course,count,first):
 c.run('mm_manager_begin');c.cmd('SET_INPUT 0 0 100000');c.run('mm_direct_menu_wait')
 select=(0,128,16,32,256,1)[course];delta=-1 if course==2 else 1 if course in(1,3)else 0
 before=(count-delta-1)%3+1
 if before!=2:
  c.cmd(f'SET_INPUT 0 {16 if before==1 else 32} 100000')
  for _ in range(3):c.run('ReadJoypad');c.run('mm_direct_menu_wait')
  c.cmd('SET_INPUT 0 0 100000')
  for _ in range(2):c.run('ReadJoypad');c.run('mm_direct_menu_wait')
 c.cmd(f'SET_INPUT 0 {select|4|8 if course else 8} 100000');c.run('mm_manager_ready')
 assert c.number('direct_campaign_target')==course and c.number('direct_players')==count and not c.number('direct_online')
 c.sym['request']=0xf030;c.run('request');c.sym=symbols(course)
 for seat in range(2):c.cmd(f'SET_INPUT {seat} {first[seat]} 100000')
 c.run('main');c.run('mm_direct_boot_end');assert not c.number('direct_load_status')and c.number('direct_live_enabled')and not c.number('direct_arena')
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--course',type=int,required=True);p.add_argument('--players',type=int,choices=(1,2),required=True);p.add_argument('--inputs',required=True);p.add_argument('--out',required=True);p.add_argument('--stop-after',type=int);p.add_argument('--capacity-diagnostic',action='store_true');p.add_argument('--allow-timeout',action='store_true');a=p.parse_args();out=ROOT/a.out;assert not out.exists();out.mkdir(parents=True)
 game=json.loads((ROOT/os.environ.get('MM_ONLINE_GAME','build/marble-online-v1/results.json')).read_text());inputs=json.loads((ROOT/a.inputs).read_text());inputs=inputs[:a.stop_after]if a.stop_after else inputs;w=reference();w._loads=iter([int.from_bytes(os.urandom(4),'little')]);w.SOURCES.append('build/marble-viewport192-v4-silly600/confirmed_stage.c');lib=w.load();lib.CampaignHostLoad(str(ROOT/f'build/campaign-terrain/course-{a.course}.mht4').encode());s=w.Simulation();assert lib.SimInitCourse(C.byref(s),a.course,a.players)
 vectors=[bytes(s)]
 for pair in inputs:lib.SimCampaignStep(C.byref(s),(C.c_uint16*2)(*pair));vectors.append(bytes(s))
 if not a.stop_after:
  if a.allow_timeout:assert any(p.falling&128 for p in s.player[:a.players])and all(p.falling&192 for p in s.player[:a.players]),'Host match needs a winner and all players done'
  else:assert all(p.falling&128 for p in s.player[:a.players]),'Host route must finish all admitted players'
 assert lib.CampaignHostLoad(str(ROOT/f'build/campaign-terrain/course-{a.course}.mht4').encode());s=w.Simulation();assert lib.SimInitCourse(C.byref(s),a.course,a.players)
 c=None;error=None;rows=[];pictures=[];minimum=4096;timing_violations=[];last_missed=0
 slots=game['courses'][a.course]['ram_tile_slots'];blob=(ROOT/game['rom']).read_bytes();base=561152+a.course*61952;flash=blob[base+512:base+61952];lookup=(PROJECT/f'assets/course-{a.course}/direct_pair_colors.bin').read_bytes();cut=json.loads((PROJECT/f'assets/course-{a.course}/manifest.json').read_text())['bank_cut'];palette=picture.embedded_palette(a.course)
 def canonical(mem=None):
  if mem is None:mem=c.memory(0,4096)
  return mem[c.sym['game']:c.sym['game']+131]+c.read('SPIRAM',0xc9c0+224*mem[c.sym['mm_world_live']],221)
 def pixels(mem):
  rgb=bytearray(224*HEIGHT);top=view_top(s);fine=top&7
  for y in range(HEIGHT):
   row=(y+fine)//8;line=(y+fine)&7;bank=c.sym['direct_background_upper'if(top//8+row)<cut else'direct_background_lower']
   for x in range(28):
    tile=mem[c.sym['vram']+row*28+x]
    if tile<slots:
     at=c.sym['ram_tiles']+tile*32+line*4;raw=bytes(v for code in mem[at:at+4]for v in mem[c.sym['direct_pair_lut']+code:c.sym['direct_pair_lut']+code+2])
    else:
     at=bank+(tile-slots)*32+line*4;raw=bytes(lookup[code+k]for code in flash[at:at+4]for k in(0,1))
    rgb[y*224+x*8:y*224+x*8+8]=raw
  image=picture.background(s).crop((0,top,224,top+HEIGHT));expected=bytearray(round(r*7/255)|(round(g*7/255)<<3)|(round(b*3/255)<<6)for r,g,b in image.getdata())
  for(x,y),index in picture.practice_pixels(s,top,0,True,lib).items():
   if y<HEIGHT:expected[y*224+x]=palette[index]
  assert rgb==expected,('composite pixels',s.frame,sum(a!=b for a,b in zip(rgb,expected)))
  display=bytearray(overlay(bytes(rgb),s))
  if a.players==1:
   for y in range(7):display[y*224+200:y*224+216]=bytes(16)
  return bytes(display)
 try:
  c=Console(out,game);boot(c,a.course,a.players,inputs[0]);assert canonical()==vectors[0]
  c.cmd(f'SET_INPUT 0 {inputs[0][0]} 100000');c.cmd(f'SET_INPUT 1 {inputs[0][1]} 100000');begin=c.run('mm_direct_field_begin');sp=c.cmd('READ_REGS')['sp'];c.poison_stack(sp)
  for tick,pair in enumerate(inputs):
   if tick+1<len(inputs):
    for seat in range(2):c.cmd(f'SET_INPUT {seat} {inputs[tick+1][seat]} 100000')
   # The first field's inputs were latched by the preceding VSync. Later
   # inputs are queued at the previous field end below.
   if tick==int(os.environ.get('MM_RACE_SNAPSHOT_TICK','-1')):
    c.run('MmDirectRender')
    (out/'render-entry-sram.bin').write_bytes(c.memory(0,4096))
    (out/'render-entry-symbols.json').write_text(json.dumps(c.sym,sort_keys=True)+'\n')
   marks=[c.run(fn)['cycle']for fn in('MmAudioFrame','MmDirectBuildScene','MmDirectRender','MmDirectHud')]if tick==int(os.environ.get('MM_RACE_PROFILE_TICK','-1'))else []
   end=c.run('mm_direct_field_end');
   if marks:print('PARTS',tick,[(b-a)&0xffffffff for a,b in zip([begin['cycle'],*marks],[*marks,end['cycle']])],flush=True)
   mem=c.memory(0,4096);actual=canonical(mem);lib.SimCampaignStep(C.byref(s),(C.c_uint16*2)(*pair));assert bytes(s)==vectors[tick+1];assert actual==bytes(s),('canonical state',tick,next((i for i,(x,y)in enumerate(zip(actual,bytes(s)))if x!=y),None))
   number=lambda n,size=1:int.from_bytes(mem[c.sym[n]:c.sym[n]+size],'little');status=[number(n,2 if n=='direct_missed'else 1)for n in('direct_missed','direct_overflow','direct_scene_error','mm_terrain_status')];
   field_missed=status[0]!=last_missed
   if field_missed:timing_violations.append(dict(frame=s.frame,missed=status[0]));last_missed=status[0]
   assert not any(status[1:])and(a.capacity_diagnostic or not status[0]),('race status',tick,status)
   free=bytes(mem[at&4095]for at in range(c.sym['_end'],sp));room=next((i for i,v in enumerate(free)if v!=165),len(free));minimum=min(minimum,room);assert room>=64,('stack headroom',tick,room)
   if (tick+1<len(inputs)or a.stop_after)and not os.environ.get('MM_RACE_PROFILE_TICK'):image=pixels(mem)
   rows.append(dict(frame=s.frame,tiles=number('direct_used'),cycles=(end['cycle']-begin['cycle'])&0xffffffff,unused_stack=room,canonical_sha256=hashlib.sha256(actual).hexdigest()))
   begin=c.run('mm_direct_field_begin')
   if (tick+1<len(inputs)or a.stop_after)and (tick%120==0 or str(s.frame)in os.environ.get('MM_RACE_SCREEN_FRAMES','').split(','))and not os.environ.get('MM_RACE_PROFILE_TICK'):
    if field_missed:pictures.append(dict(frame=s.frame,skipped=True,reason='overrun changed raster capture phase'))
    else:
     path=out/f'frame-{s.frame}.bmp';c.cmd('SCREENSHOT '+str(path));reference_image=Image.frombytes('RGB',(224,HEIGHT),bytes(z for v in image for z in((v&7)*255//7,((v>>3)&7)*255//7,((v>>6)&3)*255//3)));actual_image=Image.open(path).convert('RGB');errors,fit=raster.compare(actual_image,reference_image)
     if errors:reference_image.save(path.with_name(path.stem+'-expected.png'))
     assert not errors,('raster pixels',s.frame,errors);raster.crop(actual_image,fit).save(path.with_suffix('.png'));pictures.append(dict(frame=s.frame,errors=errors))
   if(tick+1)%240==0:print('RACE',a.course,a.players,tick+1,'/',len(inputs),'tiles',rows[-1]['tiles'],'stack',minimum,flush=True)
  if not a.stop_after:assert c.number('direct_results')
  assert a.course==5 and a.players==1 and not a.stop_after
  terminal=canonical()
  for _ in range(50):
   c.cmd('RUN_FRAMES 8');deadline=time.monotonic()+60
   while not c.cmd('GET_STATE')['paused']:assert time.monotonic()<deadline;time.sleep(.002)
   c.run('mm_direct_field_begin')
   if c.number('tag')==56:break
  assert canonical()==terminal and c.number('tag')==56 and not c.number('driver_fault')
  c.cmd('SCREENSHOT '+str(out/'ending.bmp'))
  c.cmd('SET_INPUT 0 0 100000');c.cmd('SET_INPUT 1 0 100000')
  for _ in range(2):c.run('mm_direct_field_end');c.run('mm_direct_field_begin')
  c.cmd('SET_INPUT 0 8 100000');c.run('MmCampaignLeave')
  c.sym['request']=0xf030;c.run('request')
  from marble_test_console_v1 import symbols as image_symbols
  c.sym=image_symbols(PROJECT,'manager');c.cmd('SET_INPUT 0 0 100000');c.run('main');c.run('mm_direct_menu_wait')
  assert not c.number('direct_online') and c.number('direct_campaign_target')==0
  c.cmd('SCREENSHOT '+str(out/'restart-player-menu.bmp'))
  c.cmd('SET_INPUT 0 16 100000')
  for _ in range(3):c.run('ReadJoypad');c.run('mm_direct_menu_wait')
  c.cmd('SET_INPUT 0 0 100000')
  for _ in range(2):c.run('ReadJoypad');c.run('mm_direct_menu_wait')
  c.cmd('SET_INPUT 0 8 100000');c.run('mm_manager_ready');assert c.number('direct_players')==1
  c.sym['request']=0xf030;c.run('request');c.sym=image_symbols(PROJECT,'course-0')
  c.cmd('SET_INPUT 0 0 100000');c.run('main');c.run('mm_direct_boot_end')
  assert lib.CampaignHostLoad(str(ROOT/'build/campaign-terrain/course-0.mht4').encode())
  fresh=w.Simulation();assert lib.SimInitCourse(C.byref(fresh),0,1)
  assert canonical()==bytes(fresh) and not c.number('direct_load_status')
  print('PASS actual ending, results-to-player-menu and fresh Practice restart',flush=True)
  c.cmd('SCREENSHOT '+str(out/'results.bmp'));assert sorted(p.name for p in c.card.iterdir())==['MarbleMadness.uze']
 except BaseException as e:
  error=repr(e)
  if c:(out/'failed-state.bin').write_bytes(canonical());(out/'failed-sram.bin').write_bytes(c.memory(0,4096));c.cmd('SCREENSHOT '+str(out/'failure.bmp'))
  raise
 finally:
  if c:c.close()
  bindings=set(w.SOURCES)|set(picture.native_scene_sources([a.course]))|{'tools/check_marble_ultimate_restart_v1.py','tools/marble_online_picture_v1.py','tools/marble_effects_reference_v1.py','tools/marble_effects_hud_v1.py',str(Path(raster.__file__).relative_to(ROOT))}
  reference_sha256={name:hashlib.sha256((ROOT/name).read_bytes()).hexdigest()for name in sorted(bindings)}
  result=dict(reference_source_sha256=reference_sha256,passed=error is None and not timing_violations,functional_passed=error is None,timing_passed=not timing_violations,timing_violations=timing_violations,completed_race=error is None and not bool(a.stop_after),ending_and_menu_restart_passed=error is None,capacity_diagnostic=a.capacity_diagnostic,error=error,scope=__doc__,height=HEIGHT,profiling=bool(os.environ.get('MM_RACE_PROFILE_TICK')),rom_sha256=game['sha256'],emulator_sha256=hashlib.sha256((ROOT/'build/marble-complete-v1-emulator/cuzebox').read_bytes()).hexdigest(),course=a.course,players=a.players,allow_timeout=a.allow_timeout,outcome=[dict(finished=bool(p.falling&128),timed_out=bool(p.falling&64))for p in s.player[:a.players]],actual_controller_input=True,state_injected=False,single_uze=True,minimum_unused_stack=minimum,frames=rows,pictures=pictures,inputs_sha256=hashlib.sha256((ROOT/a.inputs).read_bytes()).hexdigest());(out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
if __name__=='__main__':main()

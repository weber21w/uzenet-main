"""Full-kernel combat, screenshot, music, stack and deadline regression."""
import json,time
from pathlib import Path
from PIL import Image
from test_scanout import symbols
from room_pack import read_pack
from export_ladx import rgb_dac
ROOT=Path(__file__).resolve().parents[1]

def check(api,out):
 s=symbols('combat');fixture=json.loads((out/'fixture.json').read_text());asset=(out/'COMBAT.DAT').read_bytes();off=fixture['offsets']
 def read(n,size=1):return int.from_bytes(api.memory('SRAM',s[n],size),'little')
 def write(n,values,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,values)))
 def actors():return [list(api.memory('SRAM',s['actors']+i*6,6)) for i in range(5)]
 def state():return {n:read(n,2 if n in ('live_updates','live_frames','hits','kills','damage','animation_updates') else 1) for n in ('live_enabled','live_error','live_missed','live_count','live_peak','live_updates','live_frames','hits','kills','damage','animation_updates')}
 def press(mask,n=2):
  api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+4)
  assert not read('live_error'),dict(input=mask,frames=n,tick=read('game_tick',2),actors=actors(),state=state())
 def pause(value):write('combat_pause',[value]);api.frames(3)
 def run_to(name):
  api.command(f'RUN_TO {s[name]//2}')
  for _ in range(300):
   st=api.command('RUN_STATUS')
   if st['paused'] and not st['run_target_active']:return api.command('READ_REGS')['cycle']
   time.sleep(.005)
  raise TimeoutError(name)
 pictures=[]
 def picture(label):
  assert not read('live_error'),dict(picture=label,state=state())
  assert read('combat_pause')==1
  api.frames(3);units=actors();phase=read('anim_phase');pack=read_pack((ROOT/'default/rooms/packs'/f'{fixture["room"]}.RPK').read_bytes())
  refs=pack['refs'].copy()
  for when,patches in pack['events']:
   if when<=phase*16:
    for c,r in patches:refs[c]=r
  parts=pack['parts'];pal=asset[off['PALETTES']:off['PALETTES']+32];expected=[];priority=[]
  hud=bytearray(asset[320*32:360*32]);hp=units[0][3];money=read('rupees')
  for i in range(3):
   typ=0 if hp>=i*2+2 else 1 if hp==i*2+1 else 2
   hud[(13+i)*32:(14+i)*32]=asset[off['HEARTS']+typ*32:off['HEARTS']+(typ+1)*32]
  for cell,digit in zip((30,31,32),(money//100,money//10%10,money%10)):
   hud[cell*32:(cell+1)*32]=asset[off['DIGITS']+digit*32:off['DIGITS']+(digit+1)*32]
  for y in range(144):
   for x in range(160):
    cell=y//8*20+x//8
    if y<128:
     b=parts['background'][refs[cell]+y%8*2+x%8//4];color=(b>>(6-2*(x%4)))&3;attr=parts['attributes'][cell]
    else:
     b=hud[(cell-320)*32+y%8*4+x%8//2];color=(b>>(0 if x&1 else 4))&15;attr=7
    expected.append(pal[(attr&7)*4+color]);priority.append(bool(y<128 and color and attr&128))
  def overlay(x,y,graphic,palette):
   pixels=fixture['sprites'][graphic]
   for py in range(16):
    for px in range(16):
     c=pixels[py*16+px];index=(y+py)*160+x+px
     if c and not priority[index]:expected[index]=fixture['actor_palettes'][palette*4+c]
  for x,y,d,hp,stun,frame in units[1:]:
   if hp:overlay(x,y,8+frame,1)
  x,y,d,hp,stun,frame=units[0]
  if hp and not read('invincible')&4:overlay(x,y,d*2+frame,0)
  if read('attack'):
   dx=(0,0,-1,1)[d];dy=(1,-1,0,0)[d]
   overlay(max(0,min(144,x+dx*12)),max(0,min(112,y+dy*12)),10+d,0)
  path=out/f'{label}.bmp';api.screenshot(path);raw=Image.open(path).convert('RGB')
  actual=[raw.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(144) for x in range(160)]
  desired=[rgb_dac(c) for c in expected]
  im=Image.new('RGB',(160,144));im.putdata(actual);im.resize((480,432),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
  errors=sum(a!=b for a,b in zip(actual,desired))
  if errors:
   im.putdata(desired);im.resize((480,432),Image.Resampling.NEAREST).save(out/f'{label}-expected.png')
   (out/'pixel-errors.json').write_text(json.dumps([(i%160,i//160,a,b) for i,(a,b) in enumerate(zip(actual,desired)) if a!=b]))
  assert not errors,(label,errors)
  pictures.append(dict(name=label,pixels=23040,phase=phase,health=units[0][3],rupees=money))
  print(label,'23040 actual video pixels verified',flush=True)

 api.frames(120);assert read('live_enabled')==1 and read('live_error')==0,state()
 guard_start=s['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
 assert guard_end-guard_start>=64,(guard_start,guard_end)
 for a in range(guard_start,guard_end,64):api.command(f'WRITE_MEM SRAM {a} '+' '.join(['165']*min(64,guard_end-a)))
 pause(1);write('combat_stress',[1]);write('invincible',[0])
 for i,a in enumerate(actors()):
  # Force unaligned sprites without pushing a boundary actor outside the
  # renderer's valid 16x16 origin range (x<=144, y<=112).
  a[0]=min(a[0]|1,143);a[1]=min(a[1]|1,111);a[3]=6 if i==0 else 2;write('actors',a,i*6)
 write('hud_dirty',[1])
 pause(0)
 api.command('QUEUE_INPUT 0 '+' '.join(['1 1 0 15']*16))
 timing=[]
 for i in range(256):
  begin=run_to('combat_prepare_begin');tick=read('game_tick',2);before=read('live_missed')
  end=run_to('combat_prepare_end');deadline=run_to('live_render')
  timing.append(dict(tick=tick,cycles=(end-begin)&0xFFFFFFFF,budget=(deadline-begin)&0xFFFFFFFF,missed=(read('live_missed')-before)&255,tiles=read('live_count'),attack=read('attack')))
 (out/'timing.json').write_text(json.dumps(timing,indent=2));worst=max(timing,key=lambda r:r['cycles']);print('worst',worst,flush=True)
 assert not read('live_error') and not read('live_missed'),state()
 assert max(t['tiles'] for t in timing)>=40
 assert all(t['cycles']<t['budget']<220000 for t in timing),worst
 first=state();api.frames(512);last=state();assert 511<=last['live_updates']-first['live_updates']<=513,(first,last)
 assert not last['live_missed'] and not last['live_error'],last
 press(1,1);pause(1);picture('combat')
 pause(0);api.frames(18);pause(1);picture('water')
 # Collision uses the original physical-object flags, independent of graphics.
 pause(0);press(8);api.frames(20);press(128,12);assert actors()[0][0]>104
 press(64,100);assert actors()[0][0]==93,actors()[0]
 pause(1);picture('collision')
 # Isolate a deterministic sword target and exercise real damage/defeat code.
 write('combat_stress',[0]);write('invincible',[0]);write('attack',[0])
 write('actors',[105,81,3,6,0,0])
 write('actors',[117,81,0,2,0,0],6)
 for i in range(2,5):write('actors',[0],i*6+3)
 pause(0);oldhits=read('hits',2);press(1,1);assert read('hits',2)>oldhits,state()
 api.frames(22);oldkills=read('kills',2);press(1,1);assert read('kills',2)==oldkills+1,state()
 pause(1);picture('defeat');assert read('rupees')==1
 # Contact damage, invulnerability and a visible heart change.
 a=actors()[0];write('attack',[0]);write('invincible',[0]);write('actors',[a[0]+3,a[1],0,2,0,0],6)
 oldhp=a[3];pause(0);api.frames(2);assert actors()[0][3]==oldhp-1,actors()
 hp=actors()[0][3];api.frames(20);assert actors()[0][3]==hp
 pause(1);picture('damage')
 # Death and restart must clear old sprites and restore the three-heart HUD.
 write('actors',[1],3);write('invincible',[0]);a=actors()[0];write('actors',[a[0]+3,a[1],0,2,0,0],6)
 pause(0);api.frames(3);assert actors()[0][3]==0,actors()
 pause(1);picture('death');pause(0);press(8);assert actors()[0][3]==6 and all(a[3]==2 for a in actors()[1:])
 pause(1);picture('restart')
 final=state();assert not final['live_error'] and not final['live_missed'],final
 guard=api.memory('SRAM',guard_start,guard_end-guard_start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
 assert untouched>=64,('Stack guard',untouched)
 report=dict(passed=True,timed_frames=len(timing),cadence_frames=512,worst=worst,minimum_margin_cycles=min(t['budget']-t['cycles'] for t in timing),
  peak_tiles=final['live_peak'],pixels_verified=sum(p['pixels'] for p in pictures),pictures=pictures,final=final,
  music_writes=read('GbStreamWrites',4),music_source_frames=read('GbStreamFrameIndex',4),stack_guard_untouched_bytes=untouched,
  limitation='Representative native AI/combat, two OBJ palettes; emulator proof, not full-game or physical-hardware validation.')
 assert report['music_writes']>100 and report['music_source_frames']>100
 report['music_underruns']=read('music_underruns',2)
 assert not report['music_underruns'],report['music_underruns']
 (out/'results.json').write_text(json.dumps(report,indent=2));return report

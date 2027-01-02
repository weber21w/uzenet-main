"""Independent forming objects, shared shot mirroring and framebuffer history."""
import json,os,re,struct
import numpy as np
from native_picture import asset_dir
from native_fixture import Scene
from check_sprite_cache import shot_cache
from source_projectiles import phase as flight_phase

def exercise(api,symbols,reset):
 out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();cases=[]
 programs=json.loads((out/'forming.json').read_text())['programs'];graphics=json.loads((out/'psx.json').read_text())['fighters']
 roots=int(re.search(r'#define PSX_SHOT_ROOTS (\d+)',(out/'psx_special_assets.h').read_text())[1])
 shots={q['engine_slot']:q for q in json.loads((out/'specials.json').read_text())['projectiles']}
 smoke=os.environ.get('UMK3_FORMING_SMOKE')=='1'
 def raw(n,c=2):return s.raw(n,c)
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def unpack(a,w,h):
  b=np.frombuffer(bank[a:a+w*h//2],np.uint8).reshape(h,w//2)
  return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
 def overlay(dst,image,x,y):
  h,w=image.shape;l=max(0,x);r=min(160,x+w);t=max(15,y);b=min(126,y+h)
  if l>=r or t>=b:return
  src=image[t-y:b-y,l-x:r-x];target=dst[t:b,l:r];target[src!=0]=src[src!=0]
 def compare(drawn,r,p,age,face,extra):
  if 'freeze_draw_count' in symbols:assert raw('freeze_draw_count',1)==b'\0','Unisolated native foreground effect'
  expected=s.background().copy();cached,xs,ys=shot_cache(s);flags=raw('shot_draw_flip',5)
  pose=r['program']['poses'][age] if age<len(r['program']['poses']) else None;slot=p+2
  if pose is None:assert cached[slot*6+5]==0,(r['program']['kind'],p,age,'forming object survived native delete')
  else:
   q=r['pictures'][str(pose)];assert struct.unpack_from('<IBB',cached,slot*6)==(q['offset'],q['width'],q['height']),(r['program']['kind'],p,age,'wrong source forming picture')
   x=drawn.signed('mk_cast_x',p);y=drawn.signed('mk_cast_y',p);dx,dy=q['origin'];camera=drawn.camera()>>16
   px=((x-camera+(-dx-q['width']*2 if face else dx))>>1)&~1;py=114+int(y*2/3)+dy
   assert (xs[slot],ys[slot],flags[slot]&1)==(px,py,face),('saved native slave root/facing',p,age,xs[slot],ys[slot],px,py)
  # Frozen copies use the inherited remap and stay behind both actors.
  ice=np.asarray([0,1,*([3]*13),15],np.uint8)
  for n in (2,3,4):
   a,w,h=struct.unpack_from('<IBB',cached,n*6)
   if h and flags[n]&2:
    im=unpack(a,w,h);overlay(expected,ice[im[:,::-1] if flags[n]&1 else im],xs[n],ys[n])
  for n in s.draw_order():
   w,h=raw('draw_width')[n],raw('draw_height')[n];a=struct.unpack('<II',raw('draw_address',8))[n]
   if not h:continue
   im=unpack(a,w,h)
   if raw('flip')[n]:im=im[:,::-1]
   if raw('draw_frozen',1)[0]&(1<<n):im=ice[im]
   overlay(expected,im,struct.unpack('<hh',raw('draw_x',4))[n],raw('draw_y')[n])
  for n in range(5):
   a,w,h=struct.unpack_from('<IBB',cached,n*6)
   if not h or flags[n]&2:continue
   im=unpack(a,w,h)
   if flags[n]&1:im=im[:,::-1]
   overlay(expected,im,xs[n],ys[n])
  pixels=np.frombuffer(api.memory('SPIRAM',raw('walk_front',1)[0]*65536,10240),np.uint8).reshape(128,80)
  actual=np.stack((pixels>>4,pixels&15),axis=-1).reshape(128,160)
  if not np.array_equal(actual[15:126],expected[15:126]):
   np.savez(out/'forming-view-diff.npz',actual=actual,expected=expected,cached=np.frombuffer(cached,np.uint8),xs=xs,ys=ys,flags=list(flags),snapshot=np.frombuffer(drawn.memory,np.uint8))
  assert np.array_equal(actual[15:126],expected[15:126]),(r['program']['kind'],p,age,face,extra,'full pixels/history',int(np.count_nonzero(actual[15:126]!=expected[15:126])))
  # Both old free projectiles remain distinct from the new forming object.
  assert cached[5] and cached[11],'forming draw displaced a free projectile'
  if extra=='bombs':assert all(cached[n*6+5] for n in range(5)),'fifth live object was dropped'
 def setup(r,p,face,age,extra):
  # Injected clones can contact actors between captures. Isolate this
  # forming-object oracle from the independently tested foreground bursts.
  if 'mk_freeze_count' in symbols:s.store('mk_freeze_count',[0])
  f=(1,2,3,5)[r['slot']];t=1-p;camera=s.camera()>>16
  fighters=[f,f];fighters[t]=4 if extra=='bombs' else 2 if extra=='clone' else f
  s.store('mk_fighter',fighters);s.store('mk_roster',fighters);s.store('mk_action',[11 if n==p else 0 for n in (0,1)])
  # Keep snapshot drawing separate from earlier fixtures' combat/round cues.
  s.store('mk_round_state',[0]);s.store('mk_round_tick',[0,0]);s.store('mk_damage',bytes(4));s.store('mk_hits',bytes(4));s.store('mk_no_combos',[1]);s.store('mk_combo_message_age',[0]);s.store('mk_banner',[0]);s.store('mk_banner_slide',[0]);s.store('mk_match_done',[0])
  s.store('mk_action_tick',[age+1 if n==p else 0 for n in (0,1)]);s.store('mk_strike_kind',[{'sky':17,'air':16,'low':12}.get(r['program']['kind'],0) if n==p else 0 for n in (0,1)])
  s.store('cast_rule',bytes(12));s.store('mk_prop_ready',[0,0]);s.store('mk_reaction',[0,0]);s.store('mk_blood_age',[0,0]);s.store('sky_break',[0,0]);s.store('attack_facing',[face if n==p else face^1 for n in (0,1)]);s.store('mk_front_player',[p])
  s.store('mk_cast_x',struct.pack('<hh',camera+90,camera+235));s.store('mk_cast_y',struct.pack('<hh',-95,-55))
  s.store('mk_projectile',[2,2]);s.store('mk_projectile_age',[7,10]);s.store('mk_projectile_flip',[0,1]);s.store('mk_projectile_x',struct.pack('<hh',camera+70,camera+255));s.store('mk_projectile_y',struct.pack('<hh',-55,-35))
  s.store('mk_clone',bytes(24));s.store('mk_bomb',bytes(22))
  if r['program']['kind']=='air':
   meta=json.loads((out/'reactions.json').read_text())['fighters'][3];body=struct.unpack_from('<H',bank,r['frames']+age*2)[0]&32767
   frames=bytearray(raw('prop_frame',32));struct.pack_into('<HihHhHH',frames,p*16,body,0,0,0,0,0,body);s.store('prop_frame',frames)
   rules=bytearray(raw('prop_rule',16));rule=json.loads((out/'air-cast.json').read_text())['rules'][0];struct.pack_into('<IBBBB',rules,p*8,*rule);s.store('prop_rule',rules);s.store('mk_prop_ready',[1 if n==p else 0 for n in (0,1)])
  if extra=='bombs':s.store('mk_bomb',b''.join(struct.pack('<hhHHBBB',camera+x,y,63001,100,13,flip|(t<<1),0) for x,y,flip in ((130,-70,0),(190,-25,1))))
  if extra=='clone':
   clones=bytearray(24);struct.pack_into('<iiHBB',clones,t*12,(camera+160)<<16,0,5|(t<<15),12,0);s.store('mk_clone',clones)
 for r in programs:
  f=(1,2,3,5)[r['slot']];changes=[i for i,v in enumerate(r['program']['poses']) if not i or v!=r['program']['poses'][i-1]]+[r['program']['delete']]
  ages=changes if not smoke else [next(i for i,v in enumerate(r['program']['poses']) if v),r['program']['delete']]
  for p in ((0,) if smoke else (0,1)):
   for face in ((0,) if smoke else (0,1)):
    reset(f);s.store('__bss_end',[165]*16)
    for age in ages:
     for history in (0,1):
      drawn=s.capture(lambda:setup(r,p,face,age,'none'));compare(drawn,r,p,age,face,'none')
      cases.append(dict(test='all source forming transitions, older free shots and both histories',kind=r['program']['kind'],player=p,face=face,age=age,history=history))
  print('Forming source pictures and free-shot coexistence passed:',r['program']['kind'],flush=True)
 # These are reachable maximum-capacity combinations for the fixed roster.
 for extra in ('bombs','clone'):
  r=next(r for r in programs if r['program']['kind']=='high')
  for p in (0,1):
   reset(5);s.store('__bss_end',[165]*16)
   for age in (16,20,24,28):
    for history in (0,1):
     drawn=s.capture(lambda:setup(r,p,1,age,extra));compare(drawn,r,p,age,1,extra if age<28 else 'none')
     cases.append(dict(test='formed dragon with two old shots and two bombs or a frozen copy',extra=extra,player=p,age=age,history=history))
 assert raw('__bss_end',16)==bytes([165])*16,'forming/mirror drawing overwrote stack reserve'
 return dict(passed=True,cases=cases,smoke=smoke,scope='Injected source-visible object snapshots and complete rendered pixels; command/process timing is checked separately.',stack_guard_bytes=16)

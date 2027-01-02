"""Native vertical projection must not wrap its clipped-row count at256."""
import json,struct
from native_fixture import Scene
from native_picture import Pictures,asset_dir

def exercise(api,symbols,reset):
 out=asset_dir();s=Scene(api,symbols);pic=Pictures(out);meta=json.loads((out/'psx.json').read_text());cases=[]
 for fighter in (2,1,3,5,6,4,7,8):
  reset(fighter);pose=pic.animation(fighter,0)[0];directory=next(f['directory'] for f in meta['fighters'] if f['engine_slot']==fighter)
  address,width,_,height,dy=struct.unpack_from('<IBbBb',pic.bank,directory+pose*8)
  for player in (0,1):
   for facing in (0,1):
    for y in (-450,-500,-768,-1000,-300,-180,-120,-50,0,50,500):
     def setup():
      s.store('mk_action',[14,14]);s.store('mk_stun',[250,250]);s.store('mk_reaction',[0,0]);s.store('react_edge',[32,32]);s.store('mk_prop_ready',[0,0]);s.store('mk_native_jump',[0,0]);s.store('mk_blood_age',[0,0]);s.store('mk_projectile',[0,0]);s.store('sky_break',[0,0]);s.store('mk_clone',bytes(24));s.store('mk_bomb',bytes(22));s.store('frozen_pose',struct.pack('<HH',pose,pose));s.store('mk_prop_y',struct.pack('<hh',*[y if p==player else 0 for p in (0,1)]));s.store('attack_facing',[facing,1-facing]);s.store('mk_round_state',[0]);s.store('mk_round_tick',[0,0]);s.store('mk_damage',bytes(4));s.store('mk_hits',bytes(4));s.store('mk_banner',[0]);s.store('mk_combo_message_age',[0]);s.store('mk_no_combos',[1])
     s.capture(setup)
     top=38+dy+int(y*2/3);clipped=min(max(15-top,0),height);expected_y=min(max(top,15),126);expected_height=min(height-clipped,126-expected_y)
     got=(s.raw('draw_y',2)[player],s.raw('draw_height',2)[player],struct.unpack('<II',s.raw('draw_address',8))[player])
     # These cases intentionally capture frozen actors. The cached renderer
     # keeps the original pitch/row projection but reads the independently
     # shaded picture in its actor-specific bank63 slot.
     base=0x3f8000+(player<<12) if 'mk_ice_keys' in symbols else address
     wanted=(expected_y,expected_height,base+clipped*(width//2))
     assert got==wanted,(fighter,player,facing,y,'source bitmap clipping/projection',got,wanted,top,height)
     if 'mk_ice_keys' in symbols:
      ice=[0,1,*([3]*13),15]
      source=pic.bank[address:address+width//2*height]
      shaded=bytes((ice[b>>4]<<4)|ice[b&15] for b in source)
      assert api.memory('SPIRAM',base,len(shaded))==shaded,('Frozen clipped picture differs from native source',fighter,player,facing,y)
     cases.append(dict(fighter=fighter,player=player,facing=facing,native_y=y,expected_height=expected_height))
 return dict(passed=True,cases=cases,frozen_cache_bytes_checked='mk_ice_keys' in symbols,scope='Actual Prepare snapshots of native body descriptors, signed prop roots and exact row/address clipping. Frozen-cache source pixels independently checked against every original native bitmap. Injected high roots isolate renderer behavior; original move trajectories are tested separately.')

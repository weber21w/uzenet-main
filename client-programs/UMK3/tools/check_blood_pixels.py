"""Inherited spray masks at native airborne origins, including dirty restoration.

Birth-height selection executes linked AVR instructions in blood-origin-avr.
Here injected effect snapshots isolate the full compositor and compare every
arena pixel with the supplied inherited masks, both palette inks and clipping.
"""
import re,struct
import numpy as np
from native_fixture import Scene
from native_picture import asset_dir

def exercise(api,symbols,reset):
 out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();header=(out/'blood_assets.h').read_text()
 offsets=[int(n) for n in re.search(r'mk_blood_offsets\[2\].*?\{([^}]+)\}',header)[1].replace('UL','').split(',')]
 oil=int(re.search(r'#define MK_OIL_INK (\d+)',(out/'psx_assets.h').read_text())[1]);cases=[];total=0
 def screen():
  front=s.raw('walk_front',1)[0];p=np.frombuffer(api.memory('SPIRAM',front*65536,10240),np.uint8).reshape(128,80)
  return np.stack((p>>4,p&15),axis=-1).reshape(128,160)
 for f in (1,4):
  reset(f)
  for player in (0,1):
   for heavy in (0,1):
    for flip in (0,1):
     for index,frame in enumerate((0,5,8,11)):
      height=(0,20,50,80)[(index+player+heavy+flip)%4];left=(-20,40,140)[(index+heavy+flip)%3];top=36-height
      def setup():
       cam=s.camera();cam+=((heavy-((cam>>17)&1))<<17);s.set_camera(cam)
       # The capture barrier follows Prepare's camera latch. Keep this
       # injected isolated scene consistent with that new native camera.
       s.store('draw_camera',struct.pack('<h',cam>>17))
       s.store('mk_invisible',[1,1]);s.store('mk_reaction',[0,0]);s.store('react_edge',[0,0]);s.store('mk_action',[0,0]);s.store('mk_no_repell',[255]);s.store('mk_projectile',[0,0]);s.store('sky_break',[0,0]);s.store('mk_round_state',[0]);s.store('mk_banner',[0]);s.store('mk_combo_message_age',[0]);s.store('mk_damage',bytes(4));s.store('mk_blood_age',[1+frame*4 if p==player else 0 for p in (0,1)]);s.store('mk_blood_heavy',[heavy,heavy]);s.store('mk_blood_flip',[flip,flip]);s.store('mk_blood_y',[top,top]);cam=s.camera()>>17;s.store('mk_blood_x',struct.pack('<hh',cam+left,cam+left))
      s.capture(setup);assert (int.from_bytes(s.raw('draw_camera',2),'little',signed=True)&1)==heavy
      expected=s.background().copy();h=62 if heavy else 43;a=offsets[heavy]+frame*384
      mask=np.unpackbits(np.frombuffer(bank[a:a+h*6],np.uint8)).reshape(h,48)
      if flip:mask=mask[:,::-1]
      drawn=0
      for y,x in zip(*np.nonzero(mask)):
       xx=left+int(x);yy=top+int(y)
       if 0<=xx<160 and 15<=yy<126:expected[yy,xx]=oil if f==4 else 0;drawn+=1
      actual=screen();bad=int(np.count_nonzero(actual[15:126]!=expected[15:126]))
      assert bad==0,(f,player,heavy,flip,frame,height,left,'spray/old-pixel restoration',bad)
      total+=drawn;cases.append(dict(fighter=f,player=player,heavy=heavy,flip=flip,frame=frame,projected_height=height,left=left,painted_pixels=drawn))
  print('Inherited blood/oil pixels and restoration passed:',f,flush=True)
 assert total>500
 return dict(passed=True,cases=cases,painted_pixels=total,scope='64 complete arena comparisons: human blood/robot oil, both owners and directions, light/heavy source masks, four frame boundaries, airborne heights and both horizontal edges. Old spray regions must restore exactly. Native birth-height selection is checked separately on the linked AVR; original UMK3 spray art/trajectory remain adapted.')

from pathlib import Path
import json
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors';m=json.loads((O/'world.json').read_text());rates=[]
def hs(v,y,l):
 sy=y if v.r[11]&3==3 else y&~7 if v.r[11]&3==2 else 0
 return int(v.words[((v.r[13]&63)*1024+sy*4+l*2)//2])
def diff(a,b,y,l):return (hs(b,y,l)-hs(a,y,l)+32768)%65536-32768
for record in m['stages']:
 f=record['native_id'];a=VDP(R/f'build/arena-scroll-{f}/002144.vdp');b=VDP(R/f'build/arena-scroll-{f}/002192.vdp');ground=min(diff(a,b,y,l) for y in range(32,224) for l in (0,1));print(f,ground,[(y,diff(a,b,y,0),diff(a,b,y,1)) for y in (40,80,120,160,200)],flush=True)
 assert abs(ground)>=16,(f,'camera did not move')
 rate=[]
 for l in (1,0):
  row=[]
  for y in range(128):
   source=int((y+.5)*224/128);value=diff(a,b,source,l);row.append(max(0,min(32,round(value/ground*4)*4)))
  rate.append(row)
 if record['name']=='the-pit':rate=[[16]*128,[16]*128]
 rates.append(rate)
m['scroll_rates_q4']=rates;m['scroll_capture_displacement']=192
(O/'world.json').write_text(json.dumps(m,indent=2));(O/'scroll_assets.h').write_text('static const u8 mk_scroll_rates[7][2][128] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,row))+'}' for row in stage)+'}' for stage in rates)+'};\n')

# A row that is always opaque in the near plane needs no far-plane transfer.
# A row that is always transparent needs no near-plane transfer.
import numpy as np
blob=bytearray((O/'WORLD.DAT').read_bytes());original=bytes(blob);modes=[];baked=[];animated_baked=[]
for stage in m['stages']:
 d=stage['layers'][1];a=stage['disk']+d['base']
 raw=np.frombuffer(blob[a:a+16384],np.uint8).reshape(128,128)
 empty=(raw==0).all(1);opaque=((raw&15)!=0).all(1)&((raw>>4)!=0).all(1)
 if d['frame_bytes']:
  for phase in set(d['sequence']):
   a=stage['disk']+d['animation']+phase*d['frame_bytes'];v=np.frombuffer(blob[a:a+d['frame_bytes']],np.uint8).reshape(d['bottom']-d['top'],128)
   empty[d['top']:d['bottom']] &= (v==0).all(1)
   opaque[d['top']:d['bottom']] &= ((v&15)!=0).all(1)&((v>>4)!=0).all(1)
 modes.append([1 if e else 2 if o else 0 for e,o in zip(empty,opaque)])
 ident=len(modes)-1;merged=[];animated_rows=[]
 for y in range(128):
  if modes[-1][y] or rates[ident][0][y]!=rates[ident][1][y]:continue
  if ident==2 and 18<=y<78:continue
  moving=[i for i,d in enumerate(stage['layers']) if d['top']<=y<d['bottom']]
  if len(moving)>1:continue
  far=stage['disk']+stage['layers'][0]['base']+y*128
  near=stage['disk']+stage['layers'][1]['base']+y*128
  if moving:
   layer=moving[0];d=stage['layers'][layer]
   def merge(a,b):return bytes((v&240 if v&240 else u&240)|(v&15 if v&15 else u&15) for u,v in zip(a,b))
   far_row=bytes(blob[far:far+128]);near_row=bytes(blob[near:near+128])
   for phase in set(d['sequence']):
    at=stage['disk']+d['animation']+phase*d['frame_bytes']+(y-d['top'])*128
    source=bytes(blob[at:at+128])
    result=merge(far_row,source) if layer else merge(source,near_row)
    blob[at:at+128]=result
   dest=near if layer else far;blob[dest:dest+128]=merge(far_row,near_row)
   modes[-1][y]=2 if layer else 1;animated_rows.append(y);continue
  for x in range(128):
   a,b=blob[far+x],blob[near+x]
   blob[far+x]=(b&240 if b&240 else a&240)|(b&15 if b&15 else a&15)
  modes[-1][y]=1;merged.append(y)
 baked.append(merged)
 animated_baked.append(animated_rows)
# Verify the complete result independently with unpacked pixel composition,
# including animated strips and three camera offsets for all 32 phases.
def composed(data,stage,ident,phase,camera):
 planes=[]
 for layer,d in enumerate(stage['layers']):
  start=stage['disk']+d['base'];a=np.frombuffer(data[start:start+16384],np.uint8).reshape(128,128).copy()
  if d['frame_bytes']:
   start=stage['disk']+d['animation']+d['sequence'][phase]*d['frame_bytes']
   a[d['top']:d['bottom']]=np.frombuffer(data[start:start+d['frame_bytes']],np.uint8).reshape(d['bottom']-d['top'],128)
  pixels=np.stack((a>>4,a&15),axis=-1).reshape(128,256)
  planes.append(np.stack([np.roll(row,-((48+(camera-48)*rates[ident][layer][y]//16)&254)) for y,row in enumerate(pixels)]))
 return np.where(planes[1],planes[1],planes[0])
for ident,stage in enumerate(m['stages']):
 for phase in range(32):
  for camera in (0,48,96):
   assert np.array_equal(composed(original,stage,ident,phase,camera),composed(blob,stage,ident,phase,camera)),('prebaked pixels',ident,phase,camera)
m['prebaked_phase_camera_comparisons']=7*32*3
(O/'WORLD.DAT').write_bytes(blob)
info=[[modes[s][y]*256+(rates[s][1][y]//4)*16+rates[s][0][y]//4 for y in range(128)] for s in range(7)]
(O/'scroll_assets.h').write_text('static const u16 mk_world_row_info[7][128] PROGMEM={'+','.join('{'+','.join(map(str,row))+'}' for row in info)+'};\n')
m['prebaked_static_rows']=baked;m['prebaked_animated_rows']=animated_baked;(O/'world.json').write_text(json.dumps(m,indent=2));print('prebaked rows',list(map(len,baked)),'animated',list(map(len,animated_baked)))

#!/usr/bin/env python3
"""Independent arrow-direction, whole-cable mirror and player-priority pixels."""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import hashlib,json,sys
from cuzebox_session import launch
from native_harpoon_reference import pixels as native_hose_pixels
ROOT=Path(__file__).resolve().parents[2];BUILD=ROOT/'arcade/game-128k';ELF=BUILD/'DIGDUG-arcade-128k.elf'
sys.path.insert(0,str(ROOT/'tools'))
from validate_mode13_blitter import EXT_TO_STD
from blitter_runner import fast_to_standard
vectors=json.loads((ROOT/'arcade/generated/tutorial-vectors.json').read_text())
def check(elf,baseline=False):
 rows=[]
 with launch(ROOT/'../../../cuzebox-ex/cuzebox',elf.with_suffix('.uze'),elf) as s:
  s.mark_stack();s.boot_to_title();s.write('arcade_requested_round',[1]);s.frames(20)
  frames=s.read('FLASH',s.symbols['sprite_frames'],572);flags=s.read('FLASH',s.symbols['sprite_frame_flags'],128)
  art=fast_to_standard(s.read('FLASH',s.symbols['sprite_tiles'],227*32),EXT_TO_STD)
  hose=json.loads((ROOT/'arcade/generated/game-assets.json').read_text())['sprite_source_indices'].index(166)
  def tile(t,flip=0):
   return [[(art[t*32+((y^7) if flip&2 else y)*4+(((x^7) if flip&1 else x)//2)]>>(4*((x^7 if flip&1 else x)&1)))&15 for x in range(8)] for y in range(8)]
  def actor(frame):
   image=[[15]*16 for _ in range(16)]
   for q in range(4):
    t=frames[frame*4+q]
    if t==255:continue
    block=tile(t,flags[frame])
    for y in range(8):
     for x in range(8):image[(q//2)*8+y][(q%2)*8+x]=block[y][x]
   return image
  for mode in ('intro','game'):
   specifications=[(side,dx,dy) for side in (0,1) for dx,dy in ((0,0),(2,0),(0,2),(2,2))] if mode=='intro' else [(d,delta,offset) for d in (0,2,4,6) for delta in (8,16,30,48) for offset in (0,2)]
   for case in specifications:
    s.run_to('ProcessSprites');expected={};rope={};player_pixels={};point=None
    def paint(x0,y0,image,target):
     for y,line in enumerate(image):
      for x,c in enumerate(line):
       if c!=15 and 0<=x0+x<224 and 16<=y0+y<272:target[x0+x,y0+y]=c
    if mode=='intro':
     side,dx,dy=case;field=vectors['fields'][400 if side==0 else 700]
     g=field['state'].copy();e=[0]*88
     for slot in (0,3,4,5):
      p=field['sprites'][slot*5:slot*5+5].copy();p[2]+=dx;p[3]+=dy;e[slot*5:slot*5+5]=p
     for slot in (3,4,5):
      p=e[slot*5:slot*5+5];x=p[2]-17;y=p[3]+20
      image=native_hose_pixels(ROOT,p[0],left=(side==0))
      if p[0]==54:point=(x+(15 if side else 0),y+2)
      paint(x,y,image,rope)
     p=e[:5];pose=6 if p[0]==17 else 4 if p[0]==12 else 5 if p[0]==13 else 0
     paint((p[2]-17+4)&~7,(p[3]+16+4)&~7,actor((52 if side==0 else 65)+pose),player_pixels)
     expected.update(rope);expected.update(player_pixels)
     intro=32;scene=2;camera=80;bank='arcade_tutorial_tiles';native_player=[0]*54
    else:
     direction,delta,offset=case;g=[0]*54;g[0]=113+offset;g[1]=128+offset;g[2]=direction;g[5]=8;g[7]=1;g[19]=1;g[20]=50-delta;g[23]=direction<<5;g[53]=8
     e=[0,0,128,0,0,0,0,0,50,0,0]*8
     paint(g[0]-17,g[1]+16,actor({0:0,2:65,4:26,6:52}[direction]+6),player_pixels)
     horizontal=direction in (2,6);x=g[0]-17+(delta if direction==2 else -delta if direction==6 else 4);y=g[1]+16+(-delta if direction==0 else delta if direction==4 else 4)
     if direction==2:x+=8
     if direction==4:y+=8
     image=tile(hose if horizontal else hose+3)
     if direction==2:image=[line[::-1] for line in image]
     if direction==4:image=image[::-1]
     point=(x+(7 if direction==2 else 0),y+2) if horizontal else (x+5,y+(7 if direction==4 else 0))
     paint(x,y,image,rope)
     for n in range(max(0,delta-8)//8):
      block=tile(hose+(1 if horizontal else 4)+(n&1))
      if direction==2:block=[line[::-1] for line in block]
      if direction==4:block=block[::-1]
      step=(n+1)*8;paint(x+(step if direction==6 else -step if direction==2 else 0),y+(step if direction==0 else -step if direction==4 else 0),block,rope)
     expected.update(player_pixels);expected.update(rope)
     intro=0;scene=1;camera=48;bank='arcade_game_tiles';native_player=g.copy()
    rom=s.read('FLASH',s.symbols[bank],4096 if mode=='game' else 1120)
    black=next(n for n in range(len(rom)//32) if rom[n*32:(n+1)*32]==[0]*32)
    settings=[('arcade_game_state',g),('arcade_enemies',e),('arcade_intro',[intro]),('arcade_life',[0,0,2,128]),('arcade_fruit',[0]*5),('arcade_popup',[0]*5),('arcade_rock_popup',[0]*3),('arcade_rocks',[96,255,0]*6),('arcade_render_scene',[scene]),('arcade_camera_y',[camera]),('arcade_next_camera_y',[camera]),('vram',[128+black]*1008),('tile_table_lo',list(s.symbols[bank].to_bytes(2,'little')))]
    for name,data in settings:s.write(name,data)
    s.step_out();used=s.memory('free_tile_index')[0];restore=s.memory('ram_tiles_restore',used*3);ram=s.memory('ram_tiles',used*32);cells={}
    for n in range(used):cells[restore[n*3]+256*restore[n*3+1]-(s.symbols['vram']&65535)]=ram[n*32:(n+1)*32]
    def actual(x,y):
     data=cells.get(y//8*28+x//8)
     return 0 if data is None else (EXT_TO_STD[data[(y&7)*4+(x&7)//2]]>>(4*(x&1)))&15
    bounds=set(expected)|{(col*8+x,row*8+y) for cell in cells for row,col in [divmod(cell,28)] for y in range(8) for x in range(8)}
    mismatches=[(x,y,expected.get((x,y),0),actual(x,y)) for x,y in bounds if actual(x,y)!=expected.get((x,y),0)]
    overlap=[p for p,c in player_pixels.items() if p in rope and c!=rope[p]]
    # Fractional offsets may move a cable through transparent player pixels.
    # Require actual occlusion across each directional fixture set below.
    if not baseline:
     assert not mismatches,(mode,case,mismatches[:8])
     assert actual(*point)==3,('Arrow does not point outward',mode,case,point,actual(*point))
    elif mode=='game':assert not mismatches,('Baseline gameplay orientation unexpectedly wrong',case,mismatches[:8])
    label='-'.join(map(str,case));path=elf.parent/f'world-cuex-harpoon-{mode}-{label}.json'
    if not baseline:s.snapshot(path)
    assert s.memory('arcade_overruns')==s.memory('namco_underruns')==[0]
    rows.append(dict(mode=mode,case=case,compared_pixels=len(bounds),mismatches=len(mismatches),overlap_pixels=len(overlap),ram_tiles=used,capture=path.name if not baseline else None))
  usage=s.stack_usage()
 return dict(rows=rows,**usage)
with ThreadPoolExecutor(max_workers=2) as pool:
 old_job=pool.submit(check,BUILD/'DIGDUG-arcade-128k-iter113.elf',True);new_job=pool.submit(check,ELF)
 old=old_job.result();new=new_job.result()
for side in (0,1):assert sum(r['overlap_pixels'] for r in new['rows'] if r['mode']=='intro' and r['case'][0]==side)>0,('No player/tether occlusion',side)
assert all(r['mismatches']>0 for r in old['rows'] if r['mode']=='intro')
result=dict(passed=True,elf_sha256=hashlib.sha256(ELF.read_bytes()).hexdigest(),uze_sha256=hashlib.sha256(ELF.with_suffix('.uze').read_bytes()).hexdigest(),cases=len(new['rows']),baseline_intro_failures=sum(r['mismatches']>0 for r in old['rows'] if r['mode']=='intro'),matched_native_hose_pixels=8*3*16*8,baseline_gameplay_passes=sum(r['mismatches']==0 for r in old['rows'] if r['mode']=='game'),matched_pixels=sum(r['compared_pixels'] for r in new['rows']),rows=new['rows'],producer_overruns=0,sound_underruns=0,scope='Normal interrupts/admission limits. Full actual RAM output versus independently assembled arrow/cable/player pixels; native ROM36/37+CLUT8 horizontal shapes, whole16px strip mirror and opaque player priority. All four gameplay directions/extensions and both tutorial directions with fractional offsets.',**{k:v for k,v in new.items() if k!='rows'})
(BUILD/'cuex-harpoon-visuals.json').write_text(json.dumps(result,indent=2)+'\n')
print('Harpoon visuals: PASS',result['cases'],'cases;',result['baseline_intro_failures'],'intro baseline failures;',result['baseline_gameplay_passes'],'baseline gameplay directions/lengths pass;',result['matched_pixels'],'pixels')

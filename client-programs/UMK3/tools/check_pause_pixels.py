"""Physical pause controls and visible panel colors on every native arena."""
import hashlib,json,re
from pathlib import Path
import numpy as np
from PIL import Image
from native_fixture import Scene
from native_picture import asset_dir

def exercise(api,symbols,reset):
 out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();cases=[]
 address=int(re.search(r'#define MK_PAUSE_ROWS (\d+)UL',(out/'audio_assets.h').read_text())[1]);masks=bank[address:address+1024];assert len(masks)==1024
 worlds=json.load(open(out/'world.json'));assert len(worlds['palettes'])==11 and all((p[0],p[1],p[15])==(7,255,0) for p in worlds['palettes'])
 def val(n,c=1):return int.from_bytes(s.raw(n,c),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def check(stage,choice):
  palette=s.raw('walk_palette',16);assert (palette[0],palette[1],palette[15])==(7,255,0)
  b=np.frombuffer(api.memory('SPIRAM',63*65536,10240),np.uint8).reshape(128,80);frame=np.stack((b>>4,b&15),axis=-1).reshape(128,160);actual=frame[32:96,16:144];wanted=np.full((64,128),15,np.uint8)
  for y in range(64):
   selected=19+choice*13<=y<31+choice*13
   for x in range(128):
    on=masks[y*16+x//8]&(128>>(x&7))
    if 6<=x<=10 and 22+choice*13<=y<=26+choice*13:on=1
    if on:wanted[y,x]=0 if selected else 1
  underflows=[val('mk_audio_underflows'),val('audio_music_underruns'),*s.raw('audio_sfx_underruns',2)]
  assert underflows==[0,0,0,0],('pause audio underflow',stage,choice,underflows)
  differences=int(np.count_nonzero(actual!=wanted));report=Path(api.report_file)
  if differences:
   p=np.frombuffer(palette,np.uint8).astype(int);rgb=np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1).astype(np.uint8)
   Image.fromarray(rgb[frame]).resize((640,512),Image.Resampling.NEAREST).save(report.with_name(report.stem+'-actual.png'))
   detail=dict(passed=False,carrier_sha256=hashlib.sha256((Path(api.report_file).parent/'diagnostic-data-carrier.UZE' if not (out/'UMK3.UZE').exists() else out/'UMK3.UZE').read_bytes()).hexdigest(),stage=stage,choice=choice,different_pixels=differences,actual_indices={str(int(n)):int(c) for n,c in zip(*np.unique(actual,return_counts=True))},expected_indices={str(int(n)):int(c) for n,c in zip(*np.unique(wanted,return_counts=True))},palette=list(palette),scope='Actual paused framebuffer versus inherited bitmap masks, reserved red0/white1/black15 and selected pointer')
   report.with_name(report.stem+'-details.json').write_text(json.dumps(detail,indent=2)+'\n')
  assert differences==0,('pause panel colors or selected text differ',stage,choice,differences)
  cases.append(dict(stage=stage,choice=choice,panel_pixels=int(actual.size),selected_red_pixels=int(np.count_nonzero(actual==0)),white_pixels=int(np.count_nonzero(actual==1)),black_pixels=int(np.count_nonzero(actual==15))))
 for stage in range(11):
  api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');reset(1);s.store('mk_stage',[stage])
  for _ in range(16):
   run('mk_presented')
   if val('mk_world_loaded')==stage:break
  else:raise AssertionError(('arena did not load',stage))
  api.command('SET_INPUT 0 8 120');run('mk_pause_ready');assert val('mk_paused')==1
  tick=val('mk_game_ticks',2);api.command('CLEAR_INPUT 0');api.frames(2);run('mk_pause_ready')
  for choice in range(3):
   assert val('mk_pause_choice')==choice and val('mk_game_ticks',2)==tick,('pause control/freeze',stage,choice,val('mk_pause_choice'),val('mk_game_ticks',2),tick)
   check(stage,choice);print('Pause pixels passed:',stage,choice,flush=True)
   if choice<2:
    api.command('SET_INPUT 0 32 120')
    for _ in range(4):
     run('mk_pause_ready')
     if val('mk_pause_choice')==choice+1:break
    else:raise AssertionError(('physical Down was not consumed',stage,choice))
    api.command('CLEAR_INPUT 0')
    # Drawing the menu can span fields. Reach two polling iterations after
    # release so the next press is a new edge, rather than hiding its release
    # entirely inside PauseDraw.
    api.frames(2) # Let the physical SNES release reach the controller latch.
    run('mk_pause_ready');run('mk_pause_ready')
  api.command('SET_INPUT 0 8 120');run('mk_world_clock_ready');api.command('CLEAR_INPUT 0');assert val('mk_paused')==0
  print('Pause palette, all choices and physical resume passed:',stage,flush=True)
 return dict(passed=True,cases=cases,stages=11,panel_choices=3,logic_frozen_while_paused=True,scope='All11 native palettes, all3 menu choices, exact bitmap colors/pointer, physical Down/Start and paused logic freeze')

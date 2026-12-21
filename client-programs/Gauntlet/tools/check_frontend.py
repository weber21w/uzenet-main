"""Controller-driven frontend, raster pixels and return to gameplay on the AVR."""
import json,socket,subprocess,time,shutil,sys,os
from PIL import Image
import check_emulator
from check_emulator import Api,ROOT,OUT

def main():
 d=ROOT/'build/frontend-check';d.mkdir(exist_ok=True)
 for pattern in ('GAUNT128.UZE','Gauntlet.sym','Gauntlet.bin','LVL*.DAT','MUS*.DAT','DEMO.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','FRNT*.DAT','PAUSE.DAT','ROUTES.DAT'):
  for p in OUT.glob(pattern):
   target=d/p.name
   if p.suffix=='.DAT' and p.name!='FRNTALL.DAT':
    if target.exists() and not os.path.samefile(p,target):target.unlink()
    if not target.exists():os.link(p,target)
   else:
    if target.exists() and os.path.samefile(p,target):target.unlink()
    shutil.copy2(p,target)
 check_emulator.OUT=d
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port,skip_frontend=False)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(n,z=1):return int.from_bytes(api.memory('SRAM',sym[n]&4095,z),'little')
  def run(n):api.command(f'RUN_TO {sym[n]//2}');api.wait()
  def descriptors():
   addresses=(OUT/'Gauntlet.bin').read_bytes()[sym['s240_map_rows']:sym['s240_map_rows']+56]
   return [api.memory('SRAM',int.from_bytes(addresses[y*2:y*2+2],'little')&4095,30) for y in range(28)]
  def tap(mask,pad=0):
   stage=read('gauntlet_frontend');keys={16:0,64:1,32:2,128:3}
   old=read('player_class') if stage==3 else api.memory('SRAM',(sym['other']+28)&4095,1)[0]
   changing=stage>=3 and mask in keys and old!=keys[mask]
   if changing:old_rows=descriptors()
   api.command(f'SET_INPUT {pad} {mask} 5');api.frames(8)
   if stage==1 and mask==8:
    run('FrontLoad')
    assert all(read(n)==0 for n in ('ApuPulse1Amp','ApuPulse2Amp','ApuTriAmp','ApuNoiseAmp'))
    report['title_note_silenced_before_load']=True
   if changing:
    run('gauntlet_front_swap_begin');before=api.command('READ_REGS')['cycle'];frames=read('s240_frames',2)
    closed=descriptors();x=19 if stage==4 else 5
    for y in range(28):
     want=bytearray(old_rows[y])
     if 3<=y<15:want[x:x+6]=bytes([220])*6
     assert closed[y]==want,('portrait closure changed border or stats',y)
    assert read('s240_enabled')==1 and read('render_lines_count')==224
    run('gauntlet_front_swap_end');elapsed=api.command('READ_REGS')['cycle']-before
    assert read('s240_frames',2)==frames and read('s240_enabled')==1,('non-atomic menu swap',elapsed)
    report['max_swap_cycles']=max(report.get('max_swap_cycles',0),elapsed)
    report['visible_hero_swaps']=report.get('visible_hero_swaps',0)+1
    api.command('STEP_INTO');api.frames(5)
    opening=descriptors()
    assert opening[3][x:x+6]==bytes([220])*6
    assert opening[14][x:x+6]==api.memory('SPIRAM',28672+14*31+x,6)
    report['portrait_wipes_verified']=report.get('portrait_wipes_verified',0)+1
   api.command(f'SET_INPUT {pad} 0 5');api.frames(8)
   leaving=mask in (8,256) and (stage==4 or stage==3 and read('player_count')==1)
   if leaving:
    run('gauntlet_level_select_ready')
    # Exercise the temporary picker, including wrap and ten-level steps.
    for key,want in ((64,99),(128,0),(16,10),(32,0)):
     api.command(f'SET_INPUT 0 {key} 3');api.frames(4)
     api.command('SET_INPUT 0 0 3');api.frames(4)
     assert read('gauntlet_level')==want,(key,read('gauntlet_level'))
    api.screenshot(d/'level-select.png');report['level_picker_wrap_and_tens']=True
    api.command('SET_INPUT 0 256 3');api.frames(4);api.command('SET_INPUT 0 0 3')
    run('gauntlet_frame_ready')
   else:run('gauntlet_frame_ready' if not read('gauntlet_frontend') else 'gauntlet_frontend_ready')
  def picture(screen,count=1):
   if screen==1:api.frames(70)
   api.frames(3);api.screenshot(d/f'screen-{screen}-{count}.bmp')
   raw=Image.open(d/f'screen-{screen}-{count}.bmp').convert('RGB');out=Image.new('RGB',(240,224))
   expected=(ROOT/f'build/frontend/screen-{screen}.dac').read_bytes();bad=0
   if screen==1:
    from export_frontend import dac
    rest=Image.open(ROOT/'build/transitions/count-196.png').convert('RGB')
    expected=bytearray(expected)
    for y in range(104,120):
     for x in range(104,136):expected[y*240+x]=dac(rest.getpixel((x+8,y)))
   if screen==0:
    import sys
    sys.path.insert(0,str(ROOT/'tools'))
    from export_level import RGB
    from export_frontend import dac
    inks=(ROOT/'build/frontend/inks-0.dac').read_bytes()
    sequences=json.loads((ROOT/'build/frontend/title-animation.json').read_text())
    candidates=[bytes(sequences[c-1][phase] if 1<=c<=8 else c for c in inks) for phase in range(32)]
    def mismatches(candidate):
     return sum(raw.getpixel((8+int(((x+.5)*6-2)*624/1440),21+y))!=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85) for y in range(224) for x in range(240) for c in [candidate[y*240+x]])
    expected=min(candidates,key=mismatches)
    report.setdefault('title_palette_phases',[]).append(candidates.index(expected))
   for y in range(224):
    for x in range(240):
     actual=raw.getpixel((8+int(((x+.5)*6-2)*624/1440),21+y));out.putpixel((x,y),actual)
     if screen==1 and 80<=x<88 and 160+(count-1)*16<=y<168+(count-1)*16:
      from export_frontend import dac
      original=Image.open(ROOT/'build/frontend/players1.png').convert('RGB')
      c=dac(original.getpixel((88+x-80,160+y-(160+(count-1)*16))))
      bad+=actual!=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85);continue
     c=expected[y*240+x];want=((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85);bad+=actual!=want
   out.save(d/f'screen-{screen}-{count}.png')
   if bad:
    address=int.from_bytes(api.memory('SRAM',sym['s240_address']&4095,3),'big')
    actual=api.memory('SPIRAM',address,13888);want=(OUT/f'FRNT{screen:03}.DAT').read_bytes()[3189:17077]
    print('Staged map14',list(api.memory('SPIRAM',28672+14*31,31)),flush=True)
    print('Panorama mismatches',[(i,a,b) for i,(a,b) in enumerate(zip(actual,want)) if a!=b and i%62<60][:60],flush=True)
    (d/'bad-sram.bin').write_bytes(api.memory('SRAM',0,4096))
   assert not bad,(screen,bad)
   report['screen_pixels_verified']=report.get('screen_pixels_verified',0)+240*224-(64 if screen==1 else 0)
   assert read('render_lines_count')==224 and not read('s240_missed')
  run('gauntlet_frontend_ready');assert read('gauntlet_frontend')==1 and not read('gauntlet_ready')
  picture(0);api.frames(12);picture(0);assert len(set(report['title_palette_phases']))==2;before=read('game_music_frames',2);api.frames(2000);run('gauntlet_frontend_ready')
  assert read('game_music_frames',2)-before>=1999 and read('gauntlet_frontend')==1
  reference=(ROOT/'build/frontend/music-8.bin').read_bytes();frames=len(reference)//16
  frame=read('game_music_frames',2);assert frame>frames
  expected=reference[((frame-1)%frames)*16:((frame-1)%frames+1)*16]
  fields=[['ApuPulse1Amp','ApuPulse1DutyLimit','ApuPulse1StepLo','ApuPulse1StepHi'],
          ['ApuPulse2Amp','ApuPulse2DutyLimit','ApuPulse2StepLo','ApuPulse2StepHi'],
          ['ApuTriAmp',None,'ApuTriStepLo','ApuTriStepHi'],
          ['ApuNoiseAmp','ApuNoiseMode','ApuNoiseReload8',None]]
  for channel,names in enumerate(fields):
   actual=bytes(read(n) if n else 0 for n in names);want=bytearray(expected[channel*4:channel*4+4])
   if channel==3:want[1]=bool(want[1]);want[2]=max(1,want[2])
   assert actual==want,('title music',frame,channel,actual,want)
  report['title_music_loop_frames']=frames
  tap(8);assert read('gauntlet_frontend')==2
  mouths=set();letters=[];beeps=0
  for _ in range(65):
   api.command('STEP_INTO');run('gauntlet_frontend_ready')
   frame=read('game_music_frames',2)
   row=api.memory('SRAM',(sym['s240_workspace']+256+7)&4095,16)
   if frame<=64:
    assert sum(v!=192 for v in row)==frame//4,(frame,list(row))
    letters.append(frame//4)
    mouth=b''.join(api.memory('SRAM',(sym['s240_cache']+y*256+64)&4095,32) for y in range(8))
    if frame>=4:mouths.add(mouth)
   beeps+=read('game_sfx')==0x25
  assert len(mouths)==3 and beeps and min(letters)<16 and max(letters)==16,(len(mouths),beeps,letters)
  report['talking_mouth_poses']=len(mouths);report['typewriter_with_original_sound']=True
  picture(1)
  tap(32);assert read('player_count')==2;picture(1,2)
  tap(16);assert read('player_count')==1
  api.command('SET_INPUT 0 8 20');api.frames(12);run('gauntlet_frontend_ready')
  assert read('gauntlet_frontend')==2 and descriptors()[20][10]==216
  api.command('SET_INPUT 0 0 3');api.frames(4);run('gauntlet_frontend_ready')
  assert read('gauntlet_frontend')==3;picture(22)
  report['count_confirm_waits_for_release_white_cursor']=True
  for hero,mask in enumerate((16,64,32,128)):
   tap(mask);picture(2+hero);assert read('player_class')==hero
  tap(1);assert read('gauntlet_frontend')==2
  tap(32);tap(256);picture(22)
  for hero,mask in enumerate((16,64,32,128)):
   tap(mask);tap(256);assert read('gauntlet_frontend')==4
   for second,key in enumerate((16,64,32,128)):
    tap(key,1);picture(6+hero*4+second)
   tap(1);assert read('gauntlet_frontend')==3
  tap(16);picture(9);assert read('player_class')==0
  tap(256);assert read('gauntlet_frontend')==4
  tap(32);picture(8);assert api.memory('SRAM',(sym['other']+28)&4095,1)==bytes([2])
  assert read('player_count')==2
  tap(256);run('gauntlet_frame_ready')
  assert read('gauntlet_ready')==1 and read('gauntlet_frontend')==0 and read('player_enabled')==1
  assert read('player_count')==2 and read('render_lines_count')==192
  assert read('player_class')==0 and api.memory('SRAM',(sym['other']+28)&4095,1)==bytes([2])
  assert read('player_health',2)==9999 and not read('s240_error')
  api.frames(180);report['local_two_player_missed_frames']=read('s240_missed')
  report['frame_overruns_allowed']='--allow-frame-overruns' in sys.argv
  if not report['frame_overruns_allowed']:assert not report['local_two_player_missed_frames']
  report['local_two_player_start']=True
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frontend_ready')
  tap(8);tap(256);tap(128);tap(256);run('gauntlet_frame_ready')
  assert read('player_count')==1 and read('gauntlet_ready') and not read('monster_paused')
  report['warrior_wizard_coop']=True
  bundled='BootFsAvailable' in sym
  asset=d/('GAUNT128.UZE' if bundled else 'FRNTALL.DAT')
  original=asset.read_bytes();damaged=bytearray(original)
  if bundled:
   from uze_assets import find
   record,payload,_=find(original,'FRNTALL.DAT')
  else:payload=0
  damaged[payload+4000]^=1;asset.write_bytes(damaged)
  api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_error_ready')
  assert read('s240_error')==13 and read('s240_enabled')==2
  assert any(api.memory('SRAM',sym['s240_pair_lut']&4095,256))
  # CUzeBox retains an open host handle to the last-read SD file. Close this
  # owned instance before removing its isolated fixture on Windows.
  api.close();api=None;proc.terminate();proc.wait()
  if bundled:
   missing=bytearray(original);missing[record:record+11]=b'ABSENT .DAT'
   asset.write_bytes(missing)
  else:asset.unlink()
  proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
  end=time.monotonic()+20
  while api is None:
   try:api=Api(port,skip_frontend=False)
   except OSError:
    if time.monotonic()>end:raise
    time.sleep(.1)
  for _ in range(60):
   api.frames(5)
   if read('s240_error'):break
  assert read('s240_error')==11 and read('s240_enabled')==2
  asset.write_bytes(original)
  report['missing_and_corrupt_menu_errors']=True
  report.update(passed=True,solo_start=True,title_music_advances=True,menu_height=224,gameplay_height=192)
 finally:
  (d/'report.json').write_text(json.dumps(report,indent=2))
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()


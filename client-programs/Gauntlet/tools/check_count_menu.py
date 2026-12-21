"""Focused real-AVR typewriter repetition and confirmation sound check."""
import json,socket,subprocess,time,struct
from pathlib import Path
import check_emulator as em
ROOT=em.ROOT;LIVE=ROOT/'default';OUT=ROOT/'build/menu-count-check'
def main():
 OUT.mkdir(exist_ok=True)
 import shutil
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(LIVE/name,OUT/name)
 em.OUT=OUT
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(LIVE/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False}
 try:
  for _ in range(200):
   try:api=em.Api(port,skip_frontend=False);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name]&4095,n),'little')
  def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
  def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
  def step(buttons=0):
   api.command(f'SET_INPUT 0 {buttons} 1000');api.command('STEP_INTO');run('gauntlet_frontend_ready')
  def verify_screen(screen):
   # Compare the actual tile loader against the exported atlas, including
   # both panorama buffers and every packed pixel, rather than screenshots only.
   asset=(LIVE/'FRNTALL.DAT').read_bytes();record=16+screen*2736
   constants={k:int(v) for k,v in __import__('re').findall(r'^#define (FRONT_\w+) (\d+)$',(ROOT/'frontend_data.h').read_text(),__import__('re').M)}
   values=struct.unpack_from('<840H',asset,record+32)
   palette_map=bytearray()
   address=api.memory('SRAM',sym['s240_address']+1,2);back=int.from_bytes(address,'big')
   pixels=api.memory('SPIRAM',back,28*496)
   for y in range(28):
    row=[]
    for x in range(30):
     value=values[y*30+x]
     row.append((96+(value&255)*4)&255 if value&0x8000 else 1+(value>>12))
     at=constants['FRONT_TILE_BANK']-constants['FRONT_ARCHIVE']+(value&4095)*16
     tile=bytes(16) if value&0x8000 else asset[at:at+16]
     for r in range(8):
      pos=y*496+r*62+x*2
      assert pixels[pos:pos+2]==tile[r*2:r*2+2],('panorama',screen,x,y,r)
    palette_map.extend(row+[row[-1]])
   assert api.memory('SPIRAM',constants['FRONT_MAP'],868)==palette_map,('map',screen)
   report.setdefault('atlas_screens',[]).append(screen)
  run('gauntlet_frontend_ready');assert read('gauntlet_frontend')==1
  verify_screen(0)
  for _ in range(3):step(8)
  assert read('gauntlet_frontend')==2
  for _ in range(3):step()
  # A real full interval (no simulation-clock edits) must clear and retype.
  for _ in range(375):step()
  assert read('gauntlet_frontend')==2 and read('game_music_frames',2)<20
  report['repeat_period']=376
  for _ in range(65):step()
  api.screenshot(OUT/'count.png')
  verify_screen(1)
  online='gauntlet_online' in sym
  for count in ((1,2,3) if online else (1,2)):
   if count>1:
    # Back from untouched hero selection, then change the count.
    for _ in range(3):step(1)
    for _ in range(3):step()
    for _ in range(3):step(32)
    for _ in range(3):step()
   assert read('player_count')==(1 if count==3 else count)
   if online:assert read('gauntlet_online')==(count==3)
   if count==3:api.screenshot(OUT/'uzenet.png')
   for _ in range(3):step(8)
   assert read('gauntlet_frontend')==2 and read('game_sfx')==0x26
   for _ in range(3):step(8)
   assert read('ApuPulse1Amp')>0
   # Holding Start keeps the choice visible; release enters hero selection.
   for _ in range(26):step(8)
   assert read('gauntlet_frontend')==2
   for _ in range(3):step()
   assert read('gauntlet_frontend')==3
   verify_screen(22)
  if online:
   for button,hero in ((16,0),(64,1),(32,2),(128,3)):
    for _ in range(3):step(button)
    for _ in range(3):step()
    assert read('player_class')==hero and read('player_count')==1 and read('gauntlet_online')==1
    verify_screen(2+hero)
   api.screenshot(OUT/'hero.png')
   report['explicit_uzenet_choice']=True
  report.update(passed=True,confirmation_sound_both_counts=True,held_start_waits_for_release=True)
 finally:
  (OUT/'report.json').write_text(json.dumps(report,indent=2)+'\n')
  if api:api.close()
  proc.terminate();proc.wait();log.close()
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()

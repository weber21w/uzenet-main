"""Run real local MIDI menu/arena/result handoffs in an owned AVR emulator."""
from pathlib import Path
import argparse,hashlib,json,re,shutil,socket,subprocess,sys,time,zlib
R=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(R/'resident'))
from check import Emu,TC

def main():
 p=argparse.ArgumentParser();p.add_argument('--map',type=int,default=2);p.add_argument('--results',action='store_true');p.add_argument('--sweep',action='store_true');a=p.parse_args()
 out=R/f'build/midi-local-{time.time_ns()}';out.mkdir()
 with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (out/'api-port.txt').write_text(str(port))
 cfg=out/'guest.cfg';cfg.write_text(f'ResidentBootloader=1\nResidentBootloaderFile={R}/default/Bootloader.hex\nFastFlash=1\nFrameRateLimiter=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
 rom=out/'MGABMBER.UZE';shutil.copy2(R/'build/resident-midi-network-pipeline/MGABMBER.UZE',rom)
 sy={};e=None;child=None;resident_rounds='sprite_banks' in json.loads((R/'build/resident-midi-network-pipeline/build-report.json').read_text())
 def symbols(m):
  nonlocal sy
  nm=subprocess.check_output([TC/'avr-nm','-n',R/f'.resident-midi-network-pipeline-map{m}/resident.elf'],text=True)
  sy={n:int(v,16)for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
 def read(name,n=1):return e.read(sy,name,n)
 def overlay(m,frames=1200):
  expected=(R/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff')
  for _ in range(0,frames,30):
   e.frames(30)
   if e.block('FLASH',5142,1)!=bytes([m]):continue
   if e.cmd('GET_ROM_INFO')['live_flash_crc32']!=zlib.crc32(expected):continue
   symbols(m)
   if m==29:
    if read('guistate')[0] in (8,9,128):return
   elif read('guistate')==b'\0' and read('gamestate')[0]&2:return
  raise AssertionError(('overlay',m,e.block('FLASH',5142,1),e.cmd('READ_REGS')))
 def choose(target,current):
  e.key(8);assert read('guistate')==bytes([9])
  for _ in range((target-current)%29):e.key(128)
  e.key(8);overlay(target)
  assert read('guistate')==b'\0' and read('gamestate')[0]&2
 with (out/'emulator.log').open('w')as log:
  try:
   child=subprocess.Popen([R/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=out,stdout=log,stderr=subprocess.STDOUT)
   deadline=time.monotonic()+20
   while e is None:
    try:e=Emu(port)
    except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
   print('Owned local:',out,flush=True)
   e.cmd('LOAD_ROM WAIT '+str(rom));e.cmd('SD_PRESET NORMAL');e.frames(2500);e.key(8);overlay(29)
   assert read('guistate')==bytes([8]) and not read('uzenet_active')[0]
   for pc in (0,0xf030//2,0x1404//2):e.cmd(f'BREAK SET {pc}')
   choose(a.map,0)
   e.frames(120);before=int.from_bytes(read('roundtime',2),'little');e.frames(360);after=int.from_bytes(read('roundtime',2),'little')
   result={'passed':True,'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'map':a.map,'local_gameplay_hz':60*(before-after)/360,'full_images_match':True,'reset_full_flash_cold_init_breakpoints_armed':True}
   if a.results:
    rounds=[]
    writes_before=read('mb_resident_writes')[0]if resident_rounds else None
    if resident_rounds:e.cmd(f'BREAK SET {sy["MbResidentHandoffStarted"]//2}')
    for victory in range(1,4):
     e.stop(sy,'Logic')
     for player in range(1,4):
      e.cmd(f'WRITE_MEM SRAM {(sy["mb_pl"]+player*11)&4095} 255');e.cmd(f'WRITE_MEM SRAM {(sy["mb_pl"]+player*11+4)&4095} 255')
     for bomb in range(16):e.cmd(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
     if resident_rounds:
      for _ in range(50):
       e.frames(30)
       if read('guistate')==bytes([128]):break
      assert read('mb_resident_writes')[0]==writes_before
      expected=zlib.crc32((R/f'.resident-midi-network-pipeline-map{a.map}/resident.bin').read_bytes().ljust(61440,b'\xff'))
      assert e.cmd('GET_ROM_INFO')['live_flash_crc32']==expected
     else:overlay(29,1500)
     assert read('guistate')==bytes([128]) and read('score')[0]&3==victory
     e.frames(600);e.key(8)
     if victory<3:
      if resident_rounds:e.frames(600)
      else:overlay(a.map)
      assert read('guistate')==b'\0' and read('gamestate')[0]&2
     else:e.frames(800);assert read('guistate')==bytes([8])
     rounds.append({'victory':victory,'score_preserved':True,'returned_to_setup':victory==3});print('PASS local trophy',victory,flush=True)
    result['three_victory_match']=rounds
    if resident_rounds:
     assert read('mb_resident_writes')[0]==writes_before
     choose(a.map,a.map)
     assert read('mb_resident_writes')[0]==writes_before and read('score')==b'\0'
     e.cmd(f'BREAK CLEAR {sy["MbResidentHandoffStarted"]//2}')
     result['zero_flash_rounds_and_same_map_match']=True
   if a.sweep:
    rows=[];current=a.map
    for target in list(range(current+1,29))+list(range(current+1)):
     if read('guistate')[0]!=8:
      e.stop(sy,'Gui');e.put(sy,'guistate',[8]);e.put(sy,'gamestate',[0]);
      if not resident_rounds:overlay(29)
     choose(target,current)
     # Keep the image/transition sweep independent of autonomous fast wins
     # (especially DECKED OUT). Normal CPU play is measured above and online.
     e.put(sy,'bot_mask',[0]);e.put(sy,'padstate',[0]*8);e.frames(30)
     initial=int.from_bytes(read('roundtime',2),'little');e.frames(120)
     assert initial-int.from_bytes(read('roundtime',2),'little')>=115
     rows.append({'map':target,'full_image_matches':True,'logical_ticks_at_least':115});print('PASS local map',target,flush=True)
     (out/'sweep-progress.json').write_text(json.dumps(rows,indent=2)+'\n');current=target
    result['sweep']=rows;result['sweep_fixture']='CPU planning disabled after each arena load; normal CPUs remain active in the preceding gameplay/results test'
   (out/'verification.json').write_text(json.dumps(result,indent=2)+'\n');print('PASS',result,flush=True)
  except Exception:
   if e:
    try:e.cmd(f'SCREENSHOT {out}/failure.png');(out/'failure.json').write_text(json.dumps({'regs':e.cmd('READ_REGS'),'state':{n:list(read(n))for n in ('guistate','gamestate','uzenet_active','mb_resident_error')if n in sy}},indent=2))
    except Exception:pass
   raise
  finally:
   if e:e.cmd('QUIT');e.s.close()
   elif child:child.terminate()
   if child:child.wait(timeout=10)

if __name__=='__main__':main()

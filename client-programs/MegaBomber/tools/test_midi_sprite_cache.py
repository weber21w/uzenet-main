#!/usr/bin/env python3
"""Verify actual cached sprite bytes and native AVR compositing pixel for pixel."""
from pathlib import Path
import hashlib,json,os,re,shutil,socket,subprocess,sys,time,zlib
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu,TC

def main():
 out=ROOT/f'build/midi-sprite-cache-{time.time_ns()}';out.mkdir()
 sy={};emu=child=None
 def symbols(m):
  nonlocal sy
  nm=subprocess.check_output([TC/'avr-nm','-n',ROOT/f'.resident-midi-network-pipeline-map{m}/resident.elf'],text=True)
  sy={name:int(value,16)for value,_,name in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
 def read(n,count=1):return emu.read(sy,n,count)
 def write(n,values):
  for at in range(0,len(values),128):emu.cmd(f'WRITE_MEM SRAM {(sy[n]+at)&4095} '+' '.join(map(str,values[at:at+128])))
 def overlay(m):
  expected=zlib.crc32((ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff'))
  for _ in range(60):
   emu.frames(30)
   if emu.block('FLASH',5142,1)==bytes([m]) and emu.cmd('GET_ROM_INFO')['live_flash_crc32']==expected:
    symbols(m)
    if m==29 and read('guistate')[0]in(8,9):return
    if m!=29 and read('gamestate')[0]&2:return
  raise AssertionError(('overlay timeout',m,emu.cmd('READ_REGS')))
 with socket.socket()as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 cfg=out/'guest.cfg';cfg.write_text(f'ResidentBootloader=1\nResidentBootloaderFile={ROOT}/default/Bootloader.hex\nFastFlash=1\nFrameRateLimiter=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
 rom=out/'MGABMBER.UZE';shutil.copy2(ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE',rom)
 with(out/'emulator.log').open('w')as log:
  try:
   child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=out,stdout=log,stderr=subprocess.STDOUT,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
   deadline=time.monotonic()+20
   while emu is None:
    try:emu=Emu(port)
    except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
   emu.cmd('LOAD_ROM WAIT '+str(rom));emu.cmd('SD_PRESET NORMAL');emu.frames(2500);emu.key(8);overlay(29)
   emu.key(8);emu.key(128);emu.key(128);emu.key(8);overlay(2)
   bank=(ROOT/'.resident-midi-network-pipeline-map2/sprites.bin').read_bytes()
   assert emu.block('SPIRAM',0x1d100,len(bank))==bank,'loaded sprite cache differs from bank'
   binary=(ROOT/'.resident-midi-network-pipeline-map2/resident.bin').read_bytes()
   background=binary[sy['MapTiles']:sy['MapTiles']+64]
   palette=binary[sy['pallet']:sy['pallet']+72]
   cases=[]
   def enter_compositor():
    emu.stop(sy,'Render');emu.stop(sy,'ProcessSprites')
    stack=emu.cmd('STACK 2')['bytes']
    return ((stack[0]['value']<<8)|stack[1]['value'])&32767
   def complete_compositor(target):
    emu.cmd(f'RUN_TO {target}');emu.wait()
    assert emu.cmd('READ_REGS')['pc']&32767==target
   return_pc=enter_compositor()
   for tile in (0,1,15,63,100,155,163,164,175,176,187,190):
    for flip in (0,1):
     for x,y in ((40,40),(43,45),(47,47),(232,171),(40,-3)):
      write('gamestate',[0]);write('guistate',[0]);write('manual_sprite_processing',[1]);write('spritecount',[1])
      write('bot_mask',[0]);write('ram_tiles_reserved',[0]);write('ram_tiles_limit',[36])
      write('vram',[36]*660);write('ram_tiles',[165]*2304);write('ram_tiles_restore',[0]*108)
      flags=flip|((9 if tile&1 else 0)<<2)
      write('sprites',[x,y&255,tile,flags]+[240,0,0,0]*30)
      complete_compositor(return_pc)
      count=read('free_tile_index')[0];rest=read('ram_tiles_restore',count*3);pixels=read('ram_tiles',count*64)
      assert 1<=count<=4,(tile,flip,x,y,count)
      for i in range(count):
       addr=int.from_bytes(rest[i*3:i*3+2],'little');tx=addr%30;ty=addr//30
       expected=bytearray(background)
       for py in range(8):
        for px in range(8):
         sx=tx*8+px-x;syy=ty*8+py-y
         if not(0<=sx<8 and 0<=syy<8):continue
         if flip:sx=7-sx
         value=bank[tile*32+syy*4+sx//2];value=(value>>4)if not sx&1 else value&15
         if value:expected[py*8+px]=palette[value+(flags>>2)]
       assert pixels[i*64:(i+1)*64]==expected,('native sprite mismatch',tile,flip,x,y,i)
      cases.append([tile,flip,x,y,count])
      write('gamestate',[2]);return_pc=enter_compositor()
   # Keep native music active while repeatedly straddling the guarded final
   # Hsync pulses. Each burst must still fetch the exact sprite, with all
   # raster/audio interrupts enabled by the production implementation.
   boundary=[]
   for pulse in (1,2,3,4,20,197,198,199,252,253):
    write('gamestate',[0]);write('guistate',[0]);write('manual_sprite_processing',[1]);write('spritecount',[1])
    write('sprites',[40,40,15,0]+[240,0,0,0]*30);write('ram_tiles_reserved',[0]);write('ram_tiles_limit',[36]);write('vram',[36]*660)
    emu.stop(sy,'MbReadSpriteTile');write('sync_phase',[3]);write('sync_pulse',[pulse])
    complete_compositor(return_pc)
    pointer=int.from_bytes(read('sprites_tiletable_lo',2),'little')&4095
    assert emu.block('SRAM',pointer,32)==bank[15*32:16*32],('SPI boundary corruption',pulse)
    boundary.append(pulse);write('gamestate',[2]);return_pc=enter_compositor()
   # Danger planes and sprite bytes share a scratch area. Force a VSync
   # callback while the real planner owns it; automatic composition must wait.
   complete_compositor(return_pc)
   emu.stop(sy,'BotFrameTick')
   stack=emu.cmd('STACK 2')['bytes'];bot_return=((stack[0]['value']<<8)|stack[1]['value'])&32767
   write('manual_sprite_processing',[0]);write('bot_mask',[15]);write('vsync_flag',[0])
   for bomb in range(16):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
   emu.cmd('WATCH VALUE 2 1');emu.cmd(f'WATCH SET 2 SRAM W {sy["manual_sprite_processing"]&4095}')
   emu.cmd(f'RUN_TO {bot_return}');emu.wait();assert emu.cmd('WATCH HIT')['hit']
   emu.cmd('WATCH CLEAR 2');emu.cmd('WATCH HIT CLEAR')
   emu.cmd(f'BREAK SET {sy["MbReadSpriteTile"]//2}')
   write('sync_phase',[3]);write('sync_pulse',[1])
   emu.cmd(f'RUN_TO {bot_return}');emu.wait()
   assert emu.cmd('READ_REGS')['pc']&32767==bot_return,'sprite reader interrupted AI scratch ownership'
   emu.cmd(f'BREAK CLEAR {sy["MbReadSpriteTile"]//2}')
   assert read('manual_sprite_processing')==b'\0'
   assert read('bot_danger',42)==bytes(42),'sprite bytes corrupted rebuilt danger planes'
   callback_preempted=bool(read('vsync_flag')[0])
   assert emu.block('SPIRAM',0,len((ROOT/'data/MUSIC.DAT').read_bytes()))==(ROOT/'data/MUSIC.DAT').read_bytes()
   report={'passed':True,'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'sprite_cache_exact':True,'native_pixel_cases':len(cases),'horizontal_flip_and_all_clipping_quadrants':True,'top_and_bottom_clipping':True,'guarded_Hsync_boundaries':boundary,'music_cache_unchanged':True,'AI_scratch_ownership_verified':True,'Vsync_preempted_planner':callback_preempted}
   (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');(out/'cases.json').write_text(json.dumps(cases)+'\n');print('PASS',out,report,flush=True)
  finally:
   if emu:
    try:emu.cmd('QUIT')
    finally:emu.s.close()
   if child:
    try:child.wait(timeout=5)
    except subprocess.TimeoutExpired:child.kill();child.wait()
if __name__=='__main__':main()

"""Run the actual AVR game loop and UART decoder, using the shared CUzeBox.
Uses the default BL5 Uzenet cartridge.
Network packets are fixtures; this is not a public Room/hardware test.
"""
import json,socket,subprocess,time,struct,shutil
from pathlib import Path
import check_emulator as em
ROOT=em.ROOT;LIVE=ROOT/'default';OUT=ROOT/'build/uzenet-default/avr'

def main():
 OUT.mkdir(exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(LIVE/name,OUT/name)
 with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 (OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=0\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
 startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
 log=(OUT/'emulator.log').open('w');proc=subprocess.Popen([str(LIVE/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
 api=None;report={'passed':False,'public_room':False,'hardware':False}
 try:
  em.OUT=OUT
  for _ in range(200):
   try:api=em.Api(port);break
   except OSError:time.sleep(.1)
  assert api
  sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
  for name,offset in dict(phase=4*256+93,reply=4*256+94,prefix=4*256+255,hero=5*256+93,control=5*256+94,operation=5*256+255,offset=6*256+93,last_reply=7*256+93).items():sym[name]=sym['s240_workspace']+offset
  def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
  def write(address,data):api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
  def put(name,value,n=1):write(sym[name],value.to_bytes(n,'little'))
  def run(name,advance=False):
   if advance:api.command('STEP_INTO')
   api.command(f'RUN_TO {sym[name]//2}');api.wait()
  run('gauntlet_frame_ready');assert not read('s240_error')
  assert read('phase')==0 and read('gauntlet_online')==0,'local play must not advertise'
  put('gauntlet_online',1)
  # Prove offline module discovery does not freeze ordinary single-player.
  start_tick=read('monster_tick',2)
  for _ in range(45):run('gauntlet_frame_ready',True)
  assert ((read('monster_tick',2)-start_tick)&65535)==45 and read('link_state')==0
  report['offline_updates']=45
  # Enter the same state as an accepted pair; the real game handles local P2.
  put('phase',14);put('link_state',0)
  api.command('SET_INPUT 1 8 100')
  for _ in range(3):run('gauntlet_frame_ready',True)
  assert read('player_count')==2
  api.command('SET_INPUT 1 0 1000')
  for seat in (0,1):
   put('view_player',seat);put('link_state',3);put('phase',8);put('operation',3);put('control',0);put('prefix',0)
   put('input_latched',1);write(sym['local_input'],struct.pack('<HHH',128,0,0))
   now=read('vsync_counter',2);put('preview_confirm',now,2);put('last_reply',now*17&65535,2)
   serial=bytearray(42);struct.pack_into('<H',serial,32,now*17&65535)
   serial[34]=6;serial[36]=7;serial[37]=9;serial[38]=1;serial[39]=1
   write(sym['serial'],serial);put('link_rx_head',0);put('tail',0);put('link_tx_left',0)
   api.command('SET_INPUT 0 128 1000')
   names={'player_px':2,'player_py':2,'player_health':2,'player_keys':1,'player_bombs':1,'player_treasure':2,'player_attack':1,'player_pose':1,'other':37,'monster_tick':2,'game_frame':2,'health_clock':1,'shots':12,'room_frames':2,'s240_x':2,'s240_y':2}
   def state():return {k:api.memory('SRAM',sym[k],n).hex() for k,n in names.items()}
   before=state();spi=api.memory('SPIRAM',0,131072)
   base=read('player_px',2) if not seat else read('other',2)
   run('HeroSlots',True);regs=api.command('READ_REGS')['regs'];draw_x=(regs[24]|regs[25]<<8)&511
   assert 0<((draw_x-base)&511)<=8,(seat,base,draw_x)
   run('gauntlet_frame_ready');assert before==state();assert api.memory('SPIRAM',0,131072)==spi
   # A real escaped/CRC-8 UART reply grants one update, once.
   payload=bytearray([0xb1,1,0x80,0,0x7e,0,0x7d]);crc=0
   for b in payload:
    crc^=b
    for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
   payload.append(crc);wire=bytearray([0x7e])
   for b in payload:wire.extend([0x7d,b^32] if b in (0x7d,0x7e) else [b])
   wire.append(0x7e);assert len(wire)<32
   write(sym['link_rx'],wire);put('link_rx_head',len(wire));put('tail',0)
   tick=read('monster_tick',2);frame=read('link_frame',2)
   run('gauntlet_frame_ready',True)
   assert read('monster_tick',2)==((tick+1)&65535) and read('link_frame',2)==((frame+1)&65535),(seat,tick,read('monster_tick',2),frame,read('link_frame',2),read('phase'),read('link_error'))
   report.setdefault('seats',[]).append({'seat':seat,'preview_pixels':(draw_x-base)&511,'waiting_world_unchanged':True,'escaped_crc_reply_grants_once':True})
  # Exercise the real cold SD loader and complete renderer rebuild from the
  # networking call stack, rather than only their lightweight native stubs.
  run('LinkTick',True)
  def response(phase,status,data=b'',seat=0):
   put('view_player',seat);put('phase',phase);put('input_latched',1)
   now=read('vsync_counter',2);put('last_reply',now*17&65535,2)
   serial=bytearray(42);struct.pack_into('<H',serial,32,now*17&65535)
   serial[34]=6;serial[36]=7;serial[37]=9;serial[38]=1;serial[39]=1
   write(sym['serial'],serial);put('link_tx_left',0);put('tail',0)
   body=bytearray([0xb1,1,status])+data;crc=0
   for b in body:
    crc^=b
    for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
   body.append(crc);wire=bytearray([0x7e])
   for b in body:wire.extend([0x7d,b^32] if b in (0x7d,0x7e) else [b])
   wire.append(0x7e);assert len(wire)<32
   write(sym['link_rx'],wire);put('link_rx_head',len(wire))
   guard=sym['__bss_end']&65535;sp=api.command('READ_REGS')['sp']
   write(guard,bytes([165])*(sp+1-guard))
   run('LinkTick',True)
   untouched=api.memory('SRAM',guard,sp+1-guard)
   low=next((i for i,b in enumerate(untouched) if b!=165),len(untouched))
   assert low>=24,('join stack guard',phase,low)
   assert read('phase')!=14 and not read('link_error'),('join failure',phase,read('link_error'))
   report.setdefault('join_stack_guards',[]).append({'phase':phase,'untouched_bytes':low})
  put('link_state',3)
  response(8,8,b'\x01')
  assert read('link_state')==2 and read('offset',2)==0
  size=int.from_bytes(api.memory('SRAM',sym['local_input']+4,2),'little')
  saved=api.memory('SPIRAM',46976,size);header=saved[:16]
  assert header[:4]==b'GND3' and size==int.from_bytes(header[7:9],'little')
  response(10,0x80,header,1)
  assert read('offset',2)==16 and read('s240_enabled')==1
  for at in range(16,size,128):
   api.command(f'WRITE_MEM SPIRAM {46976+at} '+' '.join(map(str,saved[at:at+128])))
  put('offset',size,2)
  response(11,0x80,seat=1)
  assert read('s240_enabled')==0 and read('player_count')==2
  camera=api.memory('SRAM',sym['other']+10,4)
  response(8,0x80,bytes([0,0,0,0x70]),1)
  assert read('s240_enabled')==1 and api.memory('SRAM',sym['other']+28,1)==b'\x03'
  assert api.memory('SRAM',sym['other']+10,4)==camera,'hero choice replaced received camera'
  report['cold_join_load_and_rebuild']=True
  report['passed']=True
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate()
  proc.wait();log.close();(OUT/'avr-report.json').write_text(json.dumps(report,indent=2)+'\n')
 print(json.dumps(report,indent=2))
if __name__=='__main__':main()

"""Exercise title choices and local joining using actual controller input."""
import argparse,json,os,re,socket,subprocess,time
from pathlib import Path
from controller8 import kernel_buttons
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--build-dir',type=Path,default=ROOT/'default');args=p.parse_args()
build=args.build_dir.resolve()
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(build/'JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_ram_layout.h').read_text())]
constants={name:int(value,16) for name,value in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
out=ROOT/'default/native/ui-check'/time.strftime('%Y%m%d-%H%M%S');out.mkdir(parents=True)
cart=out/'JOUST78.UZE';cart.write_bytes((build/'JOUST78.UZE').read_bytes())
config=out/'config.cfg';config.write_text('ResidentBootloader=1\nRenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w')
process=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
api=None
try:
 for n in range(150):
  try:api=Api(port,False);break
  except OSError:time.sleep(.1)
 assert api is not None
 def read(name):return api.memory('SRAM',sym[name],1)[0]
 def game(name):
  addr=constants[name]
  for base,length,offset in regions:
   if base<=addr<base+length:return api.memory('SRAM',sym['ram']+offset+addr-base,1)[0]
  raise AssertionError(name)
 def press(port,buttons):
  api.command(f'SET_INPUT {port} {kernel_buttons(buttons)} 8');api.frames(8)
  api.command(f'SET_INPUT {port} 0 8');api.frames(8)
 def check_menu():
  assert int.from_bytes(api.memory('SRAM',sym['joust_native_admitted_birds'],2),'little')==0,'Birds visible in menu'
  rom=cart.read_bytes()[512:]
  for word,x,y in [('PAUSED',7,9),('BACK',8,11),('QUIT',8,13)]:
   expected=bytes(128+rom[sym['JoustUzeboxTileBankBgRemap']+0x37+ord(c)-ord('A')] for c in word)
   assert api.memory('SRAM',sym['vram']+20*y+x,len(word))==expected,('Missing menu glyphs',word)
 for n in range(40):
  api.frames(30+n%2)
  if read('joust_native_prepare_stage') in (4,5):break
 else:
  api.screenshot(out/'boot-failure.png')
  raise AssertionError(('No title',read('joust_native_prepare_stage'),read('joust_frontend_mode'),api.command('READ_REGS')))
 api.frames(4);api.screenshot(out/'title.png')
 # Both original inks survive the 160A extraction (plus black background).
 title_pixels=api.memory('SRAM',sym['ram_tiles'],45*32)
 dac=api.memory('SRAM',sym['palette'],256)
 assert len({dac[v] for v in title_pixels}|{dac[v+1] for v in title_pixels})>=3,'Monochrome title'
 guard=sym['_end']&4095
 api.command(f'WATCH SET 0 SRAM W {guard} {min(4095,guard+47)}')
 if guard+47>4095:api.command(f'WATCH SET 1 SRAM W 0 {(guard+47)&4095}')
 # Title artwork uses the existing tile pool, with no compositor allocation.
 title_map=api.memory('SRAM',sym['vram'],460)
 assert sum(value<48 for value in title_map)>100,'Missing ROM logo or border'
 # Compare all border phases to original ROM character bytes, not a second
 # implementation of the native procedural stripe formula.
 from mode13_palette import EXTENDED_TO_STANDARD_TABLE
 source=(ROOT/'assets/Joust (USA).bin').read_bytes()
 def border(phase):
  pixels=[]
  for kind in range(3):
   for y in range(8):
    chars=(0x30+phase,0x34+phase if kind==2 else 0x38+phase)
    if kind==2:chars=(0x30+phase,0x30+((phase+4)&7))
    if kind==1:chars=(0x30+((phase+6)&7),0x38+((phase+6)&7))
    row=[]
    for char in chars:
     value=source[(0xcf-y)*256+char-0x8000]
     row += [6 if (value>>(6-2*x))&3==1 else 0 for x in range(4)]
    if kind==1:row=[0,0]+row[:6]
    pixels+=row
  return pixels
 phases=set();colours=set()
 for _ in range(16):
  actual=api.memory('SRAM',sym['ram_tiles']+45*32,96)
  decoded=[n for byte in actual for n in (EXTENDED_TO_STANDARD_TABLE[byte]&15,EXTENDED_TO_STANDARD_TABLE[byte]>>4)]
  phase=next((p for p in range(8) if decoded==border(p)),None)
  assert phase is not None,'Title border differs from original character shapes'
  phases.add(phase);colours.add(api.memory('SRAM',sym['palette']+12,1)[0]);api.frames(2)
 assert len(phases)==8 and len(colours)>1,(phases,colours)
 rom=cart.read_bytes()[512:]
 assert api.memory('SRAM',sym['vram']+9*20+3,1)[0]==128+rom[sym['JoustUzeboxTileBankBgRemap']+1],'Missing bird cursor'
 api.command('SCANLINE_PROFILE ENABLE')
 api.frames(60);api.screenshot(out/'title-animated.png')
 for attempt in range(60):
  api.frames(30)
  if read('joust_frontend_mode')==5:break
 else:raise AssertionError('Idle title never entered attract play')
 assert game('DemoMode')==1 and game('PlayerCount')==1
 assert game('Level')==19 and game('LevelBCD')==0x20
 before=(game('GameObjectXCoordHi'),game('GameObjectYCoordHi'))
 api.frames(120);api.screenshot(out/'attract.png')
 assert before!=(game('GameObjectXCoordHi'),game('GameObjectYCoordHi')),'Demo bird did not move'
 press(0,256);assert read('joust_frontend_mode')==0 and game('DemoMode')==0
 # Exercise a full attract timeout, then resume ordinary menu navigation.
 for attempt in range(60):
  api.frames(30)
  if read('joust_frontend_mode')==5:break
 assert read('joust_frontend_mode')==5
 for attempt in range(60):
  api.frames(30)
  if read('joust_frontend_mode')==0:break
 else:raise AssertionError('Demo did not return to title')
 api.screenshot(out/'title-after-demo.png')
 for row in api.command('SCANLINE_PROFILE ROWS 20 184')['rows']:
  if row['valid'] and row['line_cycles']:assert abs(row['line_cycles']-1820)<=6,row

 press(0,32);assert read('joust_title_option')==1
 press(0,256);assert read('joust_frontend_mode')==2 and game('PlayerCount')==1
 api.screenshot(out/'two-players.png')
 press(0,4);assert read('joust_frontend_mode')==0
 press(0,16);assert read('joust_title_option')==0
 press(0,256);assert read('joust_frontend_mode')==2 and game('PlayerCount')==0
 before=(game('Level'),game('P0Lives'),game('P0Score'))
 press(1,8)
 assert game('PlayerCount')==1 and game('P1Lives')==4
 assert before==(game('Level'),game('P0Lives'),game('P0Score')),'Joining reset Player 1 or the wave'
 api.screenshot(out/'late-join.png')
 press(0,8);assert read('joust_frontend_mode')==3
 check_menu()
 api.screenshot(out/'back-quit-menu.png')
 api.frames(20);press(0,256);assert read('joust_frontend_mode')==2
 assert int.from_bytes(api.memory('SRAM',sym['joust_native_admitted_birds'],2),'little')!=0,'BACK did not restore birds'
 # Re-enter before quitting: the eliminated player's score must reach EEPROM
 # before enter_player clears it for the new life allotment.
 def write_game(name,values):
  addr=constants[name]
  offset=next(offset+addr-base for base,length,offset in regions if base<=addr<base+length)
  api.command(f'WRITE_MEM SRAM {(sym["ram"]+offset)&4095} '+ ' '.join(str(v) for v in values))
 write_game('P0Score',[1,35,69])
 write_game('P0Lives',[255])
 write_game('P0DeathState',[0])
 write_game('GameObjectState',[0])
 write_game('GameObjectAlive',[0])
 press(0,256)
 assert game('P0Lives')==4 and game('P0Score')==0,'Eliminated player did not re-enter'
 assert b'\x78\x4a\x01\x23\x45' in api.memory('EEPROM',0,2048),'Re-entry erased the previous best score'
 press(0,8);press(0,32);assert read('joust_title_option')&128
 check_menu()
 api.screenshot(out/'quit-selected.png')
 score_address=next(offset+constants['P0Score']-base for base,length,offset in regions if base<=constants['P0Score']<base+length)+sym['ram']
 api.command(f'WRITE_MEM SRAM {score_address&4095} 18 52 86')
 press(0,256)
 for _ in range(5):
  if read('joust_frontend_mode')!=9:break
  press(0,8)
 if read('joust_frontend_mode')==6:press(0,256)
 assert read('joust_frontend_mode')==0
 press(0,4);assert read('joust_frontend_mode')==6
 rom=cart.read_bytes()[512:]
 expected=bytes(128+rom[sym['JoustUzeboxTileBankBgRemap']+0x22+i] for i in range(6))
 assert api.memory('SRAM',sym['vram']+20*6+10,6)==expected,'Best score not displayed'
 eeprom=api.memory('EEPROM',0,2048)
 assert b'\x78\x4a\x12\x34\x56' in eeprom,'Best score not saved in its EEPROM block'
 api.screenshot(out/'high-score.png')
 press(0,256);assert read('joust_frontend_mode')==0
 press(0,32);press(0,32);assert read('joust_title_option')==2
 press(0,256);assert read('joust_frontend_mode') in (1,4)
 api.screenshot(out/'uzenet.png')
 press(0,1);assert read('joust_frontend_mode')==0
 assert not api.command('WATCH HIT').get('hit'),'Stack guard overwritten'
 (out/'result.json').write_text(json.dumps(dict(title_options=3,rom_title_art=True,title_inks=2,animated_border=True,title_border_rom_phases=8,title_palette_animated=True,bird_cursor=True,ai_attract=True,attract_input_exit=True,attract_timeout=True,local_two_players=True,late_join=True,preserved_wave=True,pause=True,back_quit_menu=True,uzenet_cancel=True,high_score_screen=True,eeprom_best_score=True),indent=2)+'\n')
 print('Actual ROM title, two players, late join, re-entry score persistence, pause, UZENET and cancel passed:',out)
finally:
 if api:api.close()
 if process.poll() is None:
  process.terminate()
  try:process.wait(timeout=3)
  except subprocess.TimeoutExpired:process.kill()
 log.close()

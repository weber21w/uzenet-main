"""Exercise the shipped five-score UI and actual SD writes with controller input."""
import argparse,hashlib,json,os,re,socket,struct,subprocess,time
from pathlib import Path
from controller8 import kernel_buttons
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('--out',type=Path);p.add_argument('--no-spi',action='store_true');p.add_argument('--unavailable',choices=['loader','crc','header','truncated']);p.add_argument('--stack-guard',type=int,required=True,choices=range(1,178));args=p.parse_args()
out=args.out.resolve() if args.out else ROOT/'default/native/local-scores-runtime'/time.strftime('%Y%m%d-%H%M%S');out.mkdir(parents=True,exist_ok=True)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'default/JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
from joust_ram_layout import RamLayout
layout=RamLayout.from_symbols(sym)
regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_ram_layout.h').read_text())]
constants={n:int(v,16) for n,v in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
source_rom_sha256=hashlib.sha256((ROOT/'default/JOUST78.UZE').read_bytes()).hexdigest()
cart=out/'JOUST78.UZE';cart.write_bytes((ROOT/'default/JOUST78.UZE').read_bytes());rom=cart.read_bytes()[512:]
SAVE=(61952+struct.unpack_from('<I',cart.read_bytes(),61952+12)[0]+511)&~511
image=bytearray(cart.read_bytes())
from binascii import crc_hqx
for d in range(4):
 payload=bytes([0x12,0x34,0x56,23,23,23])+bytes(24) if d==1 else bytes(30)
 off=SAVE+d*512;image[off+8:off+38]=payload;image[off+38:off+40]=crc_hqx(payload,0).to_bytes(2,'little')
if args.unavailable=='crc':image[SAVE+512+38]^=1
if args.unavailable=='header':image[SAVE+512]^=1
if args.unavailable=='truncated':image=image[:SAVE]
cart.write_bytes(image)
original_prefix=bytes(image[:SAVE])
config=out/'config.cfg';config.write_text(f'ResidentBootloader={0 if args.unavailable=="loader" else 1}\nSpiRamPagesMode={1 if args.no_spi else 3}\nSdTimingPreset=3\nRenderPath=3\nAudioMasterVolume=0\n')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(out/'emulator.log').open('w');process=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
a=None
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:time.sleep(.1)
 assert a
 def address(name):
  v=constants[name];return sym['ram']+layout.offset(v)
 def read(name):return layout.read(a.memory('SRAM',sym['ram'],layout.size),constants[name])
 def write(name,data):
  memory=bytearray(a.memory('SRAM',sym['ram'],layout.size))
  for i,value in enumerate(data):layout.write(memory,constants[name]+i,value)
  a.command(f'WRITE_MEM SRAM {sym["ram"]&4095} '+' '.join(map(str,memory)))
 def mode():return a.memory('SRAM',sym['joust_frontend_mode'],1)[0]
 def press(button,seat=0):
  a.command(f'SET_INPUT {seat} {kernel_buttons(button)} 8');a.frames(8);a.command(f'SET_INPUT {seat} 0 8');a.frames(50)
  hit=a.command('WATCH HIT')
  assert not hit.get('hit'),('Stack guard overwritten after button',button,mode(),hit)
 def ee(address,data):a.command(f'WRITE_MEM EEPROM {address} '+' '.join(map(str,data)))
 def payload():
  off=SAVE+(read('Difficulty')&3)*512
  return cart.read_bytes()[off+8:off+38]
 def score(data):write('P0Score',data)
 def start(players=0):
  if mode()==6:press(256)
  assert mode()==0,mode()
  a.command(f'WRITE_MEM SRAM {sym["joust_title_option"]&4095} {players}')
  press(256);assert mode()==2,mode()
 def quit_run():
  press(4)
  for _ in range(20):
   if mode()!=2:break
   a.frames(8)
 def check_table():
  data=payload();assert all(data[i:i+3]>=data[i+6:i+9] for i in range(0,24,6)),data.hex()
  for row in range(5):
   digits=[n for v in data[row*6:row*6+3] for n in (v>>4,v&15)]+[0]
   expected=bytes(128+rom[sym['JoustUzeboxTileBankBgRemap']+0x21+d] for d in digits)
   assert a.memory('SRAM',sym['vram']+(6+row*2)*20+10,7)==expected,(row,data.hex())
 def finish_entries():
  for _ in range(5):
   if mode()!=9:break
   press(8)
  assert mode()==6,mode()
 for _ in range(40):
  a.frames(30)
  if mode()==0 and a.memory('SRAM',sym['joust_native_prepare_stage'],1)[0] in (4,5):break
 else:raise AssertionError('No title')
 guard=sym['_end']&4095
 a.command(f'WATCH SET 0 SRAM W {guard} {min(4095,guard+args.stack_guard-1)}')
 if guard+args.stack_guard-1>4095:a.command(f'WATCH SET 1 SRAM W 0 {(guard+args.stack_guard-1)&4095}')
 a.frames(4);a.screenshot(out/'title.png')
 if args.unavailable:
  before=cart.read_bytes();eeprom_before=a.memory('EEPROM',0,2048)
  press(4);assert mode()==6
  assert a.memory('SRAM',sym['sprites'],1)==bytes([0])
  assert a.memory('SRAM',sym['sprites']+2,30)==bytes(30)
  press(256);start();score([0x99,0x99,0x99]);quit_run();assert mode()==0
  press(4);assert mode()==6
  assert cart.read_bytes()==before and a.memory('EEPROM',0,2048)==eeprom_before
  assert not a.command('WATCH HIT').get('hit')
  result=dict(unavailable=args.unavailable,rejected_without_writes=True,game_playable=True,stack_guard=args.stack_guard)
  (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
  raise SystemExit(0)
 # A real reset must preserve the EEPROM table, and neighbouring blocks.
 eeprom_before=a.memory('EEPROM',0,2048)
 other_boards=[cart.read_bytes()[SAVE+d*512:SAVE+(d+1)*512] for d in range(4)]
 press(4);assert mode()==6
 # Legacy best survives migration and displays its full seven digits.
 expected=bytes(128+rom[sym['JoustUzeboxTileBankBgRemap']+0x21+d] for d in (1,2,3,4,5,6,0))
 assert a.memory('SRAM',sym['vram']+6*20+10,7)==expected
 a.frames(4);a.screenshot(out/'legacy-migrated.png')
 press(256);start();score([0x99,0x99,0x99]);quit_run();assert mode()==9,(mode(),payload().hex(),list(a.memory('SRAM',address('P0Score'),3)))
 assert read('PrevResetState')==0 and read('PrevSelectState')==0
 a.frames(4);a.screenshot(out/'initials-entry.png')
 # BAD: A advances, LEFT goes back, UP/DOWN adjust, START commits all letters.
 press(16);press(256);press(128)
 for _ in range(3):press(16)
 press(64);press(16);press(32);press(128);press(8)
 assert mode()==6 and payload()[:6]==bytes([0x99,0x99,0x99,24,23,26]),payload().hex()
 check_table();a.frames(4);a.screenshot(out/'bad-maximum.png')
 start();score([0x23,0x45,0x67]);quit_run();assert mode()==9 and read('PrevResetState')==1
 finish_entries();check_table()
 start();before=payload();score([0x55,0x55,0x55]);press(256,1)
 assert read('PlayerCount')==1 and payload()==before,'Late join saved an in-progress survivor score'
 write('P0Lives',[255]);write('P0DeathState',[0]);write('GameObjectState',[0]);write('GameObjectAlive',[0]);score([0x34,0x56,0x78]);press(256)
 assert mode()==2 and read('P0Lives')==4 and read('P0Score')==0
 write('P1Lives',[255]);write('P1DeathState',[0]);write('GameObjectState',[0,0]);write('GameObjectAlive',[0,0]);write('P1Score',[0x45,0x67,0x89]);press(256,1)
 assert mode()==2 and read('P1Lives')==4 and read('P1Score')==0
 quit_run();assert mode()==0
 before=payload();start();score([0x11,0x11,0x11]);quit_run();assert mode()==0 and payload()==before
 # Both qualifying local seats are prompted, even when P2 inserts above P1.
 start(1);score([0x56,0x78,0x90]);write('P1Score',[0x67,0x89,0x01]);quit_run()
 assert mode()==9 and read('PrevResetState')==1 and read('PrevPausedState')==6
 press(8);assert mode()==9 and read('PrevResetState')==2
 press(8);assert mode()==6 and read('PrevPausedState')==0
 check_table();saved=payload();a.frames(4);a.screenshot(out/'five-scores.png')
 assert a.memory('EEPROM',0,2048)==eeprom_before
 assert cart.read_bytes()[:SAVE]==original_prefix
 assert all(cart.read_bytes()[SAVE+d*512:SAVE+(d+1)*512]==other_boards[d] for d in (0,2,3))
 # The resident bootloader may clear all SRAM during reset; the game's
 # live stack guard is rearmed only after the title is running again.
 assert not a.command('WATCH HIT').get('hit')
 a.command('WATCH CLEAR ALL');a.command('RESET');a.frames(200)
 for _ in range(30):
  if mode()==0 and a.memory('SRAM',sym['joust_native_prepare_stage'],1)[0] in (4,5):break
  a.frames(30)
 assert payload()==saved
 a.command(f'WATCH SET 0 SRAM W {guard} {min(4095,guard+args.stack_guard-1)}')
 if guard+args.stack_guard-1>4095:a.command(f'WATCH SET 1 SRAM W 0 {(guard+args.stack_guard-1)&4095}')
 press(4);assert mode()==6;check_table();a.frames(4);a.screenshot(out/'after-reset.png')
 # Open just before the coarse timer rolls over: five rows remain readable.
 press(256);assert mode()==0
 write('TimerLo',[254]);press(4);assert mode()==6
 a.frames(120);assert mode()==6,'Score table expired near timer rollover'
 # Every button on either controller dismisses the table.
 for seat in (0,1):
  for button in (1,4,8,16,32,64,128,256):
   press(button,seat);assert mode()==0,(seat,button,mode())
   press(4);assert mode()==6
 # Populate every other difficulty independently, then return to the original.
 press(256)
 for d in (0,2,3):
  write('Difficulty',[d]);start();score([0x10+d,0,0]);quit_run();assert mode()==9
  finish_entries();assert payload()[:3]==bytes([0x10+d,0,0]);press(256)
 write('Difficulty',[1]);press(4);assert payload()==saved
 assert cart.read_bytes()[:SAVE]==original_prefix
 assert not a.command('WATCH HIT').get('hit'),'Stack guard overwritten'
 result=dict(no_spi=args.no_spi,rollover_readable=True,stack_guard=args.stack_guard,entries=5,payload_bytes=30,max_score=9999990,sd_persistence=True,eeprom_untouched=True,audio_and_rom_untouched=True,difficulty_tables_isolated=True,ranked_scores=True,initials_entry=True,cursor_back=True,letter_wrap_controls=True,start_confirm=True,both_seat_prompts=True,late_join_does_not_record_survivor=True,reentry_saves_each_seat_once=True,full_table_cutoff=True,reset_persistence=True,neighbors_preserved=True,all_buttons_dismiss=True,rom_sha256=source_rom_sha256,saved_file_sha256=hashlib.sha256(cart.read_bytes()).hexdigest(),hardware_tested=False)
 (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
except Exception:
 if a:
  try:
   (out/'failure-state.json').write_text(json.dumps(dict(mode=mode(),score=list(a.memory('SRAM',address('P0Score'),3)),payload=payload().hex(),difficulty=read('Difficulty'),registers=a.command('READ_REGS'),watch=a.command('WATCH HIT')),indent=2)+'\n');a.screenshot(out/'failure.png')
  except Exception:pass
 raise
finally:
 if a:a.close()
 if process.poll() is None:
  process.terminate()
  try:process.wait(timeout=3)
  except subprocess.TimeoutExpired:process.kill()
 log.close()

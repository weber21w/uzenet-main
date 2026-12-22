"""Actual ROM -> ESP UART -> private TLS Room -> SQLite score service."""
import argparse,json,os,re,socket,sqlite3,subprocess,sys,time
from pathlib import Path
from emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('emulator',type=Path);p.add_argument('emulator_source',type=Path)
p.add_argument('--server-root',type=Path,default=ROOT.parents[1]);args=p.parse_args()
sys.path.insert(0,str(args.emulator_source.resolve()/'tools'))
import uzenet_local
from test_uzenet_room import port
original_run=uzenet_local.run
def build_service(*arguments):
 values=list(arguments)
 if values and values[0]=='cc' and any(str(v).endswith('room-server-local.c') for v in values):
  values.insert(1,str(args.server_root/'uzenet-audit/native.c'))
  if subprocess.check_output(['openssl','version'],text=True).startswith('OpenSSL 1.'):
   values.insert(1,'-DSSL_get1_peer_certificate=SSL_get_peer_certificate')
 return original_run(*values)
uzenet_local.run=build_service
out=ROOT/'default/native/score-tests'/time.strftime('%Y%m%d-%H%M%S');out.mkdir(parents=True)
local=uzenet_local.LocalNetwork(args.server_root,out/'services',players=1)
sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'default/JOUST78.elf')],text=True).splitlines() if len(v:=line.split())==3}
regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',(ROOT/'include/joust7800_ram_layout.h').read_text())]
constants={name:int(value,16) for name,value in re.findall(r'#define (\w+) (0x[\dA-F]+)u',(ROOT/'include/joust7800_ram.h').read_text())}
def address(name):
 addr=constants[name];return sym['ram']+next(offset+addr-base for base,length,offset in regions if base<=addr<base+length)
a=None;process=None;log=None
try:
 local.start();database=out/'services/accounts.db'
 with sqlite3.connect(database) as db:
  db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(1001,'scores.submit',?)",(int(time.time()),))
 local.launch(['python3','-u',args.server_root/'uzenet-score/server.py'],name='scores',env=dict(os.environ,UZENET_DB_PATH=str(database),UZENET_ROOM_SOCKET=str(Path(local.runtime.name)/'room.sock')))
 for _ in range(100):
  if 'connected to' in (out/'services/scores.log').read_text():break
  time.sleep(.05)
 else:raise RuntimeError('Score sidecar did not connect')
 config=local.identities[0]['config'];config.write_text(config.read_text()+'\nResidentBootloader=0\nSpiRamPagesMode=0\n')
 cart=out/'JOUST78.UZE';cart.write_bytes((ROOT/'default/JOUST78.UZE').read_bytes());api_port=port()
 log=(out/'emulator.log').open('w')
 process=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--config',str(config),'--api-port',str(api_port),str(cart)],cwd=out,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
 for _ in range(150):
  try:a=Api(api_port,False);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);break
  except OSError:time.sleep(.1)
 else:raise RuntimeError('Emulator startup failed')
 def read(name,n=1):return a.memory('SRAM',sym[name],n)
 def write(name,*values):a.command(f'WRITE_MEM SRAM {address(name)&4095} '+ ' '.join(map(str,values)))
 def press(button):
  a.command(f'SET_INPUT 0 {button} 8');a.frames(8);a.command('SET_INPUT 0 0 8');a.frames(8)
 for _ in range(40):
  a.frames(30)
  if read('joust_native_prepare_stage')[0] in (4,5):break
 a.command(f'WRITE_MEM SRAM {address("Difficulty")&4095} 0')
 press(8);assert read('joust_frontend_mode')==b'\2','1 PLAYER did not start'
 for _ in range(120):
  a.frames(8)
  if read('joust_network_phase')[0]==33:break
 else:raise AssertionError(('Score service setup failed',read('joust_network_phase')))
 guard=sym['_end']&4095
 a.command(f'WATCH SET 0 SRAM W {guard} {guard+47}')
 # Keep local gameplay alive beyond the former 15-second protocol deadline.
 press(8);assert read('joust_frontend_mode')[0]==3
 for _ in range(20):a.frames(50)
 assert read('joust_network_phase')[0]==33
 write('P0Score',1,0x23,0x45);write('P0Lives',255);write('GameActiveFlag',1);write('GameEndDelayTimer',100)
 for _ in range(120):
  a.frames(8)
  with sqlite3.connect(database) as db:
   rows=db.execute("SELECT score FROM highscores WHERE room_rom_id='JOUST780' AND board_id=16 AND user_id=1001").fetchall()
  if rows:break
 else:raise AssertionError('Final score did not reach SQLite')
 assert rows==[(123450,)],rows
 a.frames(60)
 with sqlite3.connect(database) as db:assert db.execute('SELECT COUNT(*) FROM highscores').fetchone()==(1,)
 # SELECT -> title, SELECT -> local high score; START now exits to title.
 press(8);press(4);press(4);assert read('joust_frontend_mode')[0]==6
 a.screenshot(out/'high-score.png')
 press(8);assert read('joust_frontend_mode')[0]==0
 press(8);assert read('joust_frontend_mode')[0]==2
 assert not a.command('WATCH HIT').get('hit'),'Stack guard overwritten'
 result=dict(status='passed',score=123450,board=16,rows=1,checks=['actual ROM/UART/TLS/sidecar/SQLite','local game beyond 15 seconds','one submission per life exhaustion','high score START exits to title','new game after score dismissal'])
 (out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True);print(out)
except Exception:
 if a:
  (out/'failure-sram.bin').write_bytes(a.memory('SRAM',0,4096))
  a.screenshot(out/'failure.png')
 print('Artifacts:',out,flush=True);raise
finally:
 if a:a.close()
 if process:
  process.terminate();process.wait(timeout=10)
 if log:log.close()
 local.stop()

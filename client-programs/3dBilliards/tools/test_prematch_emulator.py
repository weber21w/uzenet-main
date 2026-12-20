#!/usr/bin/env python3
"""Two real AVR copies: saved profile names, synchronized intro, break and return to title."""
import argparse,hashlib,json,os,shutil,socket,subprocess,sys,time
from pathlib import Path
from test_uzenet_live_match import Api,ROOT
from capture_spi_frame import capture_spi
sys.path.insert(0,str(ROOT.parents[1]/'tools/CUzeboxEX/tools'))
from uzenet_local import LocalNetwork,port

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--emulator',type=Path,required=True);p.add_argument('--server-root',type=Path,required=True);p.add_argument('--work-dir',type=Path,required=True);p.add_argument('--defaults',action='store_true');a=p.parse_args()
 work=a.work_dir.resolve();work.mkdir(parents=True,exist_ok=False)
 for name in ('Uze8Ball.uze','Uze8Ball.elf'):shutil.copyfile(ROOT/'default'/name,work/name)
 syms={}
 for line in subprocess.check_output(['avr-nm','-S',str(work/'Uze8Ball.elf')],text=True).splitlines():
  f=line.split()
  if len(f)==4 and f[0].startswith('0080'):syms[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
  if len(f)==3 and f[2]=='__bss_end':syms[f[2]]=(int(f[0],16)-0x800000,0)
 network=LocalNetwork(a.server_root,work/'network');apis=[];started=time.monotonic()
 result=dict(rom_sha256=hashlib.sha256((work/'Uze8Ball.uze').read_bytes()).hexdigest(),passed=False,controller_only=True,state_writes=0,hardware_tested=False,private_local_tls=True,checks={})
 def read(api,name):address,size=syms[name];return api.memory('SRAM',address,size)
 def val(api,name):return int.from_bytes(read(api,name),'little')
 def status():return [dict(state=val(api,'gState'),phase=val(api,'phase'),seat=val(api,'seat'),names=val(api,'gNetFrames'),playing=val(api,'gNetPlaying'),error=val(api,'error'))for api in apis]
 def run(n):
  for api in apis:api.command(f'RUN_FRAMES {n}')
  for api in apis:
   api.wait();assert not api.command('WATCH HIT')['hit']
  assert not any(x['error']for x in status()),status()
 def press(mask):
  for api in apis:api.command(f'SET_INPUT 0 {mask} 16')
  run(24)
  for api in apis:api.command('SET_INPUT 0 0 0')
  run(24)
 def profile(cfg,text):
  assert text is None or len(text)<=24
  slots=bytearray(100)
  for i in range(4):slots[i*25]=255
  if text is not None:slots[0]=len(text);slots[1:1+len(text)]=text
  Path(str(cfg)+'.uzenet-profiles.bin').write_bytes(slots)
 def wait_names():
  for _ in range(200):
   run(2);s=status()
   if all(x['state']==14 and x['names']==2 for x in s):return s
  raise AssertionError(('name card unavailable',status()))
 def assert_names(expected):
  for api in apis:
   names=read(api,'gBall')[:42];actual=[part.split(b'\0')[0].decode()for part in (names[:21],names[21:42])]
   assert actual==expected,(actual,expected)
   # Verify both names were also written to the title card's glyph rows.
   front=val(api,'bitmap_front');vram=api.memory('SPIRAM',front*16384+13200,408)
   for name,row in zip(expected,(7,13)):
    for x,ch in enumerate(name):
     glyph=ord(ch)-65 if 'A'<=ch<='Z' else ord(ch)-48+26 if ch.isdigit() else 36 if ch=='.' else 37 if ch=='-' else None
     if glyph is not None:assert vram[row*24+x+2]==128+57+glyph,(name,row,x,vram[row*24+x+2],glyph)
 try:
  network.start();profiles=[None if a.defaults else b'Alice Cue Master',b'Bob-Stripe.1234567890123']
  for i,record in enumerate(network.identities):
   cfg=record['config'];cfg.write_text(cfg.read_text().replace('ResidentBootloader=1','ResidentBootloader=0')+'FrameRateLimiter=0\nFrameMerge=0\n');profile(cfg,profiles[i])
   endpoint=port();network.launch([a.emulator.resolve(),'--headless','--paused','--unthrottled','--config',cfg,'--api-port',str(endpoint),work/'Uze8Ball.uze'],cwd=cfg.parent,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),name=f'emulator-{i+1}')
   for _ in range(100):
    try:api=Api(endpoint);break
    except OSError:time.sleep(.1)
   else:raise RuntimeError('Emulator API unavailable')
   api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);apis.append(api)
  run(240)
  for api in apis:
   end=syms['__bss_end'][0];api.command(f'WATCH SET 0 SRAM W {end} {end+63}');api.command('WATCH SET 1 SRAM W 3952 3967')
  press(128);press(8);seats=wait_names();expected=['','']
  for i,seat in enumerate(seats):expected[seat['seat']]=f'PLAYER {seat["seat"]+1}'if profiles[i]is None else profiles[i][:20].decode().upper()
  run(8);assert_names(expected);result['names']=expected;result['seats']=seats
  for i,api in enumerate(apis):capture_spi(api,syms['bitmap_front'][0],work/f'prematch-player-{i+1}.png',ROOT/'docs/validation/iteration53_palette.json')
  result['checks']['saved_names_global_seats_uppercase_and_truncation']=True
  if a.defaults:result['checks']['missing_profile_uses_global_seat_default']=True
  # One console cannot start until the other has displayed its intro.
  apis[0].frames(220);assert not apis[0].command('WATCH HIT')['hit']
  assert val(apis[0],'gNetPlaying')==0 and val(apis[0],'phase')==10,status()
  assert_names(expected);result['checks']['barrier_waits_for_both_intro_cards']=True
  for _ in range(100):
   run(10)
   if all(x['playing']for x in status()):break
  else:raise AssertionError(('intro did not finish',status()))
  assert all(x['state']==3 for x in status()),status()
  assert read(apis[0],'gBall')==read(apis[1],'gBall')
  result['checks']['clean_rack_replaces_name_scratch']=True
  press(2);assert all(x['state']==4 for x in status()),status()
  press(2)
  for _ in range(120):
   run(60)
   if all(val(api,'gPhysicsTicks')>20 for api in apis) and all(x['state']not in(9,10,11)for x in status()):break
  else:raise AssertionError(('break did not settle',status()))
  assert all(x['playing']and not x['error']for x in status())
  result['checks']['break_and_confirmed_gameplay']=True
  press(5);run(120);assert all(x['state']==0 for x in status()),status()
  result['checks']['return_to_title']=True
  result.update(passed=True,watch_hits=0,elapsed_seconds=round(time.monotonic()-started,2))
 except BaseException as exc:
  result['failure']=repr(exc)
  try:result['failure_state']=status()
  except Exception:pass
  raise
 finally:
  (work/'result.json').write_text(json.dumps(result,indent=2)+'\n')
  for api in apis:api.close()
  network.stop()
 print(json.dumps(result))
if __name__=='__main__':main()

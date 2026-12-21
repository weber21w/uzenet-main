"""Invoke the original executable's collision routine in an isolated FS-UAE session.

This is a controlled function probe, not a natural-input gameplay replay.
Only volatile emulator RAM is changed; the disk/save state remain read-only.
"""
from pathlib import Path
import argparse,json,os,re,subprocess,time
import pexpect
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--display',default=':94');p.add_argument('--smoke',action='store_true');p.add_argument('--health',type=int,nargs='+',default=[12]);p.add_argument('--record-actors',action='store_true');p.add_argument('--attacker-selectors',type=lambda s:int(s,0),nargs='+',default=[36,37,38]);p.add_argument('--targets',type=lambda s:int(s,0),nargs='+',default=[0,8,9,56]);p.add_argument('--gaps',type=int,nargs='+',default=list(range(5)));a=p.parse_args();O=a.output.resolve();O.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,DISPLAY=a.display,SDL_AUDIODRIVER='dummy');log=(O/'console.log').open('w')
child=pexpect.spawn(str(R/'build/amiga-rom-audit/emulator/local/usr/bin/fs-uae'),[str(R/'build/amiga-rom-audit/kick30.fs-uae')],cwd=R,env=env,encoding='utf-8',timeout=30);child.logfile=log
# Every command waits for its prompt, so no extra per-send delay is needed.
child.delaybeforesend=0

def command(s):
 assert len(s)<100
 child.sendline(s);child.expect(r'(?m)^>');return child.before

def write(at,data):
 for off in range(0,len(data),16):command(f'W {at+off:x} '+' '.join(f'{v:02x}.b' for v in data[off:off+16]))
try:
 child.expect('on_restore_state_finished path =');time.sleep(2)
 window=subprocess.check_output(['xdotool','search','--name','FS-UAE'],env=env,text=True).splitlines()[-1]
 subprocess.run(['xdotool','windowfocus','--sync',window],env=env,check=True)
 time.sleep(.2)
 for attempt in range(3):
  subprocess.run(['xdotool','key','alt+d'],env=env,check=True)
  try:child.expect(r'(?m)^>',timeout=5);break
  except pexpect.TIMEOUT:
   if attempt==2:raise
 command('S '+str((O/'before.bin').relative_to(R))+' 0 200000')
 baseline=(O/'before.bin').read_bytes();base=0x26e80;actors=[0x26178,0x26cc8];results=[]
 # A synthetic return trap prevents execution of any subsequent gameplay code.
 command('f 200');command('r A4 26e80')
 for attacker in ([0] if a.smoke else [0,1]):
  for right in ([True] if a.smoke else [False,True]):
   for selector in ([36] if a.smoke else a.attacker_selectors):
    for victim_selector in ([56] if a.smoke else a.targets):
     for gap in ([1] if a.smoke else a.gaps):
      for initial_health in a.health:
       for v,at in enumerate(actors):
        data=bytearray(baseline[at:at+64]);x=15 if v==attacker else 15+(gap if right else -gap)
        data[8:10]=x.to_bytes(2,'big',signed=True);data[12]=selector if v==attacker else victim_selector
        data[15]=18 if v==attacker else 5;data[22:24]=(0 if (right if v==attacker else not right) else 1).to_bytes(2,'big')
        data[36:40]=initial_health.to_bytes(4,'big');write(at,data)
       for at in [base+0x2a80,base+0x2a80+18]:write(at,bytes(4))
       # Original health is stored in the actor itself; preserve each player ID.
       stack=0x1ff000;write(stack,(0x200).to_bytes(4,'big')+actors[attacker].to_bytes(4,'big')+actors[1-attacker].to_bytes(4,'big'))
       command('r A7 1ff000');command('g 2e5c6')
       text=command('r');assert re.search(r'(?m)^00000200\s',text),text
       dest=O/'after.bin';command(f'S {dest.relative_to(R)} 26000 4000');ram=bytes(0x26000)+dest.read_bytes()
       row=dict(attacker=attacker,right=right,selector=selector,victim_selector=victim_selector,gap=gap,victim_state=ram[actors[1-attacker]+15]&127,health=int.from_bytes(ram[actors[1-attacker]+36:actors[1-attacker]+40],'big'),score=int.from_bytes(ram[base+0x2a80+18*attacker:base+0x2a84+18*attacker],'big'))
       if a.record_actors:
        row['initial_health']=initial_health
        row['victim_raw_state']=ram[actors[1-attacker]+15]
        row['victim_bytes']=ram[actors[1-attacker]:actors[1-attacker]+64].hex()
       results.append(row);print(row,flush=True)
 (O/'results.json').write_text(json.dumps(results,indent=2)+'\n')
finally:
 child.terminate(force=True);log.close()

"""Real BL5 save writes, process restart, and controller-driven restoration.

Uses the existing emulator executable and a disposable cartridge copy only.
"""
from pathlib import Path
import json,shutil,socket,subprocess,time,re,struct
import check_emulator as em
import emulator_host
from check_emulator import Api,ROOT,OUT
from uze_assets import find

folder=ROOT/'build/saves/emulator'
sym={v[2]:int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}

class Session:
 def __init__(self):
  em.OUT=folder
  with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
  (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
  self.log=(folder/'emulator.log').open('a')
  self.proc=emulator_host.launch(folder/'GAUNT128.UZE',folder,self.log)
  self.api=None
  for _ in range(200):
   try:self.api=Api(port,skip_frontend=False);break
   except OSError:time.sleep(.1)
  assert self.api
 def close(self):
  self.api.command('QUIT');self.api.close();self.proc.wait(timeout=15);self.log.close()
 def run(self,name):
  self.api.command(f'RUN_TO {sym[name]//2}')
  try:self.api.wait()
  except TimeoutError:
   self.api.command('PAUSE');print('TIMEOUT',name,self.api.command('READ_REGS'),flush=True)
   print({n:self.get(n) for n in ('s240_enabled','s240_busy','s240_error','monster_paused')},flush=True)
   self.api.screenshot(folder/'failure.png');raise
 def get(self,name,n=1):return int.from_bytes(self.api.memory('SRAM',sym[name],n),'little')
 def put(self,name,value,n=1):self.api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
 def step(self,label,mask=0):
  self.api.command(f'SET_INPUT 0 {mask} 10000');self.api.command('STEP_INTO');self.run(label)
 def tap(self,mask):
  self.api.command(f'SET_INPUT 0 {mask} 5');self.api.frames(8)
  self.api.command('SET_INPUT 0 0 40');self.api.frames(40)
 def menu_tap(self,mask):
  for key in (mask,mask,0,0):self.step('gauntlet_save_menu_ready',key)
 def boot_game(self):
  self.run('gauntlet_boot_ready');self.put('gauntlet_frontend_skip',1);self.run('gauntlet_frame_ready')

def check_panels(session,profiles,selected):
 pages=(OUT/'PAUSE.DAT').read_bytes()
 mode=session.api.command('READ_REGS')['regs'][14]
 offset=7680 if not mode and len(pages)>=11520 else 3840
 asset=pages[offset+512:offset+3840]
 flash=(OUT/'Gauntlet.bin').read_bytes()
 rows=[bytearray(asset[1281+y//3*256+y%3*31:1281+y//3*256+y%3*31+31]) for y in range(24)]
 digits=list(map(int,re.search(r'pause_digits\[10\].*?\{([^}]+)',(ROOT/'pause_data.h').read_text()).group(1).split(',')))
 def number(x,y,value):
  for n in range(4):
   rows[y][x-n]=128 if n and not value else digits[value%10]
   value//=10
 for slot in range(3):
  y=5+slot*6;status=2 if slot<len(profiles) else 1
  template=asset[512+status*44:512+(status+1)*44]
  rows[y][4:26]=template[:22];rows[y+1][4:26]=template[22:]
  rows[y-1][2]=asset[652] if slot==selected else 128
  if status==2:
   p=profiles[slot]
   number(11,y,slot+2);number(24,y,2 if slot==1 else 1)
   number(11,y+1,p['player_health']);number(24,y+1,p['player_treasure'])
 ram=session.api.memory('SRAM',0,4096)
 for y,row in enumerate(rows):
  a=struct.unpack_from('<H',flash,sym['s240_map_rows']+y*2)[0]
  assert ram[a:a+31]==row,('slot map row',y,list(ram[a:a+31]),list(row))
 for y in range(8):
  a=(sym['s240_cache']+y*256)&4095;b=1376+y*256
  assert ram[a:a+160]==asset[b:b+160],('slot font/border cache',y)
 assert not session.get('s240_error')

def main():
 folder.mkdir(parents=True,exist_ok=True)
 for n in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(OUT/n,folder/n)
 original=(folder/'GAUNT128.UZE').read_bytes();_,at,size=find(original,'SAVES.DAT');assert size==3072
 original=original[:at]+bytes([255])*size+original[at+size:]
 (folder/'GAUNT128.UZE').write_bytes(original)
 profiles=[];s=Session()
 try:
  s.boot_game();assert s.get('player_health',2)==820 and not s.get('player_bombs')
  print('Normal elf starts with 820 HP and zero bombs',flush=True)
  s.step('gauntlet_frame_ready',8);s.step('gauntlet_frame_ready');assert s.get('monster_paused')==1
  guard_start=sym['__bss_end']&65535;guard_end=s.api.command('READ_REGS')['sp']-48
  assert guard_end>guard_start
  s.api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
  for slot in range(3):
   profile=dict(player_class=slot,player_rank=slot+1,player_health=650+slot*100,player_treasure=17+slot,player_keys=2+slot,player_bombs=1+slot,player_upgrades=slot+4)
   for k,v in profile.items():s.put(k,v,2 if k in ('player_health','player_treasure') else 1)
   s.put('player_count',2 if slot==1 else 1)
   if slot==1:
    second={28:3,25:2,4:777,6:31,17:4,18:2,29:7}
    for offset,value in second.items():
     s.api.command(f'WRITE_MEM SRAM {(sym["other"]+offset)&4095} '+' '.join(map(str,value.to_bytes(2 if offset in (4,6) else 1,'little'))))
   s.put('gauntlet_level',slot+1)
   profiles.append(profile)
   s.step('gauntlet_save_menu_ready',4);s.menu_tap(0)
   for _ in range(slot):s.menu_tap(32)
   assert s.api.command('READ_REGS')['regs'][15]==slot
   check_panels(s,profiles[:slot],slot)
   s.api.frames(3)
   s.api.screenshot(folder/f'slot-{slot+1}-before.png')
   # Start is released by the queued frame duration while SaveMenu waits.
   s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('gauntlet_frame_ready')
   s.step('gauntlet_frame_ready');assert s.get('monster_paused')==1
   print('Saved slot',slot+1,flush=True)
  guard=s.api.memory('SRAM',guard_start,guard_end-guard_start)
  stack_guard=next((i for i,v in enumerate(guard) if v!=165),len(guard))
  assert stack_guard>=32,('save stack guard',stack_guard)
 finally:s.close()
 saved=(folder/'GAUNT128.UZE').read_bytes()
 assert saved[:at]==original[:at] and saved[at+size:]==original[at+size:]
 for slot in range(3):assert saved[at+slot*1024:at+slot*1024+4]==b'GSV1',('missing persisted slot',slot)
 print('All three records persisted to the cartridge; executable/assets unchanged',flush=True)
 for slot in range(3):
  s=Session()
  try:
   s.run('gauntlet_frontend_ready');s.tap(8);s.run('gauntlet_frontend_ready')
   assert s.get('gauntlet_frontend')==2
   s.tap(8);s.run('gauntlet_frontend_ready');assert s.get('gauntlet_frontend')==3
   s.tap(128);s.run('gauntlet_frontend_ready')
   s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('gauntlet_save_menu_ready')
   s.menu_tap(0)
   for _ in range(slot):s.menu_tap(32)
   check_panels(s,profiles,slot)
   s.api.frames(3)
   s.api.screenshot(folder/f'slot-{slot+1}-load.png')
   s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('gauntlet_frame_ready')
   assert s.get('gauntlet_level')==slot+1
   assert s.get('player_count')==(2 if slot==1 else 1)
   for k,v in profiles[slot].items():assert s.get(k,2 if k in ('player_health','player_treasure') else 1)==v,(slot,k,v,s.get(k,2))
   if slot==1:
    for offset,value in second.items():assert int.from_bytes(s.api.memory('SRAM',sym['other']+offset,2 if offset in (4,6) else 1),'little')==value
   assert not s.get('save_pending') and not s.get('s240_error')
   print('Restarted and loaded slot',slot+1,flush=True)
  finally:s.close()
 report=dict(passed=True,slots=3,all_panel_maps_and_font_cache=True,real_bl5_writes=True,process_restart=True,controller_save_load=True,local_coop_profiles=True,save_stack_guard=stack_guard,normal_elf_health=820,only_save_extent_changed=True,profiles=profiles)
 (ROOT/'build/saves/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
 print(report,flush=True)

if __name__=='__main__':main()

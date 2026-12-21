"""Real BL5 party save/reload plus AVR host/client checkpoint handoff."""
from pathlib import Path
import hashlib,json,shutil
import check_saves_emulator as saves
from check_emulator import ROOT,OUT
from uze_assets import find

folder=ROOT/'build/shared-checkpoints/emulator'
host=dict(player_class=0,player_rank=2,player_health=650,player_treasure=123,
          player_keys=4,player_bombs=2,player_upgrades=6)
partner={28:3,25:3,4:777,6:321,17:5,18:3,29:7}


def main():
 folder.mkdir(parents=True,exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(OUT/name,folder/name)
 saves.folder=folder;sym=saves.sym
 original=(folder/'GAUNT128.UZE').read_bytes();_,at,size=find(original,'SAVES.DAT')
 original=original[:at]+b'\xff'*size+original[at+size:];(folder/'GAUNT128.UZE').write_bytes(original)
 def check(s):
  for name,value in host.items():assert s.get(name,2 if name in ('player_health','player_treasure') else 1)==value,(name,s.get(name,2),value)
  for off,value in partner.items():assert int.from_bytes(s.api.memory('SRAM',sym['other']+off,2 if off in (4,6) else 1),'little')==value,('partner',off,value)
 def write(s,address,data):s.api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
 def phase(s,value):write(s,sym['s240_workspace']+1117,bytes([value]))
 def wire_ready(s):
  now=s.get('vsync_counter',2)*17&65535
  serial=bytearray(42);serial[32:34]=now.to_bytes(2,'little');serial[34]=6
  write(s,sym['serial'],serial);write(s,sym['s240_workspace']+1118,b'\0');write(s,sym['s240_workspace']+1885,now.to_bytes(2,'little'))
 def service(s,value,seat):
  phase(s,value);s.put('view_player',seat);s.put('link_state',2);wire_ready(s)
  s.api.command('STEP_INTO');s.run('LinkService')
  s.api.command('STEP_INTO');s.run('LinkTick')
 s=saves.Session()
 try:
  s.boot_game();s.step('gauntlet_frame_ready',8);s.step('gauntlet_frame_ready');assert s.get('monster_paused')==1
  for name,value in host.items():s.put(name,value,2 if name in ('player_health','player_treasure') else 1)
  for off,value in partner.items():write(s,sym['other']+off,value.to_bytes(2 if off in (4,6) else 1,'little'))
  s.put('gauntlet_level',3);s.put('player_count',2);s.put('link_state',3)
  write(s,sym['password_key'],bytes([7,29]))
  # A confirmed host SELECT opens saves; writing uses the actual BL5 SD path.
  s.step('gauntlet_save_menu_ready',4);s.menu_tap(0)
  s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('gauntlet_frame_ready')
  check(s)
  # A guest cannot open the host's save menu through the same confirmed input.
  s.put('view_player',1);s.step('gauntlet_frame_ready');s.step('gauntlet_frame_ready',4)
  assert s.get('monster_paused')==1
 finally:s.close()
 saved=(folder/'GAUNT128.UZE').read_bytes()
 assert saved[:at]==original[:at] and saved[at+size:]==original[at+size:]
 records=[saved[at+i*512:at+(i+1)*512] for i in (0,1)]
 record=next(v for v in records if v[:4]==b'GSV1')
 assert record[6:10]==bytes([3,2,0,2]) and record[17]==3 and record[26:28]==bytes([7,29])
 s=saves.Session()
 try:
  s.run('gauntlet_frontend_ready');s.tap(8);s.run('gauntlet_frontend_ready')
  for _ in range(2):s.tap(32);s.run('gauntlet_frontend_ready')
  assert s.get('gauntlet_online')==1
  s.tap(8);s.run('gauntlet_frontend_ready');s.tap(128);s.run('gauntlet_frontend_ready')
  s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('gauntlet_save_menu_ready')
  s.menu_tap(0);s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('gauntlet_checkpoint_waiting')
  check(s);assert s.get('save_pending')==2 and s.get('player_count')==1
  tick=s.get('monster_tick',2);s.api.frames(20);check(s)
  assert s.get('monster_tick',2)==tick and not s.get('link_error')
  assert s.get('player_enabled')==1 and s.get('join_notice')==240
  mapping=s.api.memory('SRAM',sym['s240_hud_map'],31)
  cache=s.api.memory('SRAM',sym['s240_cache'],2048)
  font=s.api.memory('FLASH',sym['error_font'],26*5)
  for i,c in enumerate('WAIT PLAYER'.ljust(13)):
   columns=font[(ord(c)-65)*5:(ord(c)-64)*5] if c!=' ' else bytes(5)
   for y in range(8):
    row=sum(((columns[x]>>y)&1)<<(7-x) for x in range(5))
    expected=bytes((0,9,10,135)[(row>>shift)&3] for shift in (6,4,2,0))
    off=y*256+mapping[i]-96
    assert cache[off:off+4]==expected,('waiting glyph',i,c,y,list(cache[off:off+4]),list(expected))
  s.api.screenshot(folder/'waiting-for-partner.png')
  # Run the actual cold snapshot preparation, with the restored partner retained.
  s.run('LinkTick');service(s,18,0);check(s)
  assert s.get('player_count')==2 and s.get('save_pending')==2
  header=s.api.memory('SPIRAM',46976,16);compressed=int.from_bytes(header[7:9],'little')
  assert header[:4]==b'GND3'
  # Decode that same transmitted world as the other seat. This exercises the
  # real codec and StateCopy field table, including the checkpoint marker.
  s.put('save_pending',0);s.put('player_health',111,2);write(s,sym['other']+4,b'\xde\0')
  write(s,sym['local_input']+2,header[9:11]);write(s,sym['local_input']+4,header[7:9])
  service(s,16,1);check(s);assert s.get('save_pending')==2 and s.get('player_count')==2
  write(s,sym['s240_workspace']+1373,b'\x01') # A conflicting fresh hero choice.
  service(s,17,1);check(s);assert s.get('save_pending')==2
  # Only the readiness barrier releases the checkpoint into confirmed play.
  phase(s,13);wire_ready(s);write(s,sym['serial'],bytes([0xb1,0,0x80]));write(s,sym['s240_workspace']+1118,b'\x03')
  s.api.command('STEP_INTO');s.run('gauntlet_frame_ready')
  assert s.get('save_pending')==0 and s.get('link_state')==3;check(s)
  phase(s,8);wire_ready(s);write(s,sym['serial'],bytes([0xb1,0,0x80,0,0,0,0]));write(s,sym['s240_workspace']+1118,b'\x07')
  s.put('input_latched',1);write(s,sym['s240_workspace']+1374,b'\0');write(s,sym['s240_workspace']+1279,b'\0')
  before=s.get('monster_tick',2);s.api.command('STEP_INTO');s.run('gauntlet_frame_ready')
  assert s.get('monster_tick',2)==(before+1)&65535
 finally:s.close()
 # Reload again to check that START cancels a waiting party without consuming it.
 s=saves.Session()
 try:
  s.boot_game();s.put('gauntlet_frontend_skip',0);s.put('save_pending',2);s.put('gauntlet_online',1)
  s.step('gauntlet_frontend_ready',8)
  assert s.get('save_pending')==0 and s.get('gauntlet_frontend')==1
 finally:s.close()
 report=dict(passed=True,real_host_save=True,guest_menu_blocked=True,both_profiles_restored=True,
             waiting_does_not_advance_world=True,waiting_banner_pixels_verified=True,start_cancels_wait=True,host_snapshot_preserves_partner=True,
             client_snapshot_restores_checkpoint_marker=True,guest_choice_does_not_reset_saved_hero=True,
             barrier_releases_confirmed_update=True,only_save_extent_changed=True,compressed_bytes=compressed,
             binary_sha256=hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest())
 (folder/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)


if __name__=='__main__':main()

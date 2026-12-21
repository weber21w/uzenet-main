"""Controller-driven Uzenet startup and measured save/load menu navigation."""
import argparse,hashlib,json,shutil
from pathlib import Path
import check_saves_emulator as saves
from check_emulator import ROOT


def main():
 p=argparse.ArgumentParser();p.add_argument('--firmware',type=Path,default=ROOT/'default');p.add_argument('--out',type=Path,required=True);p.add_argument('--require-fast',action='store_true');a=p.parse_args()
 firmware=a.firmware.resolve();folder=a.out.resolve();folder.mkdir(parents=True,exist_ok=True)
 for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
 saves.folder=folder;saves.OUT=firmware
 saves.sym={v[2]:int(v[0],16) for line in (firmware/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
 sym=saves.sym;s=saves.Session();moves=[]
 def hits(name):return s.api.command(f'READ_PROFILE {sym[name]//2} 1')['samples'][0]['hits']
 def navigate(key,expected,mode):
  s.menu_tap(0)
  s.api.command(f'SET_INPUT 0 {key} 10000');s.api.command('STEP_INTO');s.run('ReadJoypad')
  begin=s.api.command('READ_REGS')['cycle'];frame=s.get('vsync_counter',2)
  s.api.commands(['PROFILE CLEAR','PROFILE ON']);s.api.command('STEP_INTO');s.run('gauntlet_save_menu_ready');s.api.command('PROFILE OFF')
  regs=s.api.command('READ_REGS');r=dict(mode=mode,key=key,slot=regs['regs'][15],status=regs['regs'][16],cycles=(regs['cycle']-begin)&0xffffffff,fields=(s.get('vsync_counter',2)-frame)&65535,save_reads=hits('SaveAccess'),panel_loads=hits('SavePanelLoad'),blank_fields=hits('s240_blank'))
  assert r['slot']==expected and r['status']==1 and s.get('s240_enabled')==1,r
  saves.check_panels(s,[],expected)
  if a.require_fast:assert r['save_reads']==r['panel_loads']==r['blank_fields']==0 and r['fields']<=1,r
  moves.append(r)
  print(json.dumps(r),flush=True)
 try:
  s.run('gauntlet_frontend_ready');s.tap(8);s.run('gauntlet_frontend_ready');assert s.get('gauntlet_frontend')==2
  for _ in range(2):s.tap(32);s.run('gauntlet_frontend_ready')
  assert s.get('gauntlet_online')==1 and s.get('player_count')==1
  s.tap(8);s.run('gauntlet_frontend_ready');assert s.get('gauntlet_frontend')==3
  s.tap(128);s.run('gauntlet_frontend_ready')
  s.api.command('SET_INPUT 0 8 5');s.api.command('STEP_INTO');s.run('SaveMenu');begin=s.api.command('READ_REGS')['cycle'];s.run('gauntlet_save_menu_ready');entry=s.api.command('READ_REGS')['cycle']-begin
  for key,selected in ((32,1),(32,2),(32,0),(16,2),(64,1),(128,2)):navigate(key,selected,'load')
  s.api.frames(3);s.api.screenshot(folder/'load-menu.png')
  s.api.command('SET_INPUT 0 1 5');s.api.command('STEP_INTO');s.run('gauntlet_frame_ready')
  assert s.get('gauntlet_online')==1 and s.get('player_enabled')==1 and not s.get('save_pending') and not s.get('s240_error')
  # A second controller is absent. Matchmaking is automatically attempted by LinkTick.
  s.step('LinkTick')
  s.close();s=None
  s=saves.Session();s.boot_game()
  s.step('gauntlet_frame_ready',8);s.step('gauntlet_frame_ready');assert s.get('monster_paused')==1
  s.step('gauntlet_save_menu_ready',4)
  for key,selected in ((32,1),(32,2),(32,0),(16,2),(64,1),(128,2)):navigate(key,selected,'save')
  s.api.frames(3);s.api.screenshot(folder/'save-menu.png')
  report=dict(passed=True,binary_sha256=hashlib.sha256((firmware/'GAUNT128.UZE').read_bytes()).hexdigest(),online_selected=True,B_starts_new_game=True,automatic_LinkTick=True,initial_load_cycles=entry,moves=moves)
  (folder/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2),flush=True)
 finally:
  if s is not None:s.close()


if __name__=='__main__':main()

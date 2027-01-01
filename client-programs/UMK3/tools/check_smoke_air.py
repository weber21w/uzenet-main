"""Smoke's native Block air throw, paired pictures, common_slam and drop."""
import json,os,re,struct
from pathlib import Path
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_robot_air import model


def exercise(api,symbols,reset):
    root=Path(__file__).resolve().parents[1]
    out=Path(os.environ.get('UMK3_CHECK_ASSETS',root/'build/actors'))
    s=Scene(api,symbols);cases=[]
    d=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=d.get('MK3.EXE')
    names=('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')
    sources=[Fighter(d.get(f'{n}/{n}.BIN'),exe) for n in names];d.file.close()
    maps=[{int(k,16):v for k,v in a.items()} for a in json.loads((out/'air-slam.json').read_text())['atlas_ids']]
    bank=(out/'MK.DAT').read_bytes();own_table=int(re.search(r'PSX_OWN_TABLE (\d+)',(out/'psx_assets.h').read_text())[1])
    roster=(1,2,3,5,6,4,7,8)
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def y(p):return (word('mk_prop_y',p,True)<<16)+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,victim in enumerate(roster):
      for p in (0,1):
       for mirror in (False,True):
        for first in (p,1-p):
          reset(8,mirror);t=1-p
          for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,victim)
          s.store('mk_dispatch_first',[first]);s.store('mk_no_combos',[1])
          points=[0,0];points[p]=((s.camera()>>16)+(100 if mirror else 220))*65536+12345
          points[t]=points[p]+(-40 if mirror else 40)*65536+41976
          s.place_roots(points);s.face_players()
          pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_native_y',p,-60)
          pair('mk_jump_fields',p,40);pair('mk_movement_step',p,0);words('mk_jump_fraction',p,12345)
          # A real generic-air-hit process gives the victim an explicit
          # full root. A fabricated mid-jump at step zero would instead
          # acquire the base jump controller's lazy fractional carry if
          # its visit precedes capture, unrelated to this throw's physics.
          pair('mk_action',t,4);pair('mk_reaction',t,14);pair('mk_react_age',t,0)
          pair('mk_no_block',t,1);words('mk_prop_y',t,-80);words('mk_jump_fraction',t,54321)
          words('react_pose',t,word('mk_dispatch_pose',t))
          directory=struct.unpack_from('<I',bank,own_table+(slot*16+5)*4)[0]
          rules=bytearray(raw('react_rule',16));rules[t*8:t*8+8]=bank[directory+13*16:directory+13*16+8];s.store('react_rule',rules)
          origins=bytearray(raw('react_origin',8));origins[t*4:t*4+4]=struct.pack('<i',-80*65536+54321);s.store('react_origin',origins)
          trace=model(sources[7],sources[slot],True,first==p,mirror,
              owner_x=s.q16(p),victim_x=s.q16(t),owner_y=-60*65536+12345,victim_y=-80*65536+54321)
          damaged=False
          for age,r in enumerate(trace['fields']):
              field(p,2048 if not age else 0)
              if not age:assert val('mk_throw_owner')==p+1 and val('mk_strike_kind',p)==17,'Smoke Block-close air throw did not start'
              damaged|=r['damage']
              assert word('mk_damage',t)==int(damaged)*(trace['damage']*100+83)//166,('common_slam release damage',victim,p,mirror,first,age)
              assert not val('mk_combo_hits',t) and not val('mk_combo_damage',t),('Smoke common_slam has no explicit combo accounting',victim,p,mirror,first,age)
              assert s.q16(t)==r['victim_x'],('victim full X',victim,p,mirror,first,age,s.q16(t),r['victim_x'])
              assert y(t)==r['victim_y'],('victim full Y',victim,p,mirror,first,age,y(t),r['victim_y'])
              if age<trace['owner_end']:
                  assert y(p)==r['owner_y'],('owner drop full Y',victim,p,mirror,first,age,y(p),r['owner_y'])
                  assert word('mk_dispatch_pose',p)==maps[7][r['owner_pose']],('owner picture',victim,p,mirror,first,age)
              if r['victim_pose'] is not None and age<trace['victim_end']:
                  assert word('mk_dispatch_pose',t)==maps[slot][r['victim_pose']],('victim picture',victim,p,mirror,first,age,word('mk_dispatch_pose',t),maps[slot][r['victim_pose']])
          assert not val('mk_throw_owner') and not val('mk_action',p) and not val('mk_action',t),'air throw did not recover'
          cases.append(dict(victim=victim,player=p,mirror=mirror,first=first,fields=len(trace['fields']),release=trace['release'],owner_end=trace['owner_end'],victim_end=trace['victim_end']))
      print('Smoke native air throw passed against',victim,flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'Smoke air-throw stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)

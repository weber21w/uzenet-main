"""Exact native-field slave matches, retained roots and sky-child separation."""
import json,struct
from native_picture import asset_dir
from native_fixture import Scene

def exercise(api,symbols,reset):
 out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();cases=[]
 programs=json.loads((out/'forming.json').read_text())['programs'];native=json.loads((out/'reactions.json').read_text())['fighters']
 def raw(n,c=2):return s.raw(n,c)
 def val(n,p=0):return raw(n)[p]
 def pair(n,p,v):a=list(raw(n));a[p]=v;s.store(n,a)
 def words(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;s.store(n,struct.pack('<HH',*a))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def field():run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('mk_simulated')
 for r in programs:
  kind=r['program']['kind'];fighter=(1,2,3,5)[r['slot']];subtype={'sky':17,'air':16,'low':12}.get(kind,0)
  dx,dy={'ice':(38,47),'low':(23,40),'air':(32,-34)}.get(kind,(0,0));ground=native[r['slot']]['ground']
  for p in (0,1):
   for face in (0,1):
    reset(fighter,bool(face));t=p^1;s.store('__bss_end',[165]*16);s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[p]);s.store('mk_no_combos',[1])
    pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
    run('mk_input_ready');pair('mk_action',p,11);pair('mk_action_tick',p,0);pair('mk_strike_kind',p,subtype);s.store('cast_rule',bytes(12));s.store('attack_facing',[face if n==p else face^1 for n in (0,1)])
    pair('mk_button_mode',p,0);pair('mk_prop_ready',p,0)
    own_y=-ground
    if kind=='air':
     rules=bytearray(raw('prop_rule',16));rule=json.loads((out/'air-cast.json').read_text())['rules'][0];struct.pack_into('<IBBBB',rules,p*8,*rule);s.store('prop_rule',rules)
     words('prop_origin',p,-80);words('prop_fraction',p,12345);words('mk_prop_y',p,-80);words('mk_jump_fraction',p,12345);pair('mk_prop_ready',p,1);own_y-=80
    matched=None;free_x=None;checked=0
    stop=r['program']['delete']+1
    for age in range(stop):
     if age:run('mk_input_ready')
     base=s.camera()>>16;own=base+(220 if face else 100)+((age%7)-3)*2;other=base+(80 if face else 240)+((age%5)-2)*3
     points=[0,0];fraction=(10001+age*333)&65535;points[p]=(own<<16)+fraction;points[t]=(other<<16)+43210;s.place_roots(points)
     s.store('mk_input_raw',bytes(4));run('mk_simulated')
     assert val('mk_action',p)==11 and val('mk_action_tick',p)==age+1,(kind,p,face,age,'source clock/recovery changed')
     if age in r['program']['match_fields']:matched=(own+(-dx if face else dx),own_y+dy,fraction)
     if matched is not None:
      actual=(struct.unpack('<hh',raw('mk_cast_x',4))[p],struct.unpack('<hh',raw('mk_cast_y',4))[p],struct.unpack('<HH',raw('mk_cast_fraction',4))[p])
      assert actual==matched,(kind,p,face,age,'SLADD/SLANI root and fraction',actual,matched)
      checked+=1
     if kind=='sky' and age>=21:
      if age==21:free_x=other
      assert val('mk_projectile',p)==5 and struct.unpack('<hh',raw('mk_projectile_x',4))[p]==free_x,(p,face,age,'caster-side rematch moved released sky child')
    cases.append(dict(test='every native field: move caster before wake; match only at source SLADD/SLANI; retain full X fraction',kind=kind,player=p,face=face,checked_fields=checked))
  print('Native forming root matches passed:',kind,flush=True)
 assert raw('__bss_end',16)==bytes([165])*16,'forming match path overwrote stack reserve'
 return dict(passed=True,cases=cases,scope='Real process/physics visits with explicit moving-root fixtures; released sky child remains independent.',stack_guard_bytes=16)

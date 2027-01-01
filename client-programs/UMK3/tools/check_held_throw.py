"""An older projectile replaces a held victim's process, not its object.

MKANI double_next_a9 must still write that object's picture and integer
offsets; MKSLAM xfer_to_thrown must replace the reaction at release.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from source_geometry import strike_geometry


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols);cases=[]
    throws=json.loads((out/'throws.json').read_text())['fighters']
    fighters=json.loads((out/'reactions.json').read_text())['fighters']
    strikes=json.loads((out/'extended.json').read_text())['fighters']
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def full_y(p):return (word('mk_prop_y',p,True)<<16)+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    for a in (1,2):
      slot=a-1;r=throws[slot][0]
      write_ages=[n for n,row in enumerate(r['stream'][:r['release']]) if row[-1]&8]
      for p in (0,1):
       for mirror in (False,True):
        for first in (p,1-p):
          reset(a,mirror);t=1-p
          for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,1)
          s.store('mk_dispatch_first',[first]);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1])
          points=[0,0];points[p]=((s.camera()>>16)+160)*65536+12345;points[t]=points[p]+(-48 if mirror else 48)*65536+50001
          s.place_roots(points);s.face_players();words('mk_jump_fraction',t,54321)
          field(p,1);assert val('mk_throw_owner')==p+1,'body throw did not start'
          while val('mk_throw_tick')<write_ages[0]+2:field()
          # Center the real, already-free knife/ice on the currently held
          # object's multipart bounds. It predates the owner's throw.
          l,top,right,bottom=fighters[0]['bounds'][word('mk_dispatch_pose',t)]
          if val('mk_dispatch_face',t):l,right=-right,-l
          x=(s.q16(t)>>16)+48+(l+right)//2;y=-fighters[0]['ground']+word('mk_prop_y',t,True)+(top+bottom)//2
          pair('mk_projectile',p,a+1);pair('mk_projectile_age',p,3);pair('mk_projectile_flip',p,0)
          rule=strikes[slot]['strikes'][5]
          left,_,top,width,height,*_=strike_geometry(rule['box'],rule['flags'],0,0)
          words('mk_projectile_x',p,x-left-width//2);words('mk_projectile_y',p,y-top-height//2)
          hits=word('mk_hits',p);field()
          assert word('mk_hits',p)==hits+1,('older projectile did not hit held victim',a,p,mirror,first,hits,word('mk_hits',p),val('mk_projectile',p),word('mk_dispatch_pose',t),word('mk_prop_y',t,True))
          field();assert val('mk_reaction',t) or val('mk_action',t)==14,'projectile did not transfer victim process'
          wake=next(n for n in write_ages if n>=val('mk_throw_tick'))
          while val('mk_throw_tick')<wake:field()
          run('mk_input_ready');s.store('mk_input_raw',[0,0,0,0]);run('ThrowVisit')
          if first!=p:
              api.command('STEP_OUT');api.wait();run('ThrowVisit')
          row=r['stream'][wake];dx=r['motion'][wake][0]>>16
          # Sub-Zero's second paired step executes ANI_FLIPH before its
          # offset. Apply that source command to the victim's current flip.
          face=val('attack_facing',t)^bool((row[1]^r['stream'][wake-1][1])&0x8000)
          if face!=(row[1]>>15):dx=-dx
          expect_x=((s.q16(p)>>16)+dx)*65536+(s.q16(t)&65535)
          expect_y=(word('mk_prop_y',p,True)+row[3])*65536+(full_y(t)&65535)
          old_y=full_y(t);origin=int.from_bytes(raw('react_origin',8)[t*4:t*4+4],'little',signed=True)
          api.command('STEP_OUT');api.wait()
          assert (s.q16(t),full_y(t))==(expect_x,expect_y),('owner stopped writing held object after independent projectile',a,p,mirror,first,wake,s.q16(t),expect_x,full_y(t),expect_y)
          assert word('mk_dispatch_pose',t)==row[1]&32767,('native double_next_a9 picture write lost to victim process',a,p,mirror,first,wake)
          assert val('attack_facing',t)==face,'paired flip command replaced the current object flip'
          actual_origin=int.from_bytes(raw('react_origin',8)[t*4:t*4+4],'little',signed=True)
          assert actual_origin==origin+expect_y-old_y,'integer write did not rebase independent reaction flight'
          run('mk_simulated')
          while val('mk_throw_tick')<=r['release']:field()
          field();assert val('mk_action',t)==17 and not val('mk_reaction',t),'xfer_to_thrown failed to replace interrupted victim at release'
          cases.append(dict(attacker=a,player=p,mirror=mirror,first=first,projectile='knife' if a==1 else 'ice',forced_wake=wake))
          print('Held throw native writes/release passed',a,p,mirror,first,flush=True)
    return dict(passed=True,cases=cases)

"""Exercise the linked UMK3 command predicates at native timer boundaries."""
import hashlib,json
from source_cooldowns import net_allowed,zoom_allowed
from check_cyrax_rules_avr import cpu,rom,uze,sym,OUT,base,put,call

sym['block_stamp']=sym['mk_clone_stamp']
programs=json.loads((OUT/'command-programs.json').read_text())['programs']
cases=[]


def setup(f,p,mirror,name):
    base(p,mirror)
    row=next(r for r in programs[5 if f==4 else 6] if r['name']==name)
    for q in (0,1):
        put('mk_fighter',q,f)
        if 'fighter_flags' in sym:put('fighter_flags',q,int.from_bytes(rom[sym['fighter_flag_table']+(f-1)*2:][:2],'little'),2)
    history=row['history']
    if mirror:history^=(history&0x111)<<1
    put('motion_history',p,history,2)
    return row


for p in (0,1):
 for mirror in (False,True):
  for now in (0,20,1000,65535):
   for net_age in (0,79,80,81,65535):
    for block_age in (0,47,48,49,65535):
     for hits,netted in ((0,False),(2,False),(3,False),(0,True)):
        row=setup(4,p,mirror,'cyrax-net');t=1-p
        net=(now-net_age)&65535 if net_age else 0
        block=(now-block_age)&65535 if block_age else 0
        put('mk_input_clock',0,now,2);put('mk_zap_stamp',p,net,2);put('block_stamp',p,block,2)
        put('mk_combo_hits',t,hits);put('mk_reaction',t,60 if netted else 0);put('react_edge',t,64 if netted else 0)
        expected=net_allowed(now,net,block,hits,netted)
        actual=call(p,row['trigger'],row['trigger'])
        assert (actual==(11,0)) if expected else actual[0]==0,(p,mirror,now,net,block,hits,netted,expected,actual)
        cases.append(dict(move='net',player=p,mirror=mirror,now=now,last_net=net,last_block=block,hits=hits,netted=netted,accepted=expected))
   for block_age in (0,31,32,33,65535):
        row=setup(7,p,mirror,'stryker-baton-toss')
        block=(now-block_age)&65535 if block_age else 0
        put('mk_input_clock',0,now,2);put('block_stamp',p,block,2)
        expected=zoom_allowed(now,block);actual=call(p,row['trigger'],row['trigger'])
        assert (actual==(76,14)) if expected else actual[0]==0,(p,mirror,now,block,expected,actual)
        cases.append(dict(move='baton-toss',player=p,mirror=mirror,now=now,last_block=block,accepted=expected))
  # A fresh cooldown only gates its own move; it cannot lock teleport,
  # bombs or the independent baton trip.
  for f,name in ((4,'cyrax-teleport'),(4,'cyrax-bomb-full'),(7,'stryker-baton-trip')):
        row=setup(f,p,mirror,name)
        put('mk_input_clock',0,1000,2);put('mk_zap_stamp',p,1000,2);put('block_stamp',p,1000,2)
        put('mk_lk_stamp',p,1,2)
        actual=call(p,row['legal'],row['trigger'])
        assert actual==(row['result'],row['kind'][0]),(p,mirror,name,actual,row)
        cases.append(dict(move=name,player=p,mirror=mirror,test='independent move remains available'))

report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),cases=cases,command_cases=len(cases),authority='UMK3 MOVES q_robo_net/q_swat_zoom; native WORD timestamps, zero sentinel and wrap')
(OUT/'cooldowns-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(dict(passed=True,command_cases=len(cases),uze_sha256=report['uze_sha256']))

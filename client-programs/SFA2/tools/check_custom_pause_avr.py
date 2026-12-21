"""Check original contact counter assignments and per-actor scheduling.

Source frame captures establish initial counters. Victim reaction-entry
transitions and projectile animation waits require separate timeline checks.
"""
import argparse,hashlib,json
from pathlib import Path
from mechanics_avr_model import MechanicsAVR
from import_custom_playback import Capture,OUT
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--build',type=Path,required=True)
folder=p.parse_args().build.resolve();d=MechanicsAVR(folder);proof={};vectors=[]
for name in('ryu','ken','sagat'):
    c=Capture(OUT/('custom-contact-'+name+'-v2'));proof.update(c.proof());raw=(c.folder/'frames.bin').read_bytes()
    for case,plan in enumerate(c.plan['cases']):
        if plan['name']not in('early-jab','jab-block','heavy-contact'):continue
        previous=0
        for field in range(c.period):
            b=raw[(case*c.period+field)*576:(case*c.period+field+1)*576]
            a,v=b[4:260],b[260:516]
            if a[46]>previous and a[39]:
                pause=b[548+13]&31
                assert (a[46],v[46])==(pause>>2,pause),(name,case,field)
                vectors.append((pause,a[46],v[46]));break
            previous=a[46]
        else:raise AssertionError((name,case,'No source contact'))
cases=0
for raw,owner,target in vectors:
    for slot in(0,1):
        d.fresh();d.r[16]=slot^1;d.r[6]=0;d.r[18]=raw;d.call('CustomContactPause')
        assert d.num('custom_pause',1,slot)==owner
        assert d.num('custom_pause',1,slot^1)==target
        assert d.num('game',1,51)==min(owner,target)
        cases+=1
# Source stores replace earlier counters in contact order. A projectile
# updates the victim and retains its player's independent existing pause.
for first in(0,1,6,10,18):
    for second in(0,1,6,10,18):
        for common in(0,1,7,18):
            for victim in(0,1):
                for projectile in(False,True):
                    for raw in(0,1,3,4,10,14,31):
                        d.fresh();d.put('custom_pause',[first,second]);d.val('game',common,1,51)
                        d.r[16]=victim;d.r[6]=3 if projectile else 0;d.r[18]=raw;d.call('CustomContactPause')
                        wanted=[first,second];wanted[victim]=raw
                        wanted[victim^1]=max(wanted[victim^1],common)if projectile else raw>>2
                        assert list(d.get('custom_pause',2))==wanted,(first,second,common,victim,projectile,raw)
                        assert d.num('game',1,51)==min(wanted)
                        cases+=1
# An ordered CC trade must retain different pauses; taking a maximum would
# incorrectly freeze both players for the long victim duration.
d.fresh()
for victim,raw in((1,10),(0,14)):
    d.r[16]=victim;d.r[6]=0;d.r[18]=raw;d.call('CustomContactPause')
assert d.get('custom_pause',2)==bytes([14,3])
# Execute real game updates: positions, recovery clocks, mode clocks and
# outgoing attack eligibility must obey the actor-specific mask.
for slot in(0,1):
    d.match(0,slot,slot);d.val('game',128,2,0);d.val('game',224,2,10)
    d.put('custom_timer',[50,50]);d.put('custom_pause',[2,10]if slot==0 else[10,2]);d.val('game',2,1,51)
    initial=[2,10]if slot==0 else[10,2]
    for tick in range(12):
        before=[d.num('game',2,i*10)for i in(0,1)]
        d.call('GameStep',0,0)
        assert list(d.get('custom_timer',2))==[49-tick]*2
        mask=0
        for i in(0,1):
            paused=tick<initial[i];mask|=int(paused)<<i
            after=d.num('game',2,i*10)
            assert (after==before[i])==paused,(slot,tick,i,before[i],after,paused)
            assert d.num('custom_pause',1,i)==max(0,initial[i]-tick-1)
        assert d.mem[d.sym['walk_cache']+175]==mask
        assert d.num('game',1,51)==max(0,2-tick-1)
        cases+=1
report=dict(passed=True,cases=cases,original_contact_assignments=len(vectors),
    source_counter_assignment_and_ordered_trade=True,per_actor_motion_freeze=True,
    mode_clock_continues=True,projectile_retains_player_pause=True,
    victim_entry_and_projectile_animation_timeline_checks_required=True,
    only_raw_SPI_substituted=True,hardware_tested=False,
    code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest(),source_sha256=proof)
(folder/'custom-pause-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items()if k!='source_sha256'}))

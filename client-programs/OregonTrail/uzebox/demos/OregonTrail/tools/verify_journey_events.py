#!/usr/bin/env python3
"""Verify the production event scan against the original TAS first leg."""
import ctypes as C
import json
from pathlib import Path
import subprocess
import tempfile
from party_wire import Party
from applesoft_float import decode
from verify_daily_sim import from_vector
ROOT=Path(__file__).resolve().parents[1]


def main():
    vectors=json.loads((ROOT/'tests/fixtures/daily_original.json').read_text())['vectors']
    original=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['calls']
    # Original MENU/1000 talk draw precedes the first event scan. The daily
    # vectors start later, at 3200, after all fifteen event draws.
    seed=next(c['seed_after'] for c in original if c['line']=='1000')
    with tempfile.TemporaryDirectory(prefix='oregon-events-') as directory:
        library=Path(directory)/'events.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',
                        str(ROOT/'journey_events.c'),str(ROOT/'grave_game.c'),str(ROOT/'daily_sim.c'),str(ROOT/'oregon_float.c'),
                        str(ROOT/'oregon_random.c'),'-o',str(library)],check=True)
        lib=C.CDLL(str(library))
        callback=C.CFUNCTYPE(C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint16))
        lib.OregonJourneyEvents.argtypes=[C.POINTER(Party),callback]
        lib.OregonJourneyEvents.restype=C.c_uint8
        lib.OregonDailyAdvance.argtypes=[C.POINTER(Party),C.c_uint8,C.c_uint8]
        lib.OregonJourneyRemoveMember.argtypes=[C.POINTER(Party),C.c_uint8]
        p=from_vector(vectors[0]['before']);p.random_state[:]=bytes.fromhex(seed);p.random_ready=1
        notices=[]
        @callback
        def notice(kind,subject,value,losses):
            notices.append((kind,subject,value,p.day,bytes(p.random_state).hex()))
            return 1  # The TAS answers Y to PART.LIB's repair question.
        expected_notices=[(9,5,0,2,'806c92bae6'),(10,5,0,2,'7e720c1a9e'),
                          (17,0,4,8,'80214fc68e')]
        for index in (0,2,7):
            acute=lib.OregonJourneyEvents(C.byref(p),notice)
            lib.OregonDailyAdvance(C.byref(p),0,acute)
            expected=vectors[index]['after'];s=expected['scalars']
            assert p.day==int(s['AD']) and p.items[6]==round(s['PF'])
            assert abs(decode(bytes(p.simulation[0]))-s['H'])<0.004
            assert abs(decode(bytes(p.simulation[1]))-s['AR'])<0.008
            assert p.miles+p.miles_frac/256==s['M']
            assert p.leg_remaining+p.leg_frac/256==s['D']
            assert bytes(p.random_state).hex()==vectors[index]['random_after_weather']
            assert list(p.items[:6])==[round(x) for x in expected['arrays']['I'][2:8]]
            assert list(p.condition)==[int(x) for x in expected['arrays']['H1']]
        assert notices==expected_notices,notices
        assert p.day==9 and not p.leg_remaining and p.items[6]==1869
        # TOMB.LIB swaps the last member into the vacated slot, retains the
        # deceased name at the tail, and caps health at 105 before continuing.
        from party_wire import sample_party
        q=sample_party();q.health=130;q.health_frac=87
        q.condition[:]=[0,1,2,0,4];q.duration[:]=[0,9,8,0,7]
        lib.OregonJourneyRemoveMember(C.byref(q),1)
        assert [n.value for n in q.names]==[b'ALICE',b'Eve',b'Clara',b'Dan',b'Bob']
        assert list(q.condition)==[0,4,2,0,-1] and list(q.duration)==[0,7,8,0,7]
        assert q.alive==15 and q.health==105 and q.health_frac==0
        lib.OregonJourneyRemoveMember(C.byref(q),2)
        assert [n.value for n in q.names]==[b'ALICE',b'Eve',b'Dan',b'Clara',b'Bob']
        assert q.alive==7 and list(q.condition)==[0,4,0,-1,-1]
        for who in (2,1,0):lib.OregonJourneyRemoveMember(C.byref(q),who)
        assert q.alive==0 and q.phase==3
        result={'status':'PASS','death_swap_and_health_cap':'PASS: TOMB.LIB 50000/50005 source boundaries','source':'Original TAS, OREGON TRAIL/PART.LIB and eight recorded daily updates',
                'travel_days':3,'rest_days':5,'arrival':[1848,4,9],'food':p.items[6],
                'health':decode(bytes(p.simulation[0])),'original_health':vectors[7]['after']['scalars']['H'],
                'rng_after_last_travel_day':bytes(p.random_state).hex(),
                'events':['wagon tongue repaired; one rest day','wrong trail; four rest days'],
                'scope':'Continuous first leg with original RNG; later event branches are not certified by this fixture'}
    (ROOT/'tests/results/journey_events_native.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__=='__main__':main()

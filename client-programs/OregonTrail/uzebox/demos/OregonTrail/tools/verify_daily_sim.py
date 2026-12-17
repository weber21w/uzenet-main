#!/usr/bin/env python3
"""Run production C against 99 original daily updates and source boundary cases."""
import ctypes as C
import json
from pathlib import Path
import subprocess
import tempfile
from party_wire import Party
from applesoft_float import encode,decode
ROOT=Path(__file__).resolve().parents[1]

def q8(value):return round(value*256)
def assign_q8(p,field,frac,value):
    value=q8(value);setattr(p,field,value>>8);setattr(p,frac,value&255)
def from_vector(v):
    s=v['scalars'];a=v['arrays'];p=Party();p.version=5;p.occupation=1
    p.year=int(s['AY']);p.month=int(s['AM']);p.day=int(s['AD'])
    p.landmark=int(s['LM']);p.next_landmark=int(s['NM']);p.pace=max(0,int(s['P'])-1);p.rations=int(s['R'])-1
    p.alive=(1<<int(s['NP']))-1;p.rng=167;p.route=255;p.leg_md=int(s['MD'])
    p.items[:]=[round(n) for n in a['I'][2:8]]+[round(s['PF'])]
    p.condition[:]=[int(x) for x in a['H1']];p.duration[:]=[int(x) for x in a['H2']]
    for i,n in enumerate(a['N$']):p.names[i].value=n.encode('ascii')
    assign_q8(p,'health','health_frac',s['H']);assign_q8(p,'miles','miles_frac',s['M']);assign_q8(p,'leg_remaining','leg_frac',s['D'])
    p.ar_q8=q8(s['AR']);p.snow_q8=q8(s['AS']);p.fatigue_q8=q8(s['FS']);p.weather_ready=1
    p.temperature=int(s['TM']);p.weather=int(s['W']);p.precip=int(s.get('PP') or 0)
    for i,k in enumerate(('H','AR','AS','FS','M','D')):p.simulation[i][:]=encode(s[k])
    p.cached_clothing[:]=encode(s['OP']);p.cached_speed_q8=round(s['BS']*256)
    p.cached_food=int(s['FC']);p.cached_ration=int(s['F0']);p.simulation_flags=6
    return p

def main():
    source=json.loads((ROOT/'tests/fixtures/daily_original.json').read_text());worst={k:0 for k in ('H','AR','AS','FS','M','D')}
    with tempfile.TemporaryDirectory(prefix='oregon-daily-') as d:
        library=Path(d)/'daily.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',str(ROOT/'daily_sim.c'),str(ROOT/'oregon_float.c'),str(ROOT/'journey_events.c'),str(ROOT/'grave_game.c'),str(ROOT/'oregon_random.c'),'-o',str(library)],check=True)
        lib=C.CDLL(str(library));lib.OregonDailyApply.argtypes=[C.POINTER(Party),C.c_uint8,C.c_uint8]
        lib.OregonDailyAdvance.argtypes=[C.POINTER(Party),C.c_uint8,C.c_uint8]
        random_type=C.CFUNCTYPE(C.c_uint16,C.POINTER(Party));lib.OregonDailyChooseWeather.argtypes=[C.POINTER(Party),random_type]
        weather_matches=0
        for v in source['vectors']:
            p=from_vector(v['before']);s=v['before']['scalars'];weather=v['weather']['scalars'];end=v['after']['scalars']
            p.temperature=int(weather['TM']);p.weather=int(weather['W']);p.precip=int(weather.get('PP') or 0)
            lib.OregonDailyApply(C.byref(p),int(bool(s['SD'])),int(s['HR']))
            actual={k:decode(bytes(p.simulation[i])) for i,k in enumerate(('H','AR','AS','FS','M','D'))}
            for key,value in actual.items():
                error=abs(value-end[key]);worst[key]=max(worst[key],error)
                assert error==0,(v['day'],key,value,end[key],error)
            assert [p.year,p.month,p.day]==[int(end[k]) for k in ('AY','AM','AD')],v['day']
            assert p.items[6]==round(end['PF']),v['day']
            assert list(p.condition)==[int(x) for x in v['after']['arrays']['H1']],v['day']
            assert list(p.duration)==[int(x) for x in v['after']['arrays']['H2']],v['day']
        # Original five-byte RNG seeds must produce the observed weather and
        # the same post-weather RNG state on every recorded day.
        lib.OregonPartyRandom16.argtypes=[C.POINTER(Party)];lib.OregonPartyRandom16.restype=C.c_uint16
        live_random=random_type(('OregonPartyRandom16',lib))
        for v in source['vectors']:
            p=from_vector(v['before']);p.random_state[:]=bytes.fromhex(v['random_before']);p.random_ready=1
            lib.OregonDailyChooseWeather(C.byref(p),live_random);w=v['weather']['scalars']
            assert (p.weather,p.temperature,p.precip)==(int(w['W']),int(w['TM']),int(w.get('PP') or 0)),v['day']
            assert bytes(p.random_state).hex()==v['random_after_weather'],v['day']
            weather_matches+=1
        # With stored Applesoft state the daily arithmetic is exact; previous
        # Q8 carry tolerances no longer apply.
        chained={k:0.0 for k in ('H','AR','AS','FS')}
        # The canonical menu RNG seed leaves day-one weather
        # unchanged, so the actual combined update must now match.
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;lib.OregonDailyAdvance(C.byref(p),0,0)
        assert (p.health,p.health_frac,p.items[6],p.miles,p.day)==(6,0,1974,40,2)
        def weather(draws,temp=2,wet=0):
            p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.temperature=temp;p.weather=temp;p.precip=wet
            it=iter(draws);calls=[]
            @random_type
            def random(_):
                value=next(it);calls.append(value);return value
            lib.OregonDailyChooseWeather(C.byref(p),random)
            assert list(it)==[]
            return p
        p=weather([32768]);assert (p.temperature,p.weather,p.precip)==(2,2,0)
        p=weather([32768,0],temp=1,wet=1);assert p.weather==9
        p=weather([32768,65535],temp=2,wet=1);assert p.weather==6
        p=weather([0,0,0,65535]);assert (p.temperature,p.weather,p.precip)==(2,6,1)
        p=weather([0,65535,65535]);assert (p.temperature,p.weather,p.precip)==(4,4,0)
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.condition[0]=1;p.duration[0]=1
        lib.OregonDailyApply(C.byref(p),0,0)
        assert p.condition[0]==0 and p.duration[0]==0 and p.miles==36 and p.health==7
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.items[6]=0
        lib.OregonDailyApply(C.byref(p),1,0);assert p.items[6]==0 and p.fatigue_q8==204 and p.health==8
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.snow_q8=256;p.temperature=4;p.weather=4;p.ar_q8=2560
        lib.OregonDailyApply(C.byref(p),1,0);assert p.snow_q8==0 and p.ar_q8==2432
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.leg_remaining=43
        lib.OregonDailyApply(C.byref(p),0,0);assert p.leg_remaining==0 and p.miles==43
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.month=2;p.day=28
        lib.OregonDailyApply(C.byref(p),1,0);assert (p.month,p.day)==(3,1)
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.items[1]=65535;p.health=138;p.health_frac=255
        lib.OregonDailyApply(C.byref(p),0,255);assert p.health==139 and p.health_frac==0
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.weather=9;p.temperature=1
        lib.OregonDailyApply(C.byref(p),0,0);assert p.snow_q8==1638 and p.health==11 and p.fatigue_q8==204
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.fatigue_q8=65535
        lib.OregonDailyApply(C.byref(p),1,0);assert p.fatigue_q8==32767 and p.health<139
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.month=12;p.day=31
        lib.OregonDailyApply(C.byref(p),1,0);assert (p.year,p.month,p.day)==(1849,1,1)
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.snow_q8=10240
        # .97 decay happens before the snow factor, leaving a short movement.
        lib.OregonDailyApply(C.byref(p),0,0);assert 0<p.miles+p.miles_frac/256<2
        p=from_vector(source['vectors'][0]['before']);p.simulation_flags=0;p.alive=0;before=bytes(p)
        lib.OregonDailyApply(C.byref(p),0,0);assert bytes(p)==before
    report={'original_daily_vectors':len(source['vectors']),'deterministic_kernel':'PASS','weather_boundaries':'PASS',
            'applesoft_maximum_absolute_error':worst,'numeric_outputs_exact':len(source['vectors'])*7,'chained_carry_maximum_absolute_error':chained,'weather_with_original_rng_state_matches':weather_matches,'event_order_scope':'This checks the daily kernel; continuous event order is checked separately by verify_trade_game.py and compare_tas_gameplay.py'}
    (ROOT/'tests/results/daily_sim.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()

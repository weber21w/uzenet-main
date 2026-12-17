#!/usr/bin/env python3
"""Check river rules and all original TAS crossing-animation RNG transitions."""
import ctypes as C
import json
from pathlib import Path
import subprocess
import tempfile
from party_wire import Party
from verify_daily_sim import from_vector
ROOT=Path(__file__).resolve().parents[1]

class Geometry(C.Structure):
    _fields_=[('depth_tenths',C.c_uint16),('width',C.c_uint16),('speed_q8',C.c_uint32),('bottom',C.c_uint8),('optional',C.c_uint8),('speed',C.c_uint8*5)]
class Loss(C.Structure):
    _fields_=[('item',C.c_uint16*7),('drowned_mask',C.c_uint8)]
class Outcome(C.Structure):
    _fields_=[('loss',Loss),('message',C.c_uint8)]
class Stroke(C.Structure):
    _fields_=[(name,C.c_uint8) for name in ('x1','y1','x2','y2','color','random_x','random_y')]


def main():
    source=json.loads((ROOT/'tests/fixtures/river_original.json').read_text())
    days=json.loads((ROOT/'tests/fixtures/daily_original.json').read_text())['vectors']
    with tempfile.TemporaryDirectory(prefix='oregon-river-') as directory:
        library=Path(directory)/'river.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',
            *[str(ROOT/n) for n in ('river_game.c','daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(library)],check=True)
        lib=C.CDLL(str(library));party=C.POINTER(Party)
        lib.OregonRiverMeasure.argtypes=[party,C.POINTER(Geometry)]
        lib.OregonRiverFloat.argtypes=[party,C.POINTER(Geometry),C.c_uint8,C.POINTER(Outcome)]
        lib.OregonRiverFord.argtypes=lib.OregonRiverFloat.argtypes
        lib.OregonRiverFerry.argtypes=lib.OregonRiverFloat.argtypes
        lib.OregonRiverAnimationStep.argtypes=[party,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(Stroke)]
        lib.OregonDailyAdvance.argtypes=[party,C.c_uint8,C.c_uint8]
        lib.OregonPartyRandomRange.argtypes=[party,C.c_uint16]
        callback=C.CFUNCTYPE(C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint16))
        lib.OregonJourneyEvents.argtypes=[party,callback]
        @callback
        def notice(kind,subject,value,losses):return 1
        transitions=0
        for v in source['vectors']:
            p=from_vector(v['before']);p.random_state[:]=bytes.fromhex(v['random_before']);p.random_ready=1
            g=Geometry();assert lib.OregonRiverMeasure(C.byref(p),C.byref(g))
            assert g.depth_tenths==round(v['geometry']['RD']*10)
            assert g.width==round(v['geometry']['RW'])
            assert abs(g.speed_q8/256-v['geometry']['RS'])<0.004
            out=Outcome();assert lib.OregonRiverFloat(C.byref(p),C.byref(g),v['guide'],C.byref(out))
            assert out.message==9 and not any(out.loss.item) and not out.loss.drowned_mask
            assert bytes(p.random_state).hex()==v['animation_seed']
            s=v['after']['scalars'];assert p.items[6]==round(s['PF']) and p.day==int(s['AD'])
            assert abs(p.health+p.health_frac/256-s['H'])<0.004
            stroke=Stroke()
            for index,expected in enumerate(v['steps']):
                assert lib.OregonRiverAnimationStep(C.byref(p),2,0,index,C.byref(stroke))
                assert list(bytes(stroke))==expected['stroke'],(v['landmark'],index,list(bytes(stroke)),expected)
                assert bytes(p.random_state).hex()==expected['seed_after'],(v['landmark'],index)
                transitions+=2
            before=bytes(p)
            assert not lib.OregonRiverAnimationStep(C.byref(p),2,0,114,C.byref(stroke))
            assert bytes(p)==before
        # Continuous first two legs, both floats, and the TAS's one-day camp at
        # Big Blue. No state/RNG injection between the original departure and
        # final crossing. First-leg repair answers match the TAS.
        p=from_vector(days[0]['before']);p.random_state[:]=bytes.fromhex('7c1a00ca79');p.random_ready=1
        for landmark,distance in ((1,102),(2,83)):
            p.leg_remaining=distance;p.leg_frac=0;p.next_landmark=landmark;p.leg_md=20
            lib.OregonJourneyBeginLeg(C.byref(p))
            while p.simulation[5][0]:
                acute=lib.OregonJourneyEvents(C.byref(p),notice);lib.OregonDailyAdvance(C.byref(p),0,acute)
            p.landmark=landmark;lib.OregonPartyRandomRange(C.byref(p),3)
            if landmark==2:
                expected=source['checkpoints']['big_blue_arrival']['state']
                assert bytes(p.random_state).hex()==expected['random_state'] and p.day==12 and p.items[6]==1824
                lib.OregonDailyAdvance(C.byref(p),1,0)  # TAS river-menu option 3.
            g=Geometry();lib.OregonRiverMeasure(C.byref(p),C.byref(g));out=Outcome()
            assert lib.OregonRiverFloat(C.byref(p),C.byref(g),1,C.byref(out)) and out.message==9
            for i in range(114):assert lib.OregonRiverAnimationStep(C.byref(p),2,0,i,C.byref(Stroke()))
            expected=source['checkpoints']['kansas_crossed' if landmark==1 else 'big_blue_crossed']['state']
            assert bytes(p.random_state).hex()==expected['random_state'],(landmark,bytes(p.random_state).hex(),expected['random_state'])
            assert [p.year,p.month,p.day]==expected['date'] and list(p.items)==expected['items']
            assert abs(p.health+p.health_frac/256-expected['health'])<0.008
            assert abs(p.ar_q8/256-expected['water'])<0.008
        # Rejected shallow floats do not change physiology or RNG. A float at
        # <=2.5 feet still draws its zero-probability outcome after resting.
        p=from_vector(days[0]['before']);p.random_state[:]=bytes.fromhex('7c1a00ca79');p.random_ready=1
        g=Geometry(14,600,768,0,2);before=bytes(p);out=Outcome()
        assert not lib.OregonRiverFloat(C.byref(p),C.byref(g),1,C.byref(out)) and bytes(p)==before
        g.depth_tenths=20;copy=Party.from_buffer_copy(bytes(p))
        lib.OregonDailyAdvance(C.byref(copy),1,0);lib.OregonPartyRandomRange(C.byref(copy),1)
        assert lib.OregonRiverFloat(C.byref(p),C.byref(g),1,C.byref(out))
        assert bytes(p)==bytes(copy)
        # Source RC(3,2)+AR must widen before addition on the 16-bit AVR.
        p.landmark=12;p.ar_q8=65535;p.simulation_flags=0;lib.OregonRiverMeasure(C.byref(p),C.byref(g))
        assert g.speed_q8==67327
        result={'status':'PASS','original_float_crossings':4,'animation_strokes':456,
            'animation_rng_transitions':transitions,'geometry_matches':4,
            'continuous_route':'Independence -> Kansas River float -> Big Blue River -> one camp day -> float',
            'final_date':[1848,4,14],'final_food':1794,'final_rng':source['checkpoints']['big_blue_crossed']['state']['random_state'],
            'scope':'Original TAS success paths and shallow boundaries; other loss/ferry branches remain unverified'}
    (ROOT/'tests/results/river_game_native.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()

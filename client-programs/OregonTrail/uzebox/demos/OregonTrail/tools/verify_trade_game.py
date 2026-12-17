#!/usr/bin/env python3
"""Check original trade ordering and continuous progression to Oregon on the observed TAS route."""
import ctypes as C
import json
from pathlib import Path
import subprocess
import tempfile
from party_wire import Party
from applesoft_float import decode
from verify_river_game import Geometry,Outcome,Stroke
from compare_tas_gameplay import party_from_original
ROOT=Path(__file__).resolve().parents[1]

class Offer(C.Structure):
    _fields_=[('give_count',C.c_uint16),('receive_count',C.c_uint16),
              ('give_item',C.c_uint8),('receive_item',C.c_uint8),('status',C.c_uint8),('female',C.c_uint8)]


def main():
    source=json.loads((ROOT/'tests/fixtures/trade_original.json').read_text())
    with tempfile.TemporaryDirectory(prefix='oregon-trade-') as directory:
        library=Path(directory)/'trade.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',
            *[str(ROOT/n) for n in ('trade_game.c','river_game.c','daily_sim.c','oregon_float.c','oregon_random.c','journey_events.c','grave_game.c')],'-o',str(library)],check=True)
        lib=C.CDLL(str(library));party=C.POINTER(Party)
        lib.OregonTradePrepare.argtypes=[party,C.POINTER(Offer)]
        lib.OregonTradeAccept.argtypes=[party,C.POINTER(Offer)]
        lib.OregonDailyAdvance.argtypes=[party,C.c_uint8,C.c_uint8]
        lib.OregonPartyRandomRange.argtypes=[party,C.c_uint16]
        lib.OregonRiverMeasure.argtypes=[party,C.POINTER(Geometry)]
        lib.OregonRiverFloat.argtypes=[party,C.POINTER(Geometry),C.c_uint8,C.POINTER(Outcome)]
        lib.OregonRiverAnimationStep.argtypes=[party,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(Stroke)]
        callback=C.CFUNCTYPE(C.c_uint8,C.c_uint8,C.c_uint8,C.c_uint8,C.POINTER(C.c_uint16))
        lib.OregonJourneyEvents.argtypes=[party,callback]
        lib.OregonJourneyBeginLeg.argtypes=[party]
        notices=[]
        @callback
        def notice(kind,subject,value,losses):notices.append((kind,subject,value));return 1
        def check(p,name,tolerance=0.008):
            original=source['checkpoints'][name]['state']
            assert [p.year,p.month,p.day]==original['date']
            assert list(p.items)==original['items'],(name,list(p.items),original['items'])
            assert p.money==round(original['cash_dollars']*20)
            assert [n.value.decode() for n in p.names]==original['names']
            assert p.alive.bit_count()==original['survivors']
            assert [p.weather,p.temperature,p.precip]==[original['weather'],original['temperature'],original['precip']]
            assert bytes(p.random_state).hex()==original['random_state'],(name,bytes(p.random_state).hex(),original['random_state'])
            assert abs(decode(bytes(p.simulation[0]))-original['health'])<tolerance
            assert abs(decode(bytes(p.simulation[1]))-original['water'])<tolerance
            assert abs(decode(bytes(p.simulation[4]))-original['miles'])<0.00001,(name,decode(bytes(p.simulation[4])),original['miles'])
            assert decode(bytes(p.simulation[5]))==original['remaining']
            assert list(p.condition)==original['conditions'] and list(p.duration)==original['durations']
        # Original no-offer calculation plus its day, independently seeded.
        p=party_from_original(source['checkpoints']['before_trade']['state']);o=Offer()
        lib.OregonTradePrepare(C.byref(p),C.byref(o))
        assert {name:getattr(o,name) for name,_ in Offer._fields_}=={name:source['offer'][name] for name,_ in Offer._fields_}
        check(p,'no_offer')
        unchanged=bytes(p);assert not lib.OregonTradeAccept(C.byref(p),C.byref(o)) and bytes(p)==unchanged
        lib.OregonDailyAdvance(C.byref(p),1,0);check(p,'after_trade_day')
        # Removing the capacity limit exposes the source's insufficient-items
        # branch. Providing the bullets exposes the offer/accept branch. These
        # are source boundary checks, not additional original TAS executions.
        p=party_from_original(source['checkpoints']['before_trade']['state']);p.items[3]=0
        lib.OregonTradePrepare(C.byref(p),C.byref(o));assert o.status==1
        assert bytes(p.random_state).hex()==source['checkpoints']['no_offer']['state']['random_state']
        p=party_from_original(source['checkpoints']['before_trade']['state']);p.items[3]=0;p.items[2]=400
        old=list(p.items);lib.OregonTradePrepare(C.byref(p),C.byref(o))
        assert (o.status,o.give_count,o.receive_count,o.female)==(2,205,1,0)
        assert list(p.items)==old  # Declining never applies the prepared offer.
        assert lib.OregonTradeAccept(C.byref(p),C.byref(o)) and p.items[2]==195 and p.items[3]==1
        # One continuous party, without injecting later snapshots or RNG.
        departure=source['checkpoints']['departure']['state']
        p=party_from_original(departure)
        for landmark,distance in ((1,102),(2,83),(3,119)):
            p.next_landmark=landmark;p.leg_remaining=distance;p.leg_frac=0;p.leg_md=20
            lib.OregonJourneyBeginLeg(C.byref(p))
            first=True
            while p.simulation[5][0]:
                acute=lib.OregonJourneyEvents(C.byref(p),notice);lib.OregonDailyAdvance(C.byref(p),0,acute)
                if landmark==3 and first:
                    check(p,'before_trade');lib.OregonTradePrepare(C.byref(p),C.byref(o));check(p,'no_offer')
                    lib.OregonDailyAdvance(C.byref(p),1,0);check(p,'after_trade_day')
                first=False
            p.landmark=landmark;lib.OregonPartyRandomRange(C.byref(p),3)
            if landmark<3:
                if landmark==2:lib.OregonDailyAdvance(C.byref(p),1,0)
                g=Geometry();out=Outcome();lib.OregonRiverMeasure(C.byref(p),C.byref(g))
                assert lib.OregonRiverFloat(C.byref(p),C.byref(g),1,C.byref(out))
                for i in range(114):assert lib.OregonRiverAnimationStep(C.byref(p),2,0,i,C.byref(Stroke()))
        check(p,'fort_kearney')
        assert notices==[(9,5,0),(10,5,0),(17,0,4),(2,2,4),(30,0,0)],notices
        kearney=Party.from_buffer_copy(bytes(p))
        for landmark,distance,name in ((4,250,'chimney_rock'),(5,86,'fort_laramie')):
            p.next_landmark=landmark;p.leg_remaining=distance;p.leg_frac=0;p.leg_md=20
            lib.OregonJourneyBeginLeg(C.byref(p))
            while p.simulation[5][0]:
                acute=lib.OregonJourneyEvents(C.byref(p),notice);lib.OregonDailyAdvance(C.byref(p),0,acute)
            p.landmark=landmark;lib.OregonPartyRandomRange(C.byref(p),3);check(p,name,tolerance=0.012)
        assert notices[-1]==(13,3,0),notices
        later={'route':'Fort Kearney -> Chimney Rock -> Fort Laramie','final_date':[p.year,p.month,p.day],
            'final_food':p.items[6],'final_rng':bytes(p.random_state).hex(),
            'health_error':decode(bytes(p.simulation[0]))-source['checkpoints']['fort_laramie']['state']['health'],
            'conditions':list(p.condition),'durations':list(p.duration)}
        mountain_events=len(notices)
        for landmark,distance,name in ((6,190,'independence_rock'),(7,102,'south_pass')):
            p.next_landmark=landmark;p.leg_remaining=distance;p.leg_frac=0;p.leg_md=12
            lib.OregonJourneyBeginLeg(C.byref(p))
            start_month=p.month
            while p.simulation[5][0]:
                acute=lib.OregonJourneyEvents(C.byref(p),notice);lib.OregonDailyAdvance(C.byref(p),0,acute)
                assert p.leg_month==start_month
            p.landmark=landmark;lib.OregonPartyRandomRange(C.byref(p),3);check(p,name,tolerance=0.02)
        mountain={'route':'Fort Laramie -> Independence Rock -> South Pass',
            'final_date':[p.year,p.month,p.day],'final_food':p.items[6],
            'final_rng':bytes(p.random_state).hex(),'notices':notices[mountain_events:],
            'health_error':decode(bytes(p.simulation[0]))-source['checkpoints']['south_pass']['state']['health'],
            'seasonal_probability':'April leg stays frozen across May; May leg starts with fruit enabled'}
        assert notices[mountain_events:]==[(9,4,0),(10,4,0),(2,3,7),(2,2,6),(25,0,0)],notices[mountain_events:]
        western=[];western_start=len(notices)
        for landmark,distance,name in ((9,57,'green_river_arrival'),(10,144,'fort_hall'),
                (11,57,'soda_springs'),(12,182,'snake_river_arrival'),(13,114,'fort_boise'),
                (14,160,'blue_mountains'),(16,125,'the_dalles'),(17,100,'arrival')):
            if landmark==17:
                # END.LIB road choice: eight oxen cost $9, without RNG draws.
                p.money-=180;p.barlow_paid=1
            p.next_landmark=landmark;p.leg_remaining=distance;p.leg_frac=0;p.leg_md=12
            lib.OregonJourneyBeginLeg(C.byref(p));start=len(notices)
            while p.simulation[5][0]:
                acute=lib.OregonJourneyEvents(C.byref(p),notice);lib.OregonDailyAdvance(C.byref(p),0,acute)
            p.landmark=landmark
            if landmark!=17:lib.OregonPartyRandomRange(C.byref(p),3)
            check(p,name,tolerance=0.008)
            western.append({'checkpoint':name,'date':[p.year,p.month,p.day],
                'food':p.items[6],'rng':bytes(p.random_state).hex(),'notices':notices[start:],
                'health_error':decode(bytes(p.simulation[0]))-source['checkpoints'][name]['state']['health']})
            if landmark in (9,12):
                if landmark==12:
                    price=2+lib.OregonPartyRandomRange(C.byref(p),2)
                    assert price==2;p.items[1]-=price
                g=Geometry();out=Outcome();assert lib.OregonRiverMeasure(C.byref(p),C.byref(g))
                assert lib.OregonRiverFloat(C.byref(p),C.byref(g),5 if landmark==12 else 1,C.byref(out))
                assert out.message==9 and not any(out.loss.item) and not out.loss.drowned_mask
                for i in range(114):assert lib.OregonRiverAnimationStep(C.byref(p),2,0,i,C.byref(Stroke()))
                check(p,'green_river_crossed' if landmark==9 else 'snake_river_crossed')
        assert notices[western_start:]==[(2,3,7),(27,0,0),(26,0,0),(2,1,7),(19,0,8),
            (13,4,0),(27,0,0),(13,1,0),(27,0,0),(28,0,0),(20,0,0),(7,0,1),
            (7,0,1),(27,0,0),(28,0,0),(28,0,0)],notices[western_start:]
        arrival=Party.from_buffer_copy(bytes(p))
        # Evaluate production scoring on the party actually simulated here.
        scorelib=Path(directory)/'score.so'
        subprocess.run(['cc','-shared','-fPIC',str(ROOT/'raft_game.c'),str(ROOT/'oregon_float.c'),str(ROOT/'oregon_random.c'),'-o',str(scorelib)],check=True)
        score=C.CDLL(str(scorelib));score.OregonArrivalScore.argtypes=[party];score.OregonArrivalScore.restype=C.c_uint32
        assert score.OregonArrivalScore(C.byref(arrival))==1798
        p=arrival
        result={'status':'PASS','original_trade_calls':4,'original_no_offer':source['offer'],
            'continuous_route':'Independence -> Green River shortcut/float -> guided Snake River float -> The Dalles shortcut -> Barlow -> Oregon',
            'final_date':[p.year,p.month,p.day],'final_food':p.items[6],'final_rng':bytes(p.random_state).hex(),
            'health_error':decode(bytes(p.simulation[0]))-source['checkpoints']['arrival']['state']['health'],
            'fort_kearney':{'date':[kearney.year,kearney.month,kearney.day],'food':kearney.items[6],
                'rng':bytes(kearney.random_state).hex()},
            'condition':list(p.condition),'duration':list(p.duration),'later_progression':later,'mountain_progression':mountain,'western_progression':western,
            'continuous_arrival_score':1798,'later_snapshot_injections':0,
            'source_boundary_checks':['unavailable offer rejected','insufficient bullets','decline preserves items','accept exchanges 205 bullets for one wheel'],
            'scope':'Observed TAS route continuously from departure through Oregon, all four floats, guide and Barlow; unobserved branches and source FP edges remain open'}
    (ROOT/'tests/results/trade_game_native.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()

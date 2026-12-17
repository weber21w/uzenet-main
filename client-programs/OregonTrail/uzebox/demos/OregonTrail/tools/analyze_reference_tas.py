#!/usr/bin/env python3
"""Decode original Applesoft snapshots into original-game comparison fixtures."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import zipfile
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]


def apple_float(raw):
    if len(raw)!=5: raise ValueError('Applesoft float must have five bytes')
    if raw[0]==0: return 0.0
    mantissa=int.from_bytes(raw[1:],'big')&0x7fffffff
    return (-1 if raw[1]&128 else 1)*(1+mantissa/2**31)*2**(raw[0]-129)


def variables(ram):
    if len(ram)!=0xc000: raise ValueError('expected main RAM $0000-$BFFF')
    start=int.from_bytes(ram[0x69:0x6b],'little')
    arrays=int.from_bytes(ram[0x6b:0x6d],'little')
    end=int.from_bytes(ram[0x6d:0x6f],'little')
    # MECC sets LOMEM to $9902. Pointer contents during disk loads are not a
    # valid variable table; never decode those transient bytes as state.
    if not (start==0x9902 and start<=arrays<=end<len(ram) and (arrays-start)%7==0): return None
    def name(a,b): return chr(a&127)+(chr(b&127) if b&127 else '')
    def decode(a,b,raw):
        if a&128 and b&128: return int.from_bytes(raw[:2],'big',signed=True)
        if a&128: return None  # DEF FN pointer, not a scalar value
        if b&128:
            size=raw[0];p=int.from_bytes(raw[1:3],'little')
            return ram[p:p+size].decode('ascii','replace') if p+size<=len(ram) else None
        return apple_float(raw)
    scalar={}
    for p in range(start,arrays,7):
        a,b=ram[p:p+2];n=name(a,b)
        if not ('A'<=n[0]<='Z'): continue
        v=decode(a,b,ram[p+2:p+7]);scalar[n+('$' if b&128 and not a&128 else '')]=v
    result={'scalars':scalar,'arrays':{},'random_state':ram[201:206].hex()}
    p=arrays
    while p<end:
        a,b=ram[p:p+2];length=int.from_bytes(ram[p+2:p+4],'little');nd=ram[p+4]
        if not (1<=nd<=3 and p+length<=end and length>=5+2*nd): return None
        dims=[int.from_bytes(ram[p+5+i*2:p+7+i*2],'big') for i in range(nd)]
        width=2 if a&128 and b&128 else 3 if b&128 else 5
        data=p+5+2*nd;count=math.prod(dims)
        if data+count*width!=p+length: return None
        key=name(a,b)+('$' if b&128 and not a&128 else '')
        result['arrays'][key]={'dimensions':dims,'values':[decode(a,b,ram[q:q+width]) for q in range(data,p+length,width)]}
        p+=length
    return result


def state(data):
    s=data['scalars'];a=data['arrays']
    if not all(k in s for k in ('AY','AM','AD','LM','H','NP','MY','PF')): return None
    inv=a.get('I',{}).get('values',[])
    if len(inv)<9:return None
    return {'random_state':data['random_state'],'date':[int(s['AY']),int(s['AM']),int(s['AD'])],
            'landmark':int(s['LM']),'next_landmark':int(s.get('NM',0)),
            'miles':s.get('M',0),'remaining':s.get('D',0),'health':s['H'],
            'water':s.get('AR',0),'snow':s.get('AS',0),'fatigue':s.get('FS',0),
            'weather':int(s.get('W',0)), 'temperature':int(s.get('TM',0)), 'precip':int(s.get('PP') or 0),
            'pace':int(s['P']),'rations':int(s['R']),
            'survivors':int(s['NP']),'cash_dollars':s['MY'],
            'items':[inv[2],inv[3],inv[4],inv[5],inv[6],inv[7],s['PF']],
            'names':a.get('N$',{}).get('values',[]),
            'conditions':a.get('H1',{}).get('values',[]),'durations':a.get('H2',{}).get('values',[])}


def analyze(capture,output):
    output.mkdir(parents=True,exist_ok=True)
    with zipfile.ZipFile(capture/'snapshots.zip') as z:
        decoded={}
        for entry in sorted(z.namelist()):
            if not entry.startswith('ram/'):continue
            frame=int(Path(entry).stem);data=variables(z.read(entry))
            if data:decoded[frame]=data
        def at(frame):return state(decoded[frame])
        # Chosen stable points bracket the first travel day, route arrivals,
        # the Barlow payment and the final WIN serialization.
        fixtures={name:dict(frame=frame,state=at(frame)) for name,frame in (
            ('departure',3840),('first_travel_day',4320),('first_river_arrival',5260),
            ('dalles_before_toll',28560),('dalles_after_toll',28800),('arrival',29880))}
        final=z.read('ram/30458.bin');score=decoded[30458]['scalars']['SC']
        assert list(final[900:904])==[5,48,7,9]
        assert score==1798 and final[916]==2
        assert fixtures['departure']['state']['items']==[8,9,0,3,3,3,1989]
        milestones=[];last=None
        for frame,data in sorted(decoded.items()):
            st=state(data)
            if st and st['remaining']==0 and st['landmark']==st['next_landmark'] and st['landmark']!=last:
                milestones.append({'frame':frame,'state':st});last=st['landmark']
        route=decoded[12000]['arrays']['LM']['values']
        assert len(route)==57
        routes=[list(route[i::19]) for i in range(19)]
        report={'capture':'unmodified BizHawk 1.10.0 Virtu.dll; .NET 8 headless adapter',
                'movie_frames':30278,'tail_frames':180,'frame_numbering':'completed input frames, 1-based',
                'fixtures':fixtures,'landmark_arrivals':milestones,'route_table':routes,
                'final_score':score,'final_health_class':final[916],
                'final_handoff_900_919':list(final[900:920]),
                'verification_scope':'Original game replay completed to WIN score. Port equivalence is checked separately.'}
        (output/'original_tas_baseline.json').write_text(json.dumps(report,indent=2)+'\n')
        for frame in (2700,4200,12000,28500,30000,30458):
            raw=z.read(f'video/{frame:05d}.bgra')
            Image.frombytes('RGBA',(560,384),raw,'raw','BGRA').convert('RGB').save(output/f'original_{frame:05d}.png')
    print(f'Original TAS baseline: score {score:g}; arrival {fixtures["arrival"]["state"]["date"]}; {len(milestones)} observed landmark milestones')
    return report


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--capture',type=Path,default=ROOT/'tests/build/tas-replay/full')
    p.add_argument('--output',type=Path,default=ROOT/'tests/results/tas_accuracy')
    a=p.parse_args();analyze(a.capture,a.output)

if __name__=='__main__':main()

"""Compare recovered box geometry against original 65816 overlap results."""
import csv
import json
from collections import Counter
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
def signed(v):return v-256 if v>=128 else v
def overlap(a,d):
    # x,y,facing plus raw dx,dy,half-width,half-height.
    def center(p):
        x,y,flip,dx,dy,_,_=p
        return x+(-signed(dx) if flip else signed(dx)),y-signed(dy)
    ax,ay=center(a);dx,dy=center(d)
    return (abs(ax-dx)<signed(a[5])+signed(d[5]) and
            abs(ay-dy)<a[6]+d[6])

def main():
    reports=[]
    for name in ('ryu','ken'):
        path=ROOT/f'build/reference-timing/combat-{name}/collision-check.csv'
        count=Counter();groups=Counter()
        for values in csv.reader(path.open()):
            v=list(map(int,values));assert len(v)==18
            tick,attacker,defender=v[:3]
            a=v[3:6]+v[9:13];d=v[6:9]+v[13:17]
            predicted=overlap(a,d)
            assert predicted==bool(v[17]),(name,tick,a,d,predicted,v[17])
            # Simultaneously mirroring both world X axes/facings must preserve overlap.
            am=a.copy();dm=d.copy()
            am[0]=-am[0];dm[0]=-dm[0];am[2]=not am[2];dm[2]=not dm[2]
            assert overlap(am,dm)==predicted
            count['comparisons']+=1;count['overlaps' if predicted else 'misses']+=1
            groups[(tick-3600)//900]+=1
        assert count['overlaps'] and count['misses']
        reports.append(dict(character=name,**count,comparisons_by_fixture_group=dict(groups)))
    # Edge touching must not count as overlap.
    assert not overlap([0,0,0,0,0,5,5],[10,0,0,0,0,5,5])
    assert not overlap([0,0,0,0,0,5,5],[0,10,0,0,0,5,5])
    report=dict(passed=True,source='Original C0:ABD1 entry inputs and C0:ACD3 return N flag',
                characters=reports,mirrored_geometry_checked=True,edge_touch_checked=True)
    (ROOT/'build/recovered-combat/collision-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()

"""Validate recovered animation stepping against original CPU entry/exit traces."""
import csv
import json
from collections import Counter
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def main():
    reports=[]
    for name in ('ryu','ken'):
        counts=Counter();per_field=Counter()
        path=ROOT/f'build/reference-timing/combat-{name}/timer-check.csv'
        for row in csv.reader(path.open()):
            tick,player,bank,base,oldptr,oldtimer,oldflags,target,ptr,timer,flags,duration,entryflags=map(int,row)
            expected=(oldtimer-1)&255
            if expected:
                assert (ptr,timer,flags)==(oldptr,expected,oldflags),(name,tick,row)
                counts['decrements']+=1
            else:
                nextptr=(base+target if oldflags&128 else oldptr+4)&65535
                assert (ptr,timer,flags)==(nextptr,duration,entryflags),(name,tick,row)
                counts['entry_transitions']+=1
                counts['branch_transitions']+=bool(oldflags&128)
            counts['calls']+=1
            if player==0x700:per_field[tick]+=1
        assert counts['decrements'] and counts['entry_transitions'] and counts['branch_transitions']
        histogram=Counter(per_field.get(t,0) for t in range(3600,7200))
        reports.append(dict(character=name,**counts,p1_calls_per_video_field=dict(sorted(histogram.items()))))
    report=dict(passed=True,source='C1:ED3F entry and C1:ED81 exit',characters=reports,
                limitation='Interpreter calls are not a complete count of gameplay updates; some states set animations directly or pause.')
    (ROOT/'build/recovered-combat/timer-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()

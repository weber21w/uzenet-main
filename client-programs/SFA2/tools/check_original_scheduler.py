"""Recover speed masks and validate scheduler decisions/dispatches from CPU traces."""
import csv
import hashlib
import json
from collections import Counter
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/recovered-combat'
ROM=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def word(p):return int.from_bytes(ROM[p:p+2],'little')

def main():
    reports=[];vectors=[]
    for raw in (0,2,6,7,10,20):
        path=ROOT/f'build/reference-timing/scheduler-{raw}/scheduler.csv'
        entry=None;dispatches=[];counts=Counter();fields=Counter()
        iterations=[];current=[];previous_request=None;last_tick=None
        for row in csv.reader(path.open()):
            tick=int(row[0]);pc=int(row[1],16);bank=int(row[2],16)
            # The harness restores its neutral save state at fixture boundaries.
            # Pending requests cannot carry through a restored machine state.
            if tick!=last_tick and (tick-2400)%150==0:
                previous_request=None
                current=[]
            last_tick=tick
            speed,pending,phase,skip,outer,nmi,slow,freeze,x,a=map(int,row[3:])
            assert bank==0xbf and speed==raw and phase%2==0 and phase<22
            if pc==0xc06362:
                entry=(pending,phase,skip);counts['decisions']+=1
                assert current
                iterations.append(current);current=[]
            elif pc==0xc06371:
                assert a==word(0x1fbba6+raw),(raw,tick,a)
                counts['mask_reads']+=1
            elif pc in (0xc0638c,0xc06393):
                assert entry is not None
                oldpending,oldphase,oldskip=entry;mask=word(0x1fbba6+raw)
                if oldpending:
                    expected=(0,oldphase,(oldskip+1)&255)
                else:
                    expected=(int(bool(mask & word(0x1fd667+oldphase))), (oldphase+2)%22,oldskip)
                assert (pending,phase,skip)==expected,(raw,tick,entry,expected,row)
                vectors.append((mask,oldphase//2,oldpending,phase//2,pending,int(bool(oldpending))))
                entry=None
            elif pc==0xc02b10:
                assert not slow and not freeze
                if not current and previous_request is not None:
                    assert pending==previous_request,(raw,tick,pending,previous_request)
                    counts['next_iteration_requests_checked']+=1
                current.append(pending);fields[tick]+=1;counts['combat_dispatches']+=1
            if pc in (0xc0638c,0xc06393):previous_request=pending
        # Every completed normal iteration has one update, or two if its entry
        # carried the previous iteration's pending request. The second clears it.
        for calls in iterations:assert calls==([1,0] if calls[0] else [0]),(raw,calls)
        histogram=Counter(fields.get(t,0) for t in range(2400,3000))
        mask=word(0x1fbba6+raw);extra=(mask&0x7ff).bit_count()
        reports.append(dict(raw_speed_offset=raw,mask=mask,phase_count=11,
                            extra_updates_per_11_logical_iterations=extra,
                            ideal_updates_per_logical_iteration=(11+extra)/11,
                            **counts,completed_iterations=len(iterations),
                            dispatches_per_video_field=dict(sorted(histogram.items()))))
    # Include the alternate pending-entry branch and all phases for native C parity.
    for raw in range(21):
        mask=word(0x1fbba6+raw)
        for phase in range(11):
            for pending in (0,1):
                vectors.append((mask,phase,pending,phase if pending else (phase+1)%11,
                                0 if pending else int(bool(mask&(1<<phase))),pending))
    (OUT/'scheduler-vectors.txt').write_text(''.join(' '.join(map(str,v))+'\n' for v in vectors))
    report=dict(passed=True,rom_sha256=hashlib.sha256(ROM).hexdigest(),
                routine='C0:6362-6393',repeat_branch='C0:2B45-2B4D',
                configuration_raw_offsets=list(ROM[0x1fb222:0x1fb225]),
                raw_mask_bytes=ROM[0x1fbba6:0x1fbbbc].hex(),phase_bits=[word(0x1fd667+i*2) for i in range(11)],
                captures=reports,limitations=[
                    'Raw offsets are not named menu speed settings. Odd offsets are byte-shifted reads, not rounded to an even index.',
                    'A logical outer iteration is not a video field: original work can spill across fields.',
                    'Slow-motion/super/pause gates at 1B9C and 1D78 are outside the normal speed-mask model.',
                    'This validates intended update selection, not a universal model of SNES hardware slowdown.',
                ])
    (OUT/'scheduler-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()

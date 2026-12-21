"""NMI ordering from an independent, unmodified FCEUX movie replay."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

def load_clock_timing(rows):
 events=[json.loads(line) for line in (ROOT/'build/tas/clocks/events.jsonl').read_text().splitlines()]
 result={};group=[];start=None
 for event in events:
  if event['event']=='player':
   if start is not None and group:
    tick=start['tick'];reference=rows[tick]
    assert (start['frame'],start['phase'],start['clock'])==(reference['frame'],reference_ram[tick*2048+5],reference_ram[tick*2048+9])
    checks=[i for i,e in enumerate(group) if e['event']=='health_check']
    starts=[i for i,e in enumerate(group) if e['event']=='health_start']
    resets=[i for i,e in enumerate(group) if e['event']=='health_reset']
    if len(starts)==1 and len(checks)<=1 and len(resets)<=1:
     check=checks[0] if checks else starts[0]
     end=resets[0] if resets else check
     before=sum(e['event']=='nmi' for e in group[:check])
     during=sum(e['event']=='nmi' for e in group[check:end])
     after=sum(e['event']=='nmi' for e in group[end:])
     if event['tick']==tick+1 and rows[tick+1]['level']==reference['level']:
      result[tick]=dict(before=before,during=during,after=after,reset=bool(resets),frames=event['frame']-start['frame'])
   start=event;group=[]
  elif start is not None:group.append(event)
 return result

reference_ram=(ROOT/'build/tas/reference.ram').read_bytes()

def replay_clock_inputs(clock,phase,timing):
 """Count NMIs, never copy reference health/clock values into native state."""
 before,during,after=(timing[k] for k in ('before','during','after'))
 assert before+during+after==timing['frames'], 'Paused/non-gameplay interval needs separate handling'
 clock=max(0,clock-before)
 if during:
  # A zero clock stays zero until the actual reset instruction. An NMI
  # inside that interval cannot consume a tick from the newly loaded 60.
  assert clock==0, 'NMI crossing a nonzero health decision needs separate emulation'
 return clock,(phase+before+during)&255,after


def replay_queue_inputs(head,tail,clock,timing,deferred=0):
 """Drain entries that existed at the captured NMI, preserving later work.

 deferred counts entries enqueued after the interrupt but before the replay
 breakpoint (actor return or scan entry for player/world drawing).
 """
 head=(head-deferred)&15
 for _ in range(timing['before']+timing['during']):
  pending=(head-tail)&15
  tail=(tail+(0 if clock==60 else min(pending,5)))&15
  clock=max(0,clock-1)
 return tail

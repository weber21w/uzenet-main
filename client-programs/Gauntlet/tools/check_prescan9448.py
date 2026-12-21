"""Regression for drawing commands queued after a pre-scan interrupt."""
import json
from pathlib import Path
from check_tas_actor_states import compare
ROOT=Path(__file__).resolve().parents[1]

def check(trace,ram,continuation):
 window=[t for t in trace if 9445<=t['tick']<=9448]
 players=[t for t in continuation if 9446<=t['update']<=9449]
 return (len(window)==4 and len(players)==4
         and compare(window,ram,9446)['passed']
         and all(not t['differences'] for t in players))

if __name__=='__main__':
 result=json.loads((ROOT/'build/tas/comparison.json').read_text())
 trace=json.loads((ROOT/'build/tas/actor-trace.json').read_text())
 ram=(ROOT/'build/tas/reference.ram').read_bytes()
 assert check(trace,ram,result['continuation']), 'Pre-scan NMI must preserve later redraws and the following actor scan'
 print('Passed updates9446-9449 actor and player regression')

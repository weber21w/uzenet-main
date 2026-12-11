#!/usr/bin/env python3
"""Synthetic edge fixtures prove the offline checker detects timing faults."""
import csv
import importlib.util
import tempfile
from pathlib import Path

spec=importlib.util.spec_from_file_location('capture',Path(__file__).resolve().parents[1]/'tools/analyze_hardware_capture.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
clock=28636360


def fixture(path,profile,stall=False,miss=False):
    events=[(0,'sync',1),(0,'pwm',0)]
    start=100
    for field in range(2):
        for i in range(271):
            half=i<18
            width=774 if 6<=i<12 else 68 if half else 136
            events.extend([(start,'sync',0),(start+width,'sync',1)])
            start+=910 if half else 1820
    for cycle in range(1,start-256,256):
        if profile=='silence':value=128
        else:
            tick=cycle//(1820 if profile=='low' else 910)
            value=64 if tick%2==0 else 192
            if miss and 15000<cycle<18000:value=64
        events.extend([(cycle,'pwm',1),(cycle+value,'pwm',0)])
    events.sort()
    with path.open('w',newline='') as f:
        w=csv.writer(f);w.writerow(['time_s','sync','pwm'])
        for tick,name,value in events:
            if stall and tick>25000:tick+=44
            w.writerow([format(tick/clock,'.12f'),value if name=='sync' else '',value if name=='pwm' else ''])


with tempfile.TemporaryDirectory() as d:
    p=Path(d)/'edges.csv'
    for profile in ('silence','low','high'):
        fixture(p,profile);r=m.analyze(p,profile,sample_rate=100000000)
        assert r['passed'],r
    fixture(p,'silence');assert m.analyze(p,'sync',sample_rate=100000000)['passed']
    fixture(p,'high',stall=True);r=m.analyze(p,'high',sample_rate=100000000)
    assert not r['passed'] and any('SYNC falling-edge period' in x for x in r['problems']),r
    fixture(p,'high',miss=True);r=m.analyze(p,'high',sample_rate=100000000)
    assert not r['passed'] and any('PCM marker interval' in x for x in r['problems']),r
    fixture(p,'high');assert not m.analyze(p,'low',sample_rate=100000000)['passed']
    assert not m.analyze(p,'high',sample_rate=1000000)['passed']
    p.write_text('time_s,sync,pwm\n0,1,0\n');assert not m.analyze(p,'high',sample_rate=100000000)['passed']
    p.write_text('time_s,sync\n1,1\n0,0\n')
    try:m.analyze(p,'high',sample_rate=100000000)
    except ValueError:pass
    else:raise AssertionError('Unordered timestamps accepted')
print('PASS: synthetic captures, all profiles, late sync, missing PCM, wrong mode, insufficient resolution/data and invalid timestamps')

#!/usr/bin/env python3
"""Qualify fresh ordered handshakes, reject stale/partial/noisy captures."""
import importlib.util
import tempfile
from pathlib import Path
import numpy as np
spec=importlib.util.spec_from_file_location('ssl_wire',Path(__file__).resolve().parents[1]/'tools/analyze_ssl_wire.py')
m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
hw=Path('/home/datastream/dev/uzebox-master/demos/BootloaderUzenet/tools/hardware')
rate=2000000;count=400000
identify=b'\x20UZRADIO1\x26\x00\x00\x35\x00';hello=b'\xf1\x0cHello 5 1FFF';caps=b'\xf1\x08V\x05\x05\x50\xff\x1f\x01\x07'


def fixture(path,baud,missing=False,stale=False,bad=False,marker=False):
    raw=np.full(count,3,dtype=np.uint8)
    def send(start,bit,payload):
        period=rate/baud
        for j,b in enumerate(payload):
            bits=[0]+[(b>>i)&1 for i in range(8)]+[1]
            for i,value in enumerate(bits):
                a=round(start*rate+(j*10+i)*period);z=round(start*rate+(j*10+i+1)*period)
                if not value:raw[a:z]&=np.uint8(255^(1<<bit))
    if marker:send(.15 if marker=='late' else .001,0,b'\xe7RF\x03\x00\x00\xa6')
    send(.01,0,identify)
    if not missing:send(.04,1,b'\x36\x01\x00\x01\x00\x00\x00\x00\x00\x00')
    send(.07,0,hello);send(.005 if stale else .1,1,caps[:-1]+b'\x06' if bad else caps)
    raw.tofile(path)


with tempfile.TemporaryDirectory() as d:
 p=Path(d)/'logic.bin'
 for baud in (9600,115200):
    fixture(p,baud);r=m.analyze(p,rate,count,hw);assert r['passed'],r
    for case in ('missing','stale','bad'):
        fixture(p,baud,**{case:True});r=m.analyze(p,rate,count,hw);assert not r['passed'],(case,r)
 meta={'reset_phase':3,'reset_hold_frames':0}
 fixture(p,9600,marker=True);assert m.analyze(p,rate,count,hw,fault_meta=meta)['passed']
 fixture(p,9600);assert not m.analyze(p,rate,count,hw,fault_meta=meta)['passed']
 fixture(p,9600,marker='late');assert not m.analyze(p,rate,count,hw,fault_meta=meta)['passed']
 fixture(p,9600,marker=True);assert not m.analyze(p,rate,count,hw,fault_meta={'reset_phase':3,'reset_hold_frames':30})['passed']
 try:m.analyze(p,rate,count+1,hw)
 except ValueError:pass
 else:raise AssertionError('Short acquisition accepted')
print('PASS: 9600/115200 fresh SSL exchange, missing RSVP, stale capabilities, wrong protocol and truncated capture')

#!/usr/bin/env python3
"""Offline 8N1 waveform checks for causal reset qualification; no devices."""
import json
from pathlib import Path
import sys
import tempfile
import numpy as np
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from analyze_ssl_wire import analyze
HW=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT.parents[2]/'uzebox-master/demos/BootloaderUzenet/tools/hardware'
RATE=2000000
IDENTIFY=b'\x20UZRADIO1\x26\0\0\x35\0'
HELLO=b'\xf1\x0cHello 5 1FFF'
CAPS=b'\xf1\x08V\x05\x05\x50\xff\x1f\x01\x07'
META={'reset_phase':3,'reset_hold_frames':30}
MARKER=bytes([0xe7,ord('R'),ord('F'),3,30,0,0xa5^3^30])

def emit(raw,bit,start,data,baud=9600):
    for byte in data:
        for index,value in enumerate([0]+[(byte>>i)&1 for i in range(8)]+[1]):
            if not value:
                lo=round((start+index/baud)*RATE);hi=round((start+(index+1)/baud)*RATE)
                raw[lo:hi]&=np.uint8(255^(1<<bit))
        start+=11/baud

def case(folder,name,tx,rx,passed,matches):
    raw=np.full(RATE*2,255,dtype=np.uint8)
    for start,data in tx:emit(raw,0,start,data)
    for start,data in rx:emit(raw,1,start,data)
    path=folder/(name+'.bin');raw.tofile(path)
    result=analyze(path,RATE,len(raw),HW,META)
    assert result['passed']==passed,(name,result)
    assert len(result['bauds']['9600']['qualified_exchanges'])==matches,(name,result)
    print('PASS:',name)

with tempfile.TemporaryDirectory(prefix='radio-wire-analysis-') as temp:
    folder=Path(temp)
    reply=b'\x36\0'+bytes(8)
    case(folder,'fresh exchange after reset',[(.05,MARKER),(.7,IDENTIFY),(.9,HELLO)],[(.8,reply),(1.,CAPS)],True,1)
    case(folder,'pre-reset identify cannot qualify',[(.05,IDENTIFY),(.5,MARKER),(1.2,HELLO)],[(.2,reply),(1.3,CAPS)],False,1)
    case(folder,'abandoned identify cannot borrow retry',[(.05,MARKER),(.7,IDENTIFY),(.85,IDENTIFY),(1.1,HELLO)],[(.95,reply),(1.2,CAPS)],True,1)
    case(folder,'capabilities alone are insufficient',[(.05,MARKER),(.7,IDENTIFY),(.9,HELLO)],[(1.,CAPS)],False,0)
    case(folder,'missing fault marker is insufficient',[(.7,IDENTIFY),(.9,HELLO)],[(.8,reply),(1.,CAPS)],False,1)

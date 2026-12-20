#!/usr/bin/env python3
"""Exercise actual C lap state and verify the decoded SD lap sound."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from adpcm_codec import decode_precedent
compiler=shutil.which('gcc') or 'C:/mingw32/bin/gcc.exe'
with tempfile.TemporaryDirectory(prefix='rcp_lap_') as td:
    binary=Path(td)/'feedback.exe'
    subprocess.check_call([compiler,'-std=c99','-Wall','-Wextra','-Werror','-I',str(ROOT),str(ROOT/'tools/race_feedback_host_test.c'),'-o',str(binary)])
    subprocess.check_call([str(binary)])
header=(ROOT/'audio/title_adpcm4.h').read_text()
records=[tuple(map(int,r)) for r in re.findall(r'\{(\d+)UL,(\d+)U,(\d+)UL\}',header)]
music=int(re.search(r'M18_ADPCM_SEG_COUNT (\d+)U',header)[1])
offset,pairs,samples=records[music+5]
image=(ROOT/'audio/title.ad4').read_bytes()
pcm=decode_precedent(image[offset:offset+pairs*2],2,samples)
assert 0.49<samples/15180<0.51
assert max(abs(s-128) for s in pcm)<=52
assert all(abs(a-b)<=128 for a,b in zip(pcm,pcm[1:]))
# Inspect middle-of-note windows: alternating pitch must survive ADPCM.
for event in range(10):
    start=round((event*3+0.75)/60.0988138974*15180)
    end=round((event*3+2.25)/60.0988138974*15180)
    crosses=sum((a>=128)!=(b>=128) for a,b in zip(pcm[start:end],pcm[start+1:end]))
    hz=crosses*15180/(2*(end-start))
    expected=1789773/(16*((0x55 if event%2==0 else 0xaa)+1))
    assert abs(hz-expected)<70,(event,hz,expected)
print('PASS decoded lap SFX: original ten-note cadence/pitches, headroom and no wrap')

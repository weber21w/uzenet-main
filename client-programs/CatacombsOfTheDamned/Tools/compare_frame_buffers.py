"""Compare complete deterministic benchmark framebuffers before/after a change.

Usage: python3 Tools/compare_frame_buffers.py default/frame-budget-wall
Captures require COTD_CAPTURE_PIXELS=1; folders are before-SEED and seed-SEED.
"""
import json, sys
from pathlib import Path
root=Path(sys.argv[1]); count=0
for seed in ('1234','beef','c07d'):
    before=json.loads((root/f'before-{seed}/result.json').read_text())
    after=json.loads((root/f'seed-{seed}/result.json').read_text())
    assert before['seed']==after['seed']
    assert before['map_sha256']==after['map_sha256']
    assert len(before['frames'])==len(after['frames'])==212
    for a,b in zip(before['frames'],after['frames']):
        for key in ('scene','index','fixture','active_enemies','framebuffer_sha256'):
            assert a[key]==b[key],(seed,a['scene'],a['index'],key)
        count+=1
    print(seed,': all 212 framebuffer hashes and fixtures match')
print('PASS:',count,'frames')

"""MKSOUND group0 voices at the explicit MKJOY/MKSTAT entry calls."""
import re
from functools import lru_cache
from pathlib import Path
from source_run import audio as run_audio
VOICE_BASE=95
ENTRY_KINDS=frozenset((0,1,2,3,5,6,7,11))
ROSTER=(1,2,3,5,6,4,7,8)
@lru_cache(None)
def audio():
 root=Path(__file__).resolve().parents[1]/'build/reference/umk3/src';text=re.sub(r'/\*.*?\*/|//[^\n]*','',(root/'MKSOUND.C').read_text(),flags=re.S)
 values=[v.strip() for v in re.search(r'\bgs_attack\[\]\s*=\s*\{([^}]+)\}',text)[1].split(',') if v.strip()];assert values[0]=='2'
 voices=[None if v.lower()=='0xffff' else v for v in values[1:15]];assert len(voices)==14 and voices[10:12]==[None,None]
 groups=run_audio()['groups'];assert 2 not in groups
 return dict(voices=voices,groups=groups,reachable=sorted({g*2+n for g in groups for n in (0,1) if voices[g*2+n] is not None}))
def voice_base(slot,kind):
 if kind not in ENTRY_KINDS:return 255
 a=audio();group=a['groups'][ROSTER.index(slot)];return VOICE_BASE+group*2 if a['voices'][group*2] is not None else 255

"""MKSOUND group2 victim voices for the unchanged eight-fighter roster."""
import re
from functools import lru_cache
from pathlib import Path
from source_quick_audio import VOICE_BASE as QUICK_BASE
from source_run import audio as run_audio

VOICE_BASE = QUICK_BASE + 14
RELEASE_FLAG = 16  # Port-only annotation: native victim continuation calls group2.


@lru_cache(None)
def audio():
    root = Path(__file__).resolve().parents[1] / 'build/reference/umk3/src'
    text = re.sub(r'/\*.*?\*/|//[^\n]*', '', (root / 'MKSOUND.C').read_text(), flags=re.S)
    table = re.search(r'\bgs_wasted\[\]\s*=\s*\{([^}]+)\}', text)[1]
    values = [v.strip() for v in table.split(',') if v.strip()]
    assert values[0] == '2' and len(values) == 19
    voices = values[1:15]
    groups = run_audio()['groups']
    assert len(groups) == 8 and 2 not in groups and max(groups) == 6
    assert voices[10:12] == ['GS_WST_ROBO1', 'GS_WST_ROBO2']
    return dict(voices=voices, groups=groups,
                reachable=sorted({group * 2 + n for group in groups for n in (0, 1)}))

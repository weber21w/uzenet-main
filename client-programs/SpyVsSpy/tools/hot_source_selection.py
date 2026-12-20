"""Source roles for the optional fixed-ZP AVR specialization."""
from pathlib import Path
from check_mainloop import SOURCES as GAME
from check_audio import SOURCES as AUDIO
from rom import ROOT

FIXED={str((ROOT/p).resolve()) for p in (*GAME,*AUDIO,'src/nmi_banked.S') if not p.startswith('tests/')}
TIMED={'packed_mixer.S','platform.S','apu_inline.S','sparse_prefetch.S'}


def fixed_source(path):return str(Path(path).resolve()) in FIXED


def flow_source(path):
    path=Path(path).resolve()
    # Unbound production traps and test callbacks must stay opaque. In
    # particular, liveness must never infer that a future service cannot return
    # merely because the current size-only link supplies a trapping provider.
    return (path.parent==ROOT/'src' and path.name not in TIMED or
            path==ROOT/'data/native/banked-devices/dispatch.S')

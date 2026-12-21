#!/usr/bin/env python3
from pathlib import Path
import subprocess, tempfile
R=Path(__file__).resolve().parents[1]
gui=(R/'gui.h').read_text()
audio=(R/'adpcm_audio.c').read_text()

# The GAME set must be made resident before the resume cache mask is captured.
launch=gui.index('if(choice != MAP){')
preload=gui.index('MbAdpcmPrepareMatch(0);', launch)
resume=gui.index('BootFsResumeWrite(choice', launch)
boot=gui.index('BootFsBootBundle(choice)', launch)
assert launch < preload < resume < boot
assert 'MbAdpcmCacheMask()' in gui[resume:boot]

# Child StartMatch remains authoritative for the actual random theme, while a
# valid GAME cache bit means load_set() does not touch the SD payload again.
assert 'if(!(cached_sets&bit)){' in audio
assert 'ok=BootFsLoadAdpcmSet(source,bytes,base);' in audio
assert 'if(ok)loaded_set=set;' in audio

# Verify the shipped Trophy source is centered after the baked terminal taper.
with tempfile.NamedTemporaryFile(suffix='.raw') as t:
    subprocess.check_call(['ffmpeg','-v','error','-y','-i',str(R/'data/music/trophy.flac'),
                           '-ac','1','-ar','15180','-f','u8',t.name])
    raw=Path(t.name).read_bytes()
a=int(2.56*15180); b=int(2.68*15180)
assert raw[a:b] and max(abs(x-128) for x in raw[a:b]) <= 1

print('PASS: Trophy taper is source-baked and GAME audio is cached before chainload')

#!/usr/bin/env python3
from pathlib import Path
import subprocess, tempfile
R=Path(__file__).resolve().parents[1]
gui=(R/'gui.h').read_text(); boot=(R/'bootfs.c').read_text(); audio=(R/'adpcm_audio.c').read_text(); eng=(R/'engine.h').read_text()

launch=gui.index('if(choice != MAP){')
bootcall=gui.index('BootFsBootBundle(choice)', launch)
block=gui[launch:bootcall]
# Pass149 supersedes pass146's cold-boot manifest: complete residency is
# carried with immediate pre-chainload probes in the v6 mailbox.
assert 'MbAdpcmCacheMask()' in block
assert 'MB_RESUME_CACHE_ASSETS' in block
assert '#define MB_RESUME_VER  7U' in boot
assert 'BootFsValidateResumeCache(r[10],&r[13])' in boot
assert 'resume_adpcm_cache=BootFsAdoptResumeCache(resume_adpcm_cache)' in eng

# MAP0 retains the safe recovery path without a destructive SPI-RAM size probe.
# Pass164 removes that recovery/load path from MAP1..19 entirely.
a=boot.index('if(preserve_spiram){')
b=boot.index('\n\n    BootFsSharedSpiIdle();', a+1)
preserve=boot[a:b]
assert 'BootFsRestoreState(&fs)' in preserve
assert 'BootFsFatInit(&fs)' in preserve and 'BootFsSaveState(&fs)' in preserve
assert 'SpiRamInitGetSize' not in preserve
assert 'if(!(cached_sets&bit)){' in audio
assert '#if MAP == 0\n        ok=BootFsLoadAdpcmSet(source,bytes,base);' in audio
assert 'Child ROMs never carry SD/FAT audio reload code.' in audio

# Keep both source-side terminal tapers.
for fn,ra,rb in [('ready.flac',3.78,3.90),('trophy.flac',2.56,2.68)]:
    with tempfile.NamedTemporaryFile(suffix='.raw') as t:
        subprocess.check_call(['ffmpeg','-v','error','-y','-i',str(R/'data/music'/fn),'-ac','1','-ar','15180','-f','u8',t.name])
        raw=Path(t.name).read_bytes()
    aa=int(ra*15180); bb=int(rb*15180)
    assert raw[aa:bb] and max(abs(x-128) for x in raw[aa:bb]) <= 1
print('PASS: MAP0 retains safe fallback; pass164 child maps use only independently probed persistent ADPCM cache')

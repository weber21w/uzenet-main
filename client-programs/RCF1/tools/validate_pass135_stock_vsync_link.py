#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default'/'Makefile').read_text()
checks={
 'stock profile explicitly compiles soundMixerVsync.s':'uzeboxSoundEngineCore.o: $(KERNEL_DIR)/soundMixerVsync.s' in mk,
 'stock profile does not compile generic kernel core as mixer':'uzeboxSoundEngineCore.o: $(KERNEL_DIR)/uzeboxSoundEngineCore.s' not in mk,
 'stock build still selects MIXER_TYPE_VSYNC':'-DSOUND_MIXER=MIXER_TYPE_VSYNC' in mk,
 'clean removes stale objects across profiles':'rm -rf *.o' in mk,
}
for name,ok in checks.items():
 print(('PASS' if ok else 'FAIL'), name)
if not all(checks.values()): raise SystemExit(1)

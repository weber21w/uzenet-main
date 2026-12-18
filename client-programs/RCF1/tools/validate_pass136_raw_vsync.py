from pathlib import Path
p=Path(__file__).resolve().parents[1]
m=(p/'default/Makefile').read_text()
checks={
 'stock profile selects VSYNC': '-DSOUND_MIXER=MIXER_TYPE_VSYNC' in m,
 'stock profile uses NO_CHANNELS=1': '-DNO_CHANNELS=1' in m,
 'stock profile disables channel mixer': '-DENABLE_MIXER=0' in m,
 'stock profile links only core mixer': 'AUDIO_OBJECTS = uzeboxSoundEngineCore.o' in m,
 'core mixer source is soundMixerVsync': 'uzeboxSoundEngineCore.o: $(KERNEL_DIR)/soundMixerVsync.s' in m,
 'stock audio engine is not an object': 'AUDIO_OBJECTS = uzeboxSoundEngine.o uzeboxSoundEngineCore.o' not in m,
 'project root remains RCProAm': p.name == 'RCProAm',
}
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if not all(checks.values()): raise SystemExit(1)

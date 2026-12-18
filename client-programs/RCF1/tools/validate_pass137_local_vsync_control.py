from pathlib import Path
root=Path(__file__).resolve().parents[1]
m=(root/'default/Makefile').read_text()
s=(root/'scanlineMixer/soundMixerVsyncControl.s').read_text()
checks={
    'local VSYNC source bundled': (root/'scanlineMixer/soundMixerVsyncControl.s').exists(),
    'control profile links unique object': 'AUDIO_OBJECTS = soundMixerVsyncControl.o' in m,
    'control object built from local source': 'soundMixerVsyncControl.o: ../scanlineMixer/soundMixerVsyncControl.s' in m,
    'build checks mix_buf with avr-nm': 'does not define mix_buf' in m,
    'build checks update_sound with avr-nm': 'does not define update_sound' in m,
    'local source exports mix_buf': '.global mix_buf' in s and 'mix_buf:' in s,
    'local source exports mix_pos': '.global mix_pos' in s and 'mix_pos:' in s,
    'local source exports mix_bank': '.global mix_bank' in s and 'mix_bank:' in s,
    'local source exports update_sound': '.global update_sound' in s and 'update_sound:' in s,
    'raw control disables channels': '-DNO_CHANNELS=1 -DENABLE_MIXER=0' in m,
}
failed=[]
for k,v in checks.items():
    print(('PASS ' if v else 'FAIL ')+k)
    if not v: failed.append(k)
if failed: raise SystemExit(1)
print(f'PASS {len(checks)} pass137 local-VSYNC-control checks')

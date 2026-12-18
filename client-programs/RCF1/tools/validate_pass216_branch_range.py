from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'scanlineMixer/soundMixerM18Staged.s').read_text()
checks=[
 ('no out-of-range direct silent BREQ','breq .Lstage_silent' not in s),
 ('running branch target remains local','brne .Lstage_running' in s),
 ('running label exists','.Lstage_running:' in s),
 ('no obsolete 27-cycle final pad','STAGE_PAD 27' not in s),
]
for name,ok in checks:
    print(('PASS ' if ok else 'FAIL ')+name)
    if not ok: raise SystemExit(1)
print('PASS Pass216 branch-range invariant retained')

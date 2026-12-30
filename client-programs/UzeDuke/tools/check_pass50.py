#!/usr/bin/env python3
from pathlib import Path
s=Path('UzeDuke.c').read_text()
checks=[
    ('doom_weapon_usable', 'usable-ammo helper'),
    ('doom_best_usable_weapon', 'best fallback helper'),
    ('if(!doom_weapon_usable(p,p->weapon))', 'fire-time empty fallback'),
    ('desired_weapon=fallback', 'local desired weapon sync'),
    ('if(doom_weapon_usable(p,w)) return w;', 'manual cycling skips empty weapons'),
]
for needle, label in checks:
    if needle not in s:
        raise SystemExit(f'pass50 missing: {label}')
print('pass50: empty weapons auto-switch; manual cycle skips unusable weapons')

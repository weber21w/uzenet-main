#!/usr/bin/env python3
"""Catch API-arity regressions when optimization/editor branches are merged."""
from pathlib import Path
import re

src = (Path(__file__).resolve().parents[1] / 'SOKOWRLD.c').read_text(encoding='latin1')
# Remove comments so commented legacy calls do not count.
src = re.sub(r'/\*.*?\*/', '', src, flags=re.S)
src = re.sub(r'//.*', '', src)
expected = {
    'TriggerFx': 3,
    'FadeIn': 2,
    'FadeOut': 2,
    'DrawOpeningMenu': 5,
    'LoadLevel': 2,
    'LoadCustomLevel': 3,
    'PutSprite': 4,
}

def argc(text):
    text=text.strip()
    if not text: return 0
    depth=0; n=1
    for ch in text:
        if ch=='(': depth+=1
        elif ch==')': depth-=1
        elif ch==',' and depth==0: n+=1
    return n

for name, want in expected.items():
    # Calls/prototypes/definitions are all useful here; all must agree on arity.
    pat=re.compile(r'\b'+re.escape(name)+r'\s*\(([^;{}]*)\)')
    hits=pat.findall(src)
    assert hits, f'no {name} occurrences found'
    for args in hits:
        got=argc(args)
        assert got==want, f'{name} expects {want} args, found {got}: {name}({args})'

assert 'guistate = GCOOP;' in src
assert 'guistate = GCUSTOMSELECT;' in src
assert 'guistate = GEDITOR;' in src
assert 'cursorpos=(cursorpos<4)' in src
assert 'EpisodeSelect()' in src
assert 'print(9,12,PSTR("EPISODE3"));' in src and 'print(9,13,PSTR("EPISODE3"));' in src
assert 'SetTile(17,12,FONTSTART+5);' in src and 'SetTile(17,13,FONTSTART+6);' in src
assert 'SetTile(8,12,MENUSTART+2);' in src and 'SetTile(8,(u8)(12u+sel),MENUSTART+4);' in src
assert 'PSTR("E1")' not in src and 'PSTR("E2")' not in src
assert 'levelcompleted ? FONTSTART+2 : FONTSTART+3' in src
assert 'levelparmet    ? FONTSTART+2 : FONTSTART+3' in src
print('PASS call arity, title routing, episode selector, and direct UI glyph mapping')

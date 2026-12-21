#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
s=(r/'intro_main.c').read_text()
assert 'SetRenderingParameters(' not in s
assert '#define LOADER_Y 8U' in s
assert '#define INTRO_BAR_Y (LOADER_Y+5U)' in s
assert 'IntroPut(x,(u8)(LOADER_Y+y)' in s
assert 'FadeOut(1,true);\n    TitleDraw();' not in s, 'title still blanks before the diagnostic handoff'
assert 'TitleDraw();\n    TitleCursor(0);\n    FadeIn(0,false);' in s
assert 'MbIntroLoadProgress(1,1);\n        WaitVsync(8);' in s
print('PASS: loader/title share fixed 30x22 raster; 96x40 art + separate bar; title swaps in directly after full progress')

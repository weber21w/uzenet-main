#!/usr/bin/env python3
"""Keep game video blanking on the kernel API, away from peripheral DDRD."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
game=source[:source.index('void NetworkStateMachine(')] if 'void NetworkStateMachine(' in source else source
assert not re.search(r'\bDDRD\s*=',game)
init=source.split('void InitLevel(){',1)[1].split('static uint8_t GetHarpoonMaxReach',1)[0]
assert 'FadeOut(0,false);' in init and 'FadeIn(0,false);' in init
loop=source.split('void GameLoop(){',1)[1].split('void StartRound(',1)[0]
assert 'FadeOut(0,false);//blank video while saving' in loop
print('Video blanking port ownership: PASS (kernel fade API; peripheral DDRD untouched)')

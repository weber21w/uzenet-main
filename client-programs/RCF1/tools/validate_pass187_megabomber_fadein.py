#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
main=(R/'loader'/'loader_main.c').read_text()
core=(R/'loader'/'kernel'/'uzeboxCore.c').read_text()
assert 'DDRC=0;' in core, 'MegaBomber kernel no longer starts DAC black'
assert 'Fill(TILE_INIT);' in main
init=main.index('Fill(TILE_INIT);')
boot=main.index('BootFsInit()',init)
# Pass189 makes the loader visible synchronously with DDRC=0xff instead of
# relying on the asynchronous fade state machine. Earlier passes used FadeIn.
visible=[]
for token in ('DDRC=0xff;','FadeIn(1,false);'):
    try: visible.append(main.index(token,init))
    except ValueError: pass
assert visible and min(visible)<boot
fatal=main[main.index('static void Fatal'):main.index('int main')]
assert ('FadeIn(0,false);' in fatal) or ('DDRC=0xff;' in fatal)
print('PASS: MegaBomber DDRC=0 startup is explicitly made visible before BootFs and on fatal')

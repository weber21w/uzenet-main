#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
i=(r/'input.h').read_text()
g=(r/'gui.h').read_text()
e=(r/'engine.h').read_text()

# Four Score delay must be local assembly, not an undefined C symbol.
assert '#define MB_WAIT_200NS() __asm__ __volatile__("lpm\\n\\tlpm\\n\\t")' in i
assert i.count('MB_WAIT_200NS();') == 3
body=i[i.index('void MbReadControllers(void){'):i.index('u8 MbReadPackedPad')]
assert 'Wait200ns();' not in body
assert '#undef MB_WAIT_200NS' in i

# EngineInit can call FatalLoadBaseRom from MAP0's online-resume path, so both
# MAP0 and child preprocessor branches must provide an implementation.
pre, child = g.split('#else\n/* Child ROMs deliberately contain no SD/FAT recovery',1)
assert 'void FatalLoadBaseRom(void)' in pre
assert 'UZENET RESUME ERROR' in pre
assert 'void FatalLoadBaseRom(void)' in child
assert 'LOAD BASE ROM' in child
assert 'if(uzenet_active && !UzeNetResume()){ uzenet_active=0; FatalLoadBaseRom(); }' in e
assert 'if(uzenet_active && !UzeNetGameLoaded()){ uzenet_active=0; FatalLoadBaseRom(); }' in e
print('PASS pass229: MAP0 recovery symbol and local Four Score timing helper are link-safe')

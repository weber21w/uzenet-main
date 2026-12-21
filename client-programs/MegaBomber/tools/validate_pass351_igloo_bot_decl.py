#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
e=(R/'engine.h').read_text()
l=(R/'logic.h').read_text()
b=(R/'bot.h').read_text()
# bot.h must be included only after exact internal-linkage declarations.
assert 'static inline bool Map12UnderIgloo(u8 x,u8 y);' in e
assert 'static inline bool Map27UnderIgloo(u8 x,u8 y);' in e
assert e.index('Map12UnderIgloo(u8 x,u8 y);') < e.index('#include "bot.h"')
assert e.index('Map27UnderIgloo(u8 x,u8 y);') < e.index('#include "bot.h"')
# Keep one implementation only, in logic.h.
assert 'static inline bool Map12UnderIgloo(u8 x,u8 y){' in l
assert 'static inline bool Map27UnderIgloo(u8 x,u8 y){' in l
assert 'if(Map12UnderIgloo(BotFieldX(pcx),BotFieldY(pcy)))' in b
assert 'if(Map27UnderIgloo(BotFieldX(pcx),BotFieldY(pcy)))' in b
print('PASS: bot.h sees exact MAP2/MAP27 igloo predicate declarations before use; definitions remain in logic.h')

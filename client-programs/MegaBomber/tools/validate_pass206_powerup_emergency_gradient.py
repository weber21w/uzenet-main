#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
s=(ROOT/'bot.h').read_text()
assert '#define BOT_DANGER_ESCAPE_PROBE  8' in s
assert 'if(danger_urgent[origin_idx>>3]&BotBitMask(origin_idx)) target=2;' in s
assert 'else if(danger_any[origin_idx>>3]&BotBitMask(origin_idx)) target=1;' in s
assert 'for(f1=0;f1<BOT_DANGER_ESCAPE_PROBE;f1++)' in s
assert 'if(target==2)' in s
assert 'root_bonus=(int8_t)(root_bonus+(BOT_DANGER_ESCAPE_PROBE-f1));' in s
assert 'root_bonus=(int8_t)(root_bonus+((BOT_DANGER_ESCAPE_PROBE-f1+1)>>1));' in s
print('PASS dangerous-origin gradient distinguishes FUTURE from URGENT threat')
assert 'static inline u8 BotAdjacentSafePowerup' in s
assert 'kx=BotAdjacentSafePowerup(pcx,pcy,dir);' in s
assert 'dir=kx;' in s and 'power_route=true;' in s
print('PASS adjacent safe pickup remains hard action')
q=s[s.index('static inline void BotDangerQueueBomb'):s.index('/* Planner-specialized cell query',s.index('static inline void BotDangerQueueBomb'))]
assert '(void)b;' in q and 'pending' not in q
assert 'static void BotDangerRebuild(void)' in s
print('PASS bomb event hooks use next coherent per-frame danger rebuild')

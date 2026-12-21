#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
bot=(R/'bot.h').read_text()
mk=(R/'default'/'Makefile').read_text()

assert 'static __attribute__((noinline,noclone)) bool BotMapAligned(u8 x,u8 y)' in bot
assert 'static inline bool BotMapAligned(u8 x,u8 y)' not in bot
assert 'static __attribute__((noinline,noclone)) u8 BotCellFlags(u8 cx,u8 cy)' in bot
assert 'static inline u8 BotCellFlags(u8 cx,u8 cy)' not in bot

# Keep planner hot-path primitives inlined.  BotCellFlags is intentionally the
# generic service path; route expansion continues to use BotPlanCellFlags.
for sig in (
    'static inline u8 BotFieldIndex(u8 cx,u8 cy)',
    'static inline u8 BotIndexStep(u8 idx,u8 dir)',
    'static inline bool BotDangerAt(u8 cx,u8 cy)',
    'static inline u8 BotPlanCellFlags(u8 cx,u8 cy,u8 idx,u8 *danger_any,',
):
    assert sig in bot, sig

assert 'python3 ../tools/validate_pass340_bot_service_outline.py' in mk
print('PASS: generic bot boundary/service helpers are outlined while planner hot-path primitives remain inline')

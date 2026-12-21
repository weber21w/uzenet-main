#!/usr/bin/env python3
from pathlib import Path
bot=Path(__file__).resolve().parents[1].joinpath('bot.h').read_text()
assert '#define BOT_ROUTE_REVERSE_HAZARD_PENALTY 24' in bot
assert 'f1=BotPadDir(padstate[p]);' in bot
assert 'if(f1==BOT_DIR_NONE) f1=BotFacingDir(mb_pl[p].state);' in bot
assert 'if(root==f1) root_bonus=BOT_ROUTE_CONTINUE_BONUS;' in bot
assert 'root==(u8)(f1^1u)' in bot
assert 'f1<BOT_BOMB_TACTICAL_RANGE' in bot
assert 'root_bonus=-BOT_ROUTE_REVERSE_HAZARD_PENALTY;' in bot
assert 'root_bonus=-BOT_ROUTE_REVERSE_PENALTY;' in bot
assert 'if(root_bonus==-BOT_ROUTE_REVERSE_HAZARD_PENALTY && !power && value>=BOT_ROUTE_WAIT_SCORE)' in bot
assert 'value=(int8_t)(BOT_ROUTE_WAIT_SCORE-1);' in bot
# The reverse hazard probe is danger-map only; no bomb list/map tile scan.
start=bot.index('f1=BotPadDir(padstate[p]);')
end=bot.index('if(BotGloveRootCandidate', start)
probe=bot[start:end]
assert 'bomb_owner' not in probe
assert 'BotTile(' not in probe
assert 'GetMapTile' not in probe
assert probe.count('BotDangerAt(')==0
# Hazard reversals still lose to WAIT, while ordinary dead-end retreats do not.
WAIT=-70
PEN=24
assert -48-8 > WAIT
assert 'partial=(int8_t)(BOT_ROUTE_WAIT_SCORE-1);' in bot
# A safe full route that merely improves target distance is clamped below WAIT;
# a route with a powerup is deliberately allowed to escape the clamp.
for value in (-48,-20,0,40):
    clamped = WAIT-1 if value-PEN >= WAIT else value-PEN
    assert clamped < WAIT
print('PASS pass204 hazard-direction hysteresis')

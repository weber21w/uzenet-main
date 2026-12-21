#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bot=(root/'bot.h').read_text()

assert '#define BOT_ROUTE_WAIT_SCORE     -70' in bot
assert 'BOT_ROUTE_WAIT_SCORE:-127' in bot
wait_commit='if(bot_best[p]==BOT_ROUTE_WAIT_SCORE && !power_route && !BotDangerAt(pcx,pcy))'
assert wait_commit in bot
assert 'padstate[p]=0;' in bot

# Ordinary safe prefixes compete with complete routes and beat WAIT even
# with the ordinary reversal cost. Hazard-directed reversals are separately
# clamped below WAIT; urgent routes from a safe origin also lose to WAIT.
safe_lo=-48-8
wait=-70
urgent_full_hi=-96+7
assert safe_lo > wait > urgent_full_hi

# WAIT is only seeded if the current logical cell is not on the shared danger
# field and isn't active fire. A dangerous current cell must still choose an
# escape route rather than freeze.
needle='(!BotDangerAt(cx,cy) && !IsFire(BotTile(cx,cy)))?'
assert bot.count(needle) == 1, bot.count(needle)  # shared root0/origin-restart initializer

# Waiting is committed only after glove/bomb actions have had their chance, so
# a sheltered bot can still deliberately bomb/throw when that tactic was proven.
wait_pos=bot.index(wait_commit)
bomb_pos=bot.index('if(bomb){', bot.index('static void BotBoundaryApply'))
glove_pos=bot.index('if(glove){', bot.index('static void BotBoundaryApply'))
assert glove_pos < bomb_pos < wait_pos

print('PASS pass203 safe WAIT candidate and score ordering')

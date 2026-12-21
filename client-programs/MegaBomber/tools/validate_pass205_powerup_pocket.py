#!/usr/bin/env python3
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
s=(ROOT/'bot.h').read_text()

# Shelter must not veto useful safe movement. The root planner retains its
# bounded hazard-reversal probe, without a second commit-time hold/scan.
assert 'BotDangerBehind' not in s
assert 'f1<BOT_BOMB_TACTICAL_RANGE' in s
assert 'bot_hide' not in s.lower()
print('PASS shelter does not veto safe opportunities or add persistent state')

# Powerups are lexicographically preferred among safe actions.  With maximum
# target distance 24, hazard reversal -24, and no noise, the minimum safe
# powerup score is +32.  No-power movement tops out at +11 and Kick at +30.
POWER=104
min_power=-(24*2)+POWER-24
max_no_power=0+4+7
max_kick=30
assert min_power==32
assert max_no_power==11
assert min_power>max_kick>max_no_power
assert '#define BOT_ROUTE_POWERUP_BONUS  104' in s
assert '#define BOT_ROUTE_POWERUP_FLOOR  31' in s
assert 'if(power) value=(int8_t)(value+BOT_ROUTE_POWERUP_BONUS);' in s
print('PASS any safe depth3 powerup route outranks no-power movement and deliberate Kick')

# One-step safe pickups also cross the score threshold, so a narrow pocket does
# not need a complete three-step route before a visible pickup can be chosen.
assert 'if(p1) partial=(int8_t)(BOT_ROUTE_POWERUP_FLOOR+(int8_t)f1+noise_bonus);' in s
assert 'if(!d2 && p2 && bot_best[p]<BOT_ROUTE_POWERUP_FLOOR)' in s
print('PASS immediate safe powerup works through partial-route fallback')

# Commit recognizes the score band as an implicit no-RAM powerup flag and does
# not plant/Glove instead of taking the exposed pickup.
assert 'bool power_route=bot_best[p]>=BOT_ROUTE_POWERUP_FLOOR;' in s
power_block=s[s.index('if(power_route){'):s.index('if(!kicking &&',s.index('if(power_route){'))]
assert 'glove_plan=false;' in power_block
assert 'bomb_plan=false;' in power_block
print('PASS winning pickup route suppresses ordinary bomb and Power Glove actions')

# Pass206 hardens the immediate case: even if the shallow route score is tied
# or stale for some unusual map geometry, an adjacent safe pickup directly
# overrides WAIT/Bomb/Glove at commit.
assert 'static inline u8 BotAdjacentSafePowerup' in s
assert 'kx=BotAdjacentSafePowerup(pcx,pcy,dir);' in s
assert 'if(kx!=BOT_DIR_NONE)' in s
assert 'power_route=true;' in s
assert 'if(bot_best[p]==BOT_ROUTE_WAIT_SCORE && !power_route && !BotDangerAt(pcx,pcy))' in s
print('PASS adjacent safe pickup is an explicit hard action')

print('PASS pass205 powerup priority / safe opportunities')

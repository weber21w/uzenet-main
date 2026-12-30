#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
m=(root/'default'/'Makefile').read_text()

# Teleport code remains available, but current builds default it out.
assert 'TELEPORTS ?= 0' in m
assert '-DDOOM_ENABLE_TELEPORTS=$(TELEPORTS)' in m
assert '#ifndef DOOM_ENABLE_TELEPORTS' in s
assert '#if DOOM_ENABLE_TELEPORTS && DOOM_TELEPORT_COUNT > 0' in s

# Frag-limit match state / signed scores / deterministic rematch.
for needle in [
    'static uint8_t frag_limit_index=1u', 'static uint8_t match_over;',
    'static uint8_t match_winner=0xffu;', 'static uint8_t doom_frag_limit(void)',
    'static void doom_check_frag_limit', 'static void doom_draw_scoreboard',
    'static void doom_draw_match_end', 'if((in0|in1)&DI_USE) doom_zero_scores_and_reset();',
    'if(human_in&DI_USE) doom_zero_scores_and_reset();',
    'doom_draw_frag_limit_value',
]:
    assert needle in s, needle
assert 'int8_t frags;' in s
assert 'if(players[victim].frags>-99) players[victim].frags--;' in s
assert 'if(players[attacker].frags<99) players[attacker].frags++;' in s
# P1's selected limit is synchronized in existing seed exchange.
assert '(link_seed&0xfffcu)|(frag_limit_index&3u)' in s
assert 'frag_limit_index=(uint8_t)(link_seed&3u);' in s

# One-second protection, canceled by firing, but environmental damage bypasses it.
assert '#define DOOM_SPAWN_PROTECT_TICKS 30u' in s
assert 'uint8_t spawn_protect;' in s
assert 'p->spawn_protect=DOOM_SPAWN_PROTECT_TICKS' in s
assert 'if(attacker<DOOM_MAX_PLAYERS && p->spawn_protect) return;' in s
assert 'if(input&DI_FIRE){\n        p->spawn_protect=0u;' in s
assert 'if(p->spawn_protect) p->spawn_protect--;' in s

# Pickup feedback is presentation-only and short-lived.
assert 'static uint8_t pickup_notice_kind;' in s
assert 'static uint8_t pickup_notice_ticks;' in s
assert 'pickup_notice_ticks=15u' in s
assert 'static void doom_draw_pickup_notice(void)' in s

# Sanity-check the selected limit sequence used by the C source.
mm=re.search(r'static const uint8_t limits\[4\]=\{([^}]+)\};',s)
assert mm
vals=[int(x.rstrip('uU')) for x in mm.group(1).split(',')]
assert vals==[5,10,20,0],vals

print('PASS: Pass22 teleport default-off, frag matches, scoreboard, spawn protection and pickup feedback')

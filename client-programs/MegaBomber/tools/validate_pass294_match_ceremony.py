#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
p=(R/'previewstream.c').read_text()
h=(R/'previewstream.h').read_text()

assert '#ifdef MEGABOMBER_BASE_PARENT\nsetup_redraw:' in g
assert 'goto setup_redraw;' in g
assert 'MatchVictoryCeremony();' in g
assert 'BounceMatchTrophy' in g
assert 'DrawMatchWinLabel' in g
# Pass334 replaces the old firework continuation with a silent trophy loop.
assert 'MatchFireworkIndex' not in g
assert 'BounceMatchTrophyIndex' in g
assert 'ResultPrepareMatchCelebration' in p
assert "{'M','A','T','C','H','W','I','N'}" in p
assert 'RESULT_MATCH_LABEL_RAM_TILES 8U' in h
assert 'RESULT_FIREWORK_RAM_TILES' not in h
assert 'RESULT_FIREWORK_RAM_FIRST' not in h
print('PASS: match-victory ceremony keeps MATCH WIN and trophy animation with pass334 firework removal')

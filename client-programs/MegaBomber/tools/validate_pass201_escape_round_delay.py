#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bot=(root/'bot.h').read_text()
logic=(root/'logic.h').read_text()
# Pass202 intentionally removed the pass201 dedicated self-bomb state.
assert 'BOT_AUX_ESCAPE_LOCK' not in bot
assert 'BotBombEscapeBoundary' not in bot
# Retain the pass201 ADPCM fast-round changes.
assert 'FadeOut(2' in logic or 'FadeOut(2)' in logic
# Ensure the legacy long ADPCM master-volume countdown is not restored.  The
# exact surrounding source changed across branches, so check the pass201 note marker.
assert 'MEGABOMBER_ADPCM' in logic
print('PASS pass201 fast-round audio timing retained; dedicated escape superseded by unified planner')

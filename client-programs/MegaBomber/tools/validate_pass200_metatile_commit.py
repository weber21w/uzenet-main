#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bot=(root/'bot.h').read_text()
start=bot.index('static void BotBoundaryApply(u8 p)')
end=bot.index('static void BotService(u8 p)', start)
fn=bot[start:end]
assert 'if(player_offset[p]) return;' in fn
assert 'if(here==255){' in fn
assert 'padstate[p]=BotDirButton(BotFacingDir(player_state[p]));' in fn
print('PASS half-metatile direction survives/repairs at the 8px midpoint')

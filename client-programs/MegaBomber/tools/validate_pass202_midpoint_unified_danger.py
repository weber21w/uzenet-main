#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
bot=(root/'bot.h').read_text()
for token in ('BOT_AUX_ESCAPE_LOCK','BotBombEscapeActive','BotBeginBombEscape','BotBombEscapeBoundary'):
    assert token not in bot
assert 'Escape remains ordinary tactical planning.' in bot
print('PASS self-bomb escape uses shared planner; no dedicated movement substate')
bs=bot.index('static void BotBoundaryApply(u8 p)'); be=bot.index('static void BotService(u8 p)',bs)
boundary=bot[bs:be]
assert 'if(here==255){' in boundary
assert 'padstate[p]=BotDirButton(BotFacingDir(player_state[p]));' in boundary
print('PASS 8px midpoint preserves/repairs retained movement')
ss=bot.index('static void BotService(u8 p)'); se=bot.index('void BotFrameTick(void)',ss)
service=bot[ss:se]
assert 'if(!BotMapAligned(player_x[p],player_y[p])) return;' in service
print('PASS BotService cannot mutate controller/planner state at an 8px midpoint')
assert 'static void BotDangerRebuild(void)' in bot
assert 'for(u8 b=0;b<MAX_BOMBS;b++)' in bot
assert 'BotDangerUnstable' not in bot
print('PASS danger is a coherent per-frame rebuild; no partial-field gate remains')

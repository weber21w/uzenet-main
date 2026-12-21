#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
gui=(R/'gui.h').read_text()
prev=(R/'previewstream.h').read_text()
prevc=(R/'previewstream.c').read_text()
bot=(R/'bot.h').read_text()
logic=(R/'logic.h').read_text()
render=(R/'render.h').read_text()
gen=(R/'tools/rebuild_graphics.py').read_text()
spr=(R/'tools/rebuild_sprites.py').read_text()
mk=(R/'default/Makefile').read_text()
trophy=(R/'data/TROPHY.DAT').read_bytes()
guitiles=(R/'data/graphics/gui/guitiles.inc').read_text()
frames=(R/'data/graphics/frames.inc').read_text()

# GUI ROM result font is gone: only the authored 13 base GUI tiles remain.
assert 'winnerfont.inc' not in guitiles
assert 'GUI_WINNERFONT_START' not in guitiles
assert guitiles.count('/* tile ') == 13
assert 'winnerfont.png' not in mk
assert 'winner_font_tiles' not in gen

# Result screen is background RAM-tile only: 16 head tiles + 7 non-black trophy + 7 label.
def n(name):
    m=re.search(r'^#define '+name+r' (\d+)U$',prev,re.M); assert m,name; return int(m.group(1))
assert n('RESULT_PLAYER_COUNT')==4
assert n('RESULT_HEAD_TILES_PER_PLAYER')==4
assert n('RESULT_TROPHY_RAM_TILES')==7
assert n('RESULT_LABEL_RAM_TILES')==7
assert 4*4+7+7 <= 36
assert 'DrawSpriteTile(' not in gui[gui.index('void VictoryMenu()'):gui.index('void PreGameMenu()')]
assert 'ResultPrepareRam()' in gui
assert 'DrawResultHead' in gui
assert 'RESULT_LABEL_RAM_FIRST' in gui

# Asset slot: 512 trophy + 256 head + 1728 title + 8 signature = 2504 <= 2560.
assert len(trophy)==2504
assert trophy[2496:2504]==b'MBASSET5'
assert 'RESULT_HEAD_TEMPLATE_BYTES 256U' in prev
assert 'MB_BUNDLE_TROPHY_DATA_BYTES 2496U' in (R/'bundle.h').read_text()
assert "{'M','B','A','S','S','E','T','5'}" in (R/'bootfs.c').read_text()
assert 'result_head_bytes' in (R/'tools/build_trophy.py').read_text()

# The short arena fade now freezes players; dedicated victory sprite frames are gone.
assert 'VICTORYSTARTFRAME' not in render
assert 'VICTORYSTARTFRAME' not in frames
assert 'VICTORY_0' not in spr and 'VICTORY_1' not in spr
assert 'VICTORY: freeze survivors' in logic

# Directional collision/kick logic is centralized instead of four copies in UpdatePlayers.
up=logic.index('void UpdatePlayers()')
end=logic.index('\n\n#if MAP == 21',up)
update=logic[up:end]
assert 'One shared leading-edge gate replaces the former four copies' in update
assert update.count('TryKickBombAt(')==1
assert 'static bool PlayerTryBeginMove(' not in logic
assert 'IsBombFace(t,dir)' in update
assert 'IsBombTop(' not in logic and 'IsBombBottom(' not in logic
assert 'IsBombLeftSide(' not in logic and 'IsBombRightSide(' not in logic

# Planner initialization is shared between root zero and origin restart.
needle='(!BotDangerAt(cx,cy) && !IsFire(BotTile(cx,cy)))?'
assert bot.count(needle)==1

# UzeNet-facing UART budget remains exactly 32 RX / 8 TX at 9600.
assert 'UART_RX_BUFFER_SIZE ?= 32' in mk
assert 'UART_TX_BUFFER_SIZE ?= 8' in mk
assert 'UART_BAUD_RATE ?= 9600' in mk

print('PASS pass210 ROM recovery: result heads/font offload, victory sprite removal, shared movement gate, shared bot init')
print('PASS result RAM use: 30/36 tiles; result/title asset slot remains 2504/2560 bytes')

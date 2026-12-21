from pathlib import Path
import json
R=Path(__file__).resolve().parents[1]
gui=(R/'gui.h').read_text()
rg=(R/'tools/rebuild_graphics.py').read_text()
man=json.loads((R/'data/graphics/graphics_manifest.json').read_text())
mi=(R/'data/graphics/mapincludes.inc').read_text()
# Six live GUI loops now consume one edge mask rather than repeatedly calling
# the generic noinline edge helper for mutually exclusive D-pad choices.
assert gui.count('u16 pressed=(u16)(padstate[0] & ~oldpadstate[0]);') >= 6
assert 'if(pressed&(BTN_LEFT|BTN_RIGHT))' in gui
assert 'else if(pressed&BTN_DOWN)' in gui and 'else if(pressed&BTN_UP)' in gui
assert 's8 setup_adjust=(pressed&BTN_LEFT)?-1:1;' in gui
# Mechanical assumption is limited to opposite pairs; vertical branches remain
# ahead of horizontal so diagonals retain the old Setup behavior.
setup=gui[gui.index('void SetupMenu()'):gui.index('static void MapSelectPregameJingle')]
assert setup.index('else if(pressed&BTN_DOWN)') < setup.index('else if(pressed&BTN_UP)') < setup.index('else if(pressed&(BTN_LEFT|BTN_RIGHT))')
# MAP4 never had a foreground runtime path; its source/generator now says so.
assert man['maps']['4']['foreground_masks']==0
assert not (R/'data/graphics/map4/foreground.png').exists()
assert (R/'data/graphics/map4/foreground.inc').read_text() == '/* MAP4 has no foreground mask bank. */\n'
map4=mi[mi.index('#elif MAP == 4'):mi.index('#elif MAP == 5')]
assert 'foreground.inc' not in map4
assert 'MANIC MINECART has no foreground layer' in rg
print('PASS: GUI D-pad edge compaction + MAP4 dead foreground-source cleanup')

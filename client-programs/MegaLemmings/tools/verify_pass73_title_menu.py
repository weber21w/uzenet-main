#!/usr/bin/env python3
from pathlib import Path
import re

root=Path(__file__).resolve().parents[1]
game=(root/'game.c').read_text()
font=(root/'font.c').read_text()
header=(root/'font.h').read_text()

def need(cond,msg):
    if not cond:
        raise SystemExit('FAIL: '+msg)

for name,val in [('TITLE_CHOICE_SOLO','0u'),('TITLE_CHOICE_UZENET','1u'),
                 ('TITLE_CHOICE_LINK','2u'),('TITLE_CHOICE_CONTROLS','3u')]:
    need(re.search(r'#define\s+'+name+r'\s+'+re.escape(val),game) is not None,
         f'missing title choice {name}')
need('#define TITLE_CHOICE_COUNT     4u' in game,'title menu is not four entries')
need('titleStepChoice(-1)' in game and 'titleStepChoice(1)' in game,
     'D-pad title navigation missing')
need('Input_pressed(INPUT_A) || Input_pressed(INPUT_START)' in game,
     'A/Start title activation missing')
need('Input_hasMouse() && hover!=0xffu' in game and 'Input_mouseLeftPressed() && hover==menuChoice' in game,
     'mouse hover/click title activation missing')
need('titleCrowdOffsets[9]' in game and 'drawTitleCrowd();' in game and 'MEGALEMMINGS_TITLE_CROWD' in game,
     'configurable title crowd missing')
need('gameMode==GAME_TITLE || (gameMode==GAME_PLAY && !paused)' in game,
     'title animation clock is not advanced outside gameplay')
need('Font_Text2xP' in game and 'Font_Text2xP' in font and 'Font_Text2xP' in header,
     '2x procedural title font support missing')
need('PSTR("PUZZLES")' not in game and 'PSTR("SOLO LEVELS")' not in game and 'PSTR("SOLO")' in game,
     'title should show SOLO without the puzzle-count line')
need('INPUT_X) && Levels_LinkIndex' not in game[game.index('if(gameMode==GAME_TITLE){'):game.index('if(gameMode==GAME_LEVEL_SELECT){')],
     'legacy X title shortcut still present')
need('INPUT_Y) && Levels_LinkIndex' not in game[game.index('if(gameMode==GAME_TITLE){'):game.index('if(gameMode==GAME_LEVEL_SELECT){')],
     'legacy Y title shortcut still present')
print('PASS: title presentation retained with cursor menu, SOLO label, 2x logo, and configurable procedural crowd')

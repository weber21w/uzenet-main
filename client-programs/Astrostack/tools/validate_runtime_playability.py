#!/usr/bin/env python3
from pathlib import Path
import sys

if len(sys.argv) != 3:
    raise SystemExit('usage: validate_runtime_playability.py ASTROSTACK.c AstroPile.h')

src = Path(sys.argv[1]).read_text()
hdr = Path(sys.argv[2]).read_text()
checks = {
    'safe CPU pawn lookup is present': 'AIButtonsForPawn(i)' in src,
    'player-indexed one-entry AI read is absent': 'buttons = ai[i].padState;' not in src,
    'CPU menu performs first-frame FadeIn': 'if(first_frame){\n\t\t\tFadeIn(1,false);' in src,
    'CPU cursor clears complete 2x2 blocks': all(f'DrawBlock(8,{y},0);' in src for y in (8,10,12,14,20)),
    'CPU BACK cursor uses row 20': '(cursorpos == 5) ? 20' in src,
    'well redraw uses symmetric layout macro': 'u8 vxoff = WELL_SCREEN_X(i);' in src,
    'READY filler glyphs removed': 'PSTR("READY]")' not in src and 'PSTR("READY[")' not in src,
    'GO filler glyphs removed': 'PSTR("GO[[")' not in src,
    'round overlay uses symmetric well position and unshifted black tile': 'DrawRectangle(WELL_SCREEN_X(i),3,12,5,BLACK_TILE);' in src,
    'double-offset round clear is absent': 'DrawRectangle(WELL_SCREEN_X(i),3,12,5,BLACK_TILE+RAM_TILES_COUNT);' not in src,
    'incoming garbage uses center channel': 'static void DrawIncomingGarbage(void)' in src and 'INCOMING_P1_X' in src and '15' in src[src.find('INCOMING_P1_X'):src.find('INCOMING_P1_X')+64] and 'INCOMING_P2_X' in src and '16' in src[src.find('INCOMING_P2_X'):src.find('INCOMING_P2_X')+64] and 'DrawIncomingGarbage();' in src,
    'winner result is drawn in its well': 'DrawBigString(winner_x,11,PSTR("WINNER"));' in src,
    'loser result is centered as TRY AGAIN': 'DrawBigString(loser_x+3,10,PSTR("TRY"));' in src and 'DrawBigString(loser_x+1,12,PSTR("AGAIN"));' in src,
    'result waits for loss animation': 'if(!g_round_result_visible)\n\t\t\t\t\tDrawResultText();' in src and 'g_round_result_visible && RoundRestartRequested()' in src,
    'result prompt text removed': 'PSTR("PRESS START")' not in src and 'DrawBigString(x,y+4,PSTR("START"));' not in src,
    'result restart accepts held START': 'static u8 RoundRestartRequested(void)' in src and 'if(p[0].padState & BTN_START)' in src,
    'P1/P2 well labels removed': "DrawBigChar(x,0,'P');" not in src and "'1'+i" not in src,
    'outer HUD fields no longer erase well-frame corners': 'DrawPlayerHud(0);' not in src and 'DrawPlayerHud(1);' not in src and 'INCOMING_P1_X' in src,
    'centered pause menu says CONTINUE and QUIT': 'PSTR("CONTINUE")' in src and 'PSTR("QUIT")' in src and 'PSTR("BACK")' not in src[src.find('static void DrawPauseMenu'):src.find('static void FillScreenPattern')],
    'START opens a global pause state before either well advances': 'if(PauseActive())\n\t\treturn ProcessPauseMenu();' in src and 'Detect either player\'s START edge before the per-well loop' in src and src.find('Detect either player\'s START edge before the per-well loop') < src.find('for(u8 i=0; i<MAX_PLAYERS; i++){', src.find('//GET INPUT STUFF')),
    'pause menu freezes AI, star animation and particles': 'u8 paused = PauseActive();' in src and 'if(!paused){\n\t\t\tProcessAI();' in src and 'ResetSprites();' in src[src.find('Freeze and hide particles'):src.find('WaitVsync(1);',src.find('Freeze and hide particles'))],
    'pause B resumes and redraws gameplay': 'else if((p[i].padState & BTN_B)' in src and 'p[i].sub_state = 0;\n\t\tDrawScreen();' in src,
    'AI difficulty HUD removed': 'CpuDifficultyGlyph' not in src and 'PSTR("AI")' not in src,
    'local versus maps wells to physical P1/P2 ports': 'p[0].input_source = INPUT_SOURCE_PAD1;' in src and 'p[1].input_source = INPUT_SOURCE_PAD2;' in src and 'buttons = ReadJoypad(1);' in src,
    'versus is not blocked by controller autodetection': 'DetectControllers()' not in src,
    'single CPU allocation retained': '#define MAX_AIS' in hdr and 'MAX_AIS\t\t1' in hdr,
    'AI plans during countdown': 'if(p[pawn].state != STATE_AWAIT_READY)' in src,
    'base AI calculation budget remains two': 'AI_TICKS_PER_FRAME\t2' in hdr,
    'Expert receives four active simulations per frame': 'AI_EXPERT_TICKS_PER_FRAME 4' in hdr,
    'Expert uses eight countdown simulations per frame': 'AI_EXPERT_COUNTDOWN_TICKS 8' in hdr,
    'first-ply search consumes the complete AI budget': 'while(ai_ticks && ai[i].iteration < AI_EXPERT_MOVES)' in src,
    'non-expert AI tiers shifted down': all(token in hdr for token in ('AI_DIFFICULTY_EASY    0','AI_DIFFICULTY_NORMAL  2','AI_DIFFICULTY_HARD    5','AI_DIFFICULTY_EXPERT  8')),
    'easy selects lower retained candidates': 'rank = 2 + (GetPrngNumber(0) % (n-2));' in src,
    'normal selects second-best immediate candidate': 'ai[i].difficulty == AI_DIFFICULTY_NORMAL && n > 1' in src,
    'only expert retains exhaustive two-ply refinement': 'ai[i].difficulty < AI_DIFFICULTY_EXPERT' in src and 'u8 refine_limit = danger_limited ? ai[i].best_n : AI_EXPERT_MOVES;' in src and 'AI_EXPERT_MOVES (WELL_WIDTH*4)' in hdr and 'AI_SECONDARY_MOVES 8' in hdr,
    'expert simulations do not duplicate the falling pair': src.count('AIRemoveLivePairFromBuffer(i);') == 2,
}
failed=[name for name,ok in checks.items() if not ok]
if failed:
    for name in failed:
        print('FAIL:',name)
    raise SystemExit(1)
print('Astrostack runtime playability validation passed:')
for name in checks:
    print('-',name)

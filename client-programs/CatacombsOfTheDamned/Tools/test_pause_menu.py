#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]

def main():
    game = (ROOT / "Game.c").read_text()
    menu = (ROOT / "Menu.c").read_text()
    menu_h = (ROOT / "Menu.h").read_text()
    game_h = (ROOT / "Game.h").read_text()

    for token in [
        "GAME_STATE_PAUSED", "Game_TickPaused", "Game_EnterPause",
        "GAME_CONTROL_PAUSE_TURN", "GAME_CONTROL_CONTINUE_TURN",
        "GAME_CONTROL_QUIT_TURN", "Menu_DrawPause", "Menu_TickPause",
    ]:
        assert token in game or token in menu or token in menu_h or token in game_h, token
    assert '#define PAUSE_SELECTION_COUNT 4U' in menu
    assert 'Font_PrintString(PSTR("CONTINUE"), 2, 38, COLOUR_WHITE);' in menu
    assert 'Font_PrintString(PSTR("CTRL:"), 3, 26, COLOUR_WHITE);' in menu
    assert 'Font_PrintString(PSTR("MOUSE:"), 4, 26, COLOUR_WHITE);' in menu
    assert 'PSTR("FPS:")' not in menu
    assert 'Font_PrintString(PSTR("QUIT"), 5, 38, COLOUR_WHITE);' in menu
    assert 'Font_PrintString(PSTR(">"), (uint8_t)(2 + menu->selection), 18, COLOUR_WHITE);' in menu
    assert "if(startPressed || (pressed & (INPUT_A | INPUT_B)))" in menu
    assert "Game_QuitRun(input);" in game
    assert "Game_menu.lastInput = heldInput;" in game
    assert "Game_IsSerialMultiplayer() || Game_IsUzeNetMultiplayer()" in game
    assert "Game_state == GAME_STATE_IN_GAME || Game_state == GAME_STATE_PAUSED" in game
    assert "stateBeforeTick == GAME_STATE_ENTERING_LEVEL" in game
    print("pause menu/settings and synchronized transport controls OK")

if __name__ == "__main__":
    main()

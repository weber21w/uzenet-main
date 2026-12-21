#!/usr/bin/env python3
"""Verify the clean title menu and in-game control/mouse options."""
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]

def main() -> None:
    menu = (ROOT / "Menu.c").read_text()
    assert "#if WITH_UZENET\n#define MENU_SELECTION_COUNT 5" in menu
    assert "#else\n#define MENU_SELECTION_COUNT 4" in menu
    title = menu[menu.index("void Menu_Draw(Menu *menu)"):menu.index("void Menu_Tick(Menu *menu)")]
    assert 'PSTR("CTRL:")' not in title
    assert 'PSTR("SUPER MOUSE")' not in title
    assert 'PSTR("SFX:")' in title and 'PSTR("MUS:")' in title
    pause = menu[menu.index("PauseMenuAction Menu_TickPause"):menu.index("void Menu_ResetTimer")]
    assert 'PSTR("CTRL:")' in pause
    assert 'PSTR("SUPER MOUSE")' in pause and 'PSTR("JOYPAD")' in pause
    assert 'PSTR("MOUSE:")' in pause
    assert 'PSTR("FPS:")' not in pause
    assert "Input_SetControlMode(Input_GetControlMode() ^ 1U);" in pause
    assert "Input_SetMouseSensitivity" in pause
    assert '#if WITH_UZENET\n\tFont_PrintString(PSTR("UZENET")' in menu
    print("clean title/in-game options layout OK")

if __name__ == "__main__":
    main()

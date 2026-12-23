/* Zombienator - Copyright (C) 2009 Peter Hedman, GPL v3 or later.
 * Application flow: menus and real-time pacing. Simulation is in zgame.c. */
#include "Zombienator.h"
#include "zinput.h"
#include "znetwork.h"
#include "zsnapshot.h"

static uint8_t localgame(uint8_t count)
{
    ZInputBegin(count == 1);
    ZBegin(count, GetVsyncCounter());
    ZPresentationBegin();
    for (;;) {
        WaitVsync(1);
        uint16_t p0 = ZSampleInput(0, 0);
        uint16_t p1 = count == 2 ? ZSampleInput(1, 1) : 0;
        uint8_t next = ZStep(p0, p1);
        ZPresent();
        if (next) return next == 3 ? 0 : next;
    }
}

uint8_t introscreen(void)
{
    uint8_t selection = 0, cooldown = DEBOUNCE_DELAY;
    ZInputBegin(1);
    ZHideSprites();
    ClearVram();
    SetFontTilesIndex(49);
    screenSections[0].height = 0;
    screenSections[1].height = Z_DISPLAY_HEIGHT;
    screenSections[1].vramBaseAdress = vram;
    screenSections[1].flags = SCT_PRIORITY_BG;
    screenSections[0].tileTableAdress = zombienator_title;
    screenSections[1].tileTableAdress = zombienator_title;
    screenSections[1].scrollX = screenSections[1].scrollY = 0;
    DrawMap2(0, 6, title_map);
    for (uint8_t i = 0; i < 22; i++) SetTile(i, 10, 27 + i);
    Print(5, 14, PSTR("ONE PLAYER"));
    Print(5, 15, PSTR("TWO PLAYERS"));
    Print(5, 16, PSTR("UZENET"));
    Print(3, 14, PSTR("->"));
    if(!z_storage_ready)Print(0,18,PSTR("ONLINE NEEDS SD/RAM"));
    for (;;) {
        WaitVsync(1);
        uint16_t buttons = ZMenuButtons();
        if (cooldown) { cooldown--; continue; }
        if (buttons & (BTN_START | BTN_SELECT)) return selection + 1;
        if (!(buttons & (BTN_UP | BTN_DOWN))) continue;
        Print(3, 14 + selection, PSTR("  "));
        if (buttons & BTN_UP) selection = selection ? selection - 1 : 2;
        else selection = selection == 2 ? 0 : selection + 1;
        Print(3, 14 + selection, PSTR("->"));
        cooldown = DEBOUNCE_DELAY;
    }
}

#ifndef Z_TEST
int main(void)
{
    DDRA &= ~_BV(PA7);
    PORTA &= ~_BV(PA7);
    PORTD |= _BV(PD1);
    DDRD |= _BV(PD1);
    SetUserPostVsyncCallback(InputDeviceHandler);
    SetSpritesTileTable(graveyard_sprites);
    ZTextScreen();
    ZSnapshotInit();
    uint8_t mode = 0;
    for (;;) {
        switch (mode) {
        case 0: mode = introscreen(); break;
        case 1: case 2: mode = localgame(mode); break;
        case 3: ZNetworkGame(); mode = 0; break;
        }
    }
}
#endif

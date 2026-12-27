#pragma once
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "lolo_types.h"
#include "lolo_audio.h"
#include "lolo_sd.h"
#include "lolo_render.h"
#include "lolo_logic.h"

static void ReadInput(void) {
    ReadControllers(); /* poll fresh SNES controller state right at bottom of active video (-1 frame lag!) */
    for (uint8_t p = 0; p < 2u; p++) {
        uint16_t raw = ReadJoypad(p);
        /* On a real SNES pad, bits 12..15 are always 0; if Port 2 has a non-SNES device
         * (e.g. Uzebox keyboard dongle returning 0xFFFF), treat it cleanly as idle! */
        if ((raw & 0xF000u) != 0u) raw = 0u;
        g_old_pad[p] = g_pad[p];
        g_pad[p]     = raw;
        g_new_pad[p] = raw & (uint16_t)~g_old_pad[p];
    }
}

static inline uint16_t MenuNewPad(void) {
    return g_new_pad[0];
}

static void WaitFramesUI(uint8_t n) {
    while (n--) {
        Lolo_WaitVsyncUI();
    }
}

static void DrawBannerCentered(uint8_t vy) {
    // RAM tiles 0xC0..0xD7 form a 12x2 4bpp pixel-art banner (centered at vx=6..17 on 24-col screen)
    for (uint8_t r = 0; r < 2; r++) {
        for (uint8_t c = 0; c < 12; c++) {
            SetRawVram((uint8_t)(6u + c), (uint8_t)(vy + r), (uint8_t)(0xC0u + r * 12u + c));
        }
    }
}

/* Stream a static UI screen layout or dynamic label directly from SPI RAM (0 B Flash/RAM buffer!). */
static void __attribute__((noinline)) UiDrawScript(uint8_t id) {
    uint32_t base = g_sfx_base_addr + ((uint32_t)(LOLO_UI_PACK_SEC + (id >> 4)) << 9);
    uint16_t off = SpiRam_ReadU16At(base + (uint32_t)((id & 15u) << 1));
    SpiRam_SeqStart(base + (uint32_t)off);
    for (;;) {
        uint8_t cmd = SpiRamSeqReadU8();
        if (cmd == 0xFFu) break;
        if (cmd == 0xFEu) {
            uint8_t x = SpiRamSeqReadU8(), y = SpiRamSeqReadU8();
            uint8_t w = SpiRamSeqReadU8(), h = SpiRamSeqReadU8();
            DrawMenuBox(x, y, w, h);
        } else {
            uint8_t y = SpiRamSeqReadU8();
            uint8_t n = SpiRamSeqReadU8();
            while (n--) SetBgTile(cmd++, y, CharToUiTile((char)SpiRamSeqReadU8()));
        }
    }
    SpiRamSeqReadEnd();
}

static bool __attribute__((noinline)) MenuStepCursorPad(uint8_t *cur, uint8_t count, uint16_t np) {
    if (np & BTN_UP) {
        *cur = (*cur == 0u) ? (uint8_t)(count - 1u) : (uint8_t)(*cur - 1u);
    } else if (np & BTN_DOWN) {
        *cur = (*cur + 1u >= count) ? 0u : (uint8_t)(*cur + 1u);
    } else {
        return false;
    }
    TriggerFx(SFX_MENU_MOVE, 200, true);
    return true;
}

static inline bool MenuStepCursor(uint8_t *cur, uint8_t count) {
    return MenuStepCursorPad(cur, count, MenuNewPad());
}

// ---------------------------------------------------------------------------
// Boot Error Screen: halts permanently on missing SPI RAM ("ERR: NO SPI RAM"),
// or allows START retry if ADV_LOLO.UZE / ADV_LOLO.DAT is missing on SD card.
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) RunBootErrorScreen(uint8_t err_code) {
    Lolo_VramRestore();
    SetAllRowsUI();
    ClearScreenBlack();
    DrawMenuBox(1, 7, 22, 13);
    if (err_code == BOOT_ERR_NO_SPIRAM) {
        PrintP(4, 11, PSTR("ERR: NO SPI RAM"));
        PrintP(3, 14, PSTR("128K SPI RAM REQ."));
        M74_FadeIn();
        while (1) {
            WaitVsync(1);
        }
    }
    PrintP(3,  9, PSTR("SD CARD LOAD ERROR"));
    PrintP(3, 11, PSTR("PLACE ADV_LOLO.UZE"));
    PrintP(5, 12, PSTR("ON THE SD CARD"));
    PrintP(4, 14, PSTR("ERROR CODE:"));
    PrintNum(16, 14, err_code, 2);
    PrintP(3, 17, PSTR("PRESS START: RETRY"));
    M74_FadeIn();
    while (1) {
        WaitVsync(1);
        ReadInput();
        if (MenuNewPad() & (BTN_START | BTN_A)) {
            M74_FadeOut();
            uint8_t e = SD_InitPack();
            if (e == 0) {
                g_app_state = APP_TITLE;
                return;
            }
            err_code = e;
            PrintNum(16, 14, err_code, 2);
            M74_FadeIn();
        }
    }
}

// ---------------------------------------------------------------------------
// Title Screen (24x26 Mode 74)
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) RunTitleScreen(void) {
    Lolo_VramRestore();
    Audio_PrefillForTransition();
    SD_LoadBannerTiles(g_title_sector);

    ClearScreenBlack();
    SetAllRowsUI();
    g_tdesc[0]  = DESC_BORDER;
    g_tdesc[1]  = DESC_BORDER;
    g_tdesc[25] = DESC_BORDER;
    for (uint8_t x = 0; x < M74_VRAM_W; x += 2) {
        Draw2x2(x, 0, BG_BORDER + 6, BG_BORDER + 7, BG_BORDER + 9, BG_BORDER + 10);
        SetBgTile(x,     25, BG_BORDER + 1);
        SetBgTile(x + 1, 25, BG_BORDER + 2);
    }

    DrawBannerCentered(5);
    UiDrawScript(UI_SCR_TITLE);

    /* Pre-keyed Snakey (tiles 24..27) & Gol (tiles 28..31) were already loaded by SD_LoadBannerTiles! */
    Draw2x2Seq(2,  20, (uint8_t)(0xC0u + 24u));
    Draw2x2Seq(7,  20, BG_EMERALD);
    Draw2x2Seq(15, 20, BG_CHEST_OPEN);
    Draw2x2Seq(20, 20, (uint8_t)(0xC0u + 28u));

    UiDrawScript(g_coproc_ok ? UI_SCR_TITLE_CP : UI_SCR_TITLE_429);

    if (g_active_bgm != SONG_LOLO1) {
        g_active_bgm = SONG_LOLO1;
        PlayMusicIdx(SONG_LOLO1);
    }

    uint8_t cursor = 0;
    M74_FadeIn();

    while (1) {
        for (uint8_t i = 0; i < 4u; i++) {
            SetBgTile(5, (uint8_t)(11u + i * 2u), (i == cursor) ? UI_ICON_HEART : UI_BLACK);
        }
        Lolo_WaitVsyncUI();
        ReadInput();

        if (MenuStepCursor(&cursor, 4u)) {
            continue;
        } else if (MenuNewPad() & (BTN_START | BTN_A)) {
            TriggerFx(SFX_MENU_OK, 240, true);
            Lolo_ResReset();
            if (cursor == 0) {
                M74_FadeOut();
                g_app_state = APP_CAMPAIGN;
            } else if (cursor == 1) {
                uint8_t ci = save_data.last_campaign;
                if (ci >= NUM_CAMPAIGNS) ci = 0;
                uint16_t cnt = camp_info[ci].count;
                uint8_t rel = save_data.last_room_rel;
                if (rel >= (uint8_t)cnt) rel = 0;
                TransitionToRoom((uint16_t)(camp_info[ci].start_room + rel));
                g_app_state = APP_PLAYING;
            } else if (cursor == 2) {
                M74_FadeOut();
                g_app_state = APP_SOUNDTEST;
            } else {
                M74_FadeOut();
                g_app_state = APP_ONLINE;
            }
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// Campaign Select Screen (4 Games, Alter Ego Shared EEPROM Progress!)
// ---------------------------------------------------------------------------
static uint8_t g_sel_campaign = 0;

static void __attribute__((noinline)) RunCampaignSelect(void) {
    Lolo_VramRestore();
    SetAllRowsUI();
    ClearScreenBlack();

    UiDrawScript(UI_SCR_CAMP);

    for (uint8_t i = 0; i < NUM_CAMPAIGNS; i++) {
        uint8_t y = (uint8_t)(5u + i * 3u);
        PrintNum(17, y, camp_info[i].count, 3);

        uint8_t unlocked = (uint8_t)(save_data.max_room[i] + 1u);
        if (unlocked > (uint8_t)camp_info[i].count) unlocked = (uint8_t)camp_info[i].count;
        PrintNum(14, (uint8_t)(y + 1u), unlocked, 3);
        if (save_data.max_room[i] >= (uint8_t)camp_info[i].count) {
            SetBgTile(18, (uint8_t)(y + 1u), UI_ICON_STAR);
        }
    }

    if (g_active_bgm != SONG_MENU) {
        g_active_bgm = SONG_MENU;
        PlayMusicIdx(SONG_MENU);
    }

    M74_FadeIn();

    while (1) {
        for (uint8_t i = 0; i < NUM_CAMPAIGNS; i++) {
            SetBgTile(2, (uint8_t)(5u + i * 3u), (i == g_sel_campaign) ? UI_ICON_HEART : UI_BLACK);
        }
        Lolo_WaitVsyncUI();
        ReadInput();

        if (MenuStepCursor(&g_sel_campaign, NUM_CAMPAIGNS)) {
            continue;
        } else if (MenuNewPad() & BTN_B) {
            TriggerFx(SFX_MENU_MOVE, 200, true);
            M74_FadeOut();
            g_app_state = APP_TITLE;
            return;
        } else if (MenuNewPad() & (BTN_START | BTN_A)) {
            TriggerFx(SFX_MENU_OK, 240, true);
            M74_FadeOut();
            g_app_state = APP_LEVELSEL;
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// Live Room Preview & Level Select Screen (Alter Ego Progress Model)
// Play any level up to highest reached per game; SELECT toggles All-Rooms preview!
// ---------------------------------------------------------------------------
static uint8_t LevelSelLimit(uint8_t ci) {
    uint8_t cnt = (uint8_t)camp_info[ci].count;
    if (g_unlock_all) return (uint8_t)(cnt - 1u);
    uint8_t lim = save_data.max_room[ci];
    if (lim >= cnt) lim = (uint8_t)(cnt - 1u);
    return lim;
}

static void __attribute__((noinline)) RunLevelSelect(void) {
    Lolo_VramRestore();

    uint16_t base = camp_info[g_sel_campaign].start_room;
    uint8_t  lim  = LevelSelLimit(g_sel_campaign);
    uint8_t  rel  = lim;

    bool dirty = true;
    bool faded_in = false;

    while (1) {
        if (dirty) {
            lim = LevelSelLimit(g_sel_campaign);
            if (rel > lim) rel = lim;
            Lolo_VramRestore();
            LoadRoom((uint16_t)(base + rel));
            // Switch bottom row (row 25) to DESC_UI for crisp control hint bar
            g_tdesc[25] = DESC_UI;
            for (uint8_t x = 0; x < M74_VRAM_W; x++) SetBgTile(x, 25, UI_BLACK);
            UiDrawScript(g_unlock_all ? UI_SCR_LV_ALL : UI_SCR_LV_NORM);
            dirty = false;
            if (!faded_in) {
                M74_FadeInRoom();
                faded_in = true;
            }
        }

        Lolo_BeginPlayFrame();
        AnimateWaterAndLava();
        RenderPlayfieldSprites();
        Lolo_WaitVsyncPlay();
        ReadInput();

        uint16_t np = MenuNewPad();
        if (np & BTN_SELECT) {
            g_unlock_all = (uint8_t)(g_unlock_all ^ 1u);
            TriggerFx(SFX_POWER, 220, true);
            dirty = true;
        } else if (np & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN | BTN_SL | BTN_SR)) {
            if (lim > 0u) {
                if (np & BTN_LEFT)             rel = (rel == 0u) ? lim : (uint8_t)(rel - 1u);
                else if (np & BTN_RIGHT)       rel = (rel >= lim) ? 0u : (uint8_t)(rel + 1u);
                else if (np & (BTN_UP|BTN_SR)) rel = ((uint16_t)rel + 10u <= lim) ? (uint8_t)(rel + 10u) : lim;
                else                           rel = (rel >= 10u) ? (uint8_t)(rel - 10u) : 0u;
                TriggerFx(SFX_MENU_MOVE, 180, true);
                dirty = true;
            } else if (np & (BTN_LEFT | BTN_RIGHT)) {
                TriggerFx(SFX_MENU_ERR, 180, true);
            }
        } else if (np & BTN_B) {
            TriggerFx(SFX_MENU_MOVE, 200, true);
            M74_FadeOut();
            g_app_state = APP_CAMPAIGN;
            return;
        } else if (np & (BTN_START | BTN_A)) {
            TriggerFx(SFX_MENU_OK, 255, true);
            Lolo_VramRestore();
            save_data.last_campaign = g_sel_campaign;
            save_data.last_room_rel = rel;
            g_app_state = APP_PLAYING;
            StartStageMusic();
            DrawFullRoom();
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// Online 2P Co-op Matchmaking Lobby (UzeNet v4 + Keyboard Chat + UzeMic Voice)
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) RunOnlineLobby(void) {
    Lolo_VramRestore();
    SetAllRowsUI();
    ClearScreenBlack();

    UiDrawScript(UI_SCR_ONLINE);

    if (g_active_bgm != SONG_MENU) {
        g_active_bgm = SONG_MENU;
        PlayMusicIdx(SONG_MENU);
    }

    M74_FadeIn();
    Net_Start();

    if (g_kbd_ok) UiDrawScript(UI_SCR_NET_KBD_OK);
    if (g_mic_port < 2u) {
        SetBgTile(16u, 12u, CharToUiTile('P'));
        SetBgTile(17u, 12u, (uint8_t)(UI_FONT + 1u + g_mic_port));
    }

    uint8_t last_ph = 0xFFu;
    while (1) {
        Net_Pump();
        if (g_net_phase != last_ph) {
            last_ph = g_net_phase;
            if (g_net_phase == NET_PH_START) {
                UiDrawScript(UI_SCR_NET_WAIT);
            } else if (g_net_phase == NET_PH_FAIL) {
                UiDrawScript(UI_SCR_NET_ERR);
                PrintNum(13, 10, g_net_err, 2u);
                TriggerFx(SFX_MENU_ERR, 220, true);
            } else if (g_net_phase == NET_PH_ROOM) {
                UiDrawScript(UI_SCR_NET_MATCH);
                SetBgTile(17u, 10u, (uint8_t)(UI_FONT + 1u + g_net_seat));
                TriggerFx(SFX_MENU_OK, 240, true);
                Net_OpenVoice();
                UiDrawScript(g_voice_on ? UI_SCR_NET_VOX_ON : UI_SCR_NET_VOX_OFF);
                WaitFramesUI(18u);
                g_pad[0] = g_pad[1] = 0u;
                g_net_active = 1u;
                TransitionToRoom(camp_info[4].start_room);
                g_app_state = APP_PLAYING;
                return;
            }
        }
        Lolo_WaitVsyncUI();
        ReadInput();
        if (MenuNewPad() & BTN_B) {
            TriggerFx(SFX_MENU_MOVE, 200, true);
            Net_Close();
            M74_FadeOut();
            g_app_state = APP_TITLE;
            return;
        }
    }
}

// ---------------------------------------------------------------------------
// Unified In-Game Pause Menu (Local 1P/2P AND Synchronized Online 2P Co-op!)
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) RunPauseMenu(void) {
    bool net = (g_net_active != 0u);
    Lolo_VramRestore();
    SetRowsRange(4u, 20u, DESC_UI);
    for (uint8_t y = 4u; y <= 20u; y++) {
        SetBgTile(0, y, UI_BLACK); SetBgTile(1, y, UI_BLACK);
        SetBgTile(22, y, UI_BLACK); SetBgTile(23, y, UI_BLACK);
    }

    UiDrawScript(net ? UI_SCR_PAUSE_NET : UI_SCR_PAUSE_LOC);
    LoloPrintRam(10, 8, room.label);

    uint8_t n_items = net ? 5u : 7u;
    if (net) {
        SetBgTile(16u, 6u, (uint8_t)(UI_FONT + 1u + g_net_pause_owner));
        UiDrawScript(g_voice_on ? UI_SCR_PAUSE_VOX_ON : UI_SCR_PAUSE_VOX_OFF);
    }

    uint8_t cursor = 0;
    bool prefs_dirty = false;
    bool lbl_dirty = true;
    uint8_t exit_act = 0; /* 1=resume, 2=reload_room, 3=levelsel, 4=title, 5=net_disconnect */
    uint16_t target_room = g_current_room;

    while (exit_act == 0u) {
        if (!net) {
            if (lbl_dirty) {
                UiDrawScript(g_audio_coproc_mode ? UI_SCR_PAUSE_BRR4 : UI_SCR_PAUSE_2A03);
                UiDrawScript((uint8_t)(UI_SCR_BGM0 + save_data.bgm_mode));
                lbl_dirty = false;
            }
        } else {
            Chat_TickRow25();
            Net_UpdateHudVoice();
        }
        for (uint8_t i = 0; i < n_items; i++) {
            SetBgTile(4, (uint8_t)(11u + i), (i == cursor) ? UI_ICON_HEART : UI_BLACK);
        }
        if (net) Net_SubmitExchange();
        Lolo_WaitVsyncUI();

        uint16_t np;
        if (net) {
            if (!Net_ExchangeFrame() ||
                (g_pad[0] & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START) ||
                (g_pad[1] & (BTN_SELECT | BTN_START)) == (BTN_SELECT | BTN_START)) {
                exit_act = 5u;
                break;
            }
            np = g_new_pad[g_net_pause_owner];
        } else {
            ReadInput();
            np = MenuNewPad();
        }
        if (MenuStepCursorPad(&cursor, n_items, np)) continue;

        if (!net && cursor == 2 && (np & (BTN_LEFT | BTN_RIGHT | BTN_A | BTN_START))) {
            if (np & BTN_LEFT) {
                save_data.bgm_mode = (save_data.bgm_mode == 0) ? 6u : (uint8_t)(save_data.bgm_mode - 1u);
            } else {
                save_data.bgm_mode = (save_data.bgm_mode >= 6) ? 0u : (uint8_t)(save_data.bgm_mode + 1u);
            }
            if (np & (BTN_A | BTN_START)) TriggerFx(SFX_MENU_OK, 220, true);
            StartStageMusic();
            prefs_dirty = true;
            lbl_dirty = true;
        } else if (!net && cursor == 3 && g_coproc_ok && (np & (BTN_LEFT | BTN_RIGHT | BTN_A | BTN_START))) {
            save_data.prefer_2a03 = (uint8_t)(save_data.prefer_2a03 ^ 1u);
            Coproc_SetActive(save_data.prefer_2a03 == 0u);
            TriggerFx(SFX_MENU_OK, 220, true);
            prefs_dirty = true;
            lbl_dirty = true;
        } else if (np & BTN_B) {
            TriggerFx(SFX_MENU_MOVE, 180, true);
            exit_act = 1u;
        } else if (np & (BTN_START | BTN_A)) {
            TriggerFx(SFX_MENU_OK, 220, true);
            if (cursor == 0u) {
                exit_act = 1u;
            } else if (cursor == 1u) {
                exit_act = 2u;
            } else if (net) {
                uint16_t base = camp_info[4].start_room;
                uint8_t cnt = (uint8_t)camp_info[4].count;
                uint8_t rel = (uint8_t)(g_current_room - base);
                if (cursor == 2u) {
                    rel = (uint8_t)((rel + 1u >= cnt) ? 0u : (rel + 1u));
                    target_room = (uint16_t)(base + rel);
                    exit_act = 2u;
                } else if (cursor == 3u) {
                    rel = (rel == 0u) ? (uint8_t)(cnt - 1u) : (uint8_t)(rel - 1u);
                    target_room = (uint16_t)(base + rel);
                    exit_act = 2u;
                } else {
                    exit_act = 5u;
                }
            } else if (cursor == 4u) {
                uint8_t ci = room.campaign;
                uint16_t base = camp_info[ci].start_room;
                uint8_t lim = LevelSelLimit(ci);
                uint8_t rel = (uint8_t)(g_current_room - base);
                if (lim > 0u) {
                    rel = (rel >= lim) ? 0u : (uint8_t)(rel + 1u);
                    target_room = (uint16_t)(base + rel);
                    exit_act = 2u;
                } else {
                    TriggerFx(SFX_MENU_ERR, 200, true);
                }
            } else if (cursor == 5u) {
                g_sel_campaign = room.campaign;
                exit_act = 3u;
            } else if (cursor == 6u) {
                prefs_dirty = true;
                exit_act = 4u;
            }
        }
    }

    if (prefs_dirty) { Audio_PrefillForTransition(); Save_Store(); }
    if (exit_act == 1u) {
        Audio_PrefillForTransition();
        DrawFullRoom();
        if (net && (g_chat_state & CHAT_ST_COMP)) g_chat_state |= CHAT_ST_DIRTY;
        g_app_state = APP_PLAYING;
    } else if (exit_act == 2u) {
        TransitionToRoom(target_room);
        g_app_state = APP_PLAYING;
    } else {
        if (exit_act == 5u) Net_Close();
        M74_FadeOut();
        g_app_state = (exit_act == 3u) ? APP_LEVELSEL : APP_TITLE;
    }
}

// ---------------------------------------------------------------------------
// Sound Test Screen (All 8 Authentic NES 2A03 Streams + All 18 SFX + BRR4/2A03)
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) PrintSfxPackItem(uint8_t y, uint8_t sel, uint16_t base_off, uint8_t len) {
    char nb[14];
    SD_ReadSfxPackBytes((uint16_t)(base_off + (uint16_t)sel * len), len, (uint8_t *)nb);
    nb[len] = 0;
    PrintNum(9, y, (uint16_t)(sel + 1u), 2);
    LoloPrintRam(5, (uint8_t)(y + 1u), nb);
}

static void __attribute__((noinline)) RunSoundTest(void) {
    Lolo_VramRestore();
    SetAllRowsUI();
    ClearScreenBlack();

    UiDrawScript(UI_SCR_SOUNDTEST);

    uint8_t cursor = 0;
    uint8_t bgm_sel = 0, last_bgm = 0xFFu;
    uint8_t sfx_sel = 0, last_sfx = 0xFFu;
    bool pref_dirty = false;
    bool mode_dirty = true;

    M74_FadeIn();

    while (1) {
        static const uint8_t row_y[4] PROGMEM = { 8u, 12u, 16u, 19u };
        for (uint8_t i = 0; i < 4; i++) {
            SetBgTile(2, pgm_read_byte(&row_y[i]), (i == cursor) ? UI_ICON_HEART : UI_BLACK);
        }
        if (bgm_sel != last_bgm) {
            last_bgm = bgm_sel;
            PrintSfxPackItem(8u, bgm_sel, LOLO_SONG_NAMES_OFF, 13u);
        }
        if (sfx_sel != last_sfx) {
            last_sfx = sfx_sel;
            PrintSfxPackItem(12u, sfx_sel, LOLO_SFX_NAMES_OFF, 12u);
        }
        if (mode_dirty) {
            UiDrawScript((g_coproc_ok && g_audio_coproc_mode) ? UI_SCR_ST_BRR4 : UI_SCR_ST_2A03);
            mode_dirty = false;
        }

        Lolo_WaitVsyncUI();
        ReadInput();

        uint16_t np = MenuNewPad();
        if (MenuStepCursor(&cursor, 4u)) {
            continue;
        } else if (np & (BTN_LEFT | BTN_RIGHT)) {
            bool left = (np & BTN_LEFT) != 0;
            if (cursor == 0) bgm_sel = left ? (bgm_sel ? (uint8_t)(bgm_sel - 1u) : (uint8_t)(NUM_SONGS - 1u))
                                            : (uint8_t)((bgm_sel + 1u) % NUM_SONGS);
            else if (cursor == 1) sfx_sel = left ? (sfx_sel ? (uint8_t)(sfx_sel - 1u) : (uint8_t)(NUM_SFX - 1u))
                                                 : (uint8_t)((sfx_sel + 1u) % NUM_SFX);
            else if (cursor == 2 && g_coproc_ok) {
                save_data.prefer_2a03 = (uint8_t)(save_data.prefer_2a03 ^ 1u);
                Coproc_SetActive(save_data.prefer_2a03 == 0u);
                pref_dirty = true;
                mode_dirty = true;
            }
        } else if (np & BTN_B) {
            StopSong();
            g_active_bgm = 0xFF;
            if (cursor == 3) {
                if (pref_dirty) Save_Store();
                M74_FadeOut();
                g_app_state = APP_TITLE;
                return;
            }
        } else if (np & (BTN_A | BTN_START)) {
            if (cursor == 0) {
                g_active_bgm = bgm_sel;
                PlayMusicIdx(bgm_sel);
            } else if (cursor == 1) {
                TriggerFx((uint8_t)(SFX_HEART + sfx_sel), 255, true);
            } else if (cursor == 2 && g_coproc_ok) {
                save_data.prefer_2a03 = (uint8_t)(save_data.prefer_2a03 ^ 1u);
                Coproc_SetActive(save_data.prefer_2a03 == 0u);
                pref_dirty = true;
                mode_dirty = true;
            } else if (cursor == 3) {
                StopSong();
                g_active_bgm = 0xFF;
                if (pref_dirty) Save_Store();
                M74_FadeOut();
                g_app_state = APP_TITLE;
                return;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Ending / Campaign Victory Screen
// ---------------------------------------------------------------------------
static void __attribute__((noinline)) RunEndingScreen(void) {
    Lolo_VramRestore();
    Audio_PrefillForTransition();
    SD_LoadBannerTiles(g_ending_sector);

    SetAllRowsUI();
    ClearScreenBlack();
    UiDrawScript(UI_SCR_ENDING);
    DrawBannerCentered(4);
    UiDrawScript((uint8_t)(UI_SCR_END_CAMP0 + room.campaign));

    Draw2x2Seq(5,  14, BG_HEART);
    Draw2x2Seq(11, 14, BG_CHEST_OPEN);
    Draw2x2Seq(17, 14, BG_HEART);

    StopSong();
    g_active_bgm = SONG_VICTORY;
    PlayMusicIdx(SONG_VICTORY);
    M74_FadeIn();

    while (1) {
        uint8_t st = (g_frame & 16u) ? UI_ICON_STAR : UI_ICON_HEART;
        uint8_t st2 = (g_frame & 16u) ? UI_ICON_HEART : UI_ICON_STAR;
        SetBgTile(3,  4, st);
        SetBgTile(20, 4, st);
        SetBgTile(3,  6, st2);
        SetBgTile(20, 6, st2);

        Lolo_WaitVsyncUI();
        ReadInput();
        if (MenuNewPad() & (BTN_START | BTN_A | BTN_B)) {
            TriggerFx(SFX_MENU_OK, 240, true);
            M74_FadeOut();
            Lolo_ResReset();
            g_app_state = APP_CAMPAIGN;
            return;
        }
    }
}

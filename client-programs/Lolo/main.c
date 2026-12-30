#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>

#include "src/lolo_assets.h"
extern const uint8_t M74BgTiles[] PROGMEM;
extern const uint8_t LoloSprites[] PROGMEM;
extern const uint8_t M74Palette[16] PROGMEM;
#include "data/generated/lolo_sprites.inc"
#include "data/generated/lolo_sfx.inc"
#include "src/lolo_types.h"

// Global state definitions
RoomState     room;
Player        players[2];
Enemy         enemies[MAX_ENEMIES];
Projectile    projs[MAX_PROJ];
BurnBridge    burns[MAX_BURNS];
PushedBlock   pblocks[2];
SaveData      save_data;
CampaignInfo  camp_info[NUM_CAMPAIGNS];
uint16_t      g_total_rooms   = TOTAL_ROOMS;
uint16_t      g_title_sector  = 0;
uint16_t      g_ending_sector = 0;
uint16_t      g_brr_sector    = 0;
uint16_t      g_brr_bytes     = 0;
uint32_t      g_sfx_base_addr = 0;
uint16_t      g_dat_sectors   = 0;
uint8_t       g_num_songs     = 0;
uint16_t      g_current_room  = 0;
uint8_t       g_app_state     = APP_TITLE;
uint8_t       g_frame         = 0;
uint8_t       g_coproc_ok     = 0;
uint8_t       g_unlock_all    = 0;
uint16_t      g_pad[2]        = { 0, 0 };
uint16_t      g_old_pad[2]    = { 0, 0 };
uint16_t      g_new_pad[2]    = { 0, 0 };
uint8_t       g_active_bgm    = 0xFF;
uint8_t       g_anim_player   = 0;
uint8_t       g_net_active    = 0;
uint8_t       g_net_seat      = 0;

#include "src/lolo_sd.h"
#include "src/lolo_coproc.h"
#include "src/lolo_audio.h"
#include "src/lolo_render.h"
#include "src/lolo_net.h"
#include "src/lolo_logic.h"
#include "src/lolo_ui.h"

static void __attribute__((noinline)) RunGameplayFrame(void) {
    /* In Online Co-op, exchange synchronized inputs BEFORE Lolo_VramRestore() so sprites stay
     * rock-solid on screen if waiting for peer, and complete within the same VBlank at 60 FPS! */
    if (g_net_active) {
        if (!Net_ExchangeFrame()) {
            Net_Close();
            M74_FadeOut();
            g_app_state = APP_TITLE;
            return;
        }
    }

    /* Refill BGM/SFX BEFORE wiping sprites from VRAM (0 chance of blank-sprite SD stalls!). */
    Lolo_BeginPlayFrame();
    if (!g_net_active) {
        ReadInput();
    }

    if (!AnyPlayerDead()) {
        uint16_t any_new = g_new_pad[0] | (IsCoopRoom() ? g_new_pad[1] : 0u);
        if (any_new & BTN_START) {
            g_net_pause_owner = (g_new_pad[0] & BTN_START) ? 0u : 1u;
            TriggerFx(SFX_MENU_OK, 200, true);
            g_app_state = APP_PAUSE;
            return;
        }
        if (any_new & BTN_SELECT) {
            uint8_t gp = (IsCoopRoom() && (g_new_pad[1] & BTN_SELECT) && IsPlayerActive(1)) ? 1u
                       : (IsPlayerActive(0) ? 0u : 1u);
            RunLoloGiveUp(gp);
            return;
        }
    }

    UpdatePlayer(0u);
    if (IsCoopRoom()) UpdatePlayer(1u);
    UpdatePushedBlocks();
    UpdateBurnBridges();
    UpdateProjectiles();
    UpdateEnemies();
    UpdatePlatesAndGates(true);

    AnimateWaterAndLava();
    DrawPowerPanel();
    if (room.warp_flash_timer > 0u) room.warp_flash_timer--;

    /* dead == 3 means Medusa/Don Medusa gaze laser is still flying in while victim is charred
     * (and in 2P Co-op, BOTH players are frozen until the laser hits and the room restarts!). */
    if (players[0].dead == 1u || players[0].dead == 2u ||
        players[1].dead == 1u || players[1].dead == 2u) {
        RunLoloDeathSequence();
        return;
    }

    if (room.room_cleared) {
        Player *ep = &players[g_anim_player];
        if (room.room_cleared == 2u) {
            StopSong();
            g_active_bgm = 0xFF;
            PlayMusicIdx(SONG_FLOOR_CLEAR);
            RunPlayAnimFrames(184u, true, false);
        } else {
            ep->dir = DIR_UP;
            ep->step_rem = 1u;
            for (uint8_t f = 1u; f <= 23u; f++) {
                if (f <= 11u) {
                    g_door_walk_dy = (int8_t)(-(int8_t)f);
                    ep->anim++;
                } else {
                    ep->step_rem = 0u;
                }
                RunPlayAnimFrames(1u, true, false);
            }
            g_door_walk_dy = 0;
        }

        // Save progression into Alter Ego's shared EEPROM block (0x45, data[16..23])
        uint8_t ci = room.campaign;
        uint16_t base = camp_info[ci].start_room;
        uint8_t  cnt  = (uint8_t)camp_info[ci].count;
        uint8_t  rel  = (uint8_t)(g_current_room - base);
        if ((uint8_t)(rel + 1u) > save_data.max_room[ci]) {
            save_data.max_room[ci] = (uint8_t)(rel + 1u);
        }
        save_data.last_campaign = ci;

        M74_FadeOut();
        Lolo_VramRestore();
        Audio_PrefillForTransition();
        if ((uint8_t)(rel + 1u) >= cnt) {
            save_data.last_room_rel = (uint8_t)(cnt - 1u);
            Save_Store();
            if (g_net_active) Net_Close();
            g_app_state = APP_ENDING;
            return;
        }
        g_current_room++;
        save_data.last_room_rel = (uint8_t)(rel + 1u);
        Save_Store();
        LoadRoom(g_current_room);
        StartStageMusic();
        M74_FadeInRoom();
        return;
    }

    if (g_net_active) {
        Chat_TickRow25();
        Net_UpdateHudVoice();
    }
    RenderPlayfieldSprites();
    Audio_RefillSfx();
    if (g_net_active) {
        Net_SubmitExchange();
    }
    Lolo_WaitVsyncPlay();
}

int main(void) {
    /* Kernel Initialize() leaves DDRD.1=1, PORTD.1=0 (TXD0 LOW) before UART0 is enabled;
     * raise PD1 idle-HIGH immediately (<0.1 ms << 1.5 ms) so ESP8266 never sees UART BREAK! */
    PORTD |= (uint8_t)(1u << PD1);
    Audio_Init();
    M74_InitVideo();

    uint8_t boot_err = SD_InitPack();
    if (boot_err != 0) {
        RunBootErrorScreen(boot_err);
    }

    Save_Load();
    g_sel_campaign = save_data.last_campaign;

    // Auto-detect UzeNet ESP Coprocessor firmware at boot; if compatible, enable 31.468 kHz BRR4
    // (Status is displayed directly on the Title Screen without a separate splash delay!)
    Coproc_AutoEnable();

    g_app_state = APP_TITLE;

    while (1) {
        switch (g_app_state) {
            case APP_TITLE:     RunTitleScreen();     break;
            case APP_CAMPAIGN:  RunCampaignSelect();  break;
            case APP_LEVELSEL:  RunLevelSelect();     break;
            case APP_SOUNDTEST: RunSoundTest();       break;
            case APP_PLAYING:   RunGameplayFrame();   break;
            case APP_PAUSE:     RunPauseMenu();       break;
            case APP_ENDING:    RunEndingScreen();    break;
            case APP_ONLINE:    RunOnlineLobby();     break;
            default:            g_app_state = APP_TITLE; break;
        }
    }
    return 0;
}

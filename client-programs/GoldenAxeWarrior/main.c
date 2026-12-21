#include <uzebox.h>
#include "game/core.h"
#include "game/render.h"
#include "game/save.h"
#include "network/network.h"
#include "audio/game_audio.h"
#include "storage/music.h"
#include "storage/assets.h"
static Game game;
static uint8_t previous_tick;
extern volatile uint8_t sms_audio_ticks;
/* SD transfers stay in the foreground; keep the 32-byte UART receiver
 * drained while a room's sectors or CRC are being processed. */
void bundle_service(void){
    network_poll(&game);
    /* SD reads/CRCs finish between SPI transactions. Advance music once per
     * elapsed field here, and consume those fields so simulation does not
     * catch up through an invisible battle after a room load. */
    while(previous_tick!=sms_audio_ticks){
        ++previous_tick;
        game_audio_update(0,game.paused||game.map_open||game.dialog);
    }
}
static volatile uint8_t attack_presses,pause_presses,map_presses,item_presses;
static uint8_t load_game(uint8_t retain) {
    uint8_t data[GAME_SAVE_BYTES];
    return game_save_read(data)&&game_save_restore(&game,data,retain);
}
static void save_game(void) {
    uint8_t data[GAME_SAVE_BYTES];game_save_pack(&game,data);
    uint8_t success=game_save_write(data);
    if(success)game.checkpoint=game.room==GAME_NORTH_HOUSE?2:1;
    game.save_requested=0;game.dialog=success?TALK_SAVED:TALK_SAVE_FAILED;
}
static uint16_t frozen_state(void) {
    return game.paused|(game.map_open<<1)|(!game.health<<2)|(game.dialog<<3)|((uint16_t)(game.dialog||game.title?game.menu:0)<<8)|((uint16_t)game.title<<10)|((uint16_t)game.title_mode<<12)|((uint16_t)(game.death_timer!=0)<<14);
}
static void capture_buttons(void) {
    static uint16_t previous;
    uint16_t pad=ReadJoypad(0),pressed=pad&~previous;
    if(pressed&BTN_A)++attack_presses;
    if(pressed&BTN_START)++pause_presses;
    if(pressed&BTN_SELECT)++map_presses;
    if(pressed&BTN_B)++item_presses;
    previous=pad;
}
int main(void) {
    uint8_t last_attack=0,last_pause=0,last_map=0,last_items=0,start_lock=0,native_title=0;
    SetUserPostVsyncCallback(capture_buttons);
    WaitVsync(1);
    game_reset(&game);
    {uint8_t saved=load_game(0);game_title(&game,saved);}
    /* BL5 borrows RAM tiles as its sector buffer before the first render. */
    {uint8_t dac=DDRC;DDRC=0;
     music_load();
     if(music_status==MUSIC_READY){
         uint8_t action=bundle_take_request();
         native_title=action==16; /* Private regression fixture keeps the native menus. */
         if(!action){bundle_request(0);bundle_chainload(0);}
         if((action&3)==START_NEW||(action&3)==START_CONTINUE){
             game_reset(&game);if(action&START_CONTINUE)load_game(0);
             if(action&START_NETWORK)network_toggle(&game);start_lock=1;
         }
     }
     game_video_init();game_audio_init();game_audio_scene(game.title,game.room,0);
     previous_tick=sms_audio_ticks;game_render(&game);DDRC=dac;}
    previous_tick=sms_audio_ticks;
    for(;;) {
        uint16_t pad,frozen=frozen_state();uint8_t input=0,elapsed,now,edge;
        /* Service UART in otherwise idle foreground time; never wait for a
         * network response to advance local input or the video clock. */
        while(previous_tick==sms_audio_ticks)network_poll(&game);
        ClearVsyncFlag();pad=ReadJoypad(0);
        now=sms_audio_ticks;elapsed=now-previous_tick;previous_tick=now;
        if(pad&BTN_UP)input|=UP;
        if(pad&BTN_DOWN)input|=DOWN;
        if(pad&BTN_LEFT)input|=LEFT;
        if(pad&BTN_RIGHT)input|=RIGHT;
        if(pad&BTN_A)input|=ATTACK;
        /* Monotonic byte counters preserve a one-field button edge across
         * a longer render, without masking video interrupts to clear flags. */
        edge=attack_presses;
        if(edge!=last_attack) {input|=ATTACK;last_attack=edge;game.previous&=~ATTACK;}
        edge=pause_presses;
        if(edge!=last_pause) {input|=PAUSE;last_pause=edge;game.previous&=~PAUSE;}
        edge=map_presses;
        if(edge!=last_map) {input|=MAP;last_map=edge;game.previous&=~MAP;}
        edge=item_presses;
        if(edge!=last_items) {input|=ITEMS;last_items=edge;game.previous&=~ITEMS;}
        if(start_lock){
            if(!(pad&(BTN_A|BTN_B|BTN_START|BTN_SELECT)))start_lock=0;
            input&=15;
        }
        if(!game.title&&asset_status){
            /* A failed transfer never exposes a partial room or advances an
             * invisible battle. Retry the same room after correcting media. */
            uint8_t pressed=input&~game.previous;game.previous=input;
            if(net_phase)network_toggle(&game);
            game_audio_update(0,1);
            if(pressed&ATTACK)game_render(&game);
            if(pressed&PAUSE){
                if(!native_title){bundle_request(8);bundle_chainload(0);}
                game_title(&game,load_game(0));game_render(&game);
            }
            previous_tick=sms_audio_ticks;continue;
        }
        /* Keep simulation/music at video cadence when a crowded scene takes
         * two fields to compose. Intermediate PSG writes coalesce naturally. */
        while(elapsed--) {
            uint8_t was_dead=!game.health,was_net=game.net_mode;
            game_update(&game,input);
            if(game.start_requested){
                uint8_t action=game.start_requested;
                if(net_phase)network_toggle(&game);
                if(action==START_TITLE&&!native_title&&music_status==MUSIC_READY){
                    game_audio_update(0,1);bundle_request(8);bundle_chainload(0);bundle_take_request();
                }
                game_reset(&game);
                if(action==START_TITLE){uint8_t saved=load_game(0);game_title(&game,saved);}
                else {
                    if(action&START_CONTINUE)load_game(0);
                    if(action&START_NETWORK)network_toggle(&game);
                    game.previous=input;
                }
                start_lock=1;input&=15;
            }
            if(was_dead&&game.health) {load_game(was_net);game.previous=input;}
            if(game.save_requested)save_game();
            game_audio_scene(game.title,game.room,!game.health&&!game.death_timer);
            game_audio_update(game.sounds|network_sounds(),game.paused||game.map_open||game.dialog);
        }
        network_poll(&game);
        if(game.net_mode||game.death_timer||!frozen||frozen!=frozen_state())game_render(&game);
    }
}


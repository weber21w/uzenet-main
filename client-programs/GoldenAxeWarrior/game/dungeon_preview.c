/* Isolated native dungeon combat workbench. SELECT/B inspect rooms.
 * Unsupported original monster kinds are omitted, never mapped to fake AI. */
#include <uzebox.h>
#include <string.h>
#include "core.h"
#include "render.h"
#include "storage/music.h"
#include "storage/assets.h"
#include "audio/game_audio.h"
static Game game;
volatile uint8_t dungeon_preview_ready;
static uint8_t audio_tick;
static volatile uint8_t attacks,pauses,next_rooms,previous_rooms;
extern volatile uint8_t sms_audio_ticks;
static void capture_buttons(void){
    static uint16_t previous;uint16_t buttons=ReadJoypad(0),pressed=buttons&~previous;previous=buttons;
    if(pressed&BTN_A)++attacks;
    if(pressed&BTN_START)++pauses;
    if(pressed&BTN_SELECT)++next_rooms;
    if(pressed&BTN_B)++previous_rooms;
}
uint8_t game_net_event(Game *g,uint8_t type,uint8_t slot,uint8_t direction){(void)g;(void)type;(void)slot;(void)direction;return 0;}
void bundle_service(void){while(audio_tick!=sms_audio_ticks){++audio_tick;game_audio_update(0,game.paused);}}
static void enter(uint8_t room){
    game.room=room;game.x=136;game.y=144;game.steps=game.attack=game.attack_queued=0;game.direction=0;game.room_changed=1;
    memset(game.enemies,0,sizeof game.enemies);memset(game.enemy_state,0,sizeof game.enemy_state);memset(game.projectiles,0,sizeof game.projectiles);
    memset(game.generation,1,sizeof game.generation);memset(game.shot_generation,0,sizeof game.shot_generation);
    game_visit(&game,room);game_render(&game);
    for(uint8_t i=0;i<GAME_ENEMIES;i++)if(!(game_defeated(&game,room)&(1<<i))){game_spawn(room,i,game.enemies+i);game_enemy_start(&game,i);}
    game_audio_select(room?0x83:0x86);
}
int main(void){
    uint8_t last_attack=0,last_pause=0,last_next=0,last_previous=0;
    SetUserPostVsyncCallback(capture_buttons);WaitVsync(1);uint8_t dac=DDRC;DDRC=0;music_load();game_video_init();game_audio_init();
    game.health=game.mana=24;game.peer_room=255;game.random=93;enter(14);audio_tick=sms_audio_ticks;game_render(&game);DDRC=dac;dungeon_preview_ready=1;
    for(;;){
        while(audio_tick==sms_audio_ticks)WaitVsync(1);
        uint16_t buttons=ReadJoypad(0);
        if(last_next!=next_rooms){last_next=next_rooms;enter((game.room+1)%16);}
        if(last_previous!=previous_rooms){last_previous=previous_rooms;enter((game.room+15)%16);}
        uint8_t input=0,old_room=game.room;
        if(buttons&BTN_UP)input|=UP;
        if(buttons&BTN_DOWN)input|=DOWN;
        if(buttons&BTN_LEFT)input|=LEFT;
        if(buttons&BTN_RIGHT)input|=RIGHT;
        if(buttons&BTN_A)input|=ATTACK;
        uint8_t elapsed=sms_audio_ticks-audio_tick;
        while(elapsed--){
            ++audio_tick;
            if(last_attack!=attacks){last_attack=attacks;input|=ATTACK;game.previous&=~ATTACK;}
            if(last_pause!=pauses){last_pause=pauses;input|=PAUSE;game.previous&=~PAUSE;}
            if(!asset_status)game_update(&game,input);
            if(old_room!=game.room){old_room=game.room;game_audio_select(game.room?0x83:0x86);}
            game_audio_update(game.sounds,game.paused);game.sounds=0;
        }
        game_render(&game);
    }
}

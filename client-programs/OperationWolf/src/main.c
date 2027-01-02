/* Native SMS campaign; source ticks remain independent of presentation. */
#include <uzebox.h>
#include <spiram.h>
#include "../vendor/petitfatfs/pff.h"
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <string.h>
#include "assets.h"
#include "input.h"
#include "game.h"
#include "net/network.h"
#include "audio_assets.h"
extern void WolfAudioTick(void),WolfAudioPump(void),WolfAudioPrime(void),WolfAudioMusic(uint8_t cue);
extern uint8_t wolf_audio_loaded,wolf_audio_ready;
#ifndef WOLF_ASM
#include "game_sprites.h"
#endif
#ifdef WOLF_ASM
#define DRAW_STATE __attribute__((used,externally_visible))
#else
#define DRAW_STATE static
#endif
extern volatile uint8_t sync_phase,sync_pulse;
extern uint8_t wolf_palette[256];
/* Palette-bank flags: P1 vertical/horizontal, P2 vertical/horizontal. */
uint8_t wolf_overlay[128],wolf_cursor_y[2];
volatile uint8_t video_ready,video_busy,video_misses;
volatile uint8_t video_bank,video_high,video_xbyte,video_row_base,video_row_limit;
volatile uint16_t wolf_fields,wolf_presented,wolf_ticks,wolf_late_draws;
volatile uint8_t wolf_error,wolf_scene,wolf_test_override,wolf_players,wolf_lost_inputs;
uint8_t wolf_net_port;
WolfInput wolf_test_inputs[2],wolf_inputs[2];
static volatile WolfInput samples[4][2];
static volatile uint8_t input_write;
static uint8_t input_read;
static FATFS filesystem;
DRAW_STATE uint8_t work[64];
DRAW_STATE uint8_t old_camera[2];
DRAW_STATE uint16_t old_dirty[2][72];
extern uint8_t wolf_hud0[85],wolf_hud1[85],wolf_hud_front;
/* The two extra, unscanned HUD bytes are renderer/menu state, not game RAM. */
extern uint8_t wolf_graphics_started;
extern volatile uint8_t wolf_menu_keys;
extern void WolfAtlasReset(void);
extern void WolfSceneryReset(void),WolfSceneryDraw(void);
static void hud(void);
static void hud_bcd(uint8_t *map,uint8_t at,uint8_t value);
static void options_hud(void);
DRAW_STATE uint8_t span_left,span_right;
DRAW_STATE struct {uint8_t x,y;uint16_t pattern;} sprites[64];
static uint8_t sprite_count;
DRAW_STATE uint8_t row_count,row_sprites[8];
DRAW_STATE uint8_t back_buffer=1;
static uint8_t old_buttons[2],network_started,schedule_reset;
#define death_screen (wolf_game.ram[0x40]==2)
/* Presentation reuses the dirty-span cache while battle composition is idle.
 * It never aliases source game RAM or adds to the SRAM/stack budget. */
typedef struct {uint8_t id,next;uint16_t duration,elapsed;uint8_t animated,cue;} Presentation;
#define presentation (*(Presentation*)old_dirty)
#define presentation_cursor old_dirty[0][4]
static uint8_t title_screen(void){
    return !wolf_scene&&!presentation.id;
}
static void show_card(uint8_t id);
static void presentation_step(uint8_t pressed);
static uint16_t last_grant;
static uint8_t net_buttons[2];
static uint8_t fx_x,fx_y,fx_radius;
static uint16_t fx_mask;
static const uint16_t prefix[17] PROGMEM={0,1,3,7,15,31,63,127,255,511,1023,2047,4095,8191,16383,32767,65535};
/* Same complete footprints as the old 128-entry table; the high bit
 * naturally clips the last group at the right screen edge. */
static const uint16_t sprite_bits[16] PROGMEM={1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768};
static uint16_t footprint(uint8_t first,uint8_t last){return pgm_read_word(prefix+last+1)^pgm_read_word(prefix+first);}
static void sample_step(void);
static uint8_t ram(uint16_t address);
static uint16_t clock_fields(void){
    volatile const uint8_t *bytes=(volatile const uint8_t*)&wolf_fields;
    uint8_t high,low;
    do{high=bytes[1];low=bytes[0];}while(high!=bytes[1]);
    return ((uint16_t)high<<8)|low;
}
static uint16_t now_ms(void){return clock_fields()*17u;}
static void field_tick(void){
    WolfAudioTick();
    WolfInput values[2];
    if(wolf_test_override){
        memcpy(values,wolf_test_inputs,sizeof values);
        memset(wolf_overlay,0,sizeof wolf_overlay);
    }else WolfInputPoll(values); /* Clears the overlay during latch settling. */
    memcpy((void*)samples[input_write&3],values,sizeof values);
    input_write++;wolf_fields++;
    for(uint8_t p=0;p<2;p++){
        wolf_cursor_y[p]=255;
        WolfInput cursor=values[p];
        if(!wolf_scene){
            if(presentation.id&&presentation.id!=36)continue;
            if(presentation.id==36&&!(wolf_players&_BV(p)))continue;
            if(!presentation.id&&!(wolf_mouse_ports&_BV(p))){
                if(p!=(wolf_players==2))continue;
                cursor.x=32;cursor.y=51+28*presentation.next;
            }
        }else if(!(wolf_players&_BV(p))||wolf_game.ram[0x40]==2||
                 (wolf_game.coop?wolf_game.damage[p]>=27:wolf_game.ram[0x105]>=27))continue;
        else if(wolf_net_state!=WNET_OFF){
            cursor=wolf_inputs[p];
            /* Local prediction is visual only; the world uses RUN grants. */
            if(p==wolf_net_local)cursor=values[wolf_net_port];
        }
        uint8_t x=(cursor.x+7)/2;wolf_cursor_y[p]=8+(cursor.y+7)/2;
        wolf_overlay[x]|=(uint8_t)(16u<<(p*2));
        for(uint8_t at=x-3;at<=x+3;at++)wolf_overlay[at]|=(uint8_t)(32u<<(p*2));
    }
}
static void overlay_palette(void){
    for(uint16_t i=16;i<256;i++)wolf_palette[i]=wolf_palette[i&0xc0?2:i&0x30?1:i&15];
}
static void net_poll(void){if(wolf_net_state!=WNET_OFF)WolfNetPoll(now_ms());}
void bus_wait(void){while(video_ready&&sync_phase&&sync_pulse>=37&&sync_pulse<=206){};}
static void read_spi(uint8_t bank,uint16_t address,uint16_t n){
    bus_wait();video_busy=1;SpiRamReadInto(bank,address,work,n);video_busy=0;
}
static void write_spi(uint8_t bank,uint16_t address,uint16_t n){
    bus_wait();video_busy=1;SpiRamWriteFrom(bank,address,work,n);video_busy=0;
}
#ifndef WOLF_ASM
static void WolfBackgroundReference(uint8_t y,uint8_t camera,uint8_t left,uint8_t n){
    /* Immutable world rows occupy the 192-byte holes after each framebuffer
     * row: bank zero holds columns 0..191, bank one holds 192..319. */
    uint16_t x=(uint16_t)camera+left,row=((uint16_t)y<<9)+320;
    if(x<192&&x+n>192){
        uint8_t first=192-x;read_spi(0,row+x,first);
        bus_wait();video_busy=1;SpiRamReadInto(1,row,work+first,n-first);video_busy=0;
    }else read_spi(x>=192,row+(x>=192?x-192:x),n);
}
#endif
#ifdef WOLF_ASM
extern void WolfBackground(uint8_t y,uint8_t camera,uint8_t left,uint8_t n);
#define background WolfBackground
#else
#define background WolfBackgroundReference
#endif
static uint8_t read_file(uint16_t n){uint16_t got;return pf_read(work,n,&got)!=FR_OK||got!=n;}
static uint8_t load_picture(uint32_t offset){
    if(pf_lseek(61952UL+offset)!=FR_OK)return 5;
    for(uint8_t y=0;y<112;y++){
        if(read_file(64))return 6;
        SpiRamWriteFrom(0,(uint16_t)y<<9,work,64);
        if(y>=8&&y<80)SpiRamWriteFrom(0,((uint16_t)y<<9)+64,work,64);
        net_poll();
    }
    if(read_file(16))return 6;memcpy(wolf_palette,work,16);overlay_palette();
    video_bank=video_high=video_row_base=video_xbyte=0;video_row_limit=168;
    return 0;
}
static uint8_t load_audio(void){
    wolf_audio_loaded=wolf_audio_ready=0;
    if(pf_lseek(61952UL+OW_AUDIO_OFFSET)!=FR_OK)return 5;
    for(uint16_t at=0;at<OW_AUDIO_BYTES;at+=64){
        if(read_file(64))return 6;
        SpiRamWriteFrom(1,0xa000+at,work,64);net_poll();
    }
    WolfAudioPrime();return 0;
}
static uint8_t load_assets(void){
    if(pf_mount(&filesystem)!=FR_OK)return 1;
    if(!SpiRamInit())return 2;
    strcpy_P((char*)work,PSTR("OPWOLF  UZE"));if(pf_open_root_sfn((char*)work)!=FR_OK)return 3;
    if(filesystem.fsize!=61952UL+OW_ASSET_BYTES)return 4;
    uint8_t picture=load_picture(0);if(picture)return picture;
    uint8_t err=load_audio();if(err)return err;
    WolfAudioMusic(33);
    video_bank=0;video_high=0;video_row_base=0;video_row_limit=168;video_xbyte=0;video_ready=1;
    return 0;
}
static void show_stage(uint8_t players){
    video_ready=0;
    /* SMS reloads normal CHR here even when C070/C1F9 retain old flags. */
    wolf_graphics_started=0;WolfSceneryReset();WolfAtlasReset();
    /* Requested balance option: each mission begins at full life. Keep
     * WolfGameContinue's original SMS recovery rules in the reference core. */
    wolf_game.ram[0x105]=wolf_game.ram[0x106]=wolf_game.damage[0]=wolf_game.damage[1]=0;
    wolf_audio_loaded=0;WolfAudioMusic(0);
    {
        uint8_t form=wolf_game.ram[0x5a]?6:wolf_game.ram[0x102];
        if(pf_lseek(61952UL+OW_STAGE_OFFSET+(uint32_t)form*OW_STAGE_STRIDE)!=FR_OK){wolf_error=5;return;}
        for(uint8_t y=0;y<112;y++){
            for(uint16_t x=0;x<320;x+=64){
                if(read_file(64)){wolf_error=6;return;}
                SpiRamWriteFrom(0,((uint16_t)y<<9)+x,work,64);
                SpiRamWriteFrom(1,((uint16_t)y<<9)+x,work,64);
                SpiRamWriteFrom(x>=192,((uint16_t)y<<9)+320+(x>=192?x-192:x),work,64);
                net_poll();
            }
        }
        if(read_file(16)){wolf_error=6;return;}memcpy(wolf_palette,work,16);overlay_palette();
        /* Three complete sprite forms use the otherwise unused immutable
         * background holes beside the HUD/border rows (80..111). */
        for(uint8_t row=80;row<112;row++)for(uint8_t chunk=0;chunk<3;chunk++){
            if(read_file(64)){wolf_error=6;return;}
            SpiRamWriteFrom(0,((uint16_t)row<<9)+320+chunk*64,work,64);
            net_poll();
        }

    }
    wolf_error=load_audio();if(wolf_error)return;
    memset(old_dirty,0,sizeof old_dirty);memset(old_camera,0,sizeof old_camera);
    WolfInputReset(players);wolf_ticks=wolf_game.ticks;wolf_players=players;wolf_scene=1;
    wolf_inputs[0]=(WolfInput){players==2?160:120,72,0,0};
    wolf_inputs[1]=(WolfInput){players==2?120:160,72,0,0};
    input_read=input_write;
    back_buffer=video_bank^1;schedule_reset=1;video_xbyte=0;
    video_high=video_row_base=16;video_row_limit=160;hud();video_ready=1;
}
static void start_stage(uint8_t players){
    if(!WolfGameContinue(&wolf_game)&&wolf_game.ram[0x40]){
        uint8_t stage=wolf_game.ram[0x102];
        if(wolf_game.ram[0x40]==1&&stage==5)stage=0;
        WolfGameInitStage(&wolf_game,stage);
    }
    show_stage(players);
}
/* Source score has six BCD digits plus an implicit trailing zero. */
static void score_bonus(uint8_t amount){
    uint8_t value=wolf_game.ram[0x191],lo=value&15;
    uint8_t high=(value>>4)+amount;
    uint8_t carry=0;while(high>=10){high-=10;carry++;}
    wolf_game.ram[0x191]=(high<<4)|lo;
    if(amount>1){
        value=wolf_game.ram[0x192];lo=(value&15)+carry;
        if(lo>=10){lo-=10;value+=16;if(value>=0xa0)value-=0xa0;}
        wolf_game.ram[0x192]=(value&240)|lo;
    }
}
static uint16_t counter_value(uint16_t address){
    uint16_t n=0;
    for(uint8_t i=0;i<2;i++){
        uint8_t b=ram(address++);n=(n*10+(b>>4))*10+(b&15);
    }
    return n;
}
static void show_card(uint8_t id){
    /* CANCEL pumps WaitVsync, whose flag is published by completed scanout.
     * Keep the previous picture running until the session is closed. */
    if(!id){
        if(wolf_net_state!=WNET_OFF)WolfNetStop();
        network_started=0;
    }
    video_ready=0;wolf_audio_loaded=0;wolf_scene=0;
    if(id>=8&&id<=13&&WolfGameAmbush(&wolf_game))id=35;
    WolfAudioMusic(0);
    wolf_error=load_picture(id?OW_PRESENT_OFFSET+(uint32_t)(id-1)*7680:0);
    if(!id){memset(&presentation,0,sizeof presentation);wolf_players=1;WolfAudioMusic(33);}
    else{
        uint16_t got;uint8_t next=wolf_hud_front^1,*map=next?wolf_hud1:wolf_hud0;
        if(pf_read(&presentation,8,&got)!=FR_OK||got!=8||
           pf_read(map,84,&got)!=FR_OK||got!=84)wolf_error=6;
        presentation.id=id;
        if(id==14)score_bonus(1);
        if(id==25)score_bonus(6+ram(0xc14e));
        if(id==14||id==25){
            uint8_t at=id==14?6:34;
            hud_bcd(map,at,ram(0xc192));hud_bcd(map,at+2,ram(0xc191));hud_bcd(map,at+4,ram(0xc190));
            if(id==25){uint8_t bonus=6+ram(0xc14e);map[8]=1+ram(0xc14e);map[16]=1+bonus/10;map[17]=1+bonus%10;}
        }
        if(id==20)map[/* FREEING n PRISONERS */ 49]=1+ram(0xc14e);
        if(id==31){
            for(uint8_t i=0;i<2;i++){
                uint16_t at=0xc181+i*6;uint8_t row=i*28;
                hud_bcd(map,row+4,ram(at));hud_bcd(map,row+6,ram(at+1));
                hud_bcd(map,row+13,ram(at+3));hud_bcd(map,row+15,ram(at+4));
                uint16_t shots=counter_value(at);
                uint8_t rate=shots?((uint32_t)counter_value(at+3)*100/shots)%100:0;
                hud_bcd(map,row+23,(rate/10)*16+rate%10);
            }
            hud_bcd(map,62,ram(0xc192));hud_bcd(map,64,ram(0xc191));hud_bcd(map,66,ram(0xc190));
        }
        if(id==29){
            map[3]=2+(wolf_players==2);
            map[37]=1+ram(0xc118);map[67]=1+ram(0xc119);
            if(wolf_players==3){map[49]=1+wolf_game.second_weapon[1];map[79]=1+wolf_game.second_weapon[2];}
            else for(uint8_t row=0;row<3;row++)memset(map+row*28+14,0,12);
        }
        wolf_hud_front=next;
        video_high=video_row_base=16;video_row_limit=160;
        if(presentation.animated){
            if(pf_lseek(61952UL+OW_PRESENT_OFFSET+OW_PRESENT_CARDS*7680UL)!=FR_OK)wolf_error=5;
            for(uint16_t at=0;at<OW_INTRO_BYTES;at+=64){
                if(read_file(64)){wolf_error=6;break;}
                SpiRamWriteFrom(1,at,work,64);net_poll();
            }
        }
        presentation_cursor=0;
        WolfAudioMusic(presentation.cue==255?0:presentation.cue);
    }
    back_buffer=1;input_read=input_write;schedule_reset=1;
    WolfAudioPrime();video_ready=!wolf_error;
    if(id==36)options_hud();
}
/* Delta frames target the adjacent 64-byte span last shown two pictures ago.
 * The complete stream is in SPI bank one below audio; no playback SD reads. */
static void card_read(uint8_t n){
    bus_wait();video_busy=1;SpiRamReadInto(1,presentation_cursor,work,n);
    presentation_cursor+=n;video_busy=0;
}
static void card_frame(void){
    for(;;){
        card_read(1);
        uint8_t row=work[0];if(row>=254){if(row==254)presentation.animated=0;break;}
        card_read(2);uint8_t left=work[0],n=work[1];card_read(n);
        write_spi(0,((uint16_t)row<<9)+(back_buffer?64:0)+left,n);
    }
    bus_wait();video_xbyte=back_buffer?64:0;back_buffer^=1;
}
static void presentation_step(uint8_t pressed){
    if(!presentation.id)return;
    if(presentation.id==36){
        options_hud();
        if(!(pressed&(OW_START|OW_FIRE)))return;
        if(presentation.next==33){WolfNetStart(now_ms());show_card(33);return;}
        show_card(1);return;
    }
    if(!(pressed&(OW_START|OW_FIRE|OW_GRENADE))&&
       (!presentation.duration||++presentation.elapsed<presentation.duration)){
        if(presentation.animated&&!(presentation.elapsed&1))card_frame();
        return;
    }
    uint8_t next=presentation.next;
    if(presentation.id==1)WolfGamePlan(&wolf_game,wolf_net_state==WNET_OFF?clock_fields():wolf_net_frame);
    if(next==255)show_stage(wolf_players);
    else if(next==254){
        if(!ram(0xc14e))show_card(28);
        else{
            uint8_t difficulty=(ram(0xc07b)+1)&3;
            uint8_t score0=ram(0xc190),score1=ram(0xc191),score2=ram(0xc192);
            WolfGameInit(&wolf_game);wolf_game.ram[0x7b]=difficulty;
            wolf_game.ram[0x190]=score0;wolf_game.ram[0x191]=score1;wolf_game.ram[0x192]=score2;
            show_card(1);
        }
    }else if(next==253){
        if(ram(0xc102)==5){uint8_t n=ram(0xc14e);show_card(21+(n>=4?3:n>=2?2:n));}
        else{WolfGameContinue(&wolf_game);show_card(2+ram(0xc102));}
    }else if(next==252)show_card(ram(0xc102)==4&&!ram(0xc14c)?28:15+ram(0xc102));
    else if(next==251)show_card(!ram(0xc108)&&(ram(0xc05a)||ram(0xc102)<4)?30:31);
    else if(next==250){
        if((pressed&(OW_START|OW_FIRE))&&!(pressed&OW_GRENADE)){
            WolfGameRetry(&wolf_game);show_card(2+ram(0xc102));
        }else show_card(31);
    }
    else show_card(next);
}
static void play_sample(const WolfInput *inputs,uint8_t players,uint8_t pressed){
    if(!wolf_scene){
        if(presentation.id)presentation_step(pressed);
        return;
    }
    if(wolf_scene&&ram(0xc040)&&ram(0xc040)<=2&&ram(0xc1f4)){
        if(ram(0xc040)==1&&ram(0xc05a)){
            WolfGameContinue(&wolf_game);show_card(8+ram(0xc102));return;
        }
        show_card(ram(0xc040)==1?14:(ram(0xc118)||ram(0xc119))?26:27);return;
    }
    if(wolf_scene&&!ram(0xc040)&&!ram(0xc1f1)){
        if(pressed&OW_START)wolf_game.ram[8]^=1;
        if(ram(0xc008))return;
    }
    WolfGameSample(&wolf_game,inputs,players);wolf_ticks=wolf_game.ticks;
}
/* Development controls are extensions, never original SMS rules. Online
 * commands reach this function only after both consoles accept the RUN grant. */
static uint8_t debug_action(uint8_t pressed){
    if(title_screen())return 0;
    if(pressed&OW_DEBUG_STAGE){
        WolfGameInitStage(&wolf_game,(wolf_game.ram[0x102]+1)%6);show_stage(wolf_players);return 1;
    }
    if(pressed&OW_DEBUG_LIFE){
        if(!wolf_scene){start_stage(wolf_players);return 1;}
        if(wolf_game.ram[0x40]==2){WolfGameInitStage(&wolf_game,wolf_game.ram[0x102]);show_stage(wolf_players);return 1;}
        wolf_game.ram[0x105]=wolf_game.ram[0x106]=wolf_game.damage[0]=wolf_game.damage[1]=0;
    }
    return 0;
}
static void pixel(uint8_t x,uint8_t color){
    if(x/2<span_left||x/2>span_right)return;
    uint8_t *p=work+x/2-span_left;
    if(x&1)*p=(*p&240)|color;else *p=(*p&15)|(color<<4);
}
static uint8_t ram(uint16_t address){return wolf_game.ram[address-0xc000];}
static int16_t sprite_y(uint8_t i){uint8_t y=ram(0xc200+i);return 8+((y>=240?(int16_t)y-255:(int16_t)y+1)/2);}
#ifdef WOLF_ASM
extern void WolfWorldWrite(uint8_t bank,uint8_t y,uint8_t camera,uint8_t left,uint8_t n);
#define world_write WolfWorldWrite
#else
static void world_write(uint8_t bank,uint8_t y,uint8_t camera,uint8_t left,uint8_t n){
    /* Sprites live only in the currently visible copy. Restoring that copy
     * before moving the viewport keeps both background seam copies clean. */
    write_spi(bank,((uint16_t)y<<9)+(uint16_t)camera+left,n);
}
#endif
static inline __attribute__((always_inline)) void blend(uint8_t at,uint8_t value){
    if(at<span_left||at>span_right||!value)return;
    uint8_t mask=(value&240?240:0)|(value&15?15:0);
    work[at-span_left]=(work[at-span_left]&~mask)|value;
}
#ifdef WOLF_ASM
extern void WolfDrawSprites(uint8_t row);
#define draw_sprites WolfDrawSprites
#else
static __attribute__((noinline,optimize("O2"))) void draw_sprites(uint8_t row){
    for(int8_t entry=row_count-1;entry>=0;entry--){
        uint8_t i=row_sprites[(uint8_t)entry],top=sprites[i].y;
        uint8_t x=sprites[i].x,at=x/2;
        if(at>span_right||at+2<span_left)continue;
        uint16_t code=sprites[i].pattern;
        uint16_t source=(code&127)*16+(code&128?2048:0)+(code&256?4096:0)+(row-top)*2;
        uint8_t v=pgm_read_byte(game_sprites+source),w=pgm_read_byte(game_sprites+source+1);
        if(x&1){blend(at,v>>4);blend(at+1,(v<<4)|(w>>4));if(at+2<64)blend(at+2,w<<4);}
        else{blend(at,v);if(at+1<64)blend(at+1,w);}
    }
}
#endif
/* One-byte HUD publication is atomic. The video ISR owns a complete frame;
 * the foreground builds only the opposite 28x3 map. Glyph pixels stay in ROM. */
static void hud_text(uint8_t *map,uint8_t at,const char *text){
    uint8_t c;
    while((c=pgm_read_byte(text++))&&at<84){
        map[at++]=c>='0'&&c<='9'?1+c-'0':c>='A'&&c<='Z'?11+c-'A':0;
    }
}
static void hud_bcd(uint8_t *map,uint8_t at,uint8_t value){map[at]=1+(value>>4);map[at+1]=1+(value&15);}
static void hud_bar(uint8_t *map,uint8_t at,uint8_t damage,uint8_t player){
    uint8_t hp=damage<27?27-damage:0;
    for(uint8_t i=0;i<9;i++){uint8_t n=hp>3?3:hp;hp-=n;map[at+i]=37+player*4+n;}
}
static void hud_weapons(uint8_t *map,uint8_t col,uint8_t ammo,uint8_t clips,uint8_t grenades){
    map[28+col]=45;map[56+col]=46;hud_bcd(map,57+col,ammo);
    map[32+col]=47;map[60+col]=48;map[61+col]=1+clips;
    map[35+col]=49;map[63+col]=50;map[64+col]=1+grenades;
}
static void hud_aim(uint8_t *map,uint8_t at,uint8_t player){
    map[at]=29;map[at+1]=1+(wolf_inputs[player].reserved?wolf_inputs[player].reserved:2);
}
static void options_hud(void){
    uint8_t next=wolf_hud_front^1,*map=next?wolf_hud1:wolf_hud0;
    memset(map,0,84);
    for(uint8_t p=0;p<2;p++)if(wolf_players&_BV(p)){
        uint8_t at=(wolf_players==3?p:0)*28;
        hud_text(map,at,PSTR("P1 SPEED"));map[at+1]=2+p;
        uint8_t speed=wolf_inputs[p].reserved?wolf_inputs[p].reserved:2;
        map[at+9]=1+speed;
        for(uint8_t i=0;i<6;i++)map[at+12+i]=i<speed?40:37;
    }
    hud_text(map,56,PSTR("START"));wolf_hud_front=next;
}
static void hud(void){
    uint8_t next=wolf_hud_front^1,*map=next?wolf_hud1:wolf_hud0;
    memset(map,0,84);
    hud_text(map,0,PSTR("P1"));map[1]=1+(wolf_players==2?2:1);
    hud_bar(map,3,wolf_players==3?wolf_game.damage[0]:ram(0xc105),wolf_players==2);
    hud_weapons(map,0,ram(0xc116),ram(0xc118),ram(0xc119));
    hud_aim(map,38,wolf_players==2);
    hud_text(map,40,PSTR("M0"));map[41]=2+ram(0xc102);
    if(wolf_players==3){
        hud_text(map,14,PSTR("P2"));hud_bar(map,17,wolf_game.damage[1],1);
        hud_weapons(map,14,wolf_game.second_weapon[0],wolf_game.second_weapon[1],wolf_game.second_weapon[2]);
        hud_aim(map,52,1);
    }
    if(!ram(0xc05a)&&ram(0xc102)>=4){hud_text(map,80,PSTR("R0"));map[81]=1+ram(ram(0xc102)==4?0xc14c:0xc14e);}
    if(wolf_net_state!=WNET_OFF)hud_text(map,66,wolf_net_state==WNET_PLAY?PSTR("NETP"):wolf_net_state==WNET_FAILED?PSTR("NETE"):PSTR("NETW"));
    if(ram(0xc008)){memset(map+28,0,56);hud_text(map,38,PSTR("PAUSED"));}
    wolf_hud_front=next;
}
static __attribute__((noinline,optimize("O2"))) void compose(void){
    WolfSceneryDraw();
    if(!wolf_scene)return;
    uint8_t camera=ram(0xc103)>>2;camera|=(ram(0xc104)&3)<<6;
    fx_radius=0;fx_mask=0;
    if(wolf_players==3&&!ram(0xc040)&&wolf_game.second_grenade[0]&&wolf_game.second_grenade[1]>=2){
        fx_x=wolf_game.second_grenade[3]/2;fx_y=8+wolf_game.second_grenade[2]/2;
        fx_radius=wolf_game.second_grenade[1]==3?6+(wolf_game.second_grenade[4]/8)*2:3+((wolf_game.second_grenade[4]>>2)&1);
        int16_t lo=(int16_t)fx_x-fx_radius,hi=(int16_t)fx_x+fx_radius;
        if(lo<0)lo=0;if(hi>127)hi=127;
        fx_mask=footprint(lo/8,hi/8);
    }
    sprite_count=0;
    if(ram(0xc1f6))wolf_graphics_started=1;
    uint8_t stage=ram(0xc05a)?6:ram(0xc102),base_flip=wolf_graphics_started?ram(0xc070):0,split=ram(0xc1f6);
    uint16_t split_tile=(uint16_t)ram(0xc1ff)*4;
    uint8_t count=stage==0?37:stage<3?36:(stage==3||stage==6)?34:16;
    uint16_t transfer=ram(0xc1f9)|((uint16_t)ram(0xc1fa)<<8);
    uint8_t special=wolf_graphics_started&&((stage==1&&transfer>=0x7000&&transfer<=0x8500)||(stage==5&&transfer>=0x8800&&transfer<=0x9c00));
    for(uint8_t slot=0;slot<64;slot++){
        int16_t sy=sprite_y(slot);
        if(sy>=80||sy+8<=8)continue;
        uint8_t tile=ram(0xc281+slot*2)&254,flip=base_flip;
        if(split&&tile>=split_tile)flip^=1;
        if(tile>=count*4)flip=0;
        if(special&&(!split||tile<split_tile))flip=2;
        sprites[sprite_count].x=ram(0xc280+slot*2)/2;
        sprites[sprite_count].y=sy;
        sprites[sprite_count++].pattern=(tile>>1)|(flip<<7)|((uint16_t)slot<<9);
    }
    /* Sort once by top edge. A row then visits only intersecting sprites,
     * preserving the original SAT priority through the packed slot number. */
    for(uint8_t i=1;i<sprite_count;i++){
        uint8_t x=sprites[i].x,y=sprites[i].y,j=i;uint16_t code=sprites[i].pattern;
        while(j&&sprites[j-1].y>y){sprites[j]=sprites[j-1];j--;}
        sprites[j].x=x;sprites[j].y=y;sprites[j].pattern=code;
    }
    uint16_t *history=old_dirty[back_buffer];
    int16_t delta=(int16_t)old_camera[back_buffer]-camera,shift=delta>>2;
    uint8_t first=0,last=0,selected_first=255,selected_last=255;
    uint16_t sprite_coverage=0;
    for(uint8_t y=8;y<80;y++){
        while(first<sprite_count&&sprites[first].y+8<=y)first++;
        while(last<sprite_count&&sprites[last].y<=y)last++;
        /* Every tile is eight rows tall. Its active set and priority order
         * stay constant until either edge of this sorted window changes. */
        if(first!=selected_first||last!=selected_last){
        selected_first=first;selected_last=last;
        sprite_coverage=0;row_count=0;
        for(uint8_t i=first;i<last;i++){
            uint8_t at=row_count;
            if(at==8){
                if(sprites[i].pattern>=sprites[row_sprites[7]].pattern)continue;
                at=7;
            }else row_count++;
            while(at&&sprites[i].pattern<sprites[row_sprites[at-1]].pattern){row_sprites[at]=row_sprites[at-1];at--;}
            row_sprites[at]=i;
        }
        for(uint8_t i=0;i<row_count;i++){
            uint8_t x=sprites[row_sprites[i]].x;
            uint16_t mask=pgm_read_word(sprite_bits+(x>>3));
            if((x&7)>=5)mask|=mask<<1;
            sprite_coverage|=mask;
        }
        }
        uint16_t coverage=sprite_coverage;
        if(fx_radius&&y>=(int16_t)fx_y-fx_radius&&y<=fx_y+fx_radius)coverage|=fx_mask;
        if(!coverage&&!history[y-8])continue;
        /* Skip an old four-byte group only if the upcoming viewport draw
         * covers the whole group. This replaces per-byte coverage tests. */
        uint16_t covered=coverage;
        if(delta&3)covered&=covered>>1;
        if(shift>=16||shift<=-16)covered=0;
        else if(shift>0)covered>>=shift;
        else if(shift<0)covered<<=-shift;
        uint16_t old=history[y-8]&~covered;
        uint8_t block=0;
        while(old){
            if(!(old&255)){old>>=8;block+=8;}
            while(!(old&1)){old>>=1;block++;}
            uint8_t left=block*4,n=0;
            do{old>>=1;block++;n+=4;}while(old&1);
            background(y,old_camera[back_buffer],left,n);
            world_write(back_buffer,y,old_camera[back_buffer],left,n);
        }
        uint16_t v=coverage;
        history[y-8]=coverage;block=0;
        while(v){
            if(!(v&255)){v>>=8;block+=8;}
            while(!(v&1)){v>>=1;block++;}
            span_left=block*4;uint8_t n=0;
            do{v>>=1;block++;n+=4;}while(v&1);
            span_right=span_left+n-1;
            background(y,camera,span_left,n);
        draw_sprites(y);
        if(fx_radius){
            int16_t dy=(int16_t)y-fx_y;if(dy<0)dy=-dy;
            if(dy<=fx_radius){
                int16_t dx=fx_radius-dy,lx=(int16_t)fx_x-dx,rx=(int16_t)fx_x+dx;
                if(lx>=0&&lx<128)pixel(lx,2);if(rx>=0&&rx<128)pixel(rx,2);
            }
        }
        world_write(back_buffer,y,camera,span_left,n);
        }
        sample_step();net_poll();if(schedule_reset)return;
    }
    old_camera[back_buffer]=camera;hud();
}
static void menu_sample(const WolfInput local[2],const uint8_t pressed[2]){
    uint8_t keys=wolf_menu_keys,edges=keys&~presentation.cue;
    presentation.cue=keys;
    for(uint8_t p=0;p<2;p++){
        uint8_t direction=(edges>>(p*2))&3;
        if(direction){
            wolf_players=_BV(p);
            if((direction&1)&&presentation.next)presentation.next--;
            else if((direction&2)&&presentation.next<2)presentation.next++;
        }
        if((wolf_mouse_ports&_BV(p))&&(pressed[p]&(OW_FIRE|OW_GRENADE))){
            uint8_t y=local[p].y;
            if(y>=37&&y<121)presentation.next=y<65?0:y<93?1:2;
        }
        if(pressed[p]&OW_SELECT){if(++presentation.next==3)presentation.next=0;}
        if(pressed[p]&(OW_START|OW_FIRE|OW_GRENADE)){
            uint8_t mode=presentation.next;
            wolf_players=mode==1?3:_BV(p);wolf_net_port=p;
            WolfGameInit(&wolf_game);show_card(36);presentation.next=mode==2?33:1;
            return;
        }
    }
}
static void local_sample(const WolfInput local[2]){
    uint8_t pressed[2];for(uint8_t p=0;p<2;p++){pressed[p]=local[p].buttons&~old_buttons[p];old_buttons[p]=local[p].buttons;}
    uint8_t title=title_screen();
    if(title&&wolf_net_state==WNET_OFF){memcpy(wolf_inputs,local,sizeof wolf_inputs);menu_sample(local,pressed);return;}
    if(!wolf_scene&&presentation.id==36)
        for(uint8_t p=0;p<2;p++)if((wolf_players&_BV(p))&&(pressed[p]&OW_GRENADE)&&
            !(pressed[p]&(OW_START|OW_FIRE|OW_SELECT)))WolfInputNextSpeed(p);
    for(uint8_t p=0;p<2;p++)if(pressed[p]&(OW_SELECT|OW_NETWORK)){
        if(!wolf_scene&&presentation.id==36&&!(wolf_players&_BV(p)))continue;
        if(!wolf_scene&&presentation.id==36&&(pressed[p]&OW_NETWORK)){show_card(0);return;}
        if((pressed[p]&OW_NETWORK)||
           (wolf_net_state!=WNET_OFF&&!network_started)){
            if(wolf_net_state==WNET_OFF){
                wolf_net_port=p;network_started=0;WolfNetStart(now_ms());
            }else{
                WolfNetStop();wolf_game.first=0;if(!network_started)show_card(0);
            }
            return;
        }else if(wolf_scene||presentation.id!=36||!(pressed[p]&(OW_START|OW_FIRE)))WolfInputNextSpeed(p);
    }
    if(wolf_net_state==WNET_OFF){
        memcpy(wolf_inputs,local,sizeof wolf_inputs);
        if(debug_action(pressed[0]|pressed[1]))return;
        uint8_t buttons=pressed[0]|pressed[1];
        play_sample(local,wolf_players,buttons);
    }
}
static void finish_outputs(void){
    for(uint8_t p=0;p<2;p++)if(wolf_scene&&(wolf_game.ram[0x40]==2||
        (wolf_game.coop?wolf_game.damage[p]>=27:wolf_game.ram[0x105]>=27)))wolf_cursor_y[p]=255;
    WolfAudioPump();
}
/* Private high bits never enter the wire input: P0 marks picture building,
 * P1 marks an accepted second half awaiting its heavy commit. */
static void commit_confirmed(void){
    uint8_t pressed=0;
    for(uint8_t p=0;p<2;p++){
        pressed|=wolf_inputs[p].buttons&~net_buttons[p];
        net_buttons[p]=wolf_inputs[p].buttons|(net_buttons[p]&128);
    }
    if(!debug_action(pressed))play_sample(wolf_inputs,3,pressed);
}
static void commit_pending(void){
    if(net_buttons[1]&128){
        net_buttons[1]&=127;
        if(wolf_net_state==WNET_PLAY){commit_confirmed();finish_outputs();}
    }
}
static void sample_step(void){
    while(input_read!=input_write){
        if((uint8_t)(input_write-input_read)>4){input_read=input_write-4;wolf_lost_inputs++;}
        WolfInput local[2];memcpy(local,(const void*)samples[input_read&3],sizeof local);input_read++;
        local_sample(local);
    }
    if(wolf_net_state==WNET_FAILED&&!wolf_scene){
        if(network_started&&presentation.id==32)show_card(0);
        else if(presentation.id==33)show_card(34);
    }
    if(wolf_net_state!=WNET_OFF&&wolf_net_state!=WNET_FAILED&&!(net_buttons[1]&128)){
        uint16_t frame=clock_fields();
        WolfInput local[2];memcpy(local,(const void*)samples[(uint8_t)(input_write-1)&3],sizeof local);
        if(frame!=last_grant&&WolfNetStep(local+wolf_net_port,wolf_inputs,now_ms())){
            last_grant=frame;
            if(!network_started){
                WolfGameInit(&wolf_game);wolf_players=3;show_card(1);network_started=1;
                net_buttons[0]=wolf_inputs[0].buttons;net_buttons[1]=wolf_inputs[1].buttons;
                return;
            }
            if((net_buttons[0]&128)&&wolf_scene&&wolf_game.first)
                net_buttons[1]|=128; /* Copied second half waits for publication. */
            else commit_confirmed();
            WolfNetStep(local+wolf_net_port,wolf_inputs,now_ms());
        }
    }
    finish_outputs();
}
int main(void){
    memset(old_dirty,0,sizeof old_dirty);
    wolf_error=load_assets();if(wolf_error)for(;;){}
    wolf_inputs[0]=(WolfInput){96,64,0,0};wolf_inputs[1]=(WolfInput){160,64,0,0};
    SetUserPostVsyncCallback(field_tick);
    uint16_t last_present=clock_fields();
    for(;;){
        net_buttons[0]&=127; /* Private picture phase, not an input bit. */
        commit_pending();
        sample_step();net_poll();
        if(schedule_reset){last_present=clock_fields();schedule_reset=0;}
        net_buttons[0]|=128;
        compose();
        while((uint16_t)(clock_fields()-last_present)<2){sample_step();net_poll();}
        /* Publish in either blanking interval. Waiting through the safe
         * pre-display interval caused alternating one/three-field pictures
         * even when composition met its two-field CPU budget. */
        while(sync_phase&&sync_pulse>=37&&sync_pulse<=206){sample_step();net_poll();}
        uint16_t elapsed=clock_fields()-last_present;
        if(elapsed>2||(elapsed==2&&sync_phase&&sync_pulse<=206))wolf_late_draws++;
        /* This blanking window is far from the scanout entry. Consecutive
         * byte writes are safe here without delaying a horizontal sync IRQ. */
        if(wolf_scene){video_bank=back_buffer;video_xbyte=old_camera[back_buffer];back_buffer^=1;}
        wolf_presented++;
        last_present+=2;if(elapsed>2)last_present=clock_fields();
    }
}

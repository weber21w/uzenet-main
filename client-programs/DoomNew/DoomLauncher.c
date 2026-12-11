#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include <spiram.h>
#include "DoomChain.h"
#include "flash_data/doom_flash_assets.h"
#include "audio/generated/doom_adpcm_assets.h"
#define DOOM_RAM_MESSAGE "128K SPI RAM REQUIRED"
#define DOOM_FILE_MESSAGE "MEGADOOM UZE IN SD ROOT"
#define DOOM_LAUNCHER_TITLE "MEGADOOM"
/* controls bit0 = Super Mouse; bits 1-4 = mouse sensitivity 1..9. */
#define DOOM_SENS(c) ((uint8_t)(((c)>>1)&15u))
#define DOOM_SENS_DEFAULT 4u
#define DOOM_ROW_Y(r) ((uint8_t)(7u+(r)*6u))


static const uint16_t glyphs[36] PROGMEM={
    0x7b6f,0x74b2,0x79cf,0x73cf,0x13ed,0x73e7,0x7be7,0x124f,0x7bef,0x73ef,
    0x5bea,0x6bae,0x3923,0x6b6e,0x79a7,0x49a7,0x3b63,0x5bed,0x7497,
    0x2a49,0x5bad,0x7924,0x5bfd,0x5ffd,0x2b6a,0x49ae,0x3f6a,0x5bae,
    0x62a3,0x2497,0x7b6d,0x2b6d,0x5fed,0x5aad,0x24ad,0x788f
};

static void text(uint8_t x,uint8_t y,const char *s)
{
    char ch;
    while((ch=pgm_read_byte(s++))){
        if(ch!=' '){
            uint8_t g=(ch>='0' && ch<='9')?(uint8_t)(ch-'0'):(uint8_t)(ch-'A'+10);
            if(g<36u){
                uint16_t bits=pgm_read_word(&glyphs[g]);
                for(uint8_t r=0u;r<5u;++r){
                    for(uint8_t c=0u;c<3u;++c)
                        if(bits&(4u>>c)) ArduboyDrawPixel(x+c,y+r,1u);
                    bits>>=3;
                }
            }
        }
        x+=4u;
    }
}

static void digit(uint8_t x,uint8_t y,uint8_t n)
{
    uint16_t bits=pgm_read_word(&glyphs[n]);
    for(uint8_t r=0u;r<5u;++r){
        for(uint8_t c=0u;c<3u;++c) if(bits&(4u>>c)) ArduboyDrawPixel(x+c,y+r,1u);
        bits>>=3;
    }
}

static uint16_t poll_pad(void)
{
    uint16_t p1=0u,p2=0u;
#define WAIT200NS() asm volatile("lpm\n\tlpm\n\t")
    JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0u;i<9u;++i) WAIT200NS();
    JOYPAD_OUT_PORT&=(uint8_t)~_BV(JOYPAD_LATCH_PIN);
    for(uint8_t i=0u;i<16u;++i){
        p1>>=1;p2>>=1;
        JOYPAD_OUT_PORT&=(uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA1_PIN))) p1|=0x8000u;
        if(!(JOYPAD_IN_PORT&_BV(JOYPAD_DATA2_PIN))) p2|=0x8000u;
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        for(uint8_t j=0u;j<34u;++j) WAIT200NS();
    }
#undef WAIT200NS
    return (p1&0x8000u)?(uint16_t)(p2&~0x8000u):(uint16_t)(p1&~0x8000u);
}

static void fail(uint8_t error) __attribute__((noreturn));
static void fail(uint8_t error)
{
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    ArduboyClear();text(4,8,PSTR("CHAINLOAD ERROR"));digit(60,23,error);
    if(error==1u) text(4,38,PSTR("BOOTLOADER 5 REQUIRED"));
    else if(error==3u) text(4,38,PSTR(DOOM_RAM_MESSAGE));
    else text(4,38,PSTR(DOOM_FILE_MESSAGE));
    ArduboyDisplay();for(;;) WaitVsync(1);
}

/* Clear the 5-pixel text band of one menu row (x=3..127) in the draw buffer.
 * Mode 23's ArduboyFillRect is avoided: it does not currently link. */
static void blank_row(uint8_t y)
{
    for(uint8_t r=0u;r<5u;++r){
        const uint8_t yy=(uint8_t)(y+r),m=(uint8_t)~(1u<<(yy&7u));
        uint8_t *p=&sBuffer[(uint16_t)(yy>>3)*128u+3u];
        for(uint8_t x=3u;x<128u;++x) *p++&=m;
    }
}

static void draw(const DoomChainState *state,uint8_t row,uint8_t frame)
{
    ArduboyClear();
    text(4,0,PSTR(DOOM_LAUNCHER_TITLE));
    ArduboyDrawLine(0,(uint8_t)(DOOM_ROW_Y(row)+2u),2,(uint8_t)(DOOM_ROW_Y(row)+2u),1u);
    text(4,DOOM_ROW_Y(0),PSTR("MAP"));text(20,DOOM_ROW_Y(0),doom_flash_level_names[state->level]);
    text(4,DOOM_ROW_Y(1),PSTR("MODE"));
    text(24,DOOM_ROW_Y(1),state->link==2u?PSTR("UZENET 4 PLAYER"):state->link?PSTR("LINK DEATHMATCH"):PSTR("BOT DEATHMATCH"));
    text(4,DOOM_ROW_Y(2),PSTR("BOTS"));digit(28,DOOM_ROW_Y(2),state->bots);
    text(4,DOOM_ROW_Y(3),PSTR("SKILL"));
    text(28,DOOM_ROW_Y(3),state->skill==0u?PSTR("EASY"):state->skill==1u?PSTR("NORMAL"):PSTR("HARD"));
    text(4,DOOM_ROW_Y(4),PSTR("LIMIT"));
    if(state->limit==3u) text(28,DOOM_ROW_Y(4),PSTR("NONE"));
    else if(state->limit==0u) digit(28,DOOM_ROW_Y(4),5u);
    else{digit(28,DOOM_ROW_Y(4),state->limit);digit(32,DOOM_ROW_Y(4),0u);}
    text(4,DOOM_ROW_Y(5),PSTR("CONTROLS"));
    text(40,DOOM_ROW_Y(5),(state->controls&1u)?PSTR("SUPER MOUSE"):PSTR("JOYPAD"));
    text(4,DOOM_ROW_Y(6),PSTR("MOUSE SENS"));digit(48,DOOM_ROW_Y(6),DOOM_SENS(state->controls));
    text(4,DOOM_ROW_Y(7),PSTR("MUSIC"));
    if(state->ram_banks<DOOM_MUSIC_MIN_BANKS)text(28,DOOM_ROW_Y(7),PSTR("OFF - NEEDS 4MB"));
    else if(state->music==DOOM_ADPCM_TRACK_COUNT)text(28,DOOM_ROW_Y(7),PSTR("OFF"));
    else{ text(28,DOOM_ROW_Y(7),PSTR("E1M"));digit(40,DOOM_ROW_Y(7),state->music+1u); }


    if((GetVsyncCounter()>>2)&1u) blank_row(DOOM_ROW_Y(row));
    for(uint8_t page=0u;page<4u;++page)
        SpiRamReadInto(0u,(uint16_t)(DOOM_CHAIN_PREVIEW_ADDR+
            (uint16_t)state->level*DOOM_CHAIN_PREVIEW_BYTES+(uint16_t)frame*192u+page*48u),
            &sBuffer[(uint16_t)page*128u+80u],48u);
    ArduboyDisplay();
}

int main(void)
{
    DoomChainState state={0};
    state.link=2u; /* Cold start defaults to Uzenet; warm return restores its selection. */
    state.bots=0u;state.skill=state.limit=1u;
    uint16_t previous=0u;
    uint8_t row=0u,error;
    SetPalette(0xffu,0u);
    if((error=DoomChainInit(&state))) fail(error);
    if(DOOM_SENS(state.controls)<1u || DOOM_SENS(state.controls)>9u)
        state.controls=(uint8_t)((state.controls&1u)|(DOOM_SENS_DEFAULT<<1));
    row=state.link?1u:0u;
    previous=poll_pad(); /* A held QUIT/START button must not relaunch a ROM. */
    for(;;){
        uint16_t pad,pressed;
        WaitVsync(2);

        pad=poll_pad();pressed=pad&~previous;previous=pad;
        const uint8_t rows=8u;
        if(pressed&BTN_UP) row=(uint8_t)(row?row-1u:rows-1u);
        if(pressed&BTN_DOWN) row=(uint8_t)((row+1u)%rows);
        if(pressed&BTN_SELECT) state.limit=(uint8_t)((state.limit+1u)&3u);
        if(row==0u){
            if(pressed&BTN_LEFT) state.level=(uint8_t)(state.level?state.level-1u:DOOM_CHAIN_LEVELS-1u);
            if(pressed&BTN_RIGHT) state.level=(uint8_t)((state.level+1u)%DOOM_CHAIN_LEVELS);
        }
        else if(row==1u && (pressed&(BTN_LEFT|BTN_RIGHT))){
            state.link=(uint8_t)((state.link+((pressed&BTN_LEFT)?2u:1u))%3u);
            if(state.link==2u)state.bots=0u;
            if(state.link && state.bots>2u)state.bots=2u;
            else if(!state.link && !state.bots)state.bots=1u;
        }else if(row==2u && state.link!=2u){
            const uint8_t minimum=state.link?0u:1u,maximum=state.link?2u:3u;
            if(pressed&(BTN_LEFT|BTN_Y))state.bots=(uint8_t)(state.bots<=minimum?maximum:state.bots-1u);
            if(pressed&(BTN_RIGHT|BTN_X))state.bots=(uint8_t)(state.bots>=maximum?minimum:state.bots+1u);
        }else if(row==3u){
            if(pressed&BTN_LEFT)state.skill=(uint8_t)((state.skill+2u)%3u);
            if(pressed&BTN_RIGHT)state.skill=(uint8_t)((state.skill+1u)%3u);
        }else if(row==4u){
            if(pressed&BTN_LEFT)state.limit=(uint8_t)((state.limit+3u)&3u);
            if(pressed&BTN_RIGHT)state.limit=(uint8_t)((state.limit+1u)&3u);
        }
        else if(row==5u && (pressed&(BTN_LEFT|BTN_RIGHT|BTN_A|BTN_B))) state.controls^=1u;
        else if(row==6u){
            uint8_t sens=DOOM_SENS(state.controls);
            if(pressed&BTN_LEFT) sens=(uint8_t)(sens>1u?sens-1u:9u);
            if(pressed&BTN_RIGHT) sens=(uint8_t)(sens<9u?sens+1u:1u);
            state.controls=(uint8_t)((state.controls&1u)|(uint8_t)(sens<<1));
        }
        else if(row==7u && state.ram_banks>=DOOM_MUSIC_MIN_BANKS){
            if(pressed&BTN_RIGHT) state.music=(uint8_t)((state.music+1u)%(DOOM_ADPCM_TRACK_COUNT+1u));
            if(pressed&BTN_LEFT) state.music=(uint8_t)((state.music+DOOM_ADPCM_TRACK_COUNT)%(DOOM_ADPCM_TRACK_COUNT+1u));
        }
        if((pressed&BTN_START) || (row<2u && (pressed&(BTN_A|BTN_B)))){
            ArduboyClear();text(36,0,PSTR("LOADING"));ArduboyDisplay();
            SetRenderingParameters(108u,10u);WaitVsync(1);
            if((error=DoomChainLoadAssets(&state))) fail(error);
            fail(DoomChainBoot(&state,state.level+1u+(state.link==2u?DOOM_CHAIN_LEVELS:0u)));
        }
        draw(&state,row,(uint8_t)((GetVsyncCounter()/8u)%DOOM_CHAIN_PREVIEW_FRAMES));
    }
}

#include <avr/pgmspace.h>
#include <spiram.h>
#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <keyboard.h>
#include "videoModeApple2/videoMode.h"
#include "ui/oregon_ui.h"
#include "startup_flow.h"
#include "online/oregon_online.h"
#include "online/oregon_uart.h"
#include "online/oregon_exchange.h"
#include "resource_cache.h"
#include "high_scores.h"
#include "grave_game.h"
#include "raft_game.h"
#include "party_state.h"
#include "daily_sim.h"
#include "journey_events.h"
#include "river_game.h"
#include "trade_game.h"
#include "hunting_game.h"
#include "hunt_random.h"
#include "oregon_random.h"
#include "stage_handoff.h"
#include "audio/oregonAudio.h"
#include "data/generated/sd/runtime_cache.inc"
#include "data/generated/runtime/runtime_blob.inc"

typedef struct OregonInputEvent{
    uint16_t joy_edge;
    uint8_t key;
} OregonInputEvent;

#define startup_sound_on (oregon_party.sound)
static void enter_raft_stage(void);
static void draw_ui_line_set(uint16_t rel);

/* KeyboardPoll() runs once per field from the post-vsync callback.  This is
 * the timing model required by the stock Uzebox keyboard driver; consuming
 * the buffered key here does not touch the joypad bus again. */
static OregonInputEvent wait_input(uint16_t *old){
    OregonInputEvent in;
    WaitVsync(1);
    uint16_t now=ReadJoypad(0);
    in.joy_edge=now & (uint16_t)~(*old);
    *old=now;
    in.key=KeyboardHasKey()?KeyboardGetKey(true):KB_NULL;
    return in;
}

static __attribute__((noinline)) uint8_t menu_selection(OregonInputEvent in,uint8_t *choice,uint8_t *have,uint8_t count){
    uint8_t k=in.key;uint16_t e=in.joy_edge;
    if(k>='1' && k<=(uint8_t)('0'+count))*choice=k-'0';
    else if(k==KB_UP || (e&BTN_UP))*choice=*have?(*choice==1?count:*choice-1):count;
    else if(k==KB_DOWN || (e&BTN_DOWN))*choice=*have?(*choice==count?1:*choice+1):1;
    else return 0;
    *have=1;return 1;
}

static void begin_rebuild(void){
    /* UI construction and SD/SPI transfers share the framebuffer SPI bus with
     * the scanline renderer, so page rebuilds happen with rendering disabled. */
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    WaitVsync(1);
}

static void end_rebuild(void){
    A2HgrResumeRendering();
}

static void put_choice_digit(uint16_t x, uint8_t y, uint8_t choice){
    OregonUiMeccPutChar(x,y,(uint8_t)('0'+choice),2,0);
}

static uint16_t main_choice_x(void){
    return (uint16_t)(32u + OregonUiMeccTextWidthC(OTSTR_B7AB111C65,2));
}

static void draw_main_choice_field(uint8_t choice, uint8_t have_choice, uint8_t show_hint){
    uint16_t x=main_choice_x();
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_117_OFFSET);
    if(have_choice){
        put_choice_digit(x,140,choice);
        x=(uint16_t)(x + OregonUiMeccTextWidthC(OTSTR_B6589FC6AB,2));
    }
    /* The original MENU uses & INP here.  Keep the prompt itself exact, but
     * show a small visible entry cursor and a one-line Uzebox control hint. */
    OregonUiMeccPutChar(x,140,(uint8_t)'_',2,0);
    if(show_hint){
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_105_OFFSET);
    }
}

static void draw_menu_cursor_box(uint16_t x, uint8_t y, uint8_t on){
    uint8_t byte_x=(uint8_t)(x/7u);
    OregonUiFillByteRect(byte_x,y,1,8,on?0x55u:0x00u);
}

static void build_main_menu(uint8_t choice, uint8_t have_choice,
                            uint8_t sound_on, uint8_t show_hint){
    /* Original MENU lines 1000-1015:
     * IMAGE 2 at (1,10), IMAGE 3 at (8,40), DFW/WIND at (32,63),
     * HSP=2 and VSP=3.  The MECC disk font is proportional, so these are
     * pixel positions rather than 40-column character positions. */
    begin_rebuild();
    OregonUiClear();
    OregonUiDrawFirstTitle(10);
    OregonUiDrawFlourish(40);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_118_OFFSET);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_119_OFFSET);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_120_OFFSET);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_121_OFFSET);
    (void)sound_on;
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_122_OFFSET);
    draw_main_choice_field(choice,have_choice,show_hint);
    OregonUiDrawFlourish(164);
    end_rebuild();
}

static uint8_t main_menu(uint8_t *sound_on){
    uint8_t choice=1;
    uint8_t have_choice=0;
    uint8_t show_hint=1;
    uint16_t old=ReadJoypad(0);
    build_main_menu(choice,have_choice,*sound_on,show_hint);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        uint8_t changed=0;

        if(key>='1' && key<='4'){
            choice=(uint8_t)(key-'0');
            have_choice=1;
            show_hint=0;
            changed=1;
        }else if(key==KB_UP){
            choice=have_choice?((choice==1)?4:(uint8_t)(choice-1)):4u;
            have_choice=1; show_hint=0; changed=1;
        }else if(key==KB_DOWN){
            choice=have_choice?((choice==4)?1:(uint8_t)(choice+1)):1u;
            have_choice=1; show_hint=0; changed=1;
        }

        if(e&BTN_UP){
            choice=have_choice?((choice==1)?4:(uint8_t)(choice-1)):4u;
            have_choice=1; show_hint=0; changed=1;
        }
        if(e&BTN_DOWN){
            choice=have_choice?((choice==4)?1:(uint8_t)(choice+1)):1u;
            have_choice=1; show_hint=0; changed=1;
        }
        if(changed) build_main_menu(choice,have_choice,*sound_on,show_hint);

        /* Apple-II keyboard path: type a menu number and press Return.
         * Joypad path: Up/Down selects and Start accepts; Start on the untouched
         * prompt defaults to item 1 so a joypad-only player is never stuck. */
        if(key==KB_ENTER || (e&BTN_START)){
            if(!have_choice){
                if(key==KB_ENTER) continue;
                choice=1;
                have_choice=1;
            }
            if(choice==4) return 4;
            else return choice;
        }
    }
}

static void wait_continue_or_back(void){
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(in.key==KB_SPACE || in.key==KB_ENTER || in.key==KB_ESC ||
           (in.joy_edge&(BTN_A|BTN_START|BTN_B))) return;
    }
}

static uint8_t page_continue_or_back(void){
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(in.key==KB_ESC || (in.joy_edge&BTN_B)) return 0;
        if(in.key==KB_SPACE || in.key==KB_ENTER ||
           (in.joy_edge&(BTN_A|BTN_START))) return 1;
    }
}

static uint8_t wait_space_or_start(void){
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(in.key==KB_SPACE || in.key==KB_ENTER ||
           (in.joy_edge&(BTN_A|BTN_START))) return in.key==KB_ENTER;
    }
}

static void page_footer(void){
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_106_OFFSET);
}

/* Pass 47 flash-fit renderer for constant text-line groups stored in the
 * resident dependency.  Record = x,y,string-rel-lo,string-rel-hi,flags.
 * flags: bit0 centered, bit1 proportional MECC font, bit2 inverse,
 * bits3..4 proportional-font hspace. Extended flags carry exact clear, fill,
 * flourish, title and constant-character calls. For fills, width bit7 carries
 * the raw HGR phase bit; the lower7 bits remain the width. x=$ff terminates. */
static void draw_ui_line_set(uint16_t rel){
    uint8_t r[OTBLOB_UI_LINE_RECORD_BYTES];
    for(;;){
        OregonCacheRead((uint16_t)(OTCACHE_UZEBLOB_OFFSET+rel),r,OTBLOB_UI_LINE_RECORD_BYTES);
        if(r[0]==0xffu) return;
        uint16_t text=(uint16_t)r[2]|((uint16_t)r[3]<<8);
        uint8_t flags=r[4],inverse=(uint8_t)((flags>>2)&1u);
        if(flags&128u)OregonUiFillByteRect(r[0],r[1],r[2]&127u,r[3],(flags&127u)|(r[2]&128u));
        else if(flags&64u){
            if(flags&32u){if(flags&1u)OregonUiDrawFirstTitle(r[1]);else OregonUiClear();}
            else OregonUiDrawFlourish(r[1]);
        }else if(flags&32u)OregonUiPutChar(r[0],r[1],r[2],inverse);
        else if(flags&2u){
            uint8_t hspace=(uint8_t)((flags>>3)&3u);
            if(flags&1u) OregonUiMeccPrintCenteredC(r[1],text,hspace,inverse);
            else OregonUiMeccPrintC(r[0],r[1],text,hspace,inverse);
        }else{
            if(flags&1u) OregonUiPrintCenteredC(r[1],text,inverse);
            else OregonUiPrintC(r[0],r[1],text,inverse);
        }
        rel=(uint16_t)(rel+OTBLOB_UI_LINE_RECORD_BYTES);
    }
}

static uint16_t cached_text_lookup(uint16_t base,uint8_t index){
    uint16_t value;OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+base+(uint16_t)index*2u,&value,2);return value;
}
static uint16_t online_phrase(uint8_t n){
    switch(n){
    case 0:return OTSTR_NET_PHRASE0;
    case 1:return OTSTR_NET_PHRASE1;
    case 2:return OTSTR_NET_PHRASE2;
    default:return OTSTR_NET_PHRASE3;
    }
}
static void show_online_trade(void);
static void show_travelers(void){
    uint16_t old=ReadJoypad(0);
    uint8_t choice=0, redraw=1,sent=0;
    for(;;){
        if(redraw || oregon_online.changed){
            begin_rebuild();OregonUiClear();
            oregon_online.changed=0;
            if(oregon_online.peer){
                draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_107_OFFSET);
                OregonUiPrintCentered(25,(const char*)oregon_online.name,0);
                for(uint8_t i=0;i<OREGON_NET_PHRASES;i++){
                    OregonUiPutChar(1,50+12*i,'1'+i,i==choice);
                    OregonUiPrintC(3,50+12*i,online_phrase(i),i==choice);
                }
                if(oregon_online.received){
                    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_74_OFFSET);
                    OregonUiPrintC(1,122,online_phrase(oregon_online.phrase),0);
                }
                OregonUiPrintC(3,98,OTSTR_EX_ENTRY,choice==4);
                OregonUiPrintCenteredC(151,sent?OTSTR_NET_SENT:OTSTR_NET_SAY,0);
            }else draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_108_OFFSET);
            draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_109_OFFSET);
            end_rebuild();redraw=0;
        }
        OregonInputEvent in=wait_input(&old);uint8_t k=in.key;uint16_t e=in.joy_edge;
        if(k==KB_ESC || (e&BTN_B))return;
        if(k>='1' && k<='5'){choice=k-'1';redraw=1;}
        if(k==KB_UP || (e&BTN_UP)){choice=(choice+4)%5;redraw=1;}
        if(k==KB_DOWN || (e&BTN_DOWN)){choice=(choice+1)%5;redraw=1;}
        if(k==KB_ENTER || (e&(BTN_A|BTN_START))){if(choice==4){show_online_trade();old=ReadJoypad(0);}else sent=OregonOnlineSay(choice);redraw=1;}
    }
}
static void show_options(uint8_t *sound_on){
    uint16_t old=ReadJoypad(0);uint8_t choice=1,redraw=1,status=255;
    for(;;){
        if(redraw || status!=oregon_online.status){
            status=oregon_online.status;
            begin_rebuild();OregonUiClear();
            draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_110_OFFSET);
            OregonUiPrintC(2,40,OTSTR_OPTION_SOUND,choice==1);
            OregonUiPrintC(2,54,OTSTR_OPTION_NET,choice==2);
            OregonUiPrintC(2,68,OTSTR_OPTION_TRAVELERS,choice==3);
            OregonUiPrintC(2,94,*sound_on?OTSTR_E423451670:OTSTR_E53F059ED9,0);
            OregonUiPrintC(2,108,status==OREGON_NET_OFF?OTSTR_NET_OFF:
                status==OREGON_NET_CONNECTED?OTSTR_NET_ON:OTSTR_NET_WAIT,0);
            draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_111_OFFSET);
            draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_109_OFFSET);
            end_rebuild();redraw=0;
        }
        OregonInputEvent in=wait_input(&old);uint8_t k=in.key;uint16_t e=in.joy_edge;
        if(k==KB_ESC || (e&BTN_B))return;
        if(k>='1' && k<='3'){choice=k-'0';redraw=1;}
        if(k==KB_UP || (e&BTN_UP)){choice=choice==1?3:choice-1;redraw=1;}
        if(k==KB_DOWN || (e&BTN_DOWN)){choice=choice==3?1:choice+1;redraw=1;}
        if(k==KB_ENTER || (e&(BTN_A|BTN_START))){
            if(choice==1){*sound_on^=1;if(!*sound_on)OregonAudioStopTone();}
            else if(choice==2)OregonOnlineToggle();
            else show_travelers();
            old=ReadJoypad(0);redraw=1;
        }
    }
}

static void build_learn_page_1(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_49FDBC91F3_OFFSET);
    end_rebuild();
}

static void build_learn_page_2(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_52159EEBEA_OFFSET);
    /* MENU line 7015.  This page is laid out from the user's capture so the
     * visible wrapping matches the original Apple-II presentation closely. */
    OregonUiDrawFlourish(164);
    page_footer();
    end_rebuild();
}

static void build_learn_page_3(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_6ABFD8E9E0_OFFSET);
    end_rebuild();
}

static void build_learn_page_4(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_377FF953E6_OFFSET);
    end_rebuild();
}

static void build_learn_page_5(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_9F13A200F3_OFFSET);
    end_rebuild();
}

static void fill_color_box(uint8_t bx, uint8_t y, uint8_t phase, uint8_t odd_color){
    /* MENU7410: HCOLOR5/1/6/2, without a white outline. Seven-bit
     * HGR bytes alternate parity; bit7 selects orange/blue vs green/violet. */
    for(uint8_t i=0;i<7u;i++){
        uint8_t raw=((bx+i)&1u)^odd_color ? 0x2au:0x55u;
        OregonUiFillByteRect(bx+i,y,1u,30u,raw|(phase?128u:0u));
    }
}

static void build_learn_page_6(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_65D872E6C5_OFFSET);
    fill_color_box(4,114,1,1);   /* orange-ish */
    fill_color_box(13,114,0,1);  /* green */
    fill_color_box(22,114,1,0);  /* blue */
    fill_color_box(31,114,0,0);  /* violet */
    page_footer();
    end_rebuild();
}

static void build_learn_page_7(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_8CD7F57655_OFFSET);
    end_rebuild();
}

static void show_learn(void){
    build_learn_page_1(); if(!page_continue_or_back()) return;
    build_learn_page_2(); if(!page_continue_or_back()) return;
    build_learn_page_3(); if(!page_continue_or_back()) return;
    build_learn_page_4(); if(!page_continue_or_back()) return;
    build_learn_page_5(); if(!page_continue_or_back()) return;
    build_learn_page_6(); if(!page_continue_or_back()) return;
    build_learn_page_7(); wait_continue_or_back();
}

static void draw_frame_box(uint8_t bx, uint8_t y, uint8_t bw, uint8_t h){
    OregonUiFillByteRect(bx,y,bw,h,0x7f);
    if(bw>2 && h>4) OregonUiFillByteRect((uint8_t)(bx+1),(uint8_t)(y+3),(uint8_t)(bw-2),(uint8_t)(h-6),0x00);
}

typedef struct CachedPckReader{
    uint16_t base;
    uint16_t length;
    uint16_t pos;
    uint16_t chunk_base;
    uint8_t chunk_len;
    uint8_t chunk[32];
} CachedPckReader;

static uint8_t cached_pck_get(CachedPckReader *r,uint8_t *out){
    if(r->pos>=r->length) return 0;
    if(r->chunk_len==0u || r->pos<r->chunk_base ||
       r->pos>=(uint16_t)(r->chunk_base+r->chunk_len)){
        r->chunk_base=(uint16_t)(r->pos & (uint16_t)~31u);
        uint16_t remain=(uint16_t)(r->length-r->chunk_base);
        r->chunk_len=(uint8_t)((remain>32u)?32u:remain);
        OregonCacheRead((uint16_t)(r->base+r->chunk_base),r->chunk,r->chunk_len);
    }
    *out=r->chunk[(uint8_t)(r->pos-r->chunk_base)];
    r->pos++;
    return 1;
}

static void cached_pck_emit(uint8_t v,uint8_t *xb,uint8_t *y,uint16_t *count){
    if(*count>=A2HGR_LINEAR_BYTES) return;
    SpiRamWriteU8(A2HgrFramebufferBank(),
                  (uint16_t)(A2HgrFramebufferAddress()+(uint16_t)(*y)*A2HGR_BYTES_PER_ROW+*xb),v);
    (*count)++;
    (*y)++;
    if(*y>=A2HGR_HEIGHT){ *y=0; (*xb)++; }
}

/* Runtime version of the original MECC &DUN PCK decompressor.  The packed
 * streams live in the packrom-appended cache in SPI-RAM bank 1, so full-screen
 * scenes do not consume 7,680 bytes of AVR flash each.  PCK expands in Apple-II
 * byte-column order; writes are scattered directly into our row-major HGR FB. */
static uint8_t draw_cached_pck(uint16_t offset,uint16_t length){
    CachedPckReader r={offset,length,0,0,0,{0}};
    uint8_t token,a,b;
    uint8_t xb=0,y=0;
    uint16_t out=0;
    while(cached_pck_get(&r,&token)){
        if(token<=0x3fu){
            uint8_t n=(uint8_t)(token+1u);
            while(n--){ if(!cached_pck_get(&r,&a)) return 0; cached_pck_emit(a,&xb,&y,&out); }
        }else if(token==0xc0u){
            return out==A2HGR_LINEAR_BYTES;
        }else if(token<0x80u){
            uint8_t n=(uint8_t)((token&0x3fu)+1u);
            if(!cached_pck_get(&r,&a)) return 0;
            while(n--) cached_pck_emit(a,&xb,&y,&out);
        }else{
            uint8_t n=(uint8_t)((token&0x3fu)+1u);
            if(!cached_pck_get(&r,&a) || !cached_pck_get(&r,&b)) return 0;
            while(n--){ cached_pck_emit(a,&xb,&y,&out); cached_pck_emit(b,&xb,&y,&out); }
        }
        if(out>A2HGR_LINEAR_BYTES) return 0;
    }
    return 0;
}

static uint8_t draw_cold_pck(uint32_t dependency_offset,uint16_t length);

static void draw_l0_background(void){
    if(!draw_cold_pck(OTDEP_L0_PCK_OFFSET,OTDEP_L0_PCK_LENGTH)) OregonUiClear();
}

static void draw_m0_map(void){
    if(!draw_cold_pck(OTDEP_M0_PCK_OFFSET,OTDEP_M0_PCK_LENGTH)) OregonUiClear();
}

#define OREGON_STREAM_PCK_BANK 0u
#define OREGON_STREAM_PCK_ADDR 0x2000u

typedef struct SpiPckReader{
    uint8_t bank;
    uint16_t base;
    uint16_t length;
    uint16_t pos;
    uint16_t chunk_base;
    uint8_t chunk_len;
    uint8_t chunk[32];
} SpiPckReader;

static uint8_t spi_pck_get(SpiPckReader *r,uint8_t *out){
    if(r->pos>=r->length) return 0u;
    if(r->chunk_len==0u || r->pos<r->chunk_base ||
       r->pos>=(uint16_t)(r->chunk_base+r->chunk_len)){
        r->chunk_base=(uint16_t)(r->pos & (uint16_t)~31u);
        uint16_t remain=(uint16_t)(r->length-r->chunk_base);
        r->chunk_len=(uint8_t)((remain>32u)?32u:remain);
        SpiRamReadInto(r->bank,(uint16_t)(r->base+r->chunk_base),r->chunk,r->chunk_len);
    }
    *out=r->chunk[(uint8_t)(r->pos-r->chunk_base)];
    r->pos++;
    return 1u;
}

static uint8_t draw_spiram_pck(uint8_t bank,uint16_t base,uint16_t length){
    SpiPckReader r={bank,base,length,0,0,0,{0}};
    uint8_t token,a,b,xb=0u,y=0u;
    uint16_t out=0u;
    while(spi_pck_get(&r,&token)){
        if(token<=0x3fu){
            uint8_t n=(uint8_t)(token+1u);
            while(n--){ if(!spi_pck_get(&r,&a)) return 0u; cached_pck_emit(a,&xb,&y,&out); }
        }else if(token==0xc0u){
            return out==A2HGR_LINEAR_BYTES;
        }else if(token<0x80u){
            uint8_t n=(uint8_t)((token&0x3fu)+1u);
            if(!spi_pck_get(&r,&a)) return 0u;
            while(n--) cached_pck_emit(a,&xb,&y,&out);
        }else{
            uint8_t n=(uint8_t)((token&0x3fu)+1u);
            if(!spi_pck_get(&r,&a) || !spi_pck_get(&r,&b)) return 0u;
            while(n--){ cached_pck_emit(a,&xb,&y,&out); cached_pck_emit(b,&xb,&y,&out); }
        }
        if(out>A2HGR_LINEAR_BYTES) return 0u;
    }
    return 0u;
}

static uint8_t draw_cold_pck(uint32_t dependency_offset,uint16_t length){
    if(OregonDependencyLoadToSpi(dependency_offset,length,
                                 OREGON_STREAM_PCK_BANK,OREGON_STREAM_PCK_ADDR)!=OREGON_CACHE_OK) return 0u;
    return draw_spiram_pck(OREGON_STREAM_PCK_BANK,OREGON_STREAM_PCK_ADDR,length);
}

/* Original MECC music format recovered from the hidden Disk-1 runtime:
 * $8B89 reads [pitch,duration] pairs, $80 rewinds the tune, and $7F2B toggles
 * the Apple-II speaker at $C030. Pitch 0 is a rest. The pitch-delay table at
 * $7FC8 is chromatic; MS0..MS17 use only codes $11..$22. */
static const uint16_t mecc_tone_step_11_22[] PROGMEM={
    948u,1005u,1062u,1127u,1192u,1266u,1339u,1421u,1501u,
    1592u,1694u,1792u,1902u,2005u,2120u,2249u,2394u,2524u
};
#define MECC_MUSIC_FRAME_Q8 742u

typedef struct MeccMusicState{
    uint16_t base;
    uint16_t length;
    uint16_t track_start;
    uint16_t pos;
    uint16_t remain_q8;
    uint8_t valid;
} MeccMusicState;

static uint16_t mecc_tone_step(uint8_t pitch){
    if(pitch<0x11u || pitch>0x22u) return 0u;
    const uint8_t *p=(const uint8_t*)&mecc_tone_step_11_22[pitch-0x11u];
    return (uint16_t)pgm_read_byte(p) | ((uint16_t)pgm_read_byte(p+1)<<8);
}

static uint8_t mecc_music_read(MeccMusicState *m,uint8_t *v){
    if(m->pos>=m->length) return 0u;
    OregonCacheRead((uint16_t)(m->base+m->pos),v,1u);
    m->pos++;
    return 1u;
}

static uint8_t mecc_music_load_note(MeccMusicState *m){
    for(uint8_t guard=0u;guard<3u;guard++){
        uint8_t pitch,duration;
        if(!mecc_music_read(m,&pitch)){ m->pos=m->track_start; continue; }
        if(pitch&0x80u){ m->pos=m->track_start; continue; }
        if(!mecc_music_read(m,&duration)) return 0u;
        m->remain_q8=(uint16_t)duration<<8;
        if(!m->remain_q8) m->remain_q8=1u;
        if(startup_sound_on && pitch){
            uint16_t step=mecc_tone_step(pitch);
            if(step) OregonAudioSetToneStep(step); else OregonAudioStopTone();
        }else OregonAudioStopTone();
        return 1u;
    }
    OregonAudioStopTone();
    return 0u;
}

static uint8_t mecc_music_start(MeccMusicState *m,uint16_t base,uint16_t length){
    uint8_t h[4];
    if(length<5u) return 0u;
    OregonCacheRead(base,h,4u);
    if(h[0]<1u) return 0u;
    uint16_t rel=(uint16_t)h[2] | ((uint16_t)h[3]<<8);
    if(rel>=length) return 0u;
    m->base=base; m->length=length; m->track_start=rel; m->pos=rel;
    m->remain_q8=0u; m->valid=1u;
    return mecc_music_load_note(m);
}

static void mecc_music_tick(MeccMusicState *m){
    if(!m->valid) return;
    if(m->remain_q8>MECC_MUSIC_FRAME_Q8){
        m->remain_q8=(uint16_t)(m->remain_q8-MECC_MUSIC_FRAME_Q8);
    }else if(!mecc_music_load_note(m)){
        m->valid=0u;
    }
}

static void wait_space_or_start_music(uint16_t base,uint16_t length){
    MeccMusicState music={0};
    uint8_t have_music=mecc_music_start(&music,base,length);
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(have_music) mecc_music_tick(&music);
        if(in.key==KB_SPACE || in.key==KB_ENTER ||
           (in.joy_edge&(BTN_A|BTN_START))) break;
    }
    OregonAudioStopTone();
}

static uint16_t cached_u16(uint16_t base,uint16_t off){
    uint8_t b[2];
    OregonCacheRead((uint16_t)(base+off),b,2u);
    return (uint16_t)(b[0] | ((uint16_t)b[1]<<8));
}

/* Decode the ordinary bitmap subtype used by PRAIRIE.IMA wagon frames and
 * horizon strip directly from the packrom-appended runtime cache.  The IMA
 * bitmap stream is column-major like the original Apple-II IMAGE routine. */
static uint8_t draw_cached_ima_bitmap(uint16_t ima_offset,uint16_t ima_length,
                                      uint8_t image_index,uint8_t byte_x,uint8_t dst_y){
    uint16_t count=cached_u16(ima_offset,0u);
    if(image_index>=count) return 0u;
    uint16_t rec=(uint16_t)(cached_u16(ima_offset,(uint16_t)(2u+2u*image_index))&0x7fffu);
    if(!rec || rec+4u>=ima_length) return 0u;

    uint8_t wh[2];
    OregonCacheRead((uint16_t)(ima_offset+rec),wh,2u);
    uint8_t wb=wh[0], h=wh[1];
    if(!wb || !h || wb>40u || h>A2HGR_HEIGHT) return 0u;

    CachedPckReader r={(uint16_t)(ima_offset+rec+2u),(uint16_t)(ima_length-rec-2u),0,0,0,{0}};
    uint8_t token,a,b;
    uint16_t emitted=0u;
    uint8_t xb=0u, yy=0u;
    while(cached_pck_get(&r,&token)){
        if(token==0xc0u) return emitted==(uint16_t)wb*h;
        uint8_t n=(uint8_t)((token&0x3fu)+1u);
        uint8_t op=(uint8_t)(token>>6);
        if(op && !cached_pck_get(&r,&a)) return 0u;
        if(op>=2u && !cached_pck_get(&r,&b)) return 0u;
        while(n--){
            uint8_t count=op>=2u?2u:1u;
            if(!op && !cached_pck_get(&r,&a)) return 0u;
            do{
                if(emitted>=(uint16_t)wb*h) return 0u;
                if((uint8_t)(byte_x+xb)<A2HGR_BYTES_PER_ROW && (uint16_t)dst_y+yy<A2HGR_HEIGHT)
                    SpiRamWriteU8(A2HgrFramebufferBank(),
                        (uint16_t)(A2HgrFramebufferAddress()+((uint16_t)dst_y+yy)*A2HGR_BYTES_PER_ROW+byte_x+xb),a);
                emitted++; yy++; if(yy>=h){ yy=0u; xb++; }
                if(op>=2u){uint8_t swap=a;a=b;b=swap;}
            }while(--count);
        }
    }
    return 0u;
}

static void draw_prairie_bitmap(uint8_t index,uint8_t byte_x,uint8_t y){
    (void)draw_cached_ima_bitmap(OTCACHE_PRAIRIE_IMA_OFFSET,OTCACHE_PRAIRIE_IMA_LENGTH,
                                 index,byte_x,y);
}


static uint16_t occupation_cash_dollars(uint8_t occupation){
    if(occupation==1u) return 1600u;
    if(occupation==2u) return 800u;
    return 400u;
}

static void print_money_value(uint8_t x, uint8_t y, uint16_t dollars){
    char buf[12];
    buf[0]='$';
    if(dollars>=1000u){
        buf[1]=(char)('0'+(dollars/1000u)%10u);
        buf[2]=(char)('0'+(dollars/100u)%10u);
        buf[3]=(char)('0'+(dollars/10u)%10u);
        buf[4]=(char)('0'+(dollars%10u));
        buf[5]='.'; buf[6]='0'; buf[7]='0'; buf[8]=0;
    }else{
        uint8_t idx=1;
        if(dollars>=100u) buf[idx++]=(char)('0'+(dollars/100u)%10u);
        buf[idx++]=(char)('0'+(dollars/10u)%10u);
        buf[idx++]=(char)('0'+(dollars%10u));
        buf[idx++]='.'; buf[idx++]='0'; buf[idx++]='0'; buf[idx]=0;
    }
    OregonUiPrint(x,y,buf,0);
}

static void draw_supply_overlay_box(void){
    draw_frame_box(3,84,34,58);
}

static void draw_topten_headings(void){
    /* MENU2005 uses solid white BOX regions with inverse text. */
    OregonUiFillByteRect(5,20,6,14,0x7f);
    OregonUiFillByteRect(18,20,8,14,0x7f);
    OregonUiFillByteRect(31,20,8,14,0x7f);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_899E24B8A8_OFFSET);
}

static void draw_topten_row_field(uint8_t row, uint8_t field){
    char value[35];
    char *text=value;
    if(field==1u){ value[0]=' '; value[1]=' '; text+=2; }
    if(!OregonHighScoreReadField(row,field,text,33u)) return;
    uint8_t y=(uint8_t)(40u + row*13u);
    if(field==1u){
        /* MENU 2010 uses RIGHT$("  "+points,4), including its truncation. */
        uint8_t len=0;
        while(value[len]) len++;
        OregonUiPrint(21,y,value+(len>4u?len-4u:0u),0);
    }else{
        OregonUiPrint(field==0u?1u:28u,y,value,0);
    }
}

static void build_top_ten_progress(uint8_t progress, uint8_t with_prompt){
    begin_rebuild();
    OregonUiClear();
    OregonUiDrawTopTenTitle(4);
    draw_topten_headings();
    for(uint8_t r=0;r<10;r++){
        uint8_t shown=(progress>(uint8_t)(r*3u)) ? (uint8_t)(progress-r*3u) : 0u;
        if(shown>3) shown=3;
        for(uint8_t f=0; f<shown; f++) draw_topten_row_field(r,f);
    }
    if(with_prompt){
        draw_frame_box(2,160,34,30);
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_47102F73B4_OFFSET);
    }
    end_rebuild();
}

static void draw_prompt_cursor(uint8_t on){
    uint8_t raw=on ? 0x55u : 0x00u;
    OregonUiFillByteRect(30,177,1,8,raw);
}

static uint8_t top_ten_yesno_prompt(void){
    uint16_t old=ReadJoypad(0);
    uint8_t blink=1, counter=0;
    draw_prompt_cursor(blink);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        if(++counter>=12){
            counter=0;
            blink^=1u;
            draw_prompt_cursor(blink);
        }
        if(key=='y' || key=='Y' || (e&(BTN_A|BTN_START))) return 1;
        if(key=='n' || key=='N' || key==KB_ESC || (e&BTN_B)) return 0;
    }
}

static void build_points_page_1(void){
    begin_rebuild();
    OregonUiClear();

    /* MENU 2200-2210, matched to the captured Apple-II screen. */

    /* MENU2207: white-filled inverse headings, not black dialog interiors. */
    OregonUiFillByteRect(1,81,11,22,0x7f);
    OregonUiFillByteRect(21,81,13,22,0x7f);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_952F9525E5_OFFSET);
    end_rebuild();
}

static void build_points_page_2(void){
    begin_rebuild();
    OregonUiClear();

    /* MENU 2220-2225.  The title remains conceptually the same section title
     * while the text/table area is cleared for the resources page. */

    OregonUiFillByteRect(1,65,15,22,0x7f);
    OregonUiFillByteRect(23,65,13,22,0x7f);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_1E139A8942_OFFSET);
    end_rebuild();
}

static void build_points_page_3(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_49C665E590_OFFSET);
    end_rebuild();
}

static void show_points_earned(void){
    build_points_page_1(); if(!page_continue_or_back()) return;
    build_points_page_2(); if(!page_continue_or_back()) return;
    build_points_page_3(); wait_continue_or_back();
}

static void show_top_ten(void){
    build_top_ten_progress(0,0);
    WaitVsync(6);
    for(uint8_t p=1;p<=30;p++){
        build_top_ten_progress(p,0);
        WaitVsync(2);
    }
    build_top_ten_progress(30,1);
    if(top_ten_yesno_prompt()) show_points_earned();
}

static void show_occupation_difference(void){
    begin_rebuild();
    OregonUiClear();
    draw_ui_line_set(OTBLOB_UI_LINES_OCC_DIFF_OFFSET);
    end_rebuild();
    wait_continue_or_back();
}

static uint16_t occupation_choice_x(void){
    return (uint16_t)(35u + OregonUiMeccTextWidthC(OTSTR_B7AB111C65,2));
}

static void build_occupation_menu(uint8_t choice){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_3F976BE1AD_OFFSET);
    put_choice_digit(occupation_choice_x(),156,choice);
    draw_menu_cursor_box((uint16_t)(occupation_choice_x()+OregonUiMeccTextWidthC(OTSTR_B6589FC6AB,2)),156,1);
    OregonUiDrawFlourish(176);
    end_rebuild();
}


#define OREGON_PARTY_COUNT 5u
#define OREGON_NAME_MAX 9u
#define party_names (oregon_party.names)

/* Original MENU line 29000. The Apple II code randomly distributes these ten
 * defaults, then replaces N$(0) with the wagon leader and leaves the others as
 * suggestions when Return is pressed. */
static const char default_party_names[10][6] PROGMEM={
    "Zeke","Jed","Anna","Mary","Joey","Beth","John","Sara","Henry","Emily"
};

/* Original INP filter at MENU line 500 accepts A-Z, a-z, space, apostrophe,
 * period and hyphen. The leading space is intentionally selectable. */
static const char name_chars[] PROGMEM=
    " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'.-";
#define OREGON_NAME_CHAR_COUNT ((uint8_t)(sizeof(name_chars)-1u))

static uint8_t name_len(const char *s){
    uint8_t n=0;
    while(n<OREGON_NAME_MAX && s[n]) n++;
    return n;
}

static void copy_default_name(char *dst,uint8_t index){
    for(uint8_t i=0;i<6u;i++){
        char c=(char)pgm_read_byte(&default_party_names[index][i]);
        dst[i]=c;
        if(!c) return;
    }
    dst[OREGON_NAME_MAX]=0;
}

static void seed_party_defaults(void){
    uint8_t order[10];
    OregonPartyRandomReset(&oregon_party);
    for(uint8_t i=0;i<10u;i++)order[i]=255u;
    /* MENU 6000/6010 consumes ten draws and probes occupied slots forward. */
    for(uint8_t i=0;i<10u;i++){
        uint8_t slot=(uint8_t)OregonPartyRandomRange(&oregon_party,10u);
        while(order[slot]!=255u){if(++slot==10u)slot=0;}
        order[slot]=i;
    }
    for(uint8_t i=0;i<OREGON_PARTY_COUNT;i++)copy_default_name(party_names[i],order[i]);
    party_names[0][0]=0;
}

static char selected_name_char(uint8_t sel){
    return (char)pgm_read_byte(name_chars+sel);
}

static uint8_t keyboard_name_char_allowed(uint8_t key){
    if((key>='A' && key<='Z') || (key>='a' && key<='z')) return 1;
    return key==' ' || key=='\'' || key=='.' || key=='-';
}

static void draw_leader_scene(void){
    /* MENU6015: DFT7 still selects FIRST.IMA; IMAGE numbers are one-based. */
    (void)draw_cached_ima_bitmap(OTCACHE_FIRST_IMA_OFFSET,OTCACHE_FIRST_IMA_LENGTH,0u,1u,0u);
}

static void build_name_editor(uint8_t member,uint8_t sel,const char *name,uint8_t mandatory){
    begin_rebuild();
    OregonUiClear();
    if(member==0u){
        draw_leader_scene();
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_B0C9171382_OFFSET);
        OregonUiPrint(0,124,name,0);
        OregonUiPutChar((uint8_t)name_len(name),124,'_',0);
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_A9BF92EA90_OFFSET);
        (void)sel;
    }else{
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_27A482A2B8_OFFSET);
        OregonUiMeccPutChar(189,52,(uint8_t)('1'+member),2,0);

        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_123_OFFSET);
        OregonUiMeccPrint(78,82,name,2,0);
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_124_OFFSET);
        char ch=selected_name_char(sel);
        if(ch==' ') draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_125_OFFSET);
        else OregonUiMeccPutChar(112,106,(uint8_t)ch,2,1);

        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_25462D53A6_OFFSET);
    }
    if(mandatory && name[0]==0) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_112_OFFSET);
    end_rebuild();
}


static uint8_t edit_party_name(uint8_t member,uint8_t mandatory){
    char old_name[OREGON_NAME_MAX+1u];
    for(uint8_t i=0;i<=OREGON_NAME_MAX;i++) old_name[i]=party_names[member][i];
    uint8_t len=name_len(party_names[member]);
    uint8_t sel=1u; /* A */
    if(len){
        char last=party_names[member][len-1u];
        for(uint8_t i=0;i<OREGON_NAME_CHAR_COUNT;i++){
            if(selected_name_char(i)==last){ sel=i; break; }
        }
    }
    uint16_t old=ReadJoypad(0);
    build_name_editor(member,sel,party_names[member],mandatory);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        uint8_t changed=0;

        /* Native keyboard path: this is the original MENU line-500 character
         * set, with Return/Backspace/Escape mapped directly. */
        if(keyboard_name_char_allowed(key)){
            if(len<OREGON_NAME_MAX){
                party_names[member][len++]=(char)key;
                party_names[member][len]=0;
                changed=1;
            }
        }else if(key==KB_BCKSP || key==KB_DEL){
            if(len){ party_names[member][--len]=0; changed=1; }
        }else if(key==KB_ESC){
            for(uint8_t i=0;i<=OREGON_NAME_MAX;i++) party_names[member][i]=old_name[i];
            return 0;
        }else if(key==KB_ENTER){
            if(!mandatory || len) return 1;
            changed=1;
        }

        /* Joypad-only editor remains available in parallel. */
        if(e&BTN_LEFT){ sel=(sel==0u)?(OREGON_NAME_CHAR_COUNT-1u):(uint8_t)(sel-1u); changed=1; }
        if(e&BTN_RIGHT){ sel=(uint8_t)(sel+1u); if(sel>=OREGON_NAME_CHAR_COUNT) sel=0u; changed=1; }
        if(e&BTN_UP){ sel=(uint8_t)((sel+OREGON_NAME_CHAR_COUNT-13u)%OREGON_NAME_CHAR_COUNT); changed=1; }
        if(e&BTN_DOWN){ sel=(uint8_t)((sel+13u)%OREGON_NAME_CHAR_COUNT); changed=1; }
        if(e&BTN_A){
            if(len<OREGON_NAME_MAX){
                party_names[member][len++]=selected_name_char(sel);
                party_names[member][len]=0;
                changed=1;
            }
        }
        if(e&BTN_B){
            if(len){ party_names[member][--len]=0; changed=1; }
        }
        if(e&BTN_SELECT){
            for(uint8_t i=0;i<=OREGON_NAME_MAX;i++) party_names[member][i]=old_name[i];
            return 0;
        }
        if(e&BTN_START){
            if(!mandatory || len) return 1;
            changed=1;
        }
        if(changed) build_name_editor(member,sel,party_names[member],mandatory);
    }
}

static void draw_party_name_list(void){
    for(uint8_t i=0;i<OREGON_PARTY_COUNT;i++){
        uint8_t y=(uint8_t)(124u+i*10u);
        OregonUiPutChar(0,y,(uint8_t)('1'+i),0);
        OregonUiPrintC(1,y,OTSTR_94C67DA09E,0);
        OregonUiPrint(3,y,party_names[i],0);
    }
}

static void build_party_names(uint8_t selected,uint8_t confirming){
    begin_rebuild();
    OregonUiClear();
    draw_leader_scene();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_66B58B0055_OFFSET);
    draw_party_name_list();

    if(confirming){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_83FBE7A69E_OFFSET);
    }else{
        /* Editing-list mode is only used as a joypad convenience after the
         * initial one-by-one entry. The Apple-II flow itself uses the dedicated
         * Change-which-name prompt below. */
        if(selected<OREGON_PARTY_COUNT) OregonUiPutChar(0,(uint8_t)(124u+selected*10u),'>',0);
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_AE29F239B0_OFFSET);
    }
    end_rebuild();
}

static void build_change_name_prompt(uint8_t selected,uint8_t have_selection){
    begin_rebuild();
    OregonUiClear();
    draw_leader_scene();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_66B58B0055_OFFSET);
    draw_party_name_list();
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_75_OFFSET);
    if(have_selection){
        OregonUiPutChar(19,176,(uint8_t)('1'+selected),0);
        OregonUiFillByteRect(20,176,1,8,0x55u);
    }else{
        OregonUiFillByteRect(19,176,1,8,0x55u);
    }
    end_rebuild();
}


static uint8_t enter_other_party_names(void){
    uint8_t selected=0u;
    uint16_t old=ReadJoypad(0);
    build_party_names(selected,0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        if(key==KB_ESC || (e&BTN_SELECT)) return 0;
        if(key==KB_UP || (e&BTN_UP)){
            selected=(selected==0u)?4u:(uint8_t)(selected-1u);
            build_party_names(selected,0);
        }
        if(key==KB_DOWN || (e&BTN_DOWN)){
            selected=(selected==4u)?0u:(uint8_t)(selected+1u);
            build_party_names(selected,0);
        }
        if(key>='1' && key<='5'){
            selected=(uint8_t)(key-'1');
            edit_party_name(selected,0);
            old=ReadJoypad(0);
            build_party_names(selected,0);
        }else if(e&BTN_A){
            edit_party_name(selected,0);
            old=ReadJoypad(0);
            build_party_names(selected,0);
        }
        if(key==KB_ENTER || (e&BTN_START)) return 1;
    }
}

static void copy_party_name(char *dst,const char *src){
    for(uint8_t i=0;i<=OREGON_NAME_MAX;i++){
        dst[i]=src[i];
        if(!src[i]) break;
    }
}

static void build_inline_name_change(uint8_t member,uint8_t sel){
    begin_rebuild();
    OregonUiClear();
    draw_leader_scene();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_66B58B0055_OFFSET);

    for(uint8_t i=0;i<OREGON_PARTY_COUNT;i++){
        uint8_t y=(uint8_t)(124u+i*10u);
        OregonUiPutChar(0,y,(uint8_t)('1'+i),0);
        OregonUiPrintC(1,y,OTSTR_94C67DA09E,0);
        OregonUiPrint(3,y,party_names[i],0);
        if(i==member){
            uint8_t len=name_len(party_names[i]);
            OregonUiFillByteRect((uint8_t)(3u+len),y,1,8,0x55u);
        }
    }

    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_75_OFFSET);
    OregonUiPutChar(19,176,(uint8_t)('1'+member),0);

    /* Uzebox-only joypad affordance. Keyboard entry remains visually identical
     * to the Apple-II CEL + INP behavior in the selected name slot. */
    char ch=selected_name_char(sel);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_76_OFFSET);
    if(ch==' ') draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_77_OFFSET);
    else OregonUiPutChar(29,176,(uint8_t)ch,0);
    end_rebuild();
}

static void change_one_party_name(uint8_t member){
    char saved[OREGON_NAME_MAX+1u];
    copy_party_name(saved,party_names[member]);

    /* MENU 6041: CEL erases only the chosen name slot, then GOSUB 500 leaves
     * the input cursor in that same slot. An empty Return restores the old name. */
    party_names[member][0]=0;
    uint8_t len=0u;
    uint8_t sel=1u; /* A */
    uint16_t old=ReadJoypad(0);
    build_inline_name_change(member,sel);

    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        uint8_t changed=0u;

        if(keyboard_name_char_allowed(key)){
            if(len<OREGON_NAME_MAX){
                party_names[member][len++]=(char)key;
                party_names[member][len]=0;
                changed=1u;
            }
        }else if(key==KB_BCKSP || key==KB_DEL){
            if(len){ party_names[member][--len]=0; changed=1u; }
        }else if(key==KB_ENTER){
            if(!len) copy_party_name(party_names[member],saved);
            return;
        }else if(key==KB_ESC){
            copy_party_name(party_names[member],saved);
            return;
        }

        if(e&BTN_LEFT){
            sel=(sel==0u)?(OREGON_NAME_CHAR_COUNT-1u):(uint8_t)(sel-1u);
            changed=1u;
        }
        if(e&BTN_RIGHT){
            sel=(uint8_t)(sel+1u);
            if(sel>=OREGON_NAME_CHAR_COUNT) sel=0u;
            changed=1u;
        }
        if(e&BTN_UP){
            sel=(uint8_t)((sel+OREGON_NAME_CHAR_COUNT-13u)%OREGON_NAME_CHAR_COUNT);
            changed=1u;
        }
        if(e&BTN_DOWN){
            sel=(uint8_t)((sel+13u)%OREGON_NAME_CHAR_COUNT);
            changed=1u;
        }
        if(e&BTN_A){
            if(len<OREGON_NAME_MAX){
                party_names[member][len++]=selected_name_char(sel);
                party_names[member][len]=0;
                changed=1u;
            }
        }
        if(e&BTN_B){
            if(len){ party_names[member][--len]=0; changed=1u; }
        }
        if(e&BTN_START){
            if(!len) copy_party_name(party_names[member],saved);
            return;
        }
        if(e&BTN_SELECT){
            copy_party_name(party_names[member],saved);
            return;
        }

        if(changed) build_inline_name_change(member,sel);
    }
}


static uint8_t choose_name_to_change(void){
    uint8_t selected=0u;
    uint8_t have_selection=0u;
    uint16_t old=ReadJoypad(0);
    build_change_name_prompt(selected,have_selection);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;

        if(key>='1' && key<='5'){
            selected=(uint8_t)(key-'1');
            change_one_party_name(selected);
            return 1;
        }
        if(key==KB_UP || (e&BTN_UP)){
            selected=have_selection?((selected==0u)?4u:(uint8_t)(selected-1u)):4u;
            have_selection=1u;
            build_change_name_prompt(selected,have_selection);
        }
        if(key==KB_DOWN || (e&BTN_DOWN)){
            selected=have_selection?((selected==4u)?0u:(uint8_t)(selected+1u)):0u;
            have_selection=1u;
            build_change_name_prompt(selected,have_selection);
        }
        if((key==KB_ENTER || (e&BTN_START)) && have_selection){
            change_one_party_name(selected);
            return 1;
        }
        /* B/ESC returns to the yes/no confirmation without altering a name. */
        if(key==KB_ESC || (e&BTN_B)) return 0;
    }
}


static uint8_t confirm_party_names(void){
    uint16_t old=ReadJoypad(0);
    build_party_names(0u,1u);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;

        if(key==KB_ENTER || key=='y' || key=='Y' || (e&BTN_START)) return 1;

        if(key=='n' || key=='N' || key==KB_ESC || (e&BTN_B)){
            choose_name_to_change();
            old=ReadJoypad(0);
            build_party_names(0u,1u);
        }
    }
}


static void show_going_back_1848(uint8_t occupation){
    begin_rebuild();
    draw_l0_background();
    draw_frame_box(6,160,28,20);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_126_OFFSET);
    *debug_port1=occupation;
    end_rebuild();
    WaitVsync(120);
}


static void build_month_menu(uint8_t choice){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_F119E7D2D1_OFFSET);
    OregonUiPutChar(22,166,(uint8_t)('0'+choice),0);
    OregonUiPutChar(23,166,'_',0);
    OregonUiDrawFlourish(176);
    end_rebuild();
}

static void show_month_advice(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_4F4903009D_OFFSET);
    end_rebuild();
    wait_space_or_start();
}


static void draw_matt_figure(void){
    (void)draw_cached_ima_bitmap(OTCACHE_FIRST_IMA_OFFSET,OTCACHE_FIRST_IMA_LENGTH,3u,0u,50u);
}

static void build_matt_intro(uint8_t page){
    begin_rebuild();
    OregonUiClear();
    draw_matt_figure();
    draw_ui_line_set(page ? OTBLOB_UI_LINES_MATT1_OFFSET : OTBLOB_UI_LINES_MATT0_OFFSET);
    /* Original SPACE footer begins below Matt's final row181. */
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_113_OFFSET);
    end_rebuild();
}

static void draw_store_rule(uint8_t y){
    /* BUY SUPPLIES3000 BOX color1: keep green across seven-bit byte edges. */
    for(uint8_t x=7;x<39u;x++)
        OregonUiFillByteRect(x,y,1u,2u,(x&1u)?0x55u:0x2au);
}

static uint16_t month_name(uint8_t month_choice){
    switch(month_choice){
        case 1: return OTSTR_433632EA5C;
        case 2: return OTSTR_A0393902DB;
        case 3: return OTSTR_C94F479833;
        case 4: return OTSTR_A9DB906761;
        default:return OTSTR_DF97A42549;
    }
}

typedef struct StorePurchaseState{
    uint8_t ox_yokes;
    uint16_t food_pounds;
    uint8_t clothing_sets;
    uint8_t ammo_boxes;
    uint8_t spare_parts[3];
} StorePurchaseState;

static StorePurchaseState store_purchase;

/* Money is stored in exact five-cent units.  Every original store price,
 * including the 25% fort markups on 20-cent food, is a multiple of $0.05.
 * $1600 == 32000 units, so the entire original economy fits in uint16_t and
 * avoids expensive 32-bit AVR arithmetic without changing any price. */
typedef uint16_t OregonMoney;
#define MONEY_PER_DOLLAR 20u
#define MONEY_FROM_DOLLARS(v) ((OregonMoney)((v)*MONEY_PER_DOLLAR))

static OregonMoney store_item_cost_money(uint8_t item){
    if(item==1u) return (OregonMoney)store_purchase.ox_yokes*800u;       /* $40/yoke */
    if(item==2u) return (OregonMoney)store_purchase.food_pounds*4u;      /* $0.20/lb */
    if(item==3u) return (OregonMoney)store_purchase.clothing_sets*200u;  /* $10/set */
    if(item==4u) return (OregonMoney)store_purchase.ammo_boxes*40u;      /* $2/box */
    return (OregonMoney)(store_purchase.spare_parts[0]+store_purchase.spare_parts[1]+
                         store_purchase.spare_parts[2])*200u;
}

static OregonMoney store_total_money(void){
    OregonMoney v=0u;
    for(uint8_t i=1u;i<=5u;i++) v=(OregonMoney)(v+store_item_cost_money(i));
    return v;
}

static uint8_t inverse_numbers;
static void print_uint_value(uint8_t x,uint8_t y,uint16_t v){
    char b[6]; uint8_t n=0;
    if(v==0u){ b[n++]='0'; }
    else{
        char r[5]; uint8_t rn=0;
        while(v && rn<5u){ r[rn++]=(char)('0'+(v%10u)); v/=10u; }
        while(rn) b[n++]=r[--rn];
    }
    b[n]=0; OregonUiPrint(x,y,b,inverse_numbers);
}

static uint8_t uint_digits(uint16_t v){
    if(v>=1000u) return 4u;
    if(v>=100u) return 3u;
    if(v>=10u) return 2u;
    return 1u;
}

/* Tiny formatter used instead of printf/snprintf. Pulling AVR printf into this
 * 64 KiB target costs several KiB of flash for only a handful of prompts. */
static uint8_t text_append(char *dst,uint8_t pos,uint8_t cap,const char *src){
    if(!cap) return 0u;
    while(*src && pos<(uint8_t)(cap-1u)) dst[pos++]=*src++;
    dst[pos]=0;
    return pos;
}

static uint8_t text_append_u16(char *dst,uint8_t pos,uint8_t cap,uint16_t v){
    char rev[5]; uint8_t n=0u;
    if(v==0u){ if(pos<(uint8_t)(cap-1u)) dst[pos++]='0'; dst[pos]=0; return pos; }
    while(v && n<sizeof(rev)){ rev[n++]=(char)('0'+(v%10u)); v/=10u; }
    while(n && pos<(uint8_t)(cap-1u)) dst[pos++]=rev[--n];
    dst[pos]=0;
    return pos;
}

static void money_text(char *b,uint8_t cap,OregonMoney money,uint8_t dollar_sign){
    uint8_t n=0u;
    uint16_t dollars=(uint16_t)(money/MONEY_PER_DOLLAR);
    uint8_t cents=(uint8_t)((money%MONEY_PER_DOLLAR)*5u);
    if(dollar_sign && n<(uint8_t)(cap-1u)) b[n++]='$';
    n=text_append_u16(b,n,cap,dollars);
    if(n<(uint8_t)(cap-1u)) b[n++]='.';
    if(n<(uint8_t)(cap-1u)) b[n++]=(char)('0'+cents/10u);
    if(n<(uint8_t)(cap-1u)) b[n++]=(char)('0'+cents%10u);
    b[n]=0;
}

static void print_money(uint8_t x,uint8_t y,OregonMoney money){
    char b[10];
    money_text(b,sizeof(b),money,1u);
    OregonUiPrint(x,y,b,0);
}

static void draw_store_header(void){
    draw_matt_figure();
    draw_store_rule(5);
    draw_store_rule(47);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_FC91CE8B27_OFFSET);
}

static void draw_bill_so_far(OregonMoney money){
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_78_OFFSET);
    print_money(22,184,money);
}

static void build_general_store(uint8_t occupation,uint8_t month_choice,uint8_t selected,uint8_t change_mode){
    OregonMoney cash=MONEY_FROM_DOLLARS(occupation_cash_dollars(occupation));
    begin_rebuild();
    OregonUiClear();
    draw_store_header();
    draw_store_rule(100);

    OregonUiPrintC(23,32,month_name(month_choice),0);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_CBBA69C493_OFFSET);
    for(uint8_t i=0;i<5u;i++){
        uint8_t y=(uint8_t)(54u+i*10u);
        if(selected==(uint8_t)(i+1u)) OregonUiPutChar(9,y,'>',0);
        print_money(30,y,store_item_cost_money((uint8_t)(i+1u)));
    }

    print_money(30,107,store_total_money());
    print_money(28,136,cash);
    if(change_mode) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_79_OFFSET);
    else draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_80_OFFSET);
    OregonUiPutChar(25,163,'_',0);
    end_rebuild();
}

static void draw_quantity(uint8_t x,uint8_t y,uint16_t value,uint8_t have_value){
    if(have_value){
        print_uint_value(x,y,value);
        OregonUiPutChar((uint8_t)(x+uint_digits(value)),y,'_',0);
    }else OregonUiPutChar(x,y,'_',0);
}

static void build_purchase_screen(uint8_t item,uint8_t part,uint16_t value,uint8_t have_value,OregonMoney base_bill){
    begin_rebuild();
    OregonUiClear();
    draw_store_header();
    if(item==1u){
        draw_ui_line_set(OTBLOB_UI_LINES_PURCHASE_OX_OFFSET);
        draw_quantity(15,111,value,have_value);
        OregonUiBlitLinearRowsC(22,140,OREGON_OX_HGR_BYTE_W,OREGON_OX_HGR_HEIGHT,OTBLOB_OREGON_OX_HGR_OFFSET,1);
    }else if(item==2u){
        OregonUiBlitLinearRowsC(21,140,9,36,OTBLOB_STORE_FOOD_OFFSET,0);
        draw_ui_line_set(OTBLOB_UI_LINES_PURCHASE_FOOD_OFFSET);
        draw_quantity(19,130,value,have_value);
    }else if(item==3u){
        OregonUiBlitLinearRowsC(20,140,14,23,OTBLOB_STORE_CLOTH_OFFSET,0);
        draw_ui_line_set(OTBLOB_UI_LINES_PURCHASE_CLOTH_OFFSET);
        draw_quantity(19,127,value,have_value);
    }else if(item==4u){
        OregonUiBlitLinearRowsC(21,140,12,36,OTBLOB_STORE_AMMO_OFFSET,0);
        draw_ui_line_set(OTBLOB_UI_LINES_PURCHASE_AMMO_OFFSET);
        draw_quantity(19,118,value,have_value);
    }else{
        draw_ui_line_set(OTBLOB_UI_LINES_PURCHASE_PARTS_OFFSET);
        if(part==0u) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_81_OFFSET);
        else if(part==1u) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_82_OFFSET);
        else draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_83_OFFSET);
        draw_quantity(31,124,value,have_value);
        OregonUiBlitLinearRowsC(22,137,OREGON_WHEEL_HGR_BYTE_W,OREGON_WHEEL_HGR_HEIGHT,OTBLOB_OREGON_WHEEL_HGR_OFFSET,1);
    }
    draw_bill_so_far(base_bill);
    end_rebuild();
}

static void show_capacity_warning(uint8_t item,uint8_t part){
    begin_rebuild();
    OregonUiClear();
    draw_store_header();
    if(item==2u){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_D9E27C2583_OFFSET);
    }else{
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_84_OFFSET);
        if(part==0u) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_85_OFFSET);
        else if(part==1u) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_86_OFFSET);
        else draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_87_OFFSET);
    }
    page_footer();
    end_rebuild();
    wait_space_or_start();
}

static uint8_t edit_quantity(uint8_t item,uint8_t part,uint16_t cap,uint8_t max_digits,OregonMoney base_bill,uint16_t *out){
    uint16_t value=0; uint8_t digits=0;
    uint16_t old=ReadJoypad(0);
    build_purchase_screen(item,part,value,0,base_bill);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint8_t key=in.key; uint16_t e=in.joy_edge;
        uint8_t changed=0;
        if(key==KB_ESC || (e&BTN_B)) return 0;
        if(key>='0' && key<='9'){
            uint8_t d=(uint8_t)(key-'0');
            if(digits<max_digits){ value=(uint16_t)(value*10u+d); digits++; changed=1; }
        }else if(key==KB_BCKSP || key==KB_DEL){
            if(digits){ value/=10u; digits--; changed=1; }
        }else if(key==KB_UP || (e&BTN_UP)){
            if(value<cap) value++;
            digits=uint_digits(value);
            changed=1;
        }else if(key==KB_DOWN || (e&BTN_DOWN)){
            if(value) value--;
            digits=uint_digits(value);
            changed=1;
        }else if(key==KB_RIGHT || (e&BTN_RIGHT)){
            if(value+10u<=cap) value=(uint16_t)(value+10u); else value=cap;
            digits=uint_digits(value); changed=1;
        }else if(key==KB_LEFT || (e&BTN_LEFT)){
            value=(value>=10u)?(uint16_t)(value-10u):0u; digits=uint_digits(value); changed=1;
        }
        if(changed) build_purchase_screen(item,part,value,digits!=0u,base_bill);
        if(key==KB_ENTER || (e&BTN_START)){
            if(value>cap){ show_capacity_warning(item,part); value=0;digits=0;build_purchase_screen(item,part,0,0,base_bill); continue; }
            *out=value; return 1;
        }
    }
}

static void purchase_item(uint8_t item){
    OregonMoney base_bill=store_total_money()-store_item_cost_money(item);
    uint16_t value;
    if(item==1u){
        if(edit_quantity(1u,0u,9u,1u,base_bill,&value)) store_purchase.ox_yokes=(uint8_t)value;
    }else if(item==2u){
        if(edit_quantity(2u,0u,2000u,4u,base_bill,&value)) store_purchase.food_pounds=value;
    }else if(item==3u){
        if(edit_quantity(3u,0u,99u,2u,base_bill,&value)) store_purchase.clothing_sets=(uint8_t)value;
    }else if(item==4u){
        if(edit_quantity(4u,0u,99u,2u,base_bill,&value)) store_purchase.ammo_boxes=(uint8_t)value;
    }else{
        uint8_t parts[3]={store_purchase.spare_parts[0],store_purchase.spare_parts[1],store_purchase.spare_parts[2]};
        for(uint8_t p=0;p<3u;p++){
            if(!edit_quantity(5u,p,3u,1u,base_bill,&value)) return;
            parts[p]=(uint8_t)value;
        }
        for(uint8_t p=0;p<3u;p++) store_purchase.spare_parts[p]=parts[p];
    }
}

static void build_store_message_screen(uint8_t occupation,uint8_t month_choice,
                                     const char *l1,const char *l2,const char *l3,
                                     const char *l4,const char *l5){
    build_general_store(occupation,month_choice,0,1);
    begin_rebuild();
    /* Preserve the already-drawn store screen and add the lower message box. */
    draw_frame_box(8,122,30,48);
    if(l1) OregonUiPrint(10,129,l1,0);
    if(l2) OregonUiPrint(10,139,l2,0);
    if(l3) OregonUiPrint(10,149,l3,0);
    if(l4) OregonUiPrint(10,159,l4,0);
    if(l5) OregonUiPrint(10,169,l5,0);
    page_footer();
    end_rebuild();
}

static void show_overbudget_message(uint8_t occupation,uint8_t month_choice){
    char total[12], cash[12];
    money_text(total,sizeof(total),store_total_money(),1u);
    money_text(cash,sizeof(cash),MONEY_FROM_DOLLARS(occupation_cash_dollars(occupation)),1u);
    char l2[32],l3[32]; uint8_t p=0u;
    p=text_append(l2,p,sizeof(l2),"of "); p=text_append(l2,p,sizeof(l2),total);
    (void)text_append(l2,p,sizeof(l2),".  But I see that");
    p=0u; p=text_append(l3,p,sizeof(l3),"you only have "); p=text_append(l3,p,sizeof(l3),cash);
    (void)text_append(l3,p,sizeof(l3),".");
    build_store_message_screen(occupation,month_choice,"Okay, that comes to a total",l2,l3,"We'd better go over the","list again.");
    wait_space_or_start();
}

static void show_need_oxen_message(uint8_t occupation,uint8_t month_choice){
    build_store_message_screen(occupation,month_choice,
        "Don't forget, you'll need", "oxen to pull your wagon.", 0,0,0);
    wait_space_or_start();
}

static void show_ready_to_start(void){
    begin_rebuild();
    OregonUiClear();
    draw_matt_figure();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_59F97B2724_OFFSET);
    end_rebuild();
    wait_space_or_start();
}

static void show_loading_wagon(void){
    begin_rebuild();
    draw_l0_background();
    end_rebuild();
    WaitVsync(20);
    begin_rebuild();
    draw_l0_background();
    draw_frame_box(6,160,28,20);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_127_OFFSET);
    end_rebuild();
    WaitVsync(90);
}

static void show_independence_start(uint8_t month_choice){
    begin_rebuild();
    draw_l0_background();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_1671E688AC_OFFSET);
    OregonUiPrintCenteredC(174,month_name(month_choice),1);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_EDA1DEC7F8_OFFSET);
    end_rebuild();
    wait_space_or_start_music(OTCACHE_MS0_BIN_OFFSET,OTCACHE_MS0_BIN_LENGTH);
}

#define trail_pace (oregon_party.pace)    /* 0 steady, 1 strenuous, 2 grueling */
#define trail_rations (oregon_party.rations) /* 0 filling, 1 meager, 2 bare bones */
#define trail_month (oregon_party.month)   /* actual calendar month, March == 3 */
#define trail_day (oregon_party.day)

/* TRADE.LIB resource order: oxen, clothing, bullets, wheel, axle, tongue, food. */
#define trail_items (oregon_party.items)
#define trail_money (oregon_party.money)
#define trail_landmark (oregon_party.landmark)     /* Independence == LM 0 */
#define trail_talk_variant (oregon_party.talk) /* TALK.LIB A: 0..2 */
#define trail_rng_state (oregon_party.rng)
#define trail_party_alive_mask (oregon_party.alive)
#define trail_river_crossed (oregon_party.crossed)
/* VAR.BIN scalar AR starts at 3.0.  Keep it in Q8.8.  The full weather model
 * will eventually feed rainfall into this; for now each simulated day applies
 * the original .9 carry-over term so river conditions change while waiting. */
#define trail_ar_q8 (oregon_party.ar_q8)
#define trail_leg_remaining (oregon_party.leg_remaining)
#define trail_miles_traveled (oregon_party.miles)
#define trail_leg_prompt_shown (oregon_party.leg_prompt)
#define trail_route_index (oregon_party.route)
#define trail_next_landmark (oregon_party.next_landmark)
#define trail_leg_md (oregon_party.leg_md)

/* Exact VAR.BIN LM() route table.  Rows are [distance, MD, next landmark].
 * LM$ points at these rows; South Pass and the Blue Mountains have a second
 * route choice, matching the original trail-divide prompts. */
/* Dependency table: trail_route_distance[19]. */
/* Dependency table: trail_route_md[19]. */
/* Dependency table: trail_route_next[19]. */
/* Dependency table: trail_primary_route[18]. */

/* Dependency table: trail_secondary_route[18]. */

static uint16_t trail_route_distance_get(uint8_t r){return cached_text_lookup(OTBLOB_TRAIL_ROUTE_DISTANCE_OFFSET,r);}
static uint8_t trail_route_md_get(uint8_t r){return cached_text_lookup(OTBLOB_TRAIL_ROUTE_MD_OFFSET,r);}
static uint8_t trail_route_next_get(uint8_t r){return cached_text_lookup(OTBLOB_TRAIL_ROUTE_NEXT_OFFSET,r);}
static uint8_t trail_primary_route_get(uint8_t r){return cached_text_lookup(OTBLOB_TRAIL_PRIMARY_ROUTE_OFFSET,r);}
static uint8_t trail_secondary_route_get(uint8_t r){return cached_text_lookup(OTBLOB_TRAIL_SECONDARY_ROUTE_OFFSET,r);}

static uint16_t trail_landmark_name(uint8_t lm){
    /* Dependency-resident TEXT_LOOKUP_0 (names). */
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_0_OFFSET,lm<18u?lm:17u);
}

static uint16_t trail_landmark_display_name(uint8_t lm){
    switch(lm){
        case 1:return OTSTR_6BAB5B8F6C;
        case 2:return OTSTR_A432B024CE;
        case 12:return OTSTR_FAA24D1E2E;
        case 14:return OTSTR_CF6AEB0121;
        case 17:return OTSTR_7DD1830298;
        default:return trail_landmark_name(lm);
    }
}
static uint8_t trail_landmark_kind(uint8_t lm){
    /* LM$(lm,1): 2=river, 1=fort/store, 0=other. */
    if(lm==1u||lm==2u||lm==9u||lm==12u) return 2u;
    if(lm==3u||lm==5u||lm==8u||lm==11u||lm==13u||lm==15u) return 1u;
    return 0u;
}

static void trail_inventory_from_store(uint8_t occupation){
    OregonMoney cash=MONEY_FROM_DOLLARS(occupation_cash_dollars(occupation));
    OregonMoney total=store_total_money();
    trail_items[0]=(uint16_t)store_purchase.ox_yokes*2u;
    trail_items[1]=store_purchase.clothing_sets;
    trail_items[2]=(uint16_t)store_purchase.ammo_boxes*20u;
    trail_items[3]=store_purchase.spare_parts[0];
    trail_items[4]=store_purchase.spare_parts[1];
    trail_items[5]=store_purchase.spare_parts[2];
    trail_items[6]=store_purchase.food_pounds;
    trail_money=(total<=cash)?(OregonMoney)(cash-total):0u;
}

static uint16_t trail_pace_name(void){
    if(trail_pace==1u) return OTSTR_27CA613863;
    if(trail_pace==2u) return OTSTR_844B3FC683;
    return OTSTR_0C69E7AAEB;
}

static uint16_t trail_rations_name(void){
    if(trail_rations==1u) return OTSTR_17877E0EBE;
    if(trail_rations==2u) return OTSTR_F72DB7EBD7;
    return OTSTR_AF2E186371;
}

static uint16_t trail_month_name(void){
    /* Dependency-resident TEXT_LOOKUP_1 (names). */
    uint8_t i=trail_month;if(!i || i>12u)i=12u;
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_1_OFFSET,i-1u);
}
static void trail_advance_one_day(void){
    OregonDailyAdvance(&oregon_party,1u,0u);
}

static void draw_trail_date_mode(uint8_t y,uint8_t inverse){
    uint8_t len=0u;
    uint16_t m=trail_month_name();
    char month[12]; OregonUiCopyC(month,sizeof(month),m);
    while(month[len]) len++;
    uint8_t day_digits=(trail_day>=10u)?2u:1u;
    uint8_t total=(uint8_t)(len+1u+day_digits+6u);
    uint8_t x=(total<40u)?(uint8_t)((40u-total)/2u):0u;
    OregonUiPrintC(x,y,m,inverse);
    x=(uint8_t)(x+len);
    OregonUiPutChar(x++,y,' ',inverse);
    if(trail_day>=10u) OregonUiPutChar(x++,y,(uint8_t)('0'+trail_day/10u),inverse);
    OregonUiPutChar(x++,y,(uint8_t)('0'+trail_day%10u),inverse);
    OregonUiPutChar(x++,y,',',inverse); OregonUiPutChar(x++,y,' ',inverse);
    for(uint16_t place=1000u;place;place/=10u)
        OregonUiPutChar(x++,y,(uint8_t)('0'+(oregon_party.year/place)%10u),inverse);
}

static void draw_trail_date(uint8_t y){ draw_trail_date_mode(y,0u); }

static uint16_t trail_weather_name(void){
    /* Dependency-resident TEXT_LOOKUP_2 (names). */
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_2_OFFSET,OregonDailyWeather(&oregon_party));
}
static uint16_t trail_health_name(void){
    /* Dependency-resident TEXT_LOOKUP_3 (names). */
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_3_OFFSET,oregon_party.health/35u);
}

static uint16_t trail_location_name(void){ return trail_landmark_display_name(trail_landmark); }

static uint8_t trail_is_between_landmarks(void){
    return OregonDailyTravelRemaining(&oregon_party);
}

static uint8_t trail_command_count(void){
    if(trail_is_between_landmarks()) return 8u; /* option 8 becomes Hunt for food */
    return (trail_landmark_kind(trail_landmark)==1u)?9u:8u;
}

static void build_trail_command_screen(uint8_t month_choice,uint8_t choice,uint8_t have_choice){
    (void)month_choice;
    begin_rebuild();
    OregonUiClear();
    OregonUiPrintCenteredC(5,trail_location_name(),0);
    draw_trail_date(15);

    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_69F26E7DA2_OFFSET);
    OregonUiPrintC(11,38,trail_weather_name(),1);
    OregonUiPrintC(10,48,trail_health_name(),1);
    OregonUiPrintC(8,58,trail_pace_name(),1);
    OregonUiPrintC(11,68,trail_rations_name(),1);

    if(trail_is_between_landmarks()) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_88_OFFSET);
    else draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_89_OFFSET);
    if(!trail_is_between_landmarks() && trail_landmark_kind(trail_landmark)==1u)
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_90_OFFSET);
    if(have_choice) OregonUiPutChar(22,181,(uint8_t)('0'+choice),0);
    OregonUiPutChar((uint8_t)(22u+(have_choice?1u:0u)),181,'_',0);
    end_rebuild();
}

static void draw_trail_supplies_body(uint8_t with_money){
    draw_ui_line_set(OTBLOB_UI_LINES_TRAIL_SUPPLIES_STATIC_OFFSET);
    OregonUiBlitLinearRowsC(2,50,OREGON_OX_HGR_BYTE_W,OREGON_OX_HGR_HEIGHT,OTBLOB_OREGON_OX_HGR_OFFSET,1);
    OregonUiBlitLinearRowsC(3,98,OREGON_WHEEL_HGR_BYTE_W,OREGON_WHEEL_HGR_HEIGHT,OTBLOB_OREGON_WHEEL_HGR_OFFSET,1);
    for(uint8_t item=0;item<7u;item++){
        uint16_t quantity=trail_items[item];
        if(!item)quantity+=!!(oregon_party.simulation_flags&OREGON_OX_HALF);
        print_uint_value(item==2u || item==6u?31u:33u,(uint8_t)(32u+10u*item),quantity);
    }
    if(with_money){ draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_91_OFFSET); print_money(29,102,trail_money); }
}

static void show_trail_supplies(uint8_t occupation){
    (void)occupation;
    begin_rebuild();
    OregonUiClear();
    draw_trail_supplies_body(1u);
    page_footer();
    end_rebuild();
    wait_space_or_start();
}

static void show_trail_map(void){
    begin_rebuild();
    draw_m0_map();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_07C0B305CC_OFFSET);
    end_rebuild();
    wait_space_or_start();
}

static void show_pace_meanings(void){
    begin_rebuild();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_9190C446AD_OFFSET);
    end_rebuild();
    wait_space_or_start();
}


static void build_change_pace(uint8_t choice,uint8_t have_choice){
    begin_rebuild();
    OregonUiClear();
    OregonUiDrawFlourish(5);
    draw_ui_line_set(OTBLOB_UI_LINES_CHANGE_PACE_STATIC_OFFSET);
    OregonUiPrintC(20,52,trail_pace_name(),0);
    OregonUiPrintC((uint8_t)(20u + (trail_pace==1u?9u:(trail_pace==2u?8u:6u))),52,OTSTR_295C738D45,0);
    if(have_choice) OregonUiPutChar(25,162,(uint8_t)('0'+choice),0);
    OregonUiPutChar((uint8_t)(25u+(have_choice?1u:0u)),162,'_',0);
    OregonUiDrawFlourish(176);
    end_rebuild();
}

static __attribute__((noinline)) void change_pace_menu(void){
    uint8_t choice=1u,have=0u;
    uint16_t old=ReadJoypad(0);
    build_change_pace(choice,have);
    for(;;){
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(key==KB_ESC || (e&BTN_B)) return;
        if(menu_selection(in,&choice,&have,4))build_change_pace(choice,have);
        if(key==KB_ENTER || (e&BTN_START)){
            if(!have){ choice=(uint8_t)(trail_pace+1u); have=1u; }
            if(choice==4u){ show_pace_meanings(); build_change_pace(choice,1u); old=ReadJoypad(0); }
            else { trail_pace=(uint8_t)(choice-1u); OregonDailyRefreshFactors(&oregon_party,0); return; }
        }
    }
}

static void build_change_rations(uint8_t choice,uint8_t have_choice){
    begin_rebuild();
    OregonUiClear();
    OregonUiDrawFlourish(5);
    draw_ui_line_set(OTBLOB_UI_LINES_CHANGE_RATIONS_STATIC_OFFSET);
    OregonUiMeccPrintC(163,38,trail_rations_name(),1,0);
    {
        uint16_t w=OregonUiMeccTextWidthC(trail_rations_name(),1);
        OregonUiMeccPrintC((uint16_t)(163u+w),38,OTSTR_295C738D45,1,0);
    }



    if(have_choice) OregonUiMeccPutChar(177,171,(uint8_t)('0'+choice),1,0);
    OregonUiMeccPutChar((uint16_t)(177u+(have_choice?7u:0u)),171,'_',1,0);
    OregonUiDrawFlourish(181);
    end_rebuild();
}


static __attribute__((noinline)) void change_rations_menu(void){
    uint8_t choice=1u,have=0u;
    uint16_t old=ReadJoypad(0);
    build_change_rations(choice,have);
    for(;;){
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(key==KB_ESC || (e&BTN_B)) return;
        if(menu_selection(in,&choice,&have,3))build_change_rations(choice,have);
        if(key==KB_ENTER || (e&BTN_START)){
            if(have) trail_rations=(uint8_t)(choice-1u);
            OregonDailyRefreshFactors(&oregon_party,0);
            return;
        }
    }
}

static void draw_rest_overlay(uint8_t days,uint8_t have_value){
    draw_frame_box(6,68,29,30);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_60722557F2_OFFSET);
    if(have_value) OregonUiPutChar(22,85,(uint8_t)('0'+days),0);
    OregonUiPutChar((uint8_t)(22u+(have_value?1u:0u)),85,'_',0);
}

static __attribute__((noinline)) void rest_days_menu(uint8_t month_choice){
    uint8_t days=0u,have=0u;
    uint16_t old=ReadJoypad(0);
    build_trail_command_screen(month_choice,6u,1u);
    begin_rebuild();
    draw_rest_overlay(days,have);
    end_rebuild();

    for(;;){
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(key==KB_ESC || (e&BTN_B)) return;
        if(key>='0' && key<='9'){
            days=(uint8_t)(key-'0'); have=1u;
            build_trail_command_screen(month_choice,6u,1u);
            begin_rebuild(); draw_rest_overlay(days,have); end_rebuild();
        }else if(key==KB_UP || (e&BTN_UP)){
            days=have?(uint8_t)((days==9u)?0u:days+1u):1u; have=1u;
            build_trail_command_screen(month_choice,6u,1u);
            begin_rebuild(); draw_rest_overlay(days,have); end_rebuild();
        }else if(key==KB_DOWN || (e&BTN_DOWN)){
            days=have?(uint8_t)((days==0u)?9u:days-1u):9u; have=1u;
            build_trail_command_screen(month_choice,6u,1u);
            begin_rebuild(); draw_rest_overlay(days,have); end_rebuild();
        }
        if(key==KB_ENTER || (e&BTN_START)){
            if(!have || days==0u) return;
            for(uint8_t d=0u; d<days && oregon_party.alive; d++){
                trail_advance_one_day();
                build_trail_command_screen(month_choice,6u,1u);
                WaitVsync(10);
            }
            return;
        }
    }
}

static uint16_t trade_item_name(uint8_t item,uint16_t count){
    /* Dependency-resident TEXT_LOOKUP_4 (names). */
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_4_OFFSET,(item<7u?item:6u)*2u+(count==1u));
}

/* Resident online exchange. EEPROM work stays in foreground with rendering
 * disabled; the vsync callback only moves bounded network packets. */
volatile uint8_t oregon_exchange_view;
static void show_online_trade(void){
    OregonExchange *x=&oregon_exchange;
    uint16_t old=ReadJoypad(0),retry=0;
    uint8_t row=5,dirty=1,cancel=0,proposed=0,digits=0,error=0;
    if(x->phase==OT_EX_DONE){
        memset(x,0,sizeof(*x));x->peer=oregon_online.peer;
        x->give=2;x->take=6;x->give_count=x->take_count=20;
        x->phase=OT_EX_REVIEW;
    }else if(x->id)row=6;
    for(;;){
        OregonExchangeReply reply;
        if(OregonOnlineExchangeReceive(&reply) && reply.id && reply.peer && reply.peer!=65535u &&
           reply.give<7 && reply.take<7 && reply.give!=reply.take && reply.give_count && reply.take_count){
            if(!x->id && reply.decision==0){
                x->id=reply.id;x->peer=reply.peer;x->give=reply.give;x->take=reply.take;
                x->give_count=reply.give_count;x->take_count=reply.take_count;row=6;dirty=1;
            }
            if(x->id==reply.id && x->peer==reply.peer && memcmp(&x->give,&reply.give,6)==0){
                if(x->phase==OT_EX_REVIEW && reply.decision!=0){x->phase=OT_EX_DONE;break;}
                if(x->phase==OT_EX_CONFIRMED || x->phase==OT_EX_APPLIED){
                    begin_rebuild();
                    uint8_t ok=OregonExchangeDecision(x,&oregon_party,reply.decision);
                    if(ok && x->phase==OT_EX_APPLIED && (reply.flags&4u) && OregonExchangeClear())x->phase=OT_EX_DONE;
                    end_rebuild();dirty=1;
                    if(x->phase==OT_EX_DONE)break;
                }
            }
        }
        if(dirty){
            begin_rebuild();OregonUiClear();
            draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_114_OFFSET);
            draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_92_OFFSET);print_uint_value(12,25,x->peer);
            if(x->peer==oregon_online.peer)OregonUiPrint(20,25,(const char*)oregon_online.name,0);
            for(uint8_t i=0;i<2;i++){
                const uint8_t *term=(const uint8_t*)&x->give+3u*i;
                uint16_t count;memcpy(&count,term+1,2);
                uint8_t y=48+34*i;
                OregonUiPrintC(2,y,i?OTSTR_EX_TAKE:OTSTR_EX_GIVE,0);
                OregonUiPrintC(15,y,trade_item_name(*term,count),row==1u+2u*i);
                print_uint_value(5,y+14,count);if(row==2u+2u*i)OregonUiPutChar(3,y+14,'>',0);
            }
            uint8_t locked=x->phase==OT_EX_CONFIRMED || x->phase==OT_EX_APPLIED;
            OregonUiPrintC(2,120,locked?OTSTR_EX_WAIT:(x->id?OTSTR_EX_CONFIRM:OTSTR_EX_PROPOSE),row==5);
            OregonUiPrintC(2,134,locked?OTSTR_EX_CANCEL_REQUEST:OTSTR_EX_CANCEL,row==6);
            OregonUiPrintCenteredC(156,error?OTSTR_EX_INVALID:(locked?OTSTR_EX_LOCK:OTSTR_EX_EDIT),0);
            OregonUiPrintCenteredC(178,oregon_online.status==OREGON_NET_CONNECTED?OTSTR_NET_ON:OTSTR_NET_WAIT,0);
            end_rebuild();oregon_exchange_view=locked?(x->phase==OT_EX_APPLIED?4:3):(x->id?2:1);dirty=0;
        }
        /* Retry the same immutable ID. Never infer abort from a timeout. */
        if(!retry){
            uint8_t body[10],op=8,n=0;
            memcpy(body,&x->id,4);
            if(x->id){
                op=x->phase==OT_EX_APPLIED?7:(cancel?6:(x->phase==OT_EX_CONFIRMED?4:5));n=4;
                if(op==4){memcpy(body+4,&x->give,6);n=10;}
            }else if(proposed){
                op=3;n=8;memcpy(body,&x->peer,2);memcpy(body+2,&x->give,6);
            }
            if(OregonOnlineExchangeSend(op,body,n))retry=60;
        }else retry--;
        OregonInputEvent in=wait_input(&old);uint8_t k=in.key;uint16_t e=in.joy_edge;
        uint8_t locked=x->phase==OT_EX_CONFIRMED || x->phase==OT_EX_APPLIED;
        if(k==KB_ESC || (e&BTN_B) || ((k==KB_ENTER || (e&BTN_START)) && row==6)){
            if(!locked){if(x->id)OregonOnlineExchangeSend(6,(const uint8_t*)&x->id,4);x->phase=OT_EX_DONE;break;}
            if(x->phase==OT_EX_CONFIRMED){cancel=1;retry=0;dirty=1;}
        }
        if(locked)continue;
        if(k==KB_UP || (e&BTN_UP)){row=row==(x->id?5:1)?6:row-1;dirty=1;digits=0;}
        if(k==KB_DOWN || (e&BTN_DOWN)){row=row==6?(x->id?5:1):row+1;dirty=1;digits=0;}
        if(!x->id && !proposed && row<=4){
            int8_t direction=(k==KB_RIGHT || (e&BTN_RIGHT))?1:((k==KB_LEFT || (e&BTN_LEFT))?-1:0);
            uint8_t *field=(uint8_t*)&x->give+(row<=2?0:3)+((row&1u)?0:1);
            uint16_t value=*field;if(!(row&1u))memcpy(&value,field,2);
            if(k>='0' && k<='9' && !(row&1u)){
                if(!digits)value=0;
                if(value<=999u)value=value*10u+(k-'0');digits=1;dirty=1;
            }else if(direction){value=direction>0?(value<((row&1u)?6u:9999u)?value+1u:value):(value?value-1u:0u);dirty=1;}
            if(row&1u)*field=value;else memcpy(field,&value,2);

        }
        if((k==KB_ENTER || (e&(BTN_A|BTN_START)) || (x->id && (k=='y'||k=='Y'))) && row==5){
            if(x->id){
                begin_rebuild();error=!OregonExchangeConfirm(x,&oregon_party);end_rebuild();
                if(!error){retry=0;row=6;}
            }else if(x->peer && x->give!=x->take && x->give_count && x->take_count){proposed=1;retry=0;}
            dirty=1;
        }
    }
    oregon_exchange_view=0;
}

static void draw_trade_quantity_text(uint8_t x,uint8_t y,uint16_t count,uint8_t item){
    print_uint_value(x,y,count);
    uint8_t d=uint_digits(count);
    OregonUiPrintC((uint8_t)(x+d+1u),y,trade_item_name(item,count),0);
}

static uint8_t trade_yes_no(void){
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(in.key=='y'||in.key=='Y'||in.key==KB_ENTER||(in.joy_edge&BTN_START)) return 1u;
        if(in.key=='n'||in.key=='N'||in.key==KB_ESC||(in.joy_edge&BTN_B)) return 0u;
    }
}

static void show_trade_message(uint16_t a,uint16_t b){
    begin_rebuild(); OregonUiClear(); draw_trail_supplies_body(0u);
    if(a) OregonUiPrintCenteredC(154,a,0);
    if(b) OregonUiPrintCenteredC(164,b,0);
    page_footer(); end_rebuild(); wait_space_or_start();
}

/* Debugger observability; never exposed as game-facing text. */
OregonTradeOffer oregon_trade_offer;
volatile uint8_t oregon_trade_view;
static __attribute__((noinline)) void attempt_trade(void){
    OregonTradePrepare(&oregon_party,&oregon_trade_offer);
    OregonTradeOffer *o=&oregon_trade_offer;
    if(o->status==OT_TRADE_UNAVAILABLE){
        begin_rebuild();OregonUiClear();draw_trail_supplies_body(0u);
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_2C8B7C0271_OFFSET);end_rebuild();oregon_trade_view=1u;wait_space_or_start();
        oregon_trade_view=0u;return;
    }
    begin_rebuild();OregonUiClear();draw_trail_supplies_body(0u);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_6196D5EEAD_OFFSET);
    draw_trade_quantity_text(7,152,o->give_count,o->give_item);
    OregonUiPutChar(38,152,'.',0);
    if(o->status==OT_TRADE_INSUFFICIENT){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_20D39233A7_OFFSET);end_rebuild();oregon_trade_view=2u;wait_space_or_start();
        oregon_trade_view=0u;return;
    }
    OregonUiPrintC(1,164,o->female?OTSTR_B2A03BF05D:OTSTR_53A417796C,0);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_93_OFFSET);
    draw_trade_quantity_text(20,164,o->receive_count,o->receive_item);draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_A379931E8D_OFFSET);
    end_rebuild();oregon_trade_view=3u;
    if(trade_yes_no()) OregonTradeAccept(&oregon_party,o);
    oregon_trade_view=0u;
}

static char talk_record[257];

static uint8_t load_talk_record(uint8_t landmark,uint8_t variant,char **speaker,char **quote){
    uint16_t base,local;
    if(landmark<5u){ base=OTCACHE_OREGON1_SEQ_OFFSET; local=landmark; }
    else { base=OTCACHE_OREGON2_SEQ_OFFSET; local=(uint16_t)(landmark-5u); }
    uint32_t rec=(uint32_t)base + (uint32_t)local*768ul + (uint32_t)(variant%3u)*256ul;
    if(rec+256ul>OTCACHE_TOTAL_BYTES) return 0u;
    OregonCacheRead((uint16_t)rec,talk_record,256u); talk_record[256]=0;
    char *p=talk_record;
    while(*p && *p!='\r') p++;
    if(*p!='\r') return 0u;
    *p++=0; *speaker=talk_record; *quote=p;
    while(*p && *p!='\r') p++;
    *p=0;
    return 1u;
}

static void talk_to_people(void){
    char *speaker,*quote;
    if(!load_talk_record(trail_landmark,trail_talk_variant,&speaker,&quote)){
        show_trade_message(OTSTR_B48C6A4F5B,OTSTR_3254A76F92); return;
    }
    begin_rebuild();
    OregonUiClear(); OregonUiDrawFlourish(5);
    OregonUiPrint(4,35,speaker,0);
    { uint8_t n=0; while(speaker[n] && n<30u) n++; OregonUiPrintC((uint8_t)(4u+n),35,OTSTR_A83B9EF95A,0); }
    OregonUiPutChar(4,55,'"',0);
    OregonUiPrintWrapped(5,55,32,quote,10);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_00D76B1DFA_OFFSET);
    end_rebuild(); wait_space_or_start();
}

static void shift_horizon_right_one(void){
    uint8_t row[A2HGR_BYTES_PER_ROW];
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    for(uint8_t y=13u;y<29u;y++){
        uint16_t addr=(uint16_t)(base+(uint16_t)y*A2HGR_BYTES_PER_ROW);
        SpiRamReadInto(bank,addr,row,A2HGR_BYTES_PER_ROW);
        uint8_t last=row[A2HGR_BYTES_PER_ROW-1u];
        for(uint8_t x=A2HGR_BYTES_PER_ROW-1u;x>0u;x--) row[x]=row[x-1u];
        row[0]=last;
        SpiRamWriteFrom(bank,addr,row,A2HGR_BYTES_PER_ROW);
    }
}

static void draw_travel_status_panel(uint8_t active_prompt){
    OregonUiFillByteRect(0,111,40,10,0x00u);
    if(active_prompt) draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_115_OFFSET);

    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_FDDFB61EA2_OFFSET);
    {
        uint16_t m=trail_month_name(); char mn[12]; uint8_t ml=0u;
        OregonUiCopyC(mn,sizeof(mn),m); while(mn[ml]) ml++;
        uint8_t x=18u; OregonUiPrintC(x,126,m,1); x=(uint8_t)(x+ml); OregonUiPutChar(x++,126,' ',1);
        if(trail_day>=10u) OregonUiPutChar(x++,126,(uint8_t)('0'+trail_day/10u),1);
        OregonUiPutChar(x++,126,(uint8_t)('0'+trail_day%10u),1);
        OregonUiPutChar(x++,126,',',1); OregonUiPutChar(x++,126,' ',1);
        for(uint16_t place=1000u;place;place/=10u)
            OregonUiPutChar(x++,126,(uint8_t)('0'+(oregon_party.year/place)%10u),1);
    }
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_94_OFFSET); OregonUiPrintC(18,136,trail_weather_name(),1);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_95_OFFSET); OregonUiPrintC(18,146,trail_health_name(),1);
    inverse_numbers=1u; /* OREGON TRAIL315/320: the entire status panel is inverse. */
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_96_OFFSET); print_uint_value(18,156,trail_items[6]); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_DA94E81EC2_OFFSET); print_uint_value(20,166,(uint16_t)(trail_leg_remaining+(oregon_party.leg_frac>=128u))); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_44F48C2AD5_OFFSET); print_uint_value(20,176,(uint16_t)(trail_miles_traveled+(oregon_party.miles_frac>=128u))); draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_97_OFFSET);
    inverse_numbers=0u;
}

static void draw_wagon_frame(uint8_t frame){
    /* OREGON TRAIL312/3246: IMAGE at186,32, including the four-bit shift. */
    OregonUiBlitLinearRowsC(26,32,12,28,(uint16_t)(OTBLOB_PRAIRIE_WAGONS_OFFSET+(uint16_t)frame*336u),0);
}
static void build_travel_scene(uint8_t wagon_frame,uint8_t active_prompt){
    begin_rebuild();
    OregonUiClear();
    draw_prairie_bitmap(3u,0u,13u); /* PRAIRIE.IMA IMAGE 4: exact horizon */
    if(oregon_party.snow_q8>=256u) OregonUiFillByteRect(0,60,40,51,0x7fu);
    else OregonUiFillArtifactBand(60u,51u,(uint8_t)(trail_ar_q8<=51u),1u);
    draw_wagon_frame((uint8_t)(wagon_frame%3u));
    draw_travel_status_panel(active_prompt);
    end_rebuild();
}

static uint8_t append_cached(char *dst,uint8_t pos,uint8_t cap,uint16_t rel);
static void show_leg_distance(void){
    begin_rebuild();
    char from[36],to[36],msg[112]; uint8_t p=0u;
    OregonUiCopyC(from,sizeof(from),trail_landmark_name(trail_landmark));
    OregonUiCopyC(to,sizeof(to),trail_landmark_name(trail_next_landmark));
    p=append_cached(msg,p,sizeof(msg),OTSTR_6E9B4E1652); p=text_append(msg,p,sizeof(msg),from);
    p=append_cached(msg,p,sizeof(msg),OTSTR_AC21A83A4D); p=text_append_u16(msg,p,sizeof(msg),trail_leg_remaining);
    p=append_cached(msg,p,sizeof(msg),OTSTR_3D80F99865); p=text_append(msg,p,sizeof(msg),to);
    (void)append_cached(msg,p,sizeof(msg),OTSTR_3A52CE7809);
    build_travel_scene(0u,0u);
    begin_rebuild();
    draw_frame_box(4,62,32,49);
    OregonUiPrintWrapped(6,69,28,msg,10);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_EECD2F60A1_OFFSET);
    end_rebuild();
    wait_space_or_start();
}


static uint8_t travel_interrupt_requested(uint16_t *old){
    OregonInputEvent in=wait_input(old);
    if(in.key==KB_ENTER || in.key==KB_SPACE || (in.joy_edge&(BTN_START|BTN_A))) return 1u;
    return 0u;
}

static uint8_t animate_travel_day(uint16_t *old){
    /* The original cycles PRAIRIE.IMA IMAGE 1..3 while moving the prairie
     * strip. Keep the exact three wagon frames and a modest hardware-friendly
     * 24 animation steps per simulated day; raster blanking/resume adds fields. */
    for(uint8_t f=0u;f<24u;f++){
        begin_rebuild(); /* Sprite/scroll writes share SPI with the HGR ISR. */
        if((f&1u)==0u) shift_horizon_right_one();
        draw_wagon_frame((uint8_t)((f/3u)%3u));
        end_rebuild();
        if(travel_interrupt_requested(old)) return 1u;
    }
    return 0u;
}

static void trail_consume_one_day(void){
    OregonDailyAdvance(&oregon_party,1u,0u);
}

static void show_hunting_instructions(void){
    /* HUNT.LIB50010 IMAGE1: restore the original inverse key-panel bitmap.
     * Remaining geometry/rifle illustration differences stay in A027. */
    begin_rebuild();
    OregonUiClear();
    draw_ui_line_set(OTBLOB_UI_LINES_HUNT_INSTR_OFFSET);
    (void)draw_cached_ima_bitmap(OTCACHE_OREGON_IMA_OFFSET,OTCACHE_OREGON_IMA_LENGTH,0u,4u,78u);
    /* Uzebox-only control mapping; tracked under A003/A027. */
    page_footer();
    end_rebuild();
    wait_space_or_start();
}

static void show_hunting_result(uint16_t raw_meat_score){
    /* HUNT.LIB 50011: Applesoft relational true is 1. Small raw scores
     * are retained; all other scores are halved before carrying limits. */
    uint16_t meat=(raw_meat_score<3u)?raw_meat_score
                                      :(uint16_t)(raw_meat_score/2u);
    uint16_t original_meat=meat;
    uint8_t wagon_full=0u;
    uint8_t limited_capacity=0u;
    uint8_t carry_limited=0u;

    if(meat && trail_items[6]>=2000u){
        meat=0u;
        wagon_full=1u;
    }else if(meat && (uint32_t)trail_items[6]+meat>2000ul){
        meat=(uint16_t)(2000u-trail_items[6]);
        if(meat && meat<=100u) limited_capacity=1u;
    }
    if(meat>100u){ meat=100u; carry_limited=1u; }

    begin_rebuild();
    OregonUiClear();
    OregonUiDrawFlourish(5);

    if(original_meat){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_4CAFD6C659_OFFSET);
        print_uint_value(10,52,original_meat);
        OregonUiPrintC((uint8_t)(11u+uint_digits(original_meat)),52,
                       (original_meat==1u)?OTSTR_07D434B12D:OTSTR_A7F471F3CE,0);
    }
    if(wagon_full){
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_98_OFFSET);
    }else if(limited_capacity){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_4A765F1A70_OFFSET);
        print_uint_value(15,86,meat);
        OregonUiPrintC((uint8_t)(16u+uint_digits(meat)),86,OTSTR_E60FFF3E27,0);
    }else if(carry_limited){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_912DF8F9CE_OFFSET);
    }else if(!meat){
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_74A023E781_OFFSET);
    }

    if(meat) trail_items[6]=(uint16_t)(trail_items[6]+meat);
    OregonUiDrawFlourish(164);
    page_footer();
    end_rebuild();
    wait_space_or_start();
}

static void hunt_for_food(void){
    show_hunting_instructions();
    /* Hunting is repeatable: keep the engine resident and never reflash for it. */
    OregonHuntResult result;
    uint8_t lm=oregon_party.landmark;
    uint8_t region=(uint8_t)((lm>2u)+(lm>5u)+(lm>10u)+(lm>13u));
    uint8_t hunt_rng[6];
    OregonHuntRandomSeed(hunt_rng,oregon_party.random_state,GetVsyncCounter());
    OregonAudioStopTone();oregon_party.phase=OREGON_PHASE_HUNT;
    OregonHuntRun(oregon_party.items[2],(uint8_t)(lm>3u && lm<13u),
        (uint8_t)(lm>6u),(uint8_t)(lm<7u),1u,region,hunt_rng,&result);
    oregon_party.items[2]=result.bullets_left;
    oregon_party.hunt_raw_score=result.raw_meat_score;
    oregon_party.phase=OREGON_PHASE_HUNT_RETURN;
    show_hunting_result(result.raw_meat_score);
    trail_consume_one_day();if(oregon_party.alive)oregon_party.phase=OREGON_PHASE_TRAIL;
}

/* Original event notices; state changes and RNG order live in journey_events.c. */
volatile uint8_t oregon_event_kind;
/* Event text is data in the same UZE, leaving flash for resident hunting. */
static uint8_t append_cached(char *dst,uint8_t pos,uint8_t cap,uint16_t rel){
    uint8_t chunk[16];
    while(pos<cap-1u){
        OregonCacheRead((uint16_t)(OTCACHE_UZEBLOB_OFFSET+rel),chunk,sizeof(chunk));
        rel+=sizeof(chunk);
        for(uint8_t i=0;i<sizeof(chunk);i++){
            if(!chunk[i]){dst[pos]=0;return pos;}
            dst[pos++]=(char)chunk[i];
            if(pos==cap-1u){dst[pos]=0;return pos;}
        }
    }
    dst[pos]=0;return pos;
}
static void draw_grave(const OregonGrave *g){
    draw_cached_pck(OTCACHE_TS_PCK_OFFSET,OTCACHE_TS_PCK_LENGTH);
    OregonUiFillByteRect(8,62,22,45,0x7f);
    uint16_t width=OregonUiMeccTextWidthC(OTSTR_8FA82EC111,0);
    OregonUiMeccPrintC(131-width/2u,63,OTSTR_8FA82EC111,0,1);
    width=OregonUiMeccTextWidth(g->name,0);
    OregonUiMeccPrint(131-width/2u,72,g->name,0,1);
    OregonUiMeccPrint(56,90,g->epitaph,0,1);
}
volatile uint8_t oregon_grave_view;
static uint8_t visit_grave(uint8_t index){
    build_travel_scene(0,0);begin_rebuild();draw_frame_box(0,60,40,34);
    char text[100];OregonUiCopyC(text,sizeof(text),OTSTR_888DD43CC8);
    OregonUiPrintWrapped(2,65,36,text,10);end_rebuild();oregon_event_kind=OT_EVENT_GRAVE+1;oregon_grave_view=1;
    if(trade_yes_no()){
        OregonGrave g;begin_rebuild();OregonGraveRead(index>>1,index&1,&g);draw_grave(&g);
        end_rebuild();oregon_grave_view=2;wait_space_or_start();
    }
    build_travel_scene(0,0);oregon_event_kind=0;oregon_grave_view=0;return 0;
}

static uint8_t trail_event_notice(uint8_t kind,uint8_t subject,uint8_t value,const uint16_t *losses){
    if(kind==OT_EVENT_GRAVE)return visit_grave(subject);
    begin_rebuild(); /* Formatting reads resident text over the shared SPI bus. */
    char text[150]; uint8_t n=0; uint16_t message=OTSTR_DA39A3EE5E;
    /* Dependency-resident TEXT_LOOKUP_5 (illnesses). */
    /* Dependency-resident TEXT_LOOKUP_6 (parts). */
    switch(kind){
        case OT_EVENT_SNOW:message=OTSTR_BE3F8C2392;break;
        case OT_EVENT_SNAKEBITE:case OT_EVENT_ILLNESS:case OT_EVENT_INJURY:
            n=text_append(text,n,sizeof(text),oregon_party.names[subject]);
            n=append_cached(text,n,sizeof(text),OTSTR_B03676FF87);
            n=append_cached(text,n,sizeof(text),cached_text_lookup(OTBLOB_TEXT_LOOKUP_5_OFFSET,value));message=OTSTR_3A52CE7809;break;
        case OT_EVENT_DEATH:
            n=text_append(text,n,sizeof(text),oregon_party.names[subject]);message=OTSTR_EC8A1774FA;break;
        case OT_EVENT_FOOD:message=OTSTR_54DE9AFCA2;break;
        case OT_EVENT_THUNDER:message=OTSTR_C46F61DF7D;break;
        case OT_EVENT_BLIZZARD:message=OTSTR_F6E3C44FE2;break;
        case OT_EVENT_FOG:message=OTSTR_9E02EB01FE;break;
        case OT_EVENT_HAIL:message=OTSTR_76A7C22574;break;
        case OT_EVENT_REPAIR:
            n=append_cached(text,n,sizeof(text),OTSTR_3AE15FD98F);
            n=append_cached(text,n,sizeof(text),cached_text_lookup(OTBLOB_TEXT_LOOKUP_6_OFFSET,subject-3u));
            message=OTSTR_D8C2313B64;break;
        case OT_EVENT_REPAIRED:message=OTSTR_5F8E284C4B;break;
        case OT_EVENT_REPLACED:message=OTSTR_F9D689F61D;break;
        case OT_EVENT_NO_SPARE:message=OTSTR_381C7BEA93;break;
        case OT_EVENT_NO_OXEN:message=OTSTR_5EA51481D9;break;
        case OT_EVENT_OX_INJURED:message=OTSTR_89A1168CAF;break;
        case OT_EVENT_OX_DIED:message=OTSTR_B80A1BF76C;break;
        case OT_EVENT_LOSE_TRAIL:message=OTSTR_FCFF808C07;break;
        case OT_EVENT_WRONG_TRAIL:message=OTSTR_2E4D470BF8;break;
        case OT_EVENT_ROUGH:message=OTSTR_8D61F977CD;break;
        case OT_EVENT_IMPASSABLE:message=OTSTR_84E5BC0D9C;break;
        case OT_EVENT_FRUIT:message=OTSTR_3647114C04;break;
        case OT_EVENT_FIRE:message=OTSTR_BC2C217A96;break;
        case OT_EVENT_LOST:
            n=text_append(text,n,sizeof(text),oregon_party.names[subject]);message=OTSTR_571DAE27E3;break;
        case OT_EVENT_OX_WANDER:message=OTSTR_8DA4583166;break;
        case OT_EVENT_ABANDONED:message=OTSTR_2E3C03C9FB;break;
        case OT_EVENT_THIEF:message=OTSTR_586E865CAB;break;
        case OT_EVENT_BAD_WATER:message=OTSTR_17DD33EE41;break;
        case OT_EVENT_LITTLE_WATER:message=OTSTR_150A9EDBCC;break;
        case OT_EVENT_GRASS:message=OTSTR_6297C30B31;break;
    }
    n=append_cached(text,n,sizeof(text),message);
    if(kind>=OT_EVENT_REPAIRED && kind<=OT_EVENT_NO_SPARE){
        n=append_cached(text,n,sizeof(text),cached_text_lookup(OTBLOB_TEXT_LOOKUP_6_OFFSET,subject-3u));n=append_cached(text,n,sizeof(text),OTSTR_3A52CE7809);
    }
    if(value && (kind==OT_EVENT_SNOW || kind==OT_EVENT_THUNDER || kind==OT_EVENT_BLIZZARD ||
        kind==OT_EVENT_FOG || kind==OT_EVENT_LOSE_TRAIL || kind==OT_EVENT_WRONG_TRAIL ||
        kind==OT_EVENT_IMPASSABLE || kind==OT_EVENT_LOST || kind==OT_EVENT_OX_WANDER)){
        n=append_cached(text,n,sizeof(text),OTSTR_F6DE518377);
        n=text_append_u16(text,n,sizeof(text),value);
        append_cached(text,n,sizeof(text),value==1u?OTSTR_80EE8CA84C:OTSTR_E72D54A281);
    }
    build_travel_scene(0u,0u); begin_rebuild();
    draw_frame_box(2,58,36,losses?112u:52u);
    OregonUiPrintWrapped(3,65,34,text,10);
    if(losses){
        /* Dependency-resident TEXT_LOOKUP_7 (labels). */
        uint8_t y=98;
        for(uint8_t i=0;i<7u;i++) if(losses[i]){
            text[0]=0;n=text_append_u16(text,0,sizeof(text),losses[i]);
            n=append_cached(text,n,sizeof(text),OTSTR_B858CB2826);
            append_cached(text,n,sizeof(text),cached_text_lookup(OTBLOB_TEXT_LOOKUP_7_OFFSET,i));OregonUiPrint(4,y,text,0);y+=9;
        }
    }
    uint8_t hazard=kind>=OT_EVENT_BAD_WATER;
    if(!hazard && kind!=OT_EVENT_REPAIR){
        OregonUiFillByteRect(0,losses?170u:176u,40,losses?22u:16u,0);
        page_footer();
    }
    end_rebuild(); oregon_event_kind=(uint8_t)(kind+1u);
    uint8_t answer=0;
    if(kind==OT_EVENT_REPAIR){
        uint16_t old=ReadJoypad(0);
        for(;;){
            OregonInputEvent in=wait_input(&old);
            if(in.key=='Y'||in.key=='y'||(in.joy_edge&(BTN_A|BTN_START))){answer=1;break;}
            if(in.key=='N'||in.key=='n'||(in.joy_edge&BTN_B)) break;
        }
    }else if(!hazard && wait_space_or_start())answer=OREGON_NOTICE_RETURN;
    oregon_event_kind=0;return answer;
}

/* Offsets remain in the appended release payload; only these lookup records
 * are resident, keeping picture/music selection independent of flash writes. */
static uint8_t draw_landmark_pck(uint8_t lm){
    static const struct {uint32_t offset;uint16_t length;} scenes[17] PROGMEM={
        {OTDEP_L1_PCK_OFFSET,OTDEP_L1_PCK_LENGTH},
        {OTDEP_L2_PCK_OFFSET,OTDEP_L2_PCK_LENGTH},
        {OTDEP_L3_PCK_OFFSET,OTDEP_L3_PCK_LENGTH},
        {OTDEP_L4_PCK_OFFSET,OTDEP_L4_PCK_LENGTH},
        {OTDEP_L5_PCK_OFFSET,OTDEP_L5_PCK_LENGTH},
        {OTDEP_L6_PCK_OFFSET,OTDEP_L6_PCK_LENGTH},
        {OTDEP_L7_PCK_OFFSET,OTDEP_L7_PCK_LENGTH},
        {OTDEP_L8_PCK_OFFSET,OTDEP_L8_PCK_LENGTH},
        {OTDEP_L9_PCK_OFFSET,OTDEP_L9_PCK_LENGTH},
        {OTDEP_L10_PCK_OFFSET,OTDEP_L10_PCK_LENGTH},
        {OTDEP_L11_PCK_OFFSET,OTDEP_L11_PCK_LENGTH},
        {OTDEP_L12_PCK_OFFSET,OTDEP_L12_PCK_LENGTH},
        {OTDEP_L13_PCK_OFFSET,OTDEP_L13_PCK_LENGTH},
        {OTDEP_L14_PCK_OFFSET,OTDEP_L14_PCK_LENGTH},
        {OTDEP_L15_PCK_OFFSET,OTDEP_L15_PCK_LENGTH},
        {OTDEP_L16_PCK_OFFSET,OTDEP_L16_PCK_LENGTH},
        {OTDEP_L17_PCK_OFFSET,OTDEP_L17_PCK_LENGTH},
    };
    if(!lm || lm>17u)return 0;
    return draw_cold_pck(pgm_read_dword(&scenes[lm-1u].offset),pgm_read_word(&scenes[lm-1u].length));
}
static uint8_t landmark_music(uint8_t lm,uint16_t *off,uint16_t *len){
    static const uint16_t music[17][2] PROGMEM={
        {OTCACHE_MS1_BIN_OFFSET,OTCACHE_MS1_BIN_LENGTH},
        {OTCACHE_MS2_BIN_OFFSET,OTCACHE_MS2_BIN_LENGTH},
        {OTCACHE_MS3_BIN_OFFSET,OTCACHE_MS3_BIN_LENGTH},
        {OTCACHE_MS4_BIN_OFFSET,OTCACHE_MS4_BIN_LENGTH},
        {OTCACHE_MS5_BIN_OFFSET,OTCACHE_MS5_BIN_LENGTH},
        {OTCACHE_MS6_BIN_OFFSET,OTCACHE_MS6_BIN_LENGTH},
        {OTCACHE_MS7_BIN_OFFSET,OTCACHE_MS7_BIN_LENGTH},
        {OTCACHE_MS8_BIN_OFFSET,OTCACHE_MS8_BIN_LENGTH},
        {OTCACHE_MS9_BIN_OFFSET,OTCACHE_MS9_BIN_LENGTH},
        {OTCACHE_MS10_BIN_OFFSET,OTCACHE_MS10_BIN_LENGTH},
        {OTCACHE_MS11_BIN_OFFSET,OTCACHE_MS11_BIN_LENGTH},
        {OTCACHE_MS12_BIN_OFFSET,OTCACHE_MS12_BIN_LENGTH},
        {OTCACHE_MS13_BIN_OFFSET,OTCACHE_MS13_BIN_LENGTH},
        {OTCACHE_MS14_BIN_OFFSET,OTCACHE_MS14_BIN_LENGTH},
        {OTCACHE_MS15_BIN_OFFSET,OTCACHE_MS15_BIN_LENGTH},
        {OTCACHE_MS16_BIN_OFFSET,OTCACHE_MS16_BIN_LENGTH},
        {OTCACHE_MS17_BIN_OFFSET,OTCACHE_MS17_BIN_LENGTH},
    };
    if(!lm || lm>17u)return 0;
    *off=pgm_read_word(&music[lm-1u][0]);*len=pgm_read_word(&music[lm-1u][1]);return 1;
}

/* Debugger visibility: 0=inactive, 1=look-around prompt, 2=picture, 3=loading. */
volatile uint8_t oregon_landmark_view;
static uint8_t ask_landmark_lookaround(uint8_t lm){
    begin_rebuild();
    char name[36],msg[96]; uint8_t p=0u;
    OregonUiCopyC(name,sizeof(name),trail_landmark_name(lm));
    p=append_cached(msg,p,sizeof(msg),OTSTR_4344202A7D); p=text_append(msg,p,sizeof(msg),name);
    (void)append_cached(msg,p,sizeof(msg),OTSTR_9023A9A481);
    build_travel_scene(0u,0u);
    begin_rebuild();
    draw_frame_box(3,62,34,48);
    OregonUiPrintWrapped(5,69,30,msg,10);
    OregonUiPutChar(31,99,'_',0);
    end_rebuild();
    oregon_landmark_view=1u;
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(in.key=='y' || in.key=='Y' || in.key==KB_ENTER ||
           (in.joy_edge&(BTN_A|BTN_START))) return 1u;
        if(in.key=='n' || in.key=='N' || in.key==KB_ESC || (in.joy_edge&BTN_B)) return 0u;
    }
}

static void show_landmark_picture(uint8_t lm){
    uint16_t mo=0u,ml=0u;
    oregon_landmark_view=3u;
    begin_rebuild();
    if(!draw_landmark_pck(lm)){
        OregonUiClear();
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_116_OFFSET);
    }
    OregonUiFillByteRect(0,160,40,22,0x7fu);
    OregonUiPrintCenteredC(164,trail_landmark_display_name(lm),1);
    draw_trail_date_mode(174,1u);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_99AF853A57_OFFSET);
    end_rebuild();
    oregon_landmark_view=2u;
    if(landmark_music(lm,&mo,&ml)) wait_space_or_start_music(mo,ml);
    else wait_space_or_start();
    oregon_landmark_view=0u;
}

static void show_landmark_arrival(uint8_t lm){
    trail_talk_variant=(uint8_t)OregonPartyRandomRange(&oregon_party,3u);
    if(lm && ask_landmark_lookaround(lm)) show_landmark_picture(lm);
    oregon_landmark_view=0u;
}

typedef OregonRiverLoss RiverLossState;
volatile uint8_t oregon_river_view;

static uint8_t river_index_for_landmark(uint8_t lm){
    if(lm==1u) return 0u;
    if(lm==2u) return 1u;
    if(lm==9u) return 2u;
    if(lm==12u) return 3u;
    return 0xffu;
}

static uint8_t river_optional(uint8_t r){
    /* RC(*,5): 2=ferry, 1=Shoshoni guide, 0=no special option. */
    static const uint8_t v[4] PROGMEM={2u,0u,2u,1u};
    return pgm_read_byte(&v[r]);
}

static uint16_t river_depth_tenths(void){
    OregonRiverGeometry g; return OregonRiverMeasure(&oregon_party,&g)?g.depth_tenths:0;
}
static uint16_t river_width_feet(void){
    OregonRiverGeometry g; return OregonRiverMeasure(&oregon_party,&g)?g.width:0;
}

static void print_tenths(uint8_t x,uint8_t y,uint16_t v){
    print_uint_value(x,y,(uint16_t)(v/10u));
    uint8_t d=uint_digits((uint16_t)(v/10u));
    OregonUiPutChar((uint8_t)(x+d),y,'.',0);
    OregonUiPutChar((uint8_t)(x+d+1u),y,(uint8_t)('0'+v%10u),0);
}

static void build_river_intro(void){
    uint16_t depth=river_depth_tenths(),width=river_width_feet();
    begin_rebuild(); OregonUiClear(); OregonUiDrawFlourish(5);
    OregonUiPrintCenteredC(28,trail_landmark_display_name(trail_landmark),0);
    draw_trail_date(38);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_F222203E34_OFFSET);
    print_uint_value(22,88,width); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_32C55AFBFA_OFFSET); print_tenths(15,98,depth);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_3717E42E1E_OFFSET); end_rebuild(); oregon_river_view=1u; wait_space_or_start();
}

static uint8_t river_menu_count(void){
    uint8_t r=river_index_for_landmark(trail_landmark);
    return (uint8_t)(4u+(river_optional(r)?1u:0u));
}

static void build_river_menu(uint8_t choice,uint8_t have){
    uint8_t r=river_index_for_landmark(trail_landmark),opt=river_optional(r);
    uint16_t depth=river_depth_tenths(),width=river_width_feet();
    begin_rebuild(); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_53E66FF3E1_OFFSET); OregonUiPrintC(12,30,trail_weather_name(),0);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_99_OFFSET); print_uint_value(17,40,width); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_8AC398BAE1_OFFSET); print_tenths(17,50,depth); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_2A7DC6E83B_OFFSET);
    uint8_t n=3u,y=103u;
    if(opt==2u){ OregonUiPrintC(5,y,OTSTR_D5DBD7A6FA,0); n=4u; y=113u; }
    else if(opt==1u){ OregonUiPrintC(5,y,OTSTR_7176C1D6C4,0); n=4u; y=113u; }
    if(n==3u) OregonUiPrintC(5,y,OTSTR_004C46156E,0);
    else OregonUiPrintC(5,y,OTSTR_FEAC0F7A57,0);
    y=(uint8_t)(y+10u);
    if(n==3u) OregonUiPrintC(5,y,OTSTR_33787E6D4F,0);
    else OregonUiPrintC(5,y,OTSTR_57DF98CCDB,0);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_100_OFFSET);
    if(have) OregonUiPutChar(24,150,(uint8_t)('0'+choice),0);
    OregonUiPutChar((uint8_t)(24u+(have?1u:0u)),150,'_',0);
    OregonUiDrawFlourish(164); end_rebuild(); oregon_river_view=2u;
}

static void show_river_info(void){
    /* Dependency-resident TEXT_LOOKUP_8 (pages). */
    char text[160];
    for(uint8_t page=0;page<3u;page++){
        begin_rebuild();OregonUiClear();OregonUiDrawFlourish(5);
        OregonUiCopyC(text,sizeof(text),cached_text_lookup(OTBLOB_TEXT_LOOKUP_8_OFFSET,page));OregonUiPrintWrapped(3,45,34,text,10);
        OregonUiDrawFlourish(164);page_footer();end_rebuild();wait_space_or_start();
    }
}

static void show_river_simple_message(uint16_t a,uint16_t b){
    begin_rebuild(); OregonUiClear(); OregonUiDrawFlourish(5);
    OregonUiPrintCenteredC(70,a,0); if(b) OregonUiPrintCenteredC(82,b,0);
    OregonUiDrawFlourish(164); page_footer(); end_rebuild(); oregon_river_view=3u; wait_space_or_start();
}

static uint8_t river_yes_no(const char *text){
    begin_rebuild(); OregonUiClear(); OregonUiDrawFlourish(5);
    OregonUiPrintWrapped(3,58,34,text,10);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_D3235FF51C_OFFSET); end_rebuild();
    uint16_t old=ReadJoypad(0);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        if(in.key=='y'||in.key=='Y'||in.key==KB_ENTER||(in.joy_edge&(BTN_A|BTN_START))) return 1u;
        if(in.key=='n'||in.key=='N'||in.key==KB_ESC||(in.joy_edge&BTN_B)) return 0u;
    }
}

static uint8_t river_any_loss(const RiverLossState *l){ return OregonRiverHasLoss(l); }
static uint8_t river_draw_losses(uint8_t y,const RiverLossState *l){
    for(uint8_t i=0;i<OREGON_PARTY_COUNT && y<174u;i++) if(l->drowned_mask&(1u<<i)){
        OregonUiPrint(5,y,party_names[i],0); OregonUiPrintC(15,y,OTSTR_BAE9EFF13C,0); y=(uint8_t)(y+10u);
    }
    for(uint8_t i=0;i<7u && y<174u;i++) if(l->item[i]){
        print_uint_value(5,y,l->item[i]); OregonUiPrintC(10,y,trade_item_name(i,l->item[i]),0); y=(uint8_t)(y+10u);
    }
    return y;
}

/* HGR bank strokes from CROSS.LIB. Geometry and RNG order are original;
 * Bresenham rasterization and byte-aligned IMAGE placement retain A001/A021. */
static void river_hplot(const OregonRiverStroke *s){
    int16_t x=s->x1,y=s->y1,dx=(int16_t)s->x2-x,dy=(int16_t)s->y2-y;
    int8_t sx=dx<0?-1:1,sy=dy<0?-1:1;
    if(dx<0) dx=-dx;
    if(dy>0) dy=-dy;
    int16_t error=dx+dy;
    uint8_t row[40],row_y=255u,bank=A2HgrFramebufferBank();
    uint16_t base=A2HgrFramebufferAddress();
    for(;;){
        if(row_y!=(uint8_t)y){
            if(row_y!=255u) SpiRamWriteFrom(bank,base+(uint16_t)row_y*40u,row,40u);
            row_y=(uint8_t)y;SpiRamReadInto(bank,base+(uint16_t)row_y*40u,row,40u);
        }
        uint8_t byte=(uint8_t)(x/7),bit=(uint8_t)(1u<<(x%7));
        if(s->color==6u && !(x&1)) row[byte]|=bit;
        else row[byte]&=(uint8_t)~bit;
        row[byte]|=128u;
        if(x==s->x2 && y==s->y2) break;
        int16_t twice=error*2;
        if(twice>=dy){error+=dy;x+=sx;}
        if(twice<=dx){error+=dx;y+=sy;}
    }
    SpiRamWriteFrom(bank,base+(uint16_t)row_y*40u,row,40u);
}
static void build_river_crossing_scene(uint8_t method,uint8_t tipped){
    begin_rebuild(); OregonUiClear();
    OregonUiPrintCenteredC(2,trail_landmark_display_name(trail_landmark),0); draw_trail_date(12);
    (void)draw_cached_ima_bitmap(OTCACHE_RIVER_IMA_OFFSET,OTCACHE_RIVER_IMA_LENGTH,4u,8u,24u);
    uint8_t image=method==1u?1u:(method==2u?2u:0u);
    if(tipped) image=3u;
    (void)draw_cached_ima_bitmap(OTCACHE_RIVER_IMA_OFFSET,OTCACHE_RIVER_IMA_LENGTH,image,14u,63u);
    end_rebuild();
}
static void animate_river_crossing(uint8_t method,uint8_t lost){
    build_river_crossing_scene(method,0u);oregon_river_view=4u;
    OregonRiverStroke stroke;
    for(uint8_t step=0;OregonRiverAnimationStep(&oregon_party,method,lost,step,&stroke);step++){
        begin_rebuild();river_hplot(&stroke);end_rebuild();WaitVsync(2);
    }
    if(lost){build_river_crossing_scene(method,1u);WaitVsync(20);}
}
static void show_river_result(uint16_t msg,const RiverLossState *loss){
    begin_rebuild(); OregonUiClear(); OregonUiDrawFlourish(5);
    OregonUiPrintC(3,50,msg,0); uint8_t y=70u;
    if(river_any_loss(loss)){ OregonUiPrintC(3,y,OTSTR_87FC6B9AA5,0); y=(uint8_t)(y+12u); y=river_draw_losses(y,loss); }
    (void)y; OregonUiDrawFlourish(164); page_footer(); end_rebuild(); oregon_river_view=5u; wait_space_or_start();
    OregonJourneyFinishDrowning(&oregon_party);
}

static uint16_t river_result_text(uint8_t message){
    /* Dependency-resident TEXT_LOOKUP_9 (texts). */
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_9_OFFSET,message);
}
static uint8_t resolve_river_ford(uint8_t ix){
    OregonRiverGeometry g;OregonRiverOutcome out;OregonRiverMeasure(&oregon_party,&g);
    OregonRiverFord(&oregon_party,&g,ix,&out);
    animate_river_crossing(1u,OregonRiverHasLoss(&out.loss));
    show_river_result(river_result_text(out.message),&out.loss);return 1u;
}
static uint8_t resolve_river_float(uint8_t ix){
    OregonRiverGeometry g;OregonRiverOutcome out;OregonRiverMeasure(&oregon_party,&g);
    if(!OregonRiverFloat(&oregon_party,&g,ix,&out)){
        show_river_simple_message(OTSTR_7D924E5492,OTSTR_D5F70D2B56);return 0u;
    }
    animate_river_crossing(2u,OregonRiverHasLoss(&out.loss));
    show_river_result(river_result_text(out.message),&out.loss);return 1u;
}
static uint8_t resolve_river_ferry(void){
    begin_rebuild();
    OregonRiverGeometry g;OregonRiverOutcome out;OregonRiverMeasure(&oregon_party,&g);
    if(g.depth_tenths<25u){show_river_simple_message(OTSTR_9D2E59EAD2,OTSTR_E929634478);return 0u;}
    uint8_t days=(uint8_t)(1u+OregonJourneyRandomAmount(&oregon_party,5u,0));char prompt[150];uint8_t p=0u;
    p=append_cached(prompt,p,sizeof(prompt),OTSTR_FD9B5FC4DC);
    p=text_append_u16(prompt,p,sizeof(prompt),days);(void)append_cached(prompt,p,sizeof(prompt),OTSTR_C5872283B6);
    if(!river_yes_no(prompt)) return 0u;
    if(trail_money<100u){show_river_simple_message(OTSTR_680FD53C99,OTSTR_2B8729A742);return 0u;}
    OregonRiverFerry(&oregon_party,&g,days,&out);
    animate_river_crossing(3u,OregonRiverHasLoss(&out.loss));
    show_river_result(river_result_text(out.message),&out.loss);return 1u;
}
static uint8_t resolve_river_guide(void){
    begin_rebuild();
    uint8_t clothes=(uint8_t)(1u+OregonJourneyRandomAmount(&oregon_party,2u,0)); char prompt[150]; uint8_t p=0u;
    p=append_cached(prompt,p,sizeof(prompt),OTSTR_FD34F56FA6);
    p=text_append_u16(prompt,p,sizeof(prompt),clothes); (void)append_cached(prompt,p,sizeof(prompt),OTSTR_07E35D76DD);
    if(trail_items[1]<clothes){
        char msg[64]; p=0u; p=append_cached(msg,p,sizeof(msg),OTSTR_BBA298F996);
        p=text_append_u16(msg,p,sizeof(msg),clothes); (void)append_cached(msg,p,sizeof(msg),OTSTR_07E35D76DD);
        begin_rebuild(); OregonUiClear(); OregonUiDrawFlourish(5); OregonUiPrintWrapped(3,72,34,prompt,10); OregonUiPrintWrapped(3,112,34,msg,10); OregonUiDrawFlourish(164); page_footer(); end_rebuild(); wait_space_or_start();
        return 0u;
    }
    if(!river_yes_no(prompt)) return 0u;
    trail_items[1]=(uint16_t)(trail_items[1]-clothes);
    if(river_depth_tenths()<=24u) show_river_simple_message(OTSTR_047BD39B29,OTSTR_A82A8FA647);
    else show_river_simple_message(OTSTR_047BD39B29,OTSTR_FFD199AF67);
    return (river_depth_tenths()<=24u)?resolve_river_ford(5u):resolve_river_float(5u);
}

static void wait_river_day(void){
    show_river_simple_message(OTSTR_6C04DDCEDF,0); OregonDailyRiverAdvance(&oregon_party,1);
}

static uint8_t normal_river_crossing(void){
    uint8_t r=river_index_for_landmark(trail_landmark); if(r==0xffu) return 0u;
    build_river_intro(); uint8_t choice=1u,have=0u,count=river_menu_count(),opt=river_optional(r);
    uint16_t old=ReadJoypad(0);
    for(;;){
        build_river_menu(choice,have);
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(menu_selection(in,&choice,&have,count))continue;
        if(key==KB_ESC||(e&BTN_B)) continue;
        if(key==KB_ENTER||(e&BTN_START)){
            if(!have){ choice=1u; have=1u; }
            uint8_t crossed=0u,wait_choice=(uint8_t)(opt?4u:3u),info_choice=(uint8_t)(opt?5u:4u);
            if(choice==1u) crossed=resolve_river_ford(1u);
            else if(choice==2u) crossed=resolve_river_float(1u);
            else if(opt && choice==3u) crossed=(opt==2u)?resolve_river_ferry():resolve_river_guide();
            else if(choice==wait_choice) wait_river_day();
            else if(choice==info_choice) show_river_info();
            old=ReadJoypad(0);
            if(oregon_party.phase==OREGON_PHASE_DEAD)return 0;
            if(crossed){ trail_river_crossed=1u; oregon_river_view=0u; return 1u; }
        }
    }
}

static void trail_set_route(uint8_t route){
    trail_route_index=route;
    trail_leg_remaining=trail_route_distance_get(route); oregon_party.leg_frac=0;
    trail_leg_md=trail_route_md_get(route);
    trail_next_landmark=trail_route_next_get(route);
    trail_leg_prompt_shown=0u;
    OregonJourneyBeginLeg(&oregon_party);
}

static uint8_t choose_branch_route(void){
    uint8_t primary=trail_primary_route_get(trail_landmark);
    uint8_t secondary=trail_secondary_route_get(trail_landmark);
    if(primary==0xffu) return 0xffu;
    if(secondary==0xffu) return primary;

    uint8_t choice=1u,have=0u;
    uint16_t old=ReadJoypad(0);
    char a[36],b[36];
    OregonUiCopyC(a,sizeof(a),trail_landmark_name(trail_route_next_get(primary)));
    OregonUiCopyC(b,sizeof(b),trail_landmark_name(trail_route_next_get(secondary)));
    for(;;){
        begin_rebuild(); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_26C3963DCA_OFFSET); OregonUiPrint(17,70,a,0);
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_101_OFFSET); OregonUiPrint(17,82,b,0);
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_AB9FFEC206_OFFSET);
        if(have) OregonUiPutChar(24,125,(uint8_t)('0'+choice),0);
        OregonUiPutChar((uint8_t)(24u+(have?1u:0u)),125,'_',0);
        OregonUiDrawFlourish(164); end_rebuild();
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(menu_selection(in,&choice,&have,3))continue;
        if(key==KB_ENTER||(e&BTN_START)){
            if(!have){choice=1u;have=1u;}
            if(choice==3u){show_trail_map();old=ReadJoypad(0);continue;}
            return (choice==1u)?primary:secondary;
        }
        if(key==KB_ESC||(e&BTN_B)) return 0xffu;
    }
}

static uint8_t begin_next_leg(void){
    if(trail_landmark>=17u) return 0u;
    uint8_t route=choose_branch_route();
    if(route==0xffu) return 0u;
    trail_set_route(route);
    return 1u;
}

static void enter_raft_stage(void){
    oregon_party.phase=OREGON_PHASE_RAFT;
    begin_rebuild();
    OregonAudioStopTone();
    uint8_t error=OregonPartySave(OREGON_RAFT_STAGE,&oregon_party)?
        OregonCacheEnterStage(OREGON_RAFT_STAGE):0xe6u;
    OregonHandoffClear();
    oregon_party.phase=OREGON_PHASE_TRAIL;
    SetLedOn(); *debug_port2=error;
    end_rebuild();
}

static __attribute__((noinline)) void show_blocked_travel(void){
    char text[112];uint8_t item=oregon_party.blocked_item-1u;
    uint8_t n=append_cached(text,0,sizeof(text),item?OTSTR_92FC56F12E:OTSTR_4B0F761384);
    n=append_cached(text,n,sizeof(text),trade_item_name(item,1));
    append_cached(text,n,sizeof(text),OTSTR_0A08140D78);
    begin_rebuild();OregonUiClear();OregonUiPrintWrapped(4,80,32,text,10);
    end_rebuild();wait_space_or_start();
}

static void continue_on_trail(void){
    if(!OregonJourneyCanTravel(&oregon_party)){show_blocked_travel();return;}

    if((trail_landmark==16u && !oregon_party.barlow_paid) || trail_landmark==17u){
        enter_raft_stage(); return;
    }
    uint8_t ri=river_index_for_landmark(trail_landmark);
    if(ri!=0xffu && !trail_river_crossed){
        if(!normal_river_crossing()) return;
    }

    if(!OregonDailyTravelRemaining(&oregon_party)){
        if(!begin_next_leg()){
            begin_rebuild(); draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_882FAB18B8_OFFSET); end_rebuild(); wait_space_or_start();
            return;
        }
    }

    if(!trail_leg_prompt_shown){ show_leg_distance(); trail_leg_prompt_shown=1u; }

    build_travel_scene(0u,1u);
    uint16_t old=ReadJoypad(0);
    while(OregonDailyTravelRemaining(&oregon_party)){
        uint8_t acute;
        if(oregon_party.simulation_flags&OREGON_TRAVEL_PENDING){
            acute=oregon_party.pending_acute;
            oregon_party.simulation_flags&=(uint8_t)~OREGON_TRAVEL_PENDING;
        }else{
            if(animate_travel_day(&old)) return;
            acute=OregonJourneyEvents(&oregon_party,trail_event_notice);
            if(oregon_party.simulation_flags&OREGON_TRAVEL_PENDING)return;
        }
        if(oregon_party.phase==OREGON_PHASE_DEAD) return;
        OregonDailyAdvance(&oregon_party,0u,acute);
        if(oregon_party.simulation_flags&OREGON_MENU_REQUEST){
            oregon_party.simulation_flags&=(uint8_t)~OREGON_MENU_REQUEST;return;
        }
        build_travel_scene(0u,1u); WaitVsync(6);
    }

    trail_landmark=trail_next_landmark;
    trail_route_index=0xffu;
    trail_leg_prompt_shown=0u;
    trail_river_crossed=0u;
    if(trail_landmark==17u){ enter_raft_stage(); return; }
    show_landmark_arrival(trail_landmark);
    if(river_index_for_landmark(trail_landmark)!=0xffu) (void)normal_river_crossing();
}


static uint8_t trail_store_markup_q(uint8_t lm){
    /* BUY.LIB 50003: Q increments after LM 2,4,7,10,12,13. */
    uint8_t q=0u;
    if(lm>2u) q++;
    if(lm>4u) q++;
    if(lm>7u) q++;
    if(lm>10u) q++;
    if(lm>12u) q++;
    if(lm>13u) q++;
    return q;
}

static OregonMoney trail_store_base_price(uint8_t item){
    /* Exact S$ base prices from VAR.BIN / BUY.LIB, in five-cent units. */
    switch(item){
        case 1u:return 400u; /* $20 ox */
        case 2u:return 200u; /* $10 set of clothing */
        case 3u:return 40u;  /* $2 box of 20 bullets */
        case 4u:return 200u; /* $10 wagon wheel */
        case 5u:return 200u; /* $10 wagon axle */
        case 6u:return 200u; /* $10 wagon tongue */
        default:return 4u;   /* $0.20 pound of food */
    }
}

static OregonMoney trail_store_price(uint8_t item){
    OregonMoney base=trail_store_base_price(item);
    return (OregonMoney)(base + (OregonMoney)(base*trail_store_markup_q(trail_landmark))/4u);
}

static uint16_t trail_store_item_name(uint8_t item){
    /* Dependency-resident TEXT_LOOKUP_10 (names). */
    uint8_t i=item;if(!i || i>7u)i=7u;
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_10_OFFSET,i-1u);
}

static uint16_t trail_store_unit_name(uint8_t item){
    /* Dependency-resident TEXT_LOOKUP_11 (names). */
    uint8_t i=item;if(!i || i>7u)i=7u;
    return cached_text_lookup(OTBLOB_TEXT_LOOKUP_11_OFFSET,i-1u);
}

static void build_trail_store_screen(uint8_t selected,uint8_t have_selection){
    begin_rebuild();
    OregonUiClear();
    OregonUiFillByteRect(7,1,27,23,0x7fu);
    OregonUiPrintCenteredC(5,trail_landmark_display_name(trail_landmark),1);
    draw_trail_date_mode(15,1u);

    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_102_OFFSET);
    for(uint8_t item=1u;item<=7u;item++){
        uint8_t y=(uint8_t)(47u+(item-1u)*13u);
        if(have_selection && selected==item) OregonUiPutChar(1,y,'>',0);
        OregonUiPutChar(3,y,(uint8_t)('0'+item),0);
        OregonUiPrintC(4,y,OTSTR_94C67DA09E,0);
        OregonUiPrintC(6,y,trail_store_item_name(item),0);
        print_money(27,y,trail_store_price(item));
        OregonUiPrintC(34,y,OTSTR_42099B4AF0,0);
        OregonUiPrintC(35,y,trail_store_unit_name(item),0);
    }
    if(have_selection && selected==8u) OregonUiPutChar(1,138,'>',0);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_654FB1B7F6_OFFSET);
    print_money(11,156,trail_money);
    draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_103_OFFSET);
    if(have_selection) OregonUiPutChar(16,169,(uint8_t)('0'+selected),0);
    OregonUiPutChar((uint8_t)(16u+(have_selection?1u:0u)),169,'_',0);
    end_rebuild();
}

static void trail_store_warning(uint16_t a,uint16_t b){
    begin_rebuild();
    OregonUiClear();
    OregonUiFillByteRect(2,64,36,48,0x7fu);
    OregonUiPrintCenteredC(72,a,1);
    if(b) OregonUiPrintCenteredC(84,b,1);
    page_footer();
    end_rebuild();
    wait_space_or_start();
}

static uint8_t trail_store_quantity_prompt(uint8_t item,uint16_t *out){
    uint16_t value=0u;
    uint8_t digits=0u,max_digits=(item==7u)?4u:3u;
    uint16_t old=ReadJoypad(0);
    for(;;){
        build_trail_store_screen(item,1u);
        begin_rebuild();
        draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_908578B919_OFFSET);
        /* Dependency-resident TEXT_LOOKUP_12 (prompts). */
        OregonUiPrintC(11,166,cached_text_lookup(OTBLOB_TEXT_LOOKUP_12_OFFSET,item-1u),0);
        if(digits){
            print_uint_value(20,178,value);
            OregonUiPutChar((uint8_t)(20u+uint_digits(value)),178,'_',0);
        }else OregonUiPutChar(20,178,'_',0);
        end_rebuild();

        for(;;){
            OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
            uint8_t changed=0u;
            if(key==KB_ESC || (e&BTN_B)) return 0u;
            if(key>='0' && key<='9'){
                if(digits<max_digits){ value=(uint16_t)(value*10u+(uint16_t)(key-'0')); digits++; changed=1u; }
            }else if(key==KB_BCKSP || key==KB_DEL){
                if(digits){ value/=10u; digits--; changed=1u; }
            }else if(key==KB_UP || (e&BTN_UP)){
                if(value<9999u) value++;
                digits=uint_digits(value); changed=1u;
            }else if(key==KB_DOWN || (e&BTN_DOWN)){
                if(value) value--;
                digits=uint_digits(value); changed=1u;
            }else if(key==KB_RIGHT || (e&BTN_RIGHT)){
                value=(value<=9989u)?(uint16_t)(value+10u):9999u; digits=uint_digits(value); changed=1u;
            }else if(key==KB_LEFT || (e&BTN_LEFT)){
                value=(value>=10u)?(uint16_t)(value-10u):0u; digits=uint_digits(value); changed=1u;
            }
            if(key==KB_ENTER || (e&BTN_START)){ *out=value; return 1u; }
            if(changed) break;
        }
    }
}

static uint8_t trail_store_capacity_ok(uint8_t item,uint16_t qty){
    if(item==1u && (uint32_t)(trail_items[0]+qty)*2u+!!(oregon_party.simulation_flags&OREGON_OX_HALF)>40u){
        trail_store_warning(OTSTR_C667975825,0); return 0u;
    }
    if(item==4u && (uint16_t)(trail_items[3]+qty)>3u){
        trail_store_warning(OTSTR_1E6A2F7192,OTSTR_BB545AA92C); return 0u;
    }
    if(item==5u && (uint16_t)(trail_items[4]+qty)>3u){
        trail_store_warning(OTSTR_1E6A2F7192,OTSTR_CA2D79743C); return 0u;
    }
    if(item==6u && (uint16_t)(trail_items[5]+qty)>3u){
        trail_store_warning(OTSTR_1E6A2F7192,OTSTR_582233193E); return 0u;
    }
    if(item==7u && (uint16_t)(trail_items[6]+qty)>2000u){
        trail_store_warning(OTSTR_A6DBF41276,OTSTR_6277DAB4EC); return 0u;
    }
    return 1u;
}

static void trail_store_apply_purchase(uint8_t item,uint16_t qty){
    OregonMoney cost=(OregonMoney)(trail_store_price(item)*qty);
    trail_money=(OregonMoney)(trail_money-cost);
    switch(item){
        case 1u: trail_items[0]=(uint16_t)(trail_items[0]+qty); break;
        case 2u: trail_items[1]=(uint16_t)(trail_items[1]+qty); break;
        case 3u: trail_items[2]=(uint16_t)(trail_items[2]+qty*20u); break;
        case 4u: trail_items[3]=(uint16_t)(trail_items[3]+qty); break;
        case 5u: trail_items[4]=(uint16_t)(trail_items[4]+qty); break;
        case 6u: trail_items[5]=(uint16_t)(trail_items[5]+qty); break;
        default: trail_items[6]=(uint16_t)(trail_items[6]+qty); break;
    }
}

static __attribute__((noinline)) void trail_buy_supplies(void){
    if(trail_is_between_landmarks() || trail_landmark_kind(trail_landmark)!=1u) return;
    uint8_t selected=1u,have=0u;
    uint16_t old=ReadJoypad(0);
    build_trail_store_screen(selected,have);
    for(;;){
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(key==KB_ESC || (e&BTN_B)) return;
        if(menu_selection(in,&selected,&have,8))build_trail_store_screen(selected,have);
        if(key==KB_ENTER || (e&BTN_START)){
            if(!have){ selected=1u; have=1u; build_trail_store_screen(selected,have); continue; }
            if(selected==8u) return;
            uint16_t qty=0u;
            if(trail_store_quantity_prompt(selected,&qty)){
                OregonMoney price=trail_store_price(selected);
                if(price && qty>(uint16_t)(trail_money/price)){
                    trail_store_warning(OTSTR_491DB3EFD7,0);
                }else if(trail_store_capacity_ok(selected,qty)){
                    trail_store_apply_purchase(selected,qty);
                }
            }
            old=ReadJoypad(0); have=0u; build_trail_store_screen(selected,have);
        }
    }
}

static void initialize_trail(uint8_t occupation,uint8_t month_choice){
    oregon_party.version=OREGON_PARTY_VERSION; oregon_party.phase=OREGON_PHASE_TRAIL;
    oregon_party.occupation=occupation; oregon_party.year=1848u; oregon_party.barlow_paid=0u;
    oregon_party.health=0u;
    for(uint8_t i=0;i<5u;i++){ oregon_party.condition[i]=0; oregon_party.duration[i]=0; }
    trail_pace=0u; trail_rations=0u;
    trail_month=(uint8_t)(month_choice+2u);
    trail_day=1u; trail_landmark=0u; trail_river_crossed=0u;
    trail_party_alive_mask=0x1fu; trail_ar_q8=3u*256u;
    trail_leg_remaining=0u; trail_miles_traveled=0u; trail_leg_prompt_shown=0u;
    trail_route_index=0xffu; trail_next_landmark=0u; trail_leg_md=20u;
    trail_rng_state=(uint8_t)(TCNT1L ^ TCNT1H ^ 0xA7u); if(!trail_rng_state) trail_rng_state=0xA7u;
    trail_inventory_from_store(occupation);
    OregonDailyInitialize(&oregon_party);
    trail_talk_variant=(uint8_t)OregonPartyRandomRange(&oregon_party,3u);
}

static void enter_journey(void){
    begin_rebuild(); OregonAudioStopTone();
    uint8_t error=OregonPartySave(OREGON_JOURNEY_STAGE,&oregon_party)?
        OregonCacheEnterStage(OREGON_JOURNEY_STAGE):0xe6u;
    OregonHandoffClear(); SetLedOn(); *debug_port2=error;
    end_rebuild();
}

static void trail_command_loop(uint8_t occupation,uint8_t month_choice){
    uint8_t choice=1u,have=0u;
    uint16_t old=ReadJoypad(0);
    build_trail_command_screen(month_choice,choice,have);
    for(;;){
        OregonInputEvent in=wait_input(&old); uint8_t key=in.key; uint16_t e=in.joy_edge;
        if(key=='O' || key=='o' || (e&BTN_SELECT)){
            show_options(&startup_sound_on);OregonJourneyResolveBlock(&oregon_party);old=ReadJoypad(0);
            build_trail_command_screen(month_choice,choice,have);continue;
        }
        /* No repeatable title-ROM reload from the trail menu. */
        if(key==KB_ESC || (e&BTN_B)) continue;
        uint8_t count=trail_command_count();
        if(menu_selection(in,&choice,&have,count))build_trail_command_screen(month_choice,choice,have);
        if(key==KB_ENTER || (e&BTN_START)){
            if(!have){ choice=1u; have=1u; }
            if(choice==1u) continue_on_trail();
            else if(choice==2u) show_trail_supplies(occupation);
            else if(choice==3u) show_trail_map();
            else if(choice==4u) change_pace_menu();
            else if(choice==5u) change_rations_menu();
            else if(choice==6u) rest_days_menu(month_choice);
            else if(choice==7u){attempt_trade();trail_consume_one_day();}
            else if(choice==8u){
                if(trail_is_between_landmarks()) hunt_for_food();
                else { talk_to_people(); trail_talk_variant=(uint8_t)((trail_talk_variant+1u)%3u); }
            }else if(choice==9u) trail_buy_supplies();
            if(oregon_party.phase==OREGON_PHASE_DEAD) return;
            if(choice!=1u)OregonJourneyResolveBlock(&oregon_party);
            old=ReadJoypad(0); have=0u; build_trail_command_screen(month_choice,choice,have);
        }
    }
}

static void show_general_store(uint8_t occupation,uint8_t month_choice){
    uint8_t selected=0u;
    uint8_t change_mode=0u;
    uint16_t old=ReadJoypad(0);
    store_purchase.ox_yokes=0; store_purchase.food_pounds=0;
    store_purchase.clothing_sets=0; store_purchase.ammo_boxes=0;
    for(uint8_t i=0;i<3u;i++) store_purchase.spare_parts[i]=0;
    build_general_store(occupation,month_choice,selected,change_mode);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint8_t key=in.key;
        uint16_t e=in.joy_edge;
        if(key==KB_SPACE || (e&BTN_B)){
            OregonMoney cash=MONEY_FROM_DOLLARS(occupation_cash_dollars(occupation));
            if(store_total_money()>cash){
                show_overbudget_message(occupation,month_choice);
                change_mode=1u;
                old=ReadJoypad(0);
                build_general_store(occupation,month_choice,selected,change_mode);
                continue;
            }
            if(store_purchase.ox_yokes==0u){
                show_need_oxen_message(occupation,month_choice);
                change_mode=1u;
                old=ReadJoypad(0);
                build_general_store(occupation,month_choice,selected,change_mode);
                continue;
            }
            show_ready_to_start();
            show_loading_wagon();
            show_independence_start(month_choice);
            initialize_trail(occupation,month_choice);
            enter_journey();
            return;
        }
        if(key==KB_ESC) return;
        if(key>='1' && key<='5'){
            selected=(uint8_t)(key-'0');
            purchase_item(selected);
            change_mode=0u;
            old=ReadJoypad(0);
            build_general_store(occupation,month_choice,selected,change_mode);
        }else if(key==KB_UP || (e&BTN_UP)){
            selected=(selected<=1u)?5u:(uint8_t)(selected-1u);
            build_general_store(occupation,month_choice,selected,change_mode);
        }else if(key==KB_DOWN || (e&BTN_DOWN)){
            selected=(selected>=5u)?1u:(uint8_t)(selected+1u);
            build_general_store(occupation,month_choice,selected,change_mode);
        }
        if((key==KB_ENTER || (e&BTN_START)) && selected){
            purchase_item(selected);
            change_mode=0u;
            old=ReadJoypad(0);
            build_general_store(occupation,month_choice,selected,change_mode);
        }
    }
}


static void show_buy_supplies_intro(uint8_t occupation, uint8_t month_choice){
    uint16_t cash=occupation_cash_dollars(occupation);

    begin_rebuild();
    draw_l0_background();
    end_rebuild();
    WaitVsync(30);

    begin_rebuild();
    draw_l0_background();
    draw_supply_overlay_box();
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_9FEB5F4686_OFFSET);
    print_money_value(24,113,cash);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_AD90B71659_OFFSET);
    end_rebuild();
    wait_space_or_start();

    begin_rebuild();
    draw_l0_background();
    end_rebuild();
    WaitVsync(8);

    begin_rebuild();
    draw_l0_background();
    draw_frame_box(4,119,32,23);
    draw_ui_line_set(OTBLOB_UI_LINES_COMMANDS_02D45EE9CE_OFFSET);
    end_rebuild();
    wait_space_or_start();

    build_matt_intro(0u);
    wait_space_or_start();
    build_matt_intro(1u);
    wait_space_or_start();
    show_general_store(occupation,month_choice);
}

static void month_menu(uint8_t occupation){
    uint8_t choice=1u;
    uint16_t old=ReadJoypad(0);
    build_month_menu(choice);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        uint8_t changed=0;
        if(key==KB_ESC || (e&BTN_B)) return;
        if(key>='1' && key<='6'){
            choice=(uint8_t)(key-'0');
            changed=1;
        }else if(key==KB_UP || (e&BTN_UP)){
            choice=(choice==1u)?6u:(uint8_t)(choice-1u);
            changed=1;
        }else if(key==KB_DOWN || (e&BTN_DOWN)){
            choice=(choice==6u)?1u:(uint8_t)(choice+1u);
            changed=1;
        }
        if(changed) build_month_menu(choice);
        if(key==KB_ENTER || (e&BTN_START)){
            if(choice==6u){
                show_month_advice();
                build_month_menu(choice);
                old=ReadJoypad(0);
            }else{
                show_buy_supplies_intro(occupation,choice);
                return;
            }
        }
    }
}

static void show_travel_setup_ready(uint8_t occupation){
    show_going_back_1848(occupation);
    month_menu(occupation);
}


static void run_name_entry(uint8_t occupation){
    seed_party_defaults();
    if(!edit_party_name(0u,1u)) return;
    for(uint8_t i=1u;i<OREGON_PARTY_COUNT;i++){
        if(!edit_party_name(i,0u)) return;
    }
    if(confirm_party_names()) show_travel_setup_ready(occupation);
}


static void occupation_menu(void){
    uint8_t choice=1;
    uint16_t old=ReadJoypad(0);
    build_occupation_menu(choice);
    for(;;){
        OregonInputEvent in=wait_input(&old);
        uint16_t e=in.joy_edge;
        uint8_t key=in.key;
        uint8_t changed=0;
        if(key==KB_ESC || (e&BTN_B)) return;
        if(key>='1' && key<='4'){
            choice=(uint8_t)(key-'0');
            changed=1;
        }else if(key==KB_UP || (e&BTN_UP)){
            choice=(choice==1)?4:(uint8_t)(choice-1);
            changed=1;
        }else if(key==KB_DOWN || (e&BTN_DOWN)){
            choice=(choice==4)?1:(uint8_t)(choice+1);
            changed=1;
        }
        if(changed) build_occupation_menu(choice);
        if(key==KB_ENTER || (e&BTN_START)){
            if(choice==4){ show_occupation_difference(); build_occupation_menu(choice); old=ReadJoypad(0); }
            else { run_name_entry(choice); build_occupation_menu(choice); old=ReadJoypad(0); }
        }
    }
}

static uint8_t load_exact_boot_title(void){
    uint8_t bank=A2HgrFramebufferBank();
    uint16_t fb=A2HgrFramebufferAddress();
    uint8_t e=OregonDependencyLoadToSpi(OTDEP_BOOT_TITLE_HGR_OFFSET,
                                        OTDEP_BOOT_TITLE_HGR_LENGTH,
                                        bank,fb);
    if(e!=OREGON_CACHE_OK) return e;
    SpiRamWriteU8(bank,(uint16_t)(fb+A2HGR_LINEAR_BYTES),0u);
    SpiRamWriteU8(bank,(uint16_t)(fb+A2HGR_LINEAR_BYTES+1u),0u);
    return OREGON_CACHE_OK;
}

static void prepare_runtime_cache(void){
    /* The stock Uzebox keyboard driver requires one poll per field from a
     * vsync callback.  It uses the Uzebus keyboard on controller-port 2 while
     * the normal joypad path below reads controller-port 1. */
    SetUserPostVsyncCallback(KeyboardPoll);

    /* Pass 48 fixes a real shared-SPI startup hazard introduced in Pass 47.
     * The HGR renderer fetches every active scanline from SPI RAM, while
     * Bootlite/Bootloader5 talks to the SD card through the same SPI
     * peripheral. Therefore
     * resident SD->SPI-RAM transfers must run with active rendering disabled.
     *
     * The presentation method remains source-concordant: the exact recovered
     * Apple-II title is still software-blitted into the normal HGR framebuffer.
     * Only the attempted simultaneous title display + SD preload is deferred
     * until we have a measured vblank-only transfer scheduler. */
    A2VideoUseHgr();
    SetRenderingParameters(A2HGR_FIRST_RENDER_LINE,0);
    WaitVsync(1);

    uint8_t err=OregonCacheLocatePackedDependency();
    if(err!=OREGON_CACHE_OK){
        SetLedOn(); *debug_port2=err;
        for(;;) WaitVsync(1);
    }
    while(!OregonCacheReady()){
        err=OregonCacheLoadNextSector();
        if(err!=OREGON_CACHE_OK){
            SetLedOn(); *debug_port2=err;
            for(;;) WaitVsync(1);
        }
        WaitVsync(1);
    }
    OregonGraveInitialize();
    *debug_port1=(uint8_t)OregonCacheSectorsLoaded();
    *debug_port2=0;
    OregonOnlineStart();

}

void OregonJourneyRun(void){
    OregonJourneySetNotice(trail_event_notice);
    prepare_runtime_cache();
    uint8_t recovering=OregonExchangeLoad(&oregon_exchange,&oregon_party);
    if(recovering || OregonPartyLoad(OREGON_JOURNEY_STAGE,&oregon_party)){
        OregonHandoffClear();
        if(recovering){OregonOnlineEnable(1);show_online_trade();}
        if(oregon_party.phase==OREGON_PHASE_HUNT_RETURN){
            show_hunting_result(oregon_party.hunt_raw_score);
            trail_consume_one_day();
            if(oregon_party.alive)oregon_party.phase=OREGON_PHASE_TRAIL;
        }
        if(oregon_party.phase==OREGON_PHASE_TRAIL)
            trail_command_loop(oregon_party.occupation,1u);
    }
    /* Only death or an invalid startup handoff returns to the title here.
     * Ordinary menu input and repeatable hunting remain in this executable. */
    begin_rebuild(); OregonAudioStopTone();
    if(oregon_party.phase==OREGON_PHASE_DEAD){
        if(!OregonPartySave(0u,&oregon_party)){
            SetLedOn(); *debug_port2=0xe6u; for(;;) WaitVsync(1);
        }
    }else OregonHandoffClear();
    uint8_t error=OregonCacheEnterStage(0u);
    SetLedOn(); *debug_port2=error;
    for(;;) WaitVsync(1);
}

/* TOMB50010..50040 runs only after a terminal journey death. The repeated
 * grave visit above is entirely resident and never writes persistent state. */
volatile uint8_t oregon_tomb_view;
static void tomb_question(const OregonGrave *g,uint16_t question){
    begin_rebuild();draw_grave(g);OregonUiFillByteRect(0,163,40,28,0);
    char text[100];OregonUiCopyC(text,sizeof(text),question);
    OregonUiPrintWrapped(2,166,36,text,10);end_rebuild();
}
static void terminal_tomb(void){
    OregonGrave g;memset(&g,0,sizeof(g));memcpy(g.name,oregon_party.names[0],10);
    begin_rebuild();draw_grave(&g);page_footer();end_rebuild();oregon_tomb_view=1;wait_space_or_start();
    tomb_question(&g,OTSTR_8B374775D2);oregon_tomb_view=2;
    if(trade_yes_no())for(;;){
        uint8_t len=0,selected=1;g.epitaph[0]=0;uint16_t old=ReadJoypad(0);
        tomb_question(&g,OTSTR_29D0DCAD19);oregon_tomb_view=3;
        for(;;){
            OregonInputEvent in=wait_input(&old);uint8_t key=in.key;
            if(key==KB_NULL && !in.joy_edge)continue;
            if(key==KB_ENTER || (in.joy_edge&BTN_START))break;
            if(key==KB_BCKSP || key==KB_DEL || (in.joy_edge&BTN_B)){
                if(len)g.epitaph[--len]=0;
            }else{
                if(in.joy_edge&BTN_UP)selected=(selected+1u)%OREGON_NAME_CHAR_COUNT;
                if(in.joy_edge&BTN_DOWN)selected=selected?selected-1u:OREGON_NAME_CHAR_COUNT-1u;
                if(in.joy_edge&BTN_A)key=selected_name_char(selected);
                if(len<29u && (keyboard_name_char_allowed(key) || (key>='0'&&key<='9') || key==',')){
                    g.epitaph[len++]=key;g.epitaph[len]=0;
                }
            }
            tomb_question(&g,OTSTR_29D0DCAD19);begin_rebuild();
            OregonUiMeccPutChar(56+OregonUiMeccTextWidth(g.epitaph,0),90,'_',0,1);
            OregonUiPutChar(37,182,selected_name_char(selected),1);end_rebuild();
        }
        if(!len)break;
        tomb_question(&g,OTSTR_53743215FF);oregon_tomb_view=4;if(!trade_yes_no())break;
    }
    begin_rebuild();OregonGraveSave(&oregon_party,g.epitaph);end_rebuild();
    tomb_question(&g,OTSTR_DFE6CB7B84);oregon_tomb_view=5;wait_space_or_start();oregon_tomb_view=0;
}

volatile uint8_t oregon_score_view;
static void build_win_score_list(uint8_t rank){
    begin_rebuild();OregonUiClear();OregonUiDrawTopTenTitle(4);
    /* WIN2000 uses normal headings; MENU2005's inverse panels belong only
     * to the title-menu Top Ten viewer. */
    OregonUiPrintC(6,23,OTSTR_709A23220F,0);
    OregonUiPrintC(19,23,OTSTR_4B2A6A3149,0);
    OregonUiPrintC(32,23,OTSTR_6437B7BF65,0);
    char text[33];
    for(uint8_t row=0;row<10u;row++){
        if(row==rank)continue;
        uint8_t source=(rank<10u && row>rank)?row-1u:row;
        for(uint8_t field=0;field<3u;field++)if(OregonHighScoreReadField(source,field,text,sizeof(text)))
            OregonUiPrint(field==0u?1u:field==1u?20u:27u,40u+9u*row,text,0);
    }
    end_rebuild();
}
static void score_name_screen(uint8_t row,const char *name,uint8_t selected){
    build_win_score_list(row);begin_rebuild();
    OregonUiPrint(1,40u+9u*row,name,0);
    char text[112];OregonUiCopyC(text,sizeof(text),OTSTR_E35A3F43F8);
    OregonUiFillByteRect(0,150,40,42,0);OregonUiPrintWrapped(2,152,36,text,10);
    OregonUiPutChar(37,182,selected_name_char(selected),1);end_rebuild();
}
static void finish_top_ten(void){
    uint32_t score=OregonArrivalScore(&oregon_party);uint8_t rank=OregonHighScoreRank(score);
    if(rank==255){
        build_win_score_list(255);begin_rebuild();char text[128];
        uint8_t n=append_cached(text,0,sizeof(text),OTSTR_CD72E9E3EA);
        n=text_append_u16(text,n,sizeof(text),(uint16_t)score);append_cached(text,n,sizeof(text),OTSTR_5A704EE35A);
        OregonUiFillByteRect(0,150,40,42,0);OregonUiPrintWrapped(2,152,36,text,10);end_rebuild();
        oregon_score_view=3;wait_space_or_start();oregon_score_view=0;return;
    }
    char name[16];uint8_t selected=1;
    for(;;){
        uint8_t len=0;name[0]=0;score_name_screen(rank,name,selected);oregon_score_view=1;
        uint16_t old=ReadJoypad(0);
        for(;;){
            OregonInputEvent in=wait_input(&old);uint8_t key=in.key;
            if(key==KB_NULL && !in.joy_edge)continue;
            if((key==KB_ENTER || (in.joy_edge&BTN_START)) && len)break;
            if(key==KB_BCKSP || key==KB_DEL || (in.joy_edge&BTN_B)){
                if(len)name[--len]=0;
            }else{
                if(in.joy_edge&BTN_UP)selected=(selected+1u)%OREGON_NAME_CHAR_COUNT;
                if(in.joy_edge&BTN_DOWN)selected=selected?selected-1u:OREGON_NAME_CHAR_COUNT-1u;
                if(in.joy_edge&BTN_A)key=selected_name_char(selected);
                if(len<15u && keyboard_name_char_allowed(key)){name[len++]=key;name[len]=0;}
            }
            score_name_screen(rank,name,selected);
        }
        begin_rebuild();OregonUiFillByteRect(0,150,40,42,0);
        draw_ui_line_set(OTBLOB_UI_LINES_SINGLE_104_OFFSET);end_rebuild();oregon_score_view=2;
        if(!trade_yes_no())break;
    }
    begin_rebuild();OregonHighScoreInsert(score,name);end_rebuild();oregon_score_view=0;
}

void OregonStartupRun(void){
    prepare_runtime_cache();
    uint8_t err;
    uint8_t resumed=OregonExchangeLoad(&oregon_exchange,&oregon_party) || OregonPartyLoad(0u,&oregon_party);
    if(resumed){
        OregonHandoffClear();
        if(oregon_party.phase==OREGON_PHASE_TRAIL ||
           oregon_party.phase==OREGON_PHASE_HUNT_RETURN) enter_journey();
        if(oregon_party.phase==OREGON_PHASE_DEAD && !(oregon_party.simulation_flags&OREGON_DEATH_NO_TOMB))terminal_tomb();
        if(oregon_party.phase==OREGON_PHASE_ARRIVED)finish_top_ten();
    }

    /* The title itself is cold-streamed only after the resident preload has
     * finished, still with rendering disabled, so this second SD transfer also
     * cannot race the scanline renderer. */
    if(!resumed){
    err=load_exact_boot_title();
    if(err!=OREGON_CACHE_OK){
        SetLedOn(); *debug_port2=err;
        for(;;) WaitVsync(1);
    }
    A2HgrResumeRendering();
    WaitVsync(120);
    }

    if(!resumed) startup_sound_on=1u;
    for(;;){
        uint8_t c=main_menu(&startup_sound_on);
        if(c==1) occupation_menu();
        else if(c==2) show_learn();
        else if(c==3) show_top_ten();
        else if(c==4) show_options(&startup_sound_on);
    }
}

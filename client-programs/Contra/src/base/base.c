/* Level 2 (Base 1): drawing, sound output and program flow around the translated
 * NES game code in base_core.s and base_sound.s. GPL-3.0-or-later.
 * Source of src/avr/base_runtime.s (tools/build_base.py). */
#include <uzebox.h>
#include <spiram.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <string.h>
#include <stddef.h>
#include "../audio/2a03.h"
#include "../bundle.h"
#include "../gameplay.h"
#include "base_ram.h"
#include "base_assets.h"
#include "../font.h"
#include "base_pcm.h"

extern volatile u8 sync_phase,sync_pulse;
extern u8 jungle_palette[16];
extern void BaseTick(u8 pad1,u8 pad2);
extern void SoundTick(void);
extern void SoundReset(u8 code);
extern void BaseCompose(u16 *stale,u8 high);       /* base_blit.s */

volatile u8 video_ready,video_busy,video_misses;
extern volatile u8 render_lines_count,first_render_line;
/* Rows shown: the rock above the medals and below the floor of a room, and the
 * last floor stripes of the boss, are left out. Those lines give the program
 * time, since the picture itself leaves it none. */
static u8 win_top=4,win_end=104;
volatile u8 video_bank,video_high,video_xbyte,video_row_base,video_row_limit;
volatile u8 network_pause_rx=1;
u8 pcm_ring[512] __attribute__((aligned(256)));
volatile u16 pcm_tail,pcm_head_address;
volatile u8 pcm_underruns,sample_request;
static u16 pcm_head,pcm_source,pcm_remaining;
volatile u8 audio_due asm("base_audio_due");static volatile u8 playing;
volatile u16 base_fields,base_presented,base_late;

/* Rows are split into sixteen cells of four bytes. stale: what the last picture
 * drew in each buffer; fresh: what this one draws. */
/* These are shared with BaseCompose, so they have names the assembler can see. */
struct {u16 stale[2][112],fresh[112];} rows asm("base_rows");
u8 work[68] asm("base_work");
static u8 back;
typedef struct {u8 y,h,x,w,step,flags;const u8 *from;} Object;
#define OBJECTS 34
Object objects[OBJECTS] asm("base_objects");
u8 first[112] asm("base_first"),next[OBJECTS] asm("base_next"),live[OBJECTS] asm("base_live");
/* Clean pictures in SPI RAM, as bank, first row and first column. The room on
 * screen is drawn from a copy that takes the changes to its walls. */
typedef struct {u8 bank,high,x;} Place;
static const Place places[] PROGMEM={{0,0,64},{0,0,128},{0,0,192},{0,0x80,64}};
static const Place rooms[] PROGMEM={{0,0x80,128},{0,0x80,128},{0,0x80,128},{0,0x80,192},{1,0,0},{1,0,64}};
Place clean asm("base_clean");
static u8 shown,copied,copy_room,patch_tail,fence_drawn,cycle;

static void __attribute__((noinline)) bus_wait(u8 n){
    u8 margin=n<=48?1:2;
    while(video_ready && sync_phase && sync_pulse>=8 && sync_pulse<=232+margin){}
}
static void __attribute__((noinline)) get_row(u8 bank,u8 high,u8 x,u8 *p,u8 n){
    bus_wait(n);video_busy=1;SpiRamReadInto(bank,(u16)high<<8|x,p,n);video_busy=0;
}
static void __attribute__((noinline)) put_row(u8 bank,u8 high,u8 x,u8 n){
    bus_wait(n);video_busy=1;SpiRamWriteFrom(bank,(u16)high<<8|x,work,n);video_busy=0;
}

static u8 read_pad(u8 seat){
    u16 p=ReadJoypad(seat);if(p==0xffff)return 0;
    return ((p&BTN_RIGHT)?1:0)|((p&BTN_LEFT)?2:0)|((p&BTN_DOWN)?4:0)|((p&BTN_UP)?8:0)
        |((p&BTN_START)?16:0)|((p&BTN_SELECT)?32:0)|((p&BTN_B)?64:0)|((p&BTN_A)?128:0);
}
static volatile u8 pads[2];
static void field(void){
    base_fields++;audio_due=1;
    pads[0]=read_pad(0);pads[1]=read_pad(1);
    if(!playing)return;
    ApuFrameTick();
    SoundTick();
    if(playing==1){
        BaseTick(pads[0],pads[1]);
        if((nes_01a&7)==5 && !nes_025){
            cycle=(cycle+1)&3;
            jungle_palette[BASE_CYCLE_INDEX]=pgm_read_byte(base_cycle+cycle+(shown==5?4:0));
        }
    }
    asm volatile(".global BaseLogicDone\nBaseLogicDone:" ::: "memory");
}

void refill_audio(void) asm("BaseRefill");
void __attribute__((noinline)) refill_audio(void){
    audio_due=0;
    u8 request;u16 tail;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){request=sample_request;sample_request=0;tail=pcm_tail-(u16)pcm_ring;}
    if(request){
        pcm_source=(u16)pcm_samples+pgm_read_word(pcm_offsets+request-1);
        pcm_remaining=request==1?pgm_read_word(pcm_offsets+1):sizeof pcm_samples-pgm_read_word(pcm_offsets+1);
    }
    u16 free=(tail-pcm_head-1)&511;
    while(free){
        u8 count=free>64?64:free;
        if(512-pcm_head<count)count=512-pcm_head;
        u8 take=pcm_remaining<count?pcm_remaining:count;
        memcpy_P(pcm_ring+pcm_head,(const void*)pcm_source,take);
        pcm_source+=take;pcm_remaining-=take;
        memset(pcm_ring+pcm_head+take,0,count-take);
        pcm_head=(pcm_head+count)&511;free-=count;
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){pcm_head_address=(u16)pcm_ring+pcm_head;}
    }
}
static inline void service(void){if(audio_due)refill_audio();}
static u16 clock_now(void){u16 v;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){v=base_fields;}return v;}

static void spoil(u8 y,u8 h,u16 cells){
    while(h--){rows.stale[0][y]|=cells;rows.stale[1][y]|=cells;y++;}
}
static const u16 from_cell[17] PROGMEM={0xffff,0xfffe,0xfffc,0xfff8,0xfff0,0xffe0,0xffc0,0xff80,0xff00,0xfe00,0xfc00,0xf800,0xf000,0xe000,0xc000,0x8000,0};
static u16 cells_of(u8 x,u8 w){return pgm_read_word(from_cell+(x>>2))&~pgm_read_word(from_cell+((u8)(x+w+3)>>2));}

/* ---- room pictures ---- */
static void copy_rows(u8 until){
    Place p;memcpy_P(&p,rooms+copy_room,sizeof p);
    while(copied<until){
        get_row(p.bank,p.high+copied,p.x,work,64);put_row(0,copied,64,64);copied++;service();
    }
}
static void wall_pictures(void){
    while(patch_tail!=base_patch_head){
        const volatile u8 *q=base_patches+(u8)(patch_tail*3);
        u8 code=q[0]&127,y=q[1]/2,x=q[2];patch_tail=(patch_tail+1)&15;
        u8 w=8,h=16;const u8 *from=base_big+(u16)(shown==5?code+4:code)*128;
        if(x&1){w=4;h=8;from=base_small+(u16)code*32;}
        x=(x&0xf8)/4;
        if(y>=112)continue;
        spoil(y,h,cells_of(x,w));
        while(h--){memcpy_P(work,from,w);put_row(0,y++,64+x,w);from+=w;}
        service();
    }
}
static void fence(void){
    u8 step=base_fence;
    if(shown || step==fence_drawn)return;
    fence_drawn=step;
    const u8 *from=base_fence_tiles+(u8)(step*32);
    for(u8 r=0;r<8;r++){
        for(u8 i=0;i<18;i++){
            u8 t=1;if(r<4)t=i==0||i==17?0:(i==1?2:(i==16?3:1));
            u16 v=pgm_read_word(from+t*8+(r&3)*2);((u16*)work)[i]=v;
        }
        put_row(0,68+r+(r&4),64+14,36);
    }
    spoil(68,4,cells_of(14,36));spoil(76,4,cells_of(14,36));
}
/* picture on screen: 0 the room, 1-3 the walk to the next one, 5 the boss */
static void choose_picture(void){
    u8 room,phase;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){room=nes_064;phase=nes_065;}
    if(room>5)room=5;
    u8 want=room==5?5:phase;if(want>3 && want!=5)want=3;
    if(copy_room==room && copied==112 && shown==want)return;
    if(want && want<4){
        if(copy_room!=room+1){copy_room=room+1;copied=0;}
    }else if(copy_room!=room){copy_room=room;copied=0;}
    if(shown!=want){
        if(want==5){video_ready=0;playing|=0;}
        if(!want || want==5)copy_rows(112);
        shown=want;fence_drawn=255;win_top=want==5?0:4;
        memcpy_P(&clean,places+(want<4?want:0),sizeof clean);
        spoil(0,112,0xffff);
    }else copy_rows(copied+3>112?112:copied+3);
}

/* ---- life medals, drawn into the clean picture when they change ---- */
/* GAME OVER in a 3x5 font at the port's own size, white on a black box;
 * the NES letters are unreadable at half size */
static const u8 over_font[9][5] PROGMEM={
    {3,4,5,5,3},{2,5,7,5,5},{5,7,7,5,5},{7,4,6,4,7},{0,0,0,0,0},
    {2,5,5,5,2},{5,5,5,5,2},{7,4,6,4,7},{6,5,6,5,5}};
static void pixel(u8 x,u8 c){u8 *p=work+x/2;*p=x&1?(*p&0xf0)|c:(*p&15)|c<<4;}
static void over_row(u8 y,u8 x0){
    if(y>6)return;
    for(u8 x=x0-1;x<x0+36;x++)pixel(x,1);
    if(!y || y==6)return;
    for(u8 k=0;k<9;k++){
        u8 bits=pgm_read_byte(&over_font[k][y-1]);
        for(u8 dx=0;dx<3;dx++)if(bits&(4>>dx))pixel(x0+k*4+dx,2);
    }
}
static u8 hud_old[3];
static void hud(void){
    u8 want[3]={shown,0,0};
    for(u8 i=0;i<2;i++){
        const volatile u8 *p=nes_P+i*P_STRIDE;u8 n=p[P_LIVES];
        want[1+i]=i && !nes_022?0:(p[P_OVER]?5:(n>4?4:n));
    }
    if(!memcmp(want,hud_old,3))return;
    memcpy(hud_old,want,3);
    Place p;memcpy_P(&p,rooms+(shown==5?5:0),sizeof p);      /* the picture without medals */
    u8 top=shown==5?1:5;
    for(u8 y=0;y<8;y++){
        get_row(p.bank,p.high+top+y,p.x,work,64);
        for(u8 i=0;i<2;i++){
            u8 n=want[1+i];
            if(n==5){over_row(y,i?88:8);continue;}
            for(u8 k=0;k<n;k++)for(u8 b=0;b<2;b++){
                u8 v=pgm_read_byte(base_medals+i*80+y*2+b);
                u8 *q=work+4+k*3+(i?44:0)+b;
                if(v&0xf0)*q=(*q&15)|(v&0xf0);
                if(v&15)*q=(*q&0xf0)|(v&15);
            }
        }
        put_row(clean.bank,clean.high+top+y,clean.x,64);service();
    }
    spoil(top,8,0xffff);
}

/* ---- sprites ---- */
static u8 object_count;
static void add(const volatile u8 *p,u8 code,u8 attr,u8 y,u8 x){
    if(code<2 || code>=BASE_CODES)return;
    u8 id=pgm_read_byte(base_code_to_id+code);if(id==255)return;
    BaseSprite s;memcpy_P(&s,base_sprite+id,sizeof s);
    if(s.width&128){
        if((attr&5)==5)memcpy_P(&s,base_sprite+id+1,sizeof s);
        else if((attr&4) && p<nes_P+2*P_STRIDE && p>=nes_P)memcpy_P(&s,base_sprite+id+2,sizeof s);
        s.width&=127;
    }
    /* The NES shows a sprite one line below its position; round to the pixel seen
     * when every second line and column is taken. */
    s16 top=(s16)y+((attr&8)?3:2)-(shown==5?16:8);
    top=(top>>1)+(attr&128?-(s8)(s.height+s.top):s.top);
    s8 left=attr&64?-(s8)(s.width+s.left):s.left;
    u8 half=((x+1)&2) && !(attr&32);
    s16 at=(s16)((u16)(x+1)>>2)+left;
    u8 w=s.width,h=s.height,cut_x=0,cut_y=0;
    if(top<win_top){if(win_top-top>=h)return;cut_y=win_top-top;h-=cut_y;top=win_top;}
    if(top>=win_end)return;
    if(top+h>win_end)h=win_end-top;
    if(at<0){if(-at>=w)return;cut_x=-at;w-=cut_x;at=0;}
    if(at>=64)return;
    if(at+w>64)w=64-at;
    const u8 *from=base_pixels+s.offset;
    if(attr&128){cut_y=s.height-1-cut_y;}
    if(attr&64){cut_x=s.width-1-cut_x;}
    from+=(u16)cut_y*s.width+cut_x;
    Object *o=objects+object_count++;
    o->y=top;o->h=h;o->x=at;o->w=w;o->step=attr&128?-s.width:s.width;
    o->flags=(attr&64?1:0)|(attr&32?2:0)|(half?4:0);o->from=from;
}
static void gather(void){
    u16 before,after;
    do{
        before=clock_now();object_count=0;
        /* drawn first lies behind: players, shots, then the enemies */
        for(u8 i=0;i<2;i++){const volatile u8 *p=nes_P+i*P_STRIDE;add(p,p[P_SPRITE],p[P_ATTR],p[P_Y],p[P_X]);}
        const volatile u8 *p=nes_B;
        for(u8 i=0;i<16;i++,p+=B_STRIDE)if(p[B_SPRITE])add(p,p[B_SPRITE],p[B_ATTR],p[B_Y],p[B_X]);
        p=nes_E;
        for(u8 i=0;i<16;i++,p+=E_STRIDE)if(p[E_SPRITE])add(p,p[E_SPRITE],p[E_ATTR],p[E_Y],p[E_X]);
        after=clock_now();
    }while(before!=after);
    memset(rows.fresh,0,sizeof rows.fresh);memset(first,255,sizeof first);
    for(u8 i=object_count;i--;){
        Object *o=objects+i;
        next[i]=first[o->y];first[o->y]=i;
        u8 w=o->w;if((o->flags&4) && o->x+w<64)w++;
        u16 cells=cells_of(o->x,w);
        for(u16 *f=rows.fresh+o->y,*e=f+o->h;f<e;f++)*f|=cells;
    }
}
static void present(void){
    if(video_ready)WaitVsync(1);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        video_row_base=back?0x80:0;video_high=video_row_base+win_top;video_row_limit=video_row_base+112;base_presented++;
        u8 lines=(win_end-win_top)*2;render_lines_count=lines;first_render_line=20+(u8)(224-lines)/2;
    }
    asm volatile(".global BasePresented\nBasePresented:" ::: "memory");
    back^=1;
}
/* A picture must start at the top of a field. */
static void video_on(void){
    if(video_ready)return;
    while(sync_phase && sync_pulse>7)service();
    video_ready=1;
}

static void text_row(u8 row,const char *text){
    u8 x=8;
    for(u8 ch;(ch=pgm_read_byte(text++));x+=6){
        u8 glyph=ch>='A'&&ch<='Z'?ch-'A':255;
        if(glyph==255)continue;
        for(u8 dx=0;dx<5;dx++)if(pgm_read_byte(menu_font+glyph*5+dx)&(1<<row)){
            u8 *p=work+(x+dx)/2;*p=(x+dx)&1?(*p&0xf0)|2:(*p&15)|0x20;
        }
    }
}
static void message(const char *top,const char *below){
    for(u8 copy=0;copy<2;copy++){
        for(u8 y=0;y<112;y++){
            memset(work,0x11,64);
            if(y>=40 && y<47)text_row(y-40,top);
            if(y>=64 && y<71)text_row(y-64,below);
            put_row(0,(back?0x80:0)+y,0,64);service();
        }
        present();
    }
}

/* Lives and weapon of a player as Jungle left them. */
static void carry(u8 i,u16 player,u16 lives){
    JunglePlayer p;u8 n;volatile u8 *q=nes_P+i*P_STRIDE;
    SpiRamReadInto(1,BUNDLE_CARRY+player,&p,sizeof p);
    SpiRamReadInto(1,BUNDLE_CARRY+lives,&n,1);
    q[P_LIVES]=n;q[P_OVER]=p.state==2;
    q[P_WEAPON]=(p.weapon>4?0:p.weapon)|(p.rapid?16:0);
}
static void start(u8 two,u8 from_jungle){
    playing=0;
    memset((void*)nes_globals,0,nes_globals_end-nes_globals);
    patch_tail=0;cycle=0;
    nes_02c=4;nes_030=1;nes_03c=nes_03e=nes_7e0=0xc8;nes_040=1;nes_058=5;nes_0fc=0xe8;
    nes_P[P_LIVES]=2;
    if(two){nes_022=1;nes_P[P_STRIDE+P_LIVES]=2;}else nes_P[P_STRIDE+P_OVER]=1;
    if(from_jungle){
        carry(0,offsetof(JungleGame,player),offsetof(JungleGame,lives));
        if(two)carry(1,offsetof(JungleGame,player2),offsetof(JungleGame,lives2));
    }
    copy_room=255;shown=255;hud_old[0]=255;base_fence=0;
    video_ready=0;
    SpiRamReadInto(0,0x7000,jungle_palette,16);
    SoundReset(1);SoundReset(0x3e);
}
/* Back to the launcher. Comes back only when the card cannot be read. */
static void leave(void){
    u8 was=playing;
    video_ready=0;playing=0;ApuReset();
    BundleBoot(0,bundle_choice,3,(u8*)&rows);
    memset(&rows,0,sizeof rows);spoil(0,112,0xffff);playing=was;
}
int main(void){
    UCSR0B=0;
    ApuReset();ApuWrite(0x4015,0x0f);   /* as the NES reset code leaves it */
    pcm_tail=(u16)pcm_ring;pcm_head=511;pcm_head_address=(u16)pcm_ring+511;
    if(BundleLoadLevel((u8*)&rows))for(;;){}
    memset(&rows,0,sizeof rows);video_row_limit=112;
    SetUserPostVsyncCallback(field);
    u8 two=bundle_choice!=0,old=255;
    start(two,bundle_result==1);playing=1;
    u16 last=clock_now();
    for(;;){
        service();
        u8 pad=pads[0];
        if((pad&48)==48)leave();
        u8 over=0;
        if(nes_02c!=4 && nes_02c!=8 && nes_02c!=9 && nes_02c!=10)over=(nes_P[P_OVER] && nes_P[P_STRIDE+P_OVER])?2:1;
        if(over){
            playing=2;
            video_on();
            message(over==2?PSTR("GAME OVER"):PSTR("BASE CLEAR"),over==2?PSTR("START TO RETRY"):PSTR("START FOR MENU"));
            do{old=pads[0];WaitVsync(1);service();}while(!(pads[0]&16) || (old&16));
            if(over==1)leave();
            while(pads[0]&16)service();
            start(two,0);playing=1;last=clock_now();continue;
        }
        u8 whole=shown;
        wall_pictures();choose_picture();hud();fence();
        gather();
        asm volatile(".global BaseComposeStart\nBaseComposeStart:" ::: "memory");
        BaseCompose(rows.stale[back],back?0x80:0);
        while((u16)(clock_now()-last)<2 && video_ready)service();
        if(video_ready && (u16)(clock_now()-last)>2 && shown==whole)base_late++;
        if(!video_ready){
            SpiRamReadInto(0,shown==5?0x7010:0x7000,jungle_palette,16);
            present();video_on();
        }else present();
        last=clock_now();
    }
}

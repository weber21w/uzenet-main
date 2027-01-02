/* 128x96, 16-color SPI renderer. Native simulation runs independently on ESP. */
#include <uzebox.h>
#include <spiram.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <string.h>
#include <stdio.h>
#include "coproc/link.h"
#include "net.h"
#include "sfx.h"
#include "package.h"
#include "font.h"
#include "rink_blocks.h"
#include "pose_bytes.h"
#include "faceoff.h"
#include "native/presentation.h"
extern volatile uint8_t sync_phase,sync_pulse;
extern uint8_t nhl_palette[16];
extern void NhlBlitRam(uint8_t*,const uint8_t*,uint8_t);
extern void NhlBlitRamOdd(uint8_t*,const uint8_t*,uint8_t);
extern void NhlBlitRaw(uint8_t*,const uint8_t*,uint8_t,uint8_t,uint8_t);
extern void NhlBlitRawOdd(uint8_t*,const uint8_t*,uint8_t,uint8_t,uint8_t);
volatile uint8_t video_ready,video_busy,video_misses,video_bank,video_high;
volatile uint16_t nhl_presented,nhl_late_draws;
volatile uint8_t nhl_scene;
static uint8_t copy[280],strip[2][64],*work=strip[0],back;
typedef struct{int8_t x,y,top,bot;uint8_t fx;uint16_t key;NhlPoseCrop crop;} Object;
typedef struct{int8_t x,y;uint16_t key;} OldObject;
static Object objects[15];static OldObject history[2][15];
static uint8_t puck_index,count,old_count[2],old_overlay[2],old_marker_x[2][4];
static int8_t old_marker_y[2][4],puck_y;
static uint8_t pose_lut[48],raw_row[24],team_pal[3]={0,1,2},custom_pal,cur_home=255,cur_away=255;
static uint16_t crop_frame[8];
static NhlPoseCrop crop_val[8];
static uint8_t m_count,m_min_y,m_max_y,m_x[4],m_col[4];
static int8_t m_top[4];
static uint8_t stats_mode,stats_page,stats_team,stats_player,final_page;
static uint16_t stats_old;
static uint16_t bands[12];
static uint8_t left[96],right[96];
static int16_t old_top[2]={-999,-999},old_x[2]={-999,-999};
static char lines[4][28],hud[28];
static uint32_t old_hud_hash[2];
static uint8_t old_hud_len[2];
static const char team_abbr[28][4] PROGMEM={
    "ANH","BOS","BUF","CGY","CHI","DAL","DET","EDM","FLA","HFD",
    "LA","MTL","NJ","NYI","NYR","OTW","PHI","PIT","QUE","SJ",
    "STL","TB","TOR","VAN","WSH","WPG","ASE","ASW"
};
static const uint8_t team_ovr[28] PROGMEM={
    52,76,73,75,78,67,75,67,51,66,74,73,68,66,
    74,55,69,75,71,56,69,56,72,71,70,72,91,89
};
/* Authentic 1994 team colors on Uzebox 3:3:2 DAC (BBGGGRRR), rendered via
 * rink-unused palette entries 10 (Home trim/pants) and 12 (Away jersey). */
static const uint8_t team_dac[28] PROGMEM={
    0x83,0x2f,0xd0,0x0e,0x06,0x68,0x07,0xd0,0x46,0x30,
    0x52,0x06,0x07,0xd8,0xd1,0x05,0x1f,0x37,0xe1,0xa8,
    0xd0,0x88,0xc8,0x27,0x46,0xd0,0xc4,0x27
};
static void team_tag(uint8_t id,char out[4]){strcpy_P(out,team_abbr[id<28?id:11]);}
static void apply_team_colors(uint8_t home,uint8_t away){
    cur_home=home;cur_away=away;
    if(home==11&&away==10){team_pal[0]=0;team_pal[1]=1;team_pal[2]=2;custom_pal=0;return;}
    team_pal[0]=3;team_pal[1]=4;team_pal[2]=2;custom_pal=1;
    nhl_palette[10]=pgm_read_byte(team_dac+(home<28?home:11));
    nhl_palette[12]=pgm_read_byte(team_dac+(away<28?away:10));
    memcpy_P(pose_lut,nhl_custom_luts,32);
}
static uint16_t fields(void){uint16_t a,b;do{a=nhl_fields;b=nhl_fields;}while(a!=b);return a;}
static void bus_wait(void){while(video_ready&&sync_phase&&((sync_pulse>=21&&sync_pulse<=216)||sync_pulse<=2)){} }
static void write_row(uint8_t y,uint8_t x,const void *p,uint8_t n){bus_wait();video_busy=1;SpiRamWriteFrom(0,(back?FRAMEBUFFER_BANK_BYTES:0)+(uint16_t)y*FRAMEBUFFER_STRIDE+x,p,n);video_busy=0;}
static void read_pose(uint32_t at,void *p,uint8_t n){
    bus_wait();video_busy=1;SpiRamReadInto(at>>16,(uint16_t)at,p,n);video_busy=0;
}
void NhlReadPoseIndex(uint16_t frame,NhlPoseCrop *crop){
    read_pose(POSE_IMAGE_SPI_OFFSET+(uint32_t)(frame-1)*8,crop,8);
}
static void pixel(int x,uint8_t c){if(x<0||x>=128)return;uint8_t *b=work+(x>>1);if(x&1)*b=(*b&240)|c;else *b=(*b&15)|(c<<4);}
static void text_at(const char *s,int x,int y,int top,uint8_t color){
    if(y<top||y>=top+5)return;
    for(;*s;s++,x+=4){uint8_t c=(uint8_t)*s,index=0;
        if(c>='0'&&c<='9')index=c-'0'+1;else if(c>='A'&&c<='Z')index=c-'A'+11;else if(c==':')index=37;else if(c=='-')index=38;
        uint8_t row=pgm_read_byte(nhl_font+index*5+y-top);for(uint8_t bit=0;bit<3;bit++)if(row&(4>>bit))pixel(x+bit,color);
    }
}
static void text(const char *s,int y,int top,uint8_t color){
    if(y<top||y>=top+5)return;
    text_at(s,(128-(int)strlen(s)*4)/2,y,top,color);
}
static void mark(int x,int y,int w,int h){
    int end=x+w,bottom=y+h;if(x>=128||end<=0||y>=96||bottom<=0)return;
    if(x<0)x=0;if(end>128)end=128;if(y<0)y=0;if(bottom>96)bottom=96;
    x/=2;end=(end+1)/2;for(;y<bottom;y++){if(x<left[y])left[y]=x;if(end>right[y])right[y]=end;}
}
static void add(int x,int y){
    if(x+5<=0||x>=128||y+4<=0||y>=96||count>=15)return;
    objects[count++]=(Object){x,y,y,y+3,0,0xffff,{0,0,0,0,0}};
}
static void add_pose(int x,int y,uint16_t frame,uint8_t palette,uint8_t flip){
    if(x+24<=0||x>=128||y+24<=0||y>=96||count>=15)return;
    if(!frame||frame>976)frame=1;
    Object *o=objects+count;o->x=x;o->y=y;o->key=frame|((uint16_t)palette<<10)|((uint16_t)flip<<12);
    uint8_t slot=(uint8_t)(frame^(frame>>4))&7;
    if(crop_frame[slot]==frame){o->crop=crop_val[slot];}
    else{
        NhlReadPoseIndex(frame,&o->crop);
        if((o->crop.height&&!o->crop.width)||o->crop.x+o->crop.width>12||o->crop.y+o->crop.height>24||
           o->crop.offset<976UL*8||o->crop.offset>SPRITE_IMAGE_BYTES||
           (uint16_t)o->crop.width*o->crop.height>SPRITE_IMAGE_BYTES-o->crop.offset){nhl_error=29;return;}
        crop_frame[slot]=frame;crop_val[slot]=o->crop;
    }
    uint8_t dy=(flip&2)?24-o->crop.y-o->crop.height:o->crop.y;
    o->top=y+dy;o->bot=o->top+o->crop.height;
    o->fx=((flip&1)?12-o->crop.x-o->crop.width:o->crop.x)*2;
    count++;
}
static uint16_t snap_word(uint16_t at){return copy[at]|((uint16_t)copy[at+1]<<8);}
static __attribute__((noinline)) void stats(void){
    uint16_t pad=ReadJoypad(0),edge=pad&~stats_old;stats_old=pad;
    if(copy[2]&4){
        if(edge&4)final_page=(uint8_t)((final_page+1)%((copy[2]&16)?1:3));
        nhl_stats_page=0;stats_mode=0;return;
    }
    final_page=0;
    if(copy[2]&64){nhl_stats_page=0;stats_mode=0;return;}
    if(!(copy[2]&1)){stats_mode=0;return;}
    if(copy[2]&8){
        if(copy[14]==5){
            static const char lcn[7][4] PROGMEM={"SC1","SC2","CHK","PP1","PP2","PK1","PK2"};
            char tag[4];team_tag(copy[(copy[18]&128)?271:270],tag);
            uint8_t sl=copy[22];
            snprintf_P(lines[0],28,PSTR("EDIT %s %S"),tag,lcn[copy[18]&7]);
            snprintf_P(lines[1],28,PSTR("%SLW N%u  %SC N%u"),sl==0?PSTR("-"):PSTR(""),copy[26],sl==1?PSTR("-"):PSTR(""),copy[30]);
            snprintf_P(lines[2],28,PSTR("%SRW N%u  %SLD N%u"),sl==2?PSTR("-"):PSTR(""),copy[34],sl==3?PSTR("-"):PSTR(""),copy[38]);
            snprintf_P(lines[3],28,PSTR("%SRD N%u  X:BACK"),sl==4?PSTR("-"):PSTR(""),copy[42]);
            return;
        }
        uint8_t base=copy[14]>=4?1:0;
        for(uint8_t r=0;r<4;r++){
            uint8_t item=base+r;const char *mk=copy[14]==item?PSTR("-"):PSTR("");
            if(item==0)snprintf_P(lines[r],28,PSTR("%SGOALIE CONTROL %S"),mk,copy[18]?PSTR("MAN"):PSTR("AUTO"));
            else if(item==1)snprintf_P(lines[r],28,PSTR("%SDEFENSE CONTROL %S"),mk,copy[22]?PSTR("ON"):PSTR("OFF"));
            else if(item==2){
                if(copy[26]==255)snprintf_P(lines[r],28,PSTR("%SGOALIE EMPTY"),mk);
                else snprintf_P(lines[r],28,PSTR("%SGOALIE %u"),mk,copy[26]+1);
            }
            else if(item==3)snprintf_P(lines[r],28,PSTR("%STIMEOUT %u"),mk,copy[30]);
            else snprintf_P(lines[r],28,PSTR("%SEDIT LINES"),mk);
        }
        return;
    }
    if(edge&4){stats_mode=(stats_mode+1)%4;stats_page=0;}
    uint8_t pages=stats_mode==1?6:7;
    if(edge&16)stats_page=stats_page?stats_page-1:pages-1;
    if(edge&32)stats_page=(stats_page+1)%pages;
    if(edge&2)stats_team^=1;
    if(edge&256)stats_player=(stats_player+1)&3;
    uint8_t pref=(stats_mode==1&&stats_page>=4?64:0)|(stats_mode>=2?stats_page:0)|(stats_team?128:0);
    nhl_stats_page=pref;
    if(!stats_mode)return;
    if(copy[1]!=pref){strcpy_P(lines[0],PSTR("LOADING STATS"));lines[1][0]=lines[2][0]=lines[3][0]=0;return;}
    if(stats_mode==1){
        static const char labels[24][10] PROGMEM={"GOALS","SHOTS","CHECKS","PASSES","PASS OK","FACEOFFS","PENALTIES","PIM","PP GOALS","PP CHANCE","PP SHOTS","SH GOALS","ATOP","BREAKAWAY","ONETIMER","PEN SHOT","PP TIME","SH SHOTS","BA GOALS","OT GOALS","PS GOALS","OT SWINGS","PER SHOTS",""};
        uint8_t start=stats_page*4,offset=(stats_page&3)*4;
        for(uint8_t row=0;row<4;row++){
            uint16_t at=96+(offset+row)*4;
            snprintf_P(lines[row],28,PSTR("%S %u %u"),labels[start+row],snap_word(at),snap_word(at+2));
        }
    }else if(stats_mode==2){
        for(uint8_t row=0;row<4;row++){
            uint16_t at=160+(uint16_t)row*24;uint8_t number=copy[at+1],jersey=(number>>4)*10+(number&15);
            if(copy[at]==255){lines[row][0]=0;continue;}
            if(copy[at+22]&128)snprintf_P(lines[row],28,PSTR("G%u GA%u SA%u"),jersey,copy[at+2],copy[at+4]);
            else snprintf_P(lines[row],28,PSTR("N%u G%u A%u S%u P%u"),jersey,copy[at+2],copy[at+3],copy[at+4],copy[at+5]);
        }
    }else{
        uint16_t at=160+(uint16_t)stats_player*24;
        if(copy[at]==255){strcpy_P(lines[0],PSTR("NO PLAYER"));lines[1][0]=lines[2][0]=lines[3][0]=0;return;}
        for(uint8_t row=0;row<4;row++)snprintf_P(lines[row],28,PSTR("%u:%u %u:%u %u:%u"),row*3+1,copy[at+9+row*3],row*3+2,copy[at+10+row*3],row*3+3,copy[at+11+row*3]);
    }
}
#include "presentation.inc"
static void prepare(void){
    uint8_t index=nhl_latest;memcpy(copy,nhl_snapshot[index],280);count=0;
    flash_phase=(fields()>>4)&1;
    if(nhl_scene==1){
        if(copy[270]<28&&copy[271]<28&&(copy[270]!=cur_home||copy[271]!=cur_away))apply_team_colors(copy[270],copy[271]);
        stats();
        add_pose((int)copy[264]-12,(int)copy[265]-32-20,407,2,0);
        add_pose((int)copy[266]-12,(int)copy[267]-32-20,408,2,0);
        for(uint8_t i=0;i<12;i++)if(copy[13+i*4]!=255){
            uint8_t flip=copy[15+i*4]&3;
            add_pose((int)copy[12+i*4]-((flip&1)?11:12),(int)copy[13+i*4]-32-((flip&2)?3:20),snap_word(72+i*2),i>=6,flip);
        }
        if(copy[61]!=255&&!(copy[VIEW_FLAGS]&VIEW_FACEOFF))add((int)copy[60]-2,(int)copy[61]-8-1);
    }
    for(uint8_t i=1;i<count;i++){Object o=objects[i];uint8_t j=i;while(j&&objects[j-1].y>o.y){objects[j]=objects[j-1];j--;}objects[j]=o;}
    ui_prepare();puck_index=255;puck_y=100;
    for(uint8_t i=0;i<count;i++)if(objects[i].key==0xffff){puck_index=i;puck_y=objects[i].y;}
    memset(bands,0,sizeof(bands));
    int8_t min_vis=nhl_scene==1?8:0;
    for(uint8_t i=0;i<count;i++){
        if(objects[i].key==0xffff||!objects[i].crop.width)continue;
        int y=objects[i].top,end=objects[i].bot;
        if(y<min_vis)y=min_vis;if(end>96)end=96;
        if(y>=end)continue;
        for(uint8_t band=(uint8_t)y>>3;band<((uint8_t)(end+7)>>3);band++)bands[band]|=(uint16_t)1<<i;
    }
    m_count=0;m_min_y=96;m_max_y=0;
    if(nhl_scene==1){
        for(uint8_t s=0;s<4;s++)if(copy[3]&(1<<s)){
            uint8_t i=copy[62+s];
            if(i<12&&copy[13+i*4]!=255){
                int ty=(int)copy[13+i*4]-55;
                if(ty+4>8&&ty<96){
                    m_x[m_count]=copy[12+i*4];m_top[m_count]=(int8_t)ty;m_col[m_count]=ui_color(s);m_count++;
                    uint8_t lo=ty<8?8:(uint8_t)ty,hi=ty+4>96?96:(uint8_t)(ty+4);
                    if(lo<m_min_y)m_min_y=lo;if(hi>m_max_y)m_max_y=hi;
                }
            }
        }
    }
    uint16_t sec=snap_word(9);
    char ht[4],vt[4];team_tag(copy[270],ht);team_tag(copy[271],vt);
    static const char per_lbl[4][3] PROGMEM={"P1","P2","P3","OT"};
    const char *pl=per_lbl[copy[8]>=1&&copy[8]<=4?copy[8]-1:0];
    if(copy[2]&16)snprintf_P(hud,sizeof(hud),PSTR("%s %u %s %u R%u 0:%02u"),vt,copy[7],ht,copy[6],copy[8],sec%60);
    else if(!(copy[VIEW_FLAGS]&VIEW_STOPPED)&&(copy[VIEW_SFX]&(VIEW_SFX_PP_HOME|VIEW_SFX_PP_AWAY)))
        snprintf_P(hud,sizeof(hud),PSTR("%s %u %s %u %S %u:%02u %S"),vt,copy[7],ht,copy[6],pl,sec/60,sec%60,(copy[VIEW_SFX]&VIEW_SFX_PP_HOME)?PSTR("HPP"):PSTR("VPP"));
    else snprintf_P(hud,sizeof(hud),PSTR("%s %u %s %u %S %u:%02u"),vt,copy[7],ht,copy[6],pl,sec/60,sec%60);
    if(copy[2]&8){
        if(copy[14]==5)snprintf_P(hud,sizeof(hud),PSTR("Y:LN LR:SWP S%u H%u E%u"),copy[46]>>4,copy[46]&7,copy[54]);
        else strcpy_P(hud,PSTR("X CLOSE START RESUME"));
    }
    else if((copy[2]&1)&&stats_mode==3){uint16_t at=160+(uint16_t)stats_player*24;snprintf_P(hud,sizeof(hud),PSTR("WC %u ENERGY %u"),copy[at+8],snap_word(at+6));}
    if(nhl_scene==1&&(copy[2]&64)){
        const char *ended=per_lbl[copy[8]>=2&&copy[8]<=4?copy[8]-2:0];
        snprintf_P(lines[0],28,PSTR("END %S %s %u - %s %u"),ended,vt,copy[7],ht,copy[6]);
        snprintf_P(lines[1],28,PSTR("SOG %s %u - %s %u"),vt,snap_word(102),ht,snap_word(100));
        snprintf_P(lines[2],28,PSTR("HIT %u-%u FO %u-%u"),snap_word(106),snap_word(104),snap_word(118),snap_word(116));
        snprintf_P(lines[3],28,PSTR("START FOR %S"),pl);
    }else if(nhl_scene==1&&(copy[2]&4)){
        if((copy[2]&16)||final_page==0){
            snprintf_P(lines[0],28,PSTR("FINAL %s %u - %s %u"),vt,copy[7],ht,copy[6]);
            if(copy[2]&16){
                snprintf_P(lines[1],28,PSTR("SHOOTOUT %u ROUNDS"),copy[272]);
                snprintf_P(lines[2],28,PSTR("%s WINS"),copy[6]>=copy[7]?ht:vt);
                strcpy_P(lines[3],PSTR("START FOR REMATCH"));
            }else{
                snprintf_P(lines[1],28,PSTR("P1 %u-%u P2 %u-%u P3 %u-%u"),copy[273],copy[272],copy[275],copy[274],copy[277],copy[276]);
                if(copy[2]&128){
                    if(copy[6]>copy[7]){
                        if(copy[14]>=3)snprintf_P(lines[2],28,PSTR("STANLEY CUP CHAMP %s"),ht);
                        else snprintf_P(lines[2],28,PSTR("RD%u WIN - NEXT RD%u"),copy[14]+1,copy[14]+2);
                    }else snprintf_P(lines[2],28,PSTR("ELIMINATED RD%u"),copy[14]+1);
                }else if(copy[2]&32){
                    if(copy[14]>=4||copy[18]>=4)snprintf_P(lines[2],28,PSTR("CUP CHAMP %s %u-%u"),copy[14]>=4?ht:vt,copy[14]>=4?copy[14]:copy[18],copy[14]>=4?copy[18]:copy[14]);
                    else snprintf_P(lines[2],28,PSTR("SER %s %u - %s %u"),vt,copy[18],ht,copy[14]);
                }else if(copy[278]||copy[279])snprintf_P(lines[2],28,PSTR("OT %u-%u"),copy[279],copy[278]);
                else lines[2][0]=0;
                strcpy_P(lines[3],PSTR("SEL:STARS START:NEXT"));
            }
        }else if(final_page==1){
            static const char ord_lbl[3][4] PROGMEM={"1ST","2ND","3RD"};
            for(uint8_t s=0;s<3;s++){
                uint8_t fl=copy[22+s*12],jn=copy[26+s*12],st=copy[30+s*12];
                if(!(fl&128)){lines[s][0]=0;continue;}
                const char *tt=(fl&1)?vt:ht;
                if(fl&2)snprintf_P(lines[s],28,PSTR("%S %s G%u %uSV"),ord_lbl[s],tt,jn,st);
                else snprintf_P(lines[s],28,PSTR("%S %s N%u %uG %uA"),ord_lbl[s],tt,jn,st>>4,st&15);
            }
            strcpy_P(lines[3],PSTR("SEL:STATS START:NEXT"));
        }else{
            snprintf_P(lines[0],28,PSTR("SOG %s %u - %s %u"),vt,snap_word(102),ht,snap_word(100));
            snprintf_P(lines[1],28,PSTR("HIT %u-%u FO %u-%u"),snap_word(106),snap_word(104),snap_word(118),snap_word(116));
            snprintf_P(lines[2],28,PSTR("PP %u-%u %u-%u PIM %u-%u"),snap_word(130),snap_word(134),snap_word(128),snap_word(132),snap_word(126),snap_word(124));
            strcpy_P(lines[3],PSTR("SEL:SCORE START:NEXT"));
        }
    }
}
static void draw_puck_row(Object *o,uint8_t y){
    uint8_t row=y-o->y;
    if(row==0){pixel(o->x+1,14);pixel(o->x+2,flash_phase?2:8);pixel(o->x+3,14);}
    else if(row==1){pixel(o->x,14);for(uint8_t i=1;i<4;i++)pixel(o->x+i,1);pixel(o->x+4,14);}
    else if(row==2){pixel(o->x+1,14);pixel(o->x+2,1);pixel(o->x+3,14);}
}
static void blit_pose_row(uint8_t *dst,const uint8_t *src,int x,uint8_t n,uint8_t palette,uint8_t flip){
    uint8_t width=n*2;
    if(x>=0&&x+width<=128){
        if(x&1)NhlBlitRawOdd(dst+(x>>1),src,n,palette,flip);
        else NhlBlitRaw(dst+(x>>1),src,n,palette,flip);
    }else{
        uint8_t sprite_row[13];
        work=dst;
        const uint8_t *lut=nhl_pose_bytes+((uint16_t)palette<<8);
        for(uint8_t i=0;i<n;i++){
            uint8_t b=src[(flip&1)?n-1-i:i];if(flip&1)b=(b<<4)|(b>>4);
            sprite_row[i]=pgm_read_byte(lut+b);
        }
        for(uint8_t j=0;j<width;j++){uint8_t color=(j&1)?sprite_row[j/2]&15:sprite_row[j/2]>>4;if(color)pixel(x+j,color);}
    }
}
static void draw_pose_strip(Object *o,uint8_t y0,uint8_t active_mask){
    uint8_t r0=o->top>(int8_t)y0?(uint8_t)o->top:y0;
    uint8_t r1=o->bot<(int8_t)(y0+2)?(uint8_t)o->bot:(uint8_t)(y0+2);
    if(r0>=r1)return;
    if(r0==y0&&!(active_mask&1))r0++;
    if(r1==y0+2&&!(active_mask&2))r1--;
    if(r0>=r1)return;
    NhlPoseCrop *c=&o->crop;uint8_t w=c->width,k=r1-r0,flip=o->key>>12,palette=team_pal[(o->key>>10)&3];
    uint8_t sr=(flip&2)?(uint8_t)(c->height-(r1-o->top)):(uint8_t)(r0-o->top);
    read_pose(POSE_IMAGE_SPI_OFFSET+c->offset+(uint16_t)sr*w,raw_row,(uint8_t)(k*w));
    int x=o->x+o->fx;
    if(k==1){
        blit_pose_row(strip[r0-y0],raw_row,x,w,palette,flip);
    }else if(flip&2){
        blit_pose_row(strip[0],raw_row+w,x,w,palette,flip);
        blit_pose_row(strip[1],raw_row,x,w,palette,flip);
    }else{
        blit_pose_row(strip[0],raw_row,x,w,palette,flip);
        blit_pose_row(strip[1],raw_row+w,x,w,palette,flip);
    }
}
/* Fixed 16-byte blocks: flat ice is one byte; detailed blocks are direct flash reads. */
static void rink_row(uint16_t row,uint8_t skip,uint8_t *dst,uint8_t n){
    const uint16_t *index=rink_blocks+row*6+(skip>>4);
    skip&=15;
    while(n){
        uint16_t tag=pgm_read_word(index++);
        uint8_t count=16-skip;if(count>n)count=n;
        const uint8_t *p=rink_bytes+(tag&0x7fff);
        if(tag&0x8000)memset(dst,pgm_read_byte(p),count);
        else memcpy_P(dst,p+skip,count);
        dst+=count;n-=count;skip=0;
    }
}
static void compose(void){
    int camera=(int16_t)(copy[4]|((uint16_t)copy[5]<<8)),top=(368-camera)/2-48;
    if(top<0)top=0;if(top>244)top=244;
    int camera_x=(int16_t)snap_word(256),column=32+camera_x/2;if(column<0)column=0;if(column>64)column=64;column/=2;
    uint8_t overlay=(copy[2]&69)|(stats_mode<<3)|(final_page<<3)|(nhl_scene<<5);
    uint8_t full=(nhl_scene!=1||old_overlay[back]!=overlay||(copy[2]&65)||old_top[back]!=top||old_x[back]!=column);
    if(!full){
        for(uint8_t y=8;y<96;y++){left[y]=64;right[y]=0;}
        for(uint8_t i=0;i<count||i<old_count[back];i++){
            if(i<count&&i<old_count[back]&&objects[i].x==history[back][i].x&&
               objects[i].y==history[back][i].y&&objects[i].key==history[back][i].key)continue;
            if(i<old_count[back])mark(history[back][i].x,history[back][i].y-4,24,28);
            if(i<count)mark(objects[i].x,objects[i].y-4,24,28);
        }
        for(uint8_t seat=0;seat<4;seat++){
            if(old_marker_x[back][seat]<130)mark((int)old_marker_x[back][seat]-3,old_marker_y[back][seat],7,4);
            uint8_t o=copy[62+seat];
            if((copy[3]&(1<<seat))&&o<12&&copy[13+o*4]!=255)
                mark((int)copy[12+o*4]-3,(int)copy[13+o*4]-55,7,4);
        }
        mark(0,8,128,1);
        ui_mark();
    }
    uint8_t y_start=0;
    if(nhl_scene==1){
        y_start=8;
        uint8_t hud_bg=(!(copy[2]&69)&&(copy[VIEW_FLAGS]&VIEW_STOPPED)&&copy[VIEW_WHISTLE]==14&&flash_phase)?0x44:0x11;
        uint8_t hlen=(uint8_t)strlen(hud);
        uint32_t hhash=5381UL^hud_bg;
        for(uint8_t i=0;i<hlen;i++)hhash=((hhash<<5)+hhash)^(uint8_t)hud[i];
        if(old_hud_len[back]!=hlen||old_hud_hash[back]!=hhash||old_overlay[back]!=overlay||old_top[back]<0){
            int hx=(128-(int)hlen*4)/2;
            memset(strip[0],hud_bg,64);
            memset(strip[1],hud_bg,64);work=strip[1];text_at(hud,hx,1,1,2);
            write_row(0,0,strip[0],128);
            memset(strip[0],hud_bg,64);work=strip[0];text_at(hud,hx,2,1,2);
            memset(strip[1],hud_bg,64);work=strip[1];text_at(hud,hx,3,1,2);
            write_row(2,0,strip[0],128);
            memset(strip[0],hud_bg,64);work=strip[0];text_at(hud,hx,4,1,2);
            memset(strip[1],hud_bg,64);work=strip[1];text_at(hud,hx,5,1,2);
            write_row(4,0,strip[0],128);
            memset(strip[0],hud_bg,128);
            write_row(6,0,strip[0],128);
            old_hud_len[back]=hlen;old_hud_hash[back]=hhash;
        }
    }else{
        old_hud_len[back]=0;
    }
    uint8_t has_over=(ui_icons||ui_banner||ui_lc||ui_face_now!=255);
    uint8_t paused_or_final=(copy[2]&69);
    for(uint8_t y0=y_start;y0<96;y0+=2){
        uint8_t active=full?3:((left[y0]<right[y0]?1:0)|(left[y0+1]<right[y0+1]?2:0));
        if(!active)continue;
        if(active&1){
            uint8_t l=full?0:left[y0],n=full?64:(right[y0]-l);
            rink_row(top+y0,column+l,strip[0]+l,n);
            if(ui_shadow_on){work=strip[0];ui_under(y0);}
        }
        if(active&2){
            uint8_t l=full?0:left[y0+1],n=full?64:(right[y0+1]-l);
            rink_row(top+y0+1,column+l,strip[1]+l,n);
            if(ui_shadow_on){work=strip[1];ui_under(y0+1);}
        }
        uint16_t mask=bands[y0>>3];
        for(uint8_t i=0;mask;i++,mask>>=1)if(mask&1)draw_pose_strip(objects+i,y0,active);
        for(uint8_t k=0;k<2;k++){
            if(!(active&(1<<k)))continue;
            uint8_t y=y0+k;
            work=strip[k];
            if(puck_index<count&&(uint8_t)(y-puck_y)<3)draw_puck_row(objects+puck_index,y);
            if(nhl_scene==1){
                if(m_count&&y>=m_min_y&&y<m_max_y){
                    for(uint8_t s=0;s<m_count;s++){
                        int dy=(int)y-m_top[s];
                        if(dy>=0&&dy<4)for(int xx=dy-3;xx<=3-dy;xx++)pixel((int)m_x[s]+xx,xx==dy-3||xx==3-dy?1:m_col[s]);
                    }
                }
                if(has_over)ui_over(y);
                if(paused_or_final){
                    if((copy[2]&1)&&!stats_mode&&!(copy[2]&8)){if(y>=48&&y<59)memset(work+20,0x11,24);char ps[7];strcpy_P(ps,PSTR("PAUSED"));text(ps,y,51,2);}
                    if((copy[2]&68)||((copy[2]&1)&&(stats_mode||(copy[2]&8)))){
                        if(y>=25&&y<92)memset(work+4,0x11,56);
                        for(uint8_t l=0;l<4;l++)text(lines[l],y,31+l*16,2);
                    }
                }
            }else{
                if(y>=25&&y<92)memset(work+7,0x11,50);
                for(uint8_t l=0;l<4;l++)text(lines[l],y,31+l*16,2);
            }
        }
        if(full||(active==3&&left[y0]==0&&right[y0]==64&&left[y0+1]==0&&right[y0+1]==64)){
            write_row(y0,0,strip[0],128);
        }else{
            if(active&1)write_row(y0,left[y0],strip[0]+left[y0],right[y0]-left[y0]);
            if(active&2)write_row(y0+1,left[y0+1],strip[1]+left[y0+1],right[y0+1]-left[y0+1]);
        }
    }
    work=strip[0];
    for(uint8_t seat=0;seat<4;seat++){
        uint8_t o=copy[62+seat];old_marker_x[back][seat]=255;
        if(nhl_scene==1&&(copy[3]&(1<<seat))&&o<12&&copy[13+o*4]!=255){
            old_marker_x[back][seat]=copy[12+o*4];old_marker_y[back][seat]=(int)copy[13+o*4]-55;
        }
    }
    ui_remember();
    for(uint8_t i=0;i<count;i++)history[back][i]=(OldObject){objects[i].x,objects[i].y,objects[i].key};old_count[back]=count;old_top[back]=top;old_x[back]=column;old_overlay[back]=overlay;
}
static void present(void){
    uint16_t began=fields();prepare();compose();
    video_high=back?32:0;video_ready=1;nhl_presented++;if((uint16_t)(fields()-began)>2)nhl_late_draws++;
    back^=1;
}
void NhlLobby(uint8_t mask,uint8_t ready){
    nhl_scene=2;strcpy_P(lines[0],PSTR("UZENET NHL94"));strcpy_P(lines[1],PSTR("PLAYERS ----"));strcpy_P(lines[2],PSTR("READY   ----"));strcpy_P(lines[3],PSTR("START WHEN READY"));
    for(uint8_t i=0;i<4;i++){if(mask&(1<<i))lines[1][8+i]='1'+i;if(ready&(1<<i))lines[2][8+i]='1'+i;}
    present();
}
static __attribute__((noinline)) void error_screen(void){
    NhlSfxSilence();
    nhl_scene=3;strcpy_P(lines[0],PSTR("NHL94 STOPPED"));snprintf_P(lines[1],28,PSTR("ERROR %u"),nhl_error?nhl_error:nhl_net_error);if(nhl_model_fault){snprintf_P(lines[2],28,PSTR("MODEL %08lX"),(unsigned long)nhl_model_fault);strcpy_P(lines[3],PSTR("RESET TO RETRY"));}
    else{strcpy_P(lines[2],PSTR("RESET TO RETRY"));lines[3][0]=0;}
    for(;;)present();
}
static __attribute__((noinline)) uint8_t setup_menu(NhlMatchConfig *cfg,uint16_t *old_pad){
    static const uint8_t per_mins[3] PROGMEM={5,10,20};
    static const char pen_lbl[3][11] PROGMEM={"OFF","ON","NO OFFSIDE"};
    static const char line_lbl[3][5] PROGMEM={"OFF","ON","AUTO"};
    nhl_scene=4;uint8_t row=0;
    for(;;){
        uint8_t base=row&4;
        for(uint8_t i=0;i<4;i++){
            uint8_t item=base+i;const char *mark=item==row?PSTR("- "):PSTR("");
            char tag[4];
            if(item==0){team_tag(cfg->home,tag);snprintf_P(lines[i],28,PSTR("%SHOME %s %u"),mark,tag,pgm_read_byte(team_ovr+cfg->home));}
            else if(item==1){
                if(cfg->mode==2)snprintf_P(lines[i],28,PSTR("%SAWAY 16-TEAM CUP"),mark);
                else{team_tag(cfg->away,tag);snprintf_P(lines[i],28,PSTR("%SAWAY %s %u"),mark,tag,pgm_read_byte(team_ovr+cfg->away));}
            }
            else if(item==2){
                if(cfg->mode==3)snprintf_P(lines[i],28,PSTR("%SMODE SHOOTOUT"),mark);
                else if(cfg->mode==2)snprintf_P(lines[i],28,PSTR("%SSTANLEY CUP 16T"),mark);
                else if(cfg->mode==1)snprintf_P(lines[i],28,PSTR("%SPLAYOFF 7-GAME"),mark);
                else snprintf_P(lines[i],28,PSTR("%SPERIOD %u MIN"),mark,pgm_read_byte(per_mins+cfg->perlen));
            }
            else if(item==3)snprintf_P(lines[i],28,PSTR("%SPEN %S"),mark,pen_lbl[cfg->pen]);
            else if(item==4)snprintf_P(lines[i],28,PSTR("%SLINES %S"),mark,line_lbl[cfg->line]);
            else if(item==5)snprintf_P(lines[i],28,PSTR("%SGOALIE %S"),mark,cfg->goalie?PSTR("MANUAL"):PSTR("AUTO"));
            else if(item==6)snprintf_P(lines[i],28,PSTR("%SICON PASS %S"),mark,cfg->icon_pass?PSTR("ON"):PSTR("OFF"));
            else snprintf_P(lines[i],28,PSTR("%SAUDIO SFX %S"),mark,nhl_audio_on?PSTR("ON"):PSTR("OFF"));
        }
        present();
        uint16_t p=ReadJoypad(0),edge=p&~*old_pad;*old_pad=p;
        if(edge&16){row=row?row-1:7;NhlSfxQueue(NHL_SFX_UI_MOVE);}
        if(edge&32){row=(row+1)&7;NhlSfxQueue(NHL_SFX_UI_MOVE);}
        int8_t delta=(edge&64)?-1:((edge&(128|256))?1:0);
        if(delta){
            if(row==0)cfg->home=(uint8_t)((cfg->home+28+delta)%28);
            else if(row==1)cfg->away=(uint8_t)((cfg->away+28+delta)%28);
            else if(row==2){
                uint8_t m=(uint8_t)(((cfg->mode?cfg->mode+2:cfg->perlen)+6+delta)%6);
                if(m<3){cfg->mode=0;cfg->perlen=m;}
                else{cfg->mode=(uint8_t)(m-2);cfg->perlen=0;}
            }
            else if(row==3)cfg->pen=(uint8_t)((cfg->pen+3+delta)%3);
            else if(row==4)cfg->line=(uint8_t)((cfg->line+3+delta)%3);
            else if(row==5)cfg->goalie^=1;
            else if(row==6)cfg->icon_pass^=1;
            else{nhl_audio_on^=1;if(!nhl_audio_on)NhlSfxSilence();}
            NhlSfxQueue(NHL_SFX_UI_MOVE);
        }
        if(edge&(1|4)){NhlSfxQueue(NHL_SFX_UI_OK);nhl_scene=0;return 0;}
        if(edge&8){NhlSfxQueue(NHL_SFX_UI_OK);return 1;}
    }
}
int main(void){
    SetUserPreVsyncCallback(NhlField);
    if(!NhlStorage()||!SpiRamInit()){if(!nhl_error)nhl_error=15;for(;;){}}
    uint8_t chunk[64];
    for(uint32_t at=0;at<SPRITE_IMAGE_BYTES;){uint8_t n=SPRITE_IMAGE_BYTES-at>64?64:SPRITE_IMAGE_BYTES-at;
        uint32_t dest=POSE_IMAGE_SPI_OFFSET+at;
        if(!NhlReadData(SPRITE_INDEX_DATA_OFFSET+at,chunk,n))for(;;){}
        SpiRamWriteFrom(dest>>16,(uint16_t)dest,chunk,n);at+=n;}
    if(!NhlReadData(LUT_DATA_OFFSET,pose_lut,48)||!NhlReadData(PALETTE_DATA_OFFSET,nhl_palette,16))for(;;){}
    NhlMatchConfig cfg={11,10,0,1,2,0,1,0};
    back=0;uint8_t menu=0,online=1;uint16_t old=0;
    for(;;){
        char ht[4],vt[4];team_tag(cfg.home,ht);team_tag(cfg.away,vt);
        if(cfg.mode==2)snprintf_P(lines[0],28,PSTR("NHL94 CUP %s"),ht);
        else snprintf_P(lines[0],28,cfg.mode==3?PSTR("NHL94 SO %s-%s"):(cfg.mode==1?PSTR("NHL94 PO %s-%s"):PSTR("NHL94 %s-%s")),vt,ht);
        strcpy_P(lines[1],menu==0?PSTR("- UZENET 4"):PSTR("UZENET 4"));
        strcpy_P(lines[2],menu==1?PSTR("- LOCAL"):PSTR("LOCAL"));
        strcpy_P(lines[3],menu==2?PSTR("- MATCH SETUP"):PSTR("MATCH SETUP"));
        present();
        uint16_t p=ReadJoypad(0),edge=p&~old;old=p;
        if(edge&16){menu=menu?menu-1:2;NhlSfxQueue(NHL_SFX_UI_MOVE);}
        if(edge&32){menu=(menu+1)%3;NhlSfxQueue(NHL_SFX_UI_MOVE);}
        if((edge&4)||((edge&(8|256))&&menu==2)){
            NhlSfxQueue(NHL_SFX_UI_OK);
            if(setup_menu(&cfg,&old)){online=0;break;}
            menu=1;continue;
        }
        if(edge&8){online=(menu==0);NhlSfxQueue(NHL_SFX_UI_OK);break;}
    }
    /* Local starts follow the user's Start timing instead of replaying seed 1's
     * hot/cold ratings every session. Online replaces this with the room seed. */
    uint32_t seed=((uint32_t)fields()<<16)|TCNT1;
    if(!seed)seed=1;
    uint8_t humans=(ReadJoypad(1)&8)?3:1;
    if(online){if(!NhlNetStart(&seed))error_screen();humans=nhl_net_mask;}
    apply_team_colors(online?11:cfg.home,online?10:cfg.away);
    video_ready=0;nhl_scene=1;old_top[0]=old_top[1]=-999;old_count[0]=old_count[1]=0;
    if(!NhlCoprocBoot(online,humans,seed,&cfg))error_screen();
    if(online&&!NhlNetBarrier())error_screen();
    nhl_running=1;
    for(;;){if(nhl_error||nhl_net_error||nhl_uart_faults){if(!nhl_error)nhl_error=nhl_uart_faults?70:nhl_net_error;error_screen();}present();}
}

/* 128x96, 16-color SPI renderer. Native simulation runs independently on ESP. */
#include <uzebox.h>
#include <spiram.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <string.h>
#include <stdio.h>
#include "coproc/link.h"
#include "net.h"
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
static uint8_t copy[280],work[64],sprite_row[13],back;
typedef struct{int8_t x,y;uint16_t key;NhlPoseCrop crop;} Object;
typedef struct{int8_t x,y;uint16_t key;} OldObject;
static Object objects[15];static OldObject history[2][15];
static uint8_t puck_index,count,old_count[2],old_overlay[2],old_marker_x[2][4];
static int8_t old_marker_y[2][4];
static uint8_t pose_lut[48],raw_row[12];
static uint8_t stats_mode,stats_page,stats_team,stats_player;
static uint16_t stats_old;
static uint16_t bands[12];
static uint8_t left[96],right[96];
static int16_t old_top[2]={-999,-999},old_x[2]={-999,-999};
static char lines[4][28],hud[32];
static uint16_t fields(void){uint16_t a,b;do{a=nhl_fields;b=nhl_fields;}while(a!=b);return a;}
static void bus_wait(void){while(video_ready&&sync_phase&&((sync_pulse>=21&&sync_pulse<=216)||sync_pulse<=2)){} }
static void read_spi(uint16_t at,void *p,uint8_t n){bus_wait();video_busy=1;SpiRamReadInto(1,at,p,n);video_busy=0;}
static void write_row(uint8_t y,uint8_t x,const void *p,uint8_t n){bus_wait();video_busy=1;SpiRamWriteFrom(0,(back?FRAMEBUFFER_BANK_BYTES:0)+(uint16_t)y*FRAMEBUFFER_STRIDE+x,p,n);video_busy=0;}
static void read_pose(uint32_t at,void *p,uint8_t n){
    bus_wait();video_busy=1;SpiRamReadInto(at>>16,(uint16_t)at,p,n);video_busy=0;
}
void NhlReadPoseIndex(uint16_t frame,NhlPoseCrop *crop){
    read_pose(POSE_IMAGE_SPI_OFFSET+(uint32_t)(frame-1)*8,crop,8);
}
static void pixel(int x,uint8_t c){if(x<0||x>=128)return;uint8_t *b=work+(x>>1);if(x&1)*b=(*b&240)|c;else *b=(*b&15)|(c<<4);}
static void text(const char *s,int y,int top,uint8_t color){
    if(y<top||y>=top+5)return;int x=(128-(int)strlen(s)*4)/2;
    for(;*s;s++,x+=4){uint8_t c=(uint8_t)*s,index=0;
        if(c>='0'&&c<='9')index=c-'0'+1;else if(c>='A'&&c<='Z')index=c-'A'+11;else if(c==':')index=37;else if(c=='-')index=38;
        uint8_t row=pgm_read_byte(nhl_font+index*5+y-top);for(uint8_t bit=0;bit<3;bit++)if(row&(4>>bit))pixel(x+bit,color);
    }
}
static void mark(int x,int y,int w,int h){
    int end=x+w,bottom=y+h;if(x>=128||end<=0||y>=96||bottom<=0)return;
    if(x<0)x=0;if(end>128)end=128;if(y<0)y=0;if(bottom>96)bottom=96;
    x/=2;end=(end+1)/2;for(;y<bottom;y++){if(x<left[y])left[y]=x;if(end>right[y])right[y]=end;}
}
static void add(int x,int y){
    if(x+5<=0||x>=128||y+4<=0||y>=96||count>=15)return;
    objects[count++]=(Object){x,y,0xffff,{0,0,0,0,0}};
}
static void add_pose(int x,int y,uint16_t frame,uint8_t palette,uint8_t flip){
    if(x+24<=0||x>=128||y+24<=0||y>=96||count>=15)return;
    if(!frame||frame>976)frame=1;
    Object *o=objects+count;o->x=x;o->y=y;o->key=frame|((uint16_t)palette<<10)|((uint16_t)flip<<12);
    NhlReadPoseIndex(frame,&o->crop);
    if((o->crop.height&&!o->crop.width)||o->crop.x+o->crop.width>12||o->crop.y+o->crop.height>24||
       o->crop.offset<976UL*8||o->crop.offset>SPRITE_IMAGE_BYTES||
       (uint16_t)o->crop.width*o->crop.height>SPRITE_IMAGE_BYTES-o->crop.offset){nhl_error=29;return;}
    count++;
}
static uint16_t snap_word(uint16_t at){return copy[at]|((uint16_t)copy[at+1]<<8);}
static void stats(void){
    uint16_t pad=ReadJoypad(0),edge=pad&~stats_old;stats_old=pad;
    if(!(copy[2]&1)){stats_mode=0;return;}
    if(copy[2]&8){
        snprintf(lines[0],28,"%sGOALIE CONTROL %s",copy[14]==0?"-":"",copy[18]?"MAN":"AUTO");
        snprintf(lines[1],28,"%sDEFENSE CONTROL %s",copy[14]==1?"-":"",copy[22]?"ON":"OFF");
        if(copy[26]==255)snprintf(lines[2],28,"%sGOALIE EMPTY",copy[14]==2?"-":"");
        else snprintf(lines[2],28,"%sGOALIE %u",copy[14]==2?"-":"",copy[26]+1);
        snprintf(lines[3],28,"%sTIMEOUT %u",copy[14]==3?"-":"",copy[30]);return;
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
    if(copy[1]!=pref){strcpy(lines[0],"LOADING STATS");lines[1][0]=lines[2][0]=lines[3][0]=0;return;}
    if(stats_mode==1){
        static const char labels[24][10] PROGMEM={"GOALS","SHOTS","CHECKS","PASSES","PASS OK","FACEOFFS","PENALTIES","PIM","PP GOALS","PP CHANCE","PP SHOTS","SH GOALS","ATOP","BREAKAWAY","ONETIMER","PEN SHOT","PP TIME","SH SHOTS","BA GOALS","OT GOALS","PS GOALS","OT SWINGS","PER SHOTS",""};
        uint8_t start=stats_page*4,offset=(stats_page&3)*4;
        for(uint8_t row=0;row<4;row++){
            char label[10];strcpy_P(label,labels[start+row]);uint16_t at=96+(offset+row)*4;
            snprintf(lines[row],28,"%s %u %u",label,snap_word(at),snap_word(at+2));
        }
    }else if(stats_mode==2){
        for(uint8_t row=0;row<4;row++){
            uint16_t at=160+(uint16_t)row*24;uint8_t number=copy[at+1],jersey=(number>>4)*10+(number&15);
            if(copy[at]==255){lines[row][0]=0;continue;}
            if(copy[at+22]&128)snprintf(lines[row],28,"G%u GA%u SA%u",jersey,copy[at+2],copy[at+4]);
            else snprintf(lines[row],28,"N%u G%u A%u S%u P%u",jersey,copy[at+2],copy[at+3],copy[at+4],copy[at+5]);
        }
    }else{
        uint16_t at=160+(uint16_t)stats_player*24;
        if(copy[at]==255){strcpy(lines[0],"NO PLAYER");lines[1][0]=lines[2][0]=lines[3][0]=0;return;}
        for(uint8_t row=0;row<4;row++)snprintf(lines[row],28,"%u:%u %u:%u %u:%u",row*3+1,copy[at+9+row*3],row*3+2,copy[at+10+row*3],row*3+3,copy[at+11+row*3]);
    }
}
#include "presentation.inc"
static void prepare(void){
    uint8_t index=nhl_latest;memcpy(copy,nhl_snapshot[index],280);count=0;
    flash_phase=(fields()>>4)&1;
    if(nhl_scene==1){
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
    ui_prepare();puck_index=255;
    for(uint8_t i=0;i<count;i++)if(objects[i].key==0xffff)puck_index=i;
    memset(bands,0,sizeof(bands));
    for(uint8_t i=0;i<count;i++){
        int y=objects[i].y;if(y<0)y=0;int end=objects[i].y+(objects[i].key==0xffff?4:24);if(end>96)end=96;
        for(uint8_t band=y/8;band<(end+7)/8;band++)bands[band]|=(uint16_t)1<<i;
    }
    uint16_t sec=snap_word(9);
    snprintf(hud,sizeof(hud),"V %u H %u P%u %u:%02u",copy[7],copy[6],copy[8],sec/60,sec%60);
    if(copy[2]&8)strcpy(hud,"X CLOSE START RESUME");
    else if((copy[2]&1)&&stats_mode==3){uint16_t at=160+(uint16_t)stats_player*24;snprintf(hud,sizeof(hud),"WC %u ENERGY %u",copy[at+8],snap_word(at+6));}
}
static void draw_object(Object *o,uint8_t y){
    uint8_t row=y-o->y;if(o->key==0xffff){
        if(row==0){pixel(o->x+1,14);pixel(o->x+2,flash_phase?2:8);pixel(o->x+3,14);}
        else if(row==1){pixel(o->x,14);for(uint8_t i=1;i<4;i++)pixel(o->x+i,1);pixel(o->x+4,14);}
        else if(row==2){pixel(o->x+1,14);pixel(o->x+2,1);pixel(o->x+3,14);}return;
    }
    NhlPoseCrop *c=&o->crop;uint8_t flip=o->key>>12,palette=(o->key>>10)&3;
    uint8_t dy=(flip&2)?24-c->y-c->height:c->y;
    if(row<dy||row>=dy+c->height||!c->width)return;
    uint8_t source_row=(flip&2)?c->height-1-(row-dy):row-dy;
    read_pose(POSE_IMAGE_SPI_OFFSET+c->offset+(uint16_t)source_row*c->width,raw_row,c->width);
    uint8_t first=((flip&1)?12-c->x-c->width:c->x)*2,width=c->width*2,n=c->width;
    int x=o->x+first;
    if(x>=0&&x+width<=128){
        if(x&1)NhlBlitRawOdd(work+(x>>1),raw_row,n,palette,flip);
        else NhlBlitRaw(work+(x>>1),raw_row,n,palette,flip);
    }else{
        const uint8_t *lut=nhl_pose_bytes+((uint16_t)palette<<8);
        for(uint8_t i=0;i<n;i++){
            uint8_t b=raw_row[(flip&1)?n-1-i:i];if(flip&1)b=(b<<4)|(b>>4);
            sprite_row[i]=pgm_read_byte(lut+b);
        }
        for(uint8_t j=0;j<width;j++){uint8_t color=(j&1)?sprite_row[j/2]&15:sprite_row[j/2]>>4;if(color)pixel(x+j,color);}
    }
}
/* Fixed 32-byte blocks: flat ice is one byte; detailed blocks are direct flash reads. */
static void rink_row(uint16_t row,uint8_t skip,uint8_t *dst,uint8_t n){
    const uint16_t *index=rink_blocks+row*3+(skip>>5);
    skip&=31;
    while(n){
        uint16_t tag=pgm_read_word(index++);
        uint8_t count=32-skip;if(count>n)count=n;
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
    uint8_t overlay=(copy[2]&5)|(stats_mode<<3)|(nhl_scene<<5);
    for(uint8_t y=0;y<96;y++){left[y]=64;right[y]=0;}
    if(nhl_scene!=1||old_overlay[back]!=overlay||(copy[2]&1)||old_top[back]!=top||old_x[back]!=column)mark(0,0,128,96);
    else{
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
        mark(0,0,128,9);
    }
    if(nhl_scene==1)ui_mark();
    for(uint8_t y=0;y<96;y++){
        uint8_t n=right[y]-left[y];if(left[y]>=right[y])continue;
        rink_row(top+y,column+left[y],work+left[y],n);
        if(ui_shadow_on)ui_under(y);
        uint16_t mask=bands[y/8];for(uint8_t i=0;mask;i++,mask>>=1)if((mask&1)&&objects[i].key!=0xffff)draw_object(objects+i,y);
        if(puck_index<count)draw_object(objects+puck_index,y);
        if(nhl_scene==1){
            for(uint8_t s=0;s<4;s++)if(copy[3]&(1<<s)){
                uint8_t i=copy[62+s];if(i>=12)continue;int x=copy[12+i*4],dy=y-((int)copy[13+i*4]-32-23);
                if(i<12&&copy[13+i*4]!=255&&dy>=0&&dy<4)for(int xx=dy-3;xx<=3-dy;xx++)pixel(x+xx,xx==dy-3||xx==3-dy?1:ui_color(s));
            }
            if(ui_icons||ui_banner||ui_face_now!=255)ui_over(y);
            if(y<8){memset(work,0x11,64);text(hud,y,1,2);}
            if((copy[2]&1)&&!stats_mode&&!(copy[2]&8)){if(y>=48&&y<59)memset(work+20,0x11,24);text("PAUSED",y,51,2);}
            if(copy[2]&4){if(y>=48&&y<59)memset(work+14,0x11,36);text("FINAL",y,51,2);}
            if((copy[2]&1)&&(stats_mode||(copy[2]&8))){
                if(y>=25&&y<92)memset(work+4,0x11,56);
                for(uint8_t l=0;l<4;l++)text(lines[l],y,31+l*16,2);
            }
        }else{
            if(y>=25&&y<92)memset(work+7,0x11,50);
            for(uint8_t l=0;l<4;l++)text(lines[l],y,31+l*16,2);
        }
        write_row(y,left[y],work+left[y],n);
    }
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
    nhl_scene=2;strcpy(lines[0],"UZENET NHL94");strcpy(lines[1],"PLAYERS ----");strcpy(lines[2],"READY   ----");strcpy(lines[3],"START WHEN READY");
    for(uint8_t i=0;i<4;i++){if(mask&(1<<i))lines[1][8+i]='1'+i;if(ready&(1<<i))lines[2][8+i]='1'+i;}
    present();
}
static void error_screen(void){
    nhl_scene=3;strcpy(lines[0],"NHL94 STOPPED");snprintf(lines[1],28,"ERROR %u",nhl_error?nhl_error:nhl_net_error);if(nhl_model_fault){snprintf(lines[2],28,"MODEL %08lX",(unsigned long)nhl_model_fault);strcpy(lines[3],"RESET TO RETRY");}
    else{strcpy(lines[2],"RESET TO RETRY");lines[3][0]=0;}
    for(;;)present();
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
    back=0;uint8_t online=1,old=0;strcpy(lines[0],"NHL94");strcpy(lines[3],"START TO PLAY");
    for(;;){
        strcpy(lines[1],online?"- UZENET 4":"UZENET 4");strcpy(lines[2],online?"LOCAL":"- LOCAL");present();
        uint16_t p=ReadJoypad(0);if((p&(16|32))&&!(old&(16|32)))online^=1;
        if((p&8)&&!(old&8))break;old=p;
    }
    /* Local starts follow the user's Start timing instead of replaying seed 1's
     * hot/cold ratings every session. Online replaces this with the room seed. */
    uint32_t seed=((uint32_t)fields()<<16)|TCNT1;
    if(!seed)seed=1;
    uint8_t humans=(ReadJoypad(1)&8)?3:1;
    if(online){if(!NhlNetStart(&seed))error_screen();humans=nhl_net_mask;}
    video_ready=0;nhl_scene=1;old_top[0]=old_top[1]=-999;old_count[0]=old_count[1]=0;
    if(!NhlCoprocBoot(online,humans,seed))error_screen();
    if(online&&!NhlNetBarrier())error_screen();
    nhl_running=1;
    for(;;){if(nhl_error||nhl_net_error||nhl_uart_faults){if(!nhl_error)nhl_error=nhl_uart_faults?70:nhl_net_error;error_screen();}present();}
}

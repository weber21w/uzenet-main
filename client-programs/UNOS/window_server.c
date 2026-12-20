#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "uos_display.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "cursor.h"
#include "window_server.h"

/* Pass 29 keeps three proof windows in separate byte-aligned horizontal
 * regions. That lets the server restore/move them without a backing bitmap or
 * overlap compositor while we measure scheduling cost. */
#define WIN_W          112
#define WIN_H          124
#define WIN_BYTES       14
#define WIN_TITLE_H     13
#define WS_ROWS_PER_SERVICE 32u

#define MINE_MIN_X       8
#define MINE_MAX_X      16
#define P2048_MIN_X    132
#define P2048_MAX_X    144
#define CALC_MIN_X     256
#define CALC_MAX_X     264
#define WIN_MIN_Y       14
#define WIN_MAX_Y       36

#define MINE_BOARD_X    24
#define MINE_BOARD_Y    28
#define MINE_CELL       16
#define MINE_COLS        4
#define MINE_ROWS        4

#define P2048_BOARD_X    16
#define P2048_BOARD_Y    22
#define P2048_CELL       20
#define P2048_COLS        4
#define P2048_ROWS        4
#define P2048_BOARD_BYTES 10u

#define JOB_NONE          0u
#define JOB_MOVE          1u
#define JOB_FOCUS         2u
#define JOB_CALC_CONTENT  3u
#define JOB_MINE_CELL     4u
#define JOB_MINE_FULL     5u
#define JOB_2048_BOARD    6u

static const uint8_t desktop_pattern[8]={
    0x00,0x22,0x00,0x88,0x00,0x22,0x00,0x88
};

static UosVmTask *calc_task;
static UosVmTask *mine_task;
static UosVmTask *p2048_task;
static int16_t calc_x=256,calc_y=18;
static int16_t mine_x=8,mine_y=18;
static int16_t p2048_x=136,p2048_y=18;
static uint16_t calc_value;
static uint8_t mine_cells[16];
static uint8_t p2048_cells[16];
static uint8_t active_app=UOS_APP_CALCULATOR;
static uint8_t primary_old;
static uint8_t dragging;
static uint8_t drag_app;
static int16_t drag_dx,drag_dy;

typedef struct {
    uint8_t type;
    uint8_t app;
    uint8_t phase;
    uint8_t row;
    uint8_t cell;
    int16_t ox,oy,nx,ny;
} UosWindowJob;
static UosWindowJob job;

static uint16_t fb_row_addr(uint16_t y){
    return (uint16_t)(UZEOS_FB_ADDR+(uint16_t)(y*UZEOS_FB_STRIDE));
}
static int16_t clamp16(int16_t v,int16_t lo,int16_t hi){
    if(v<lo) return lo;
    if(v>hi) return hi;
    return v;
}
static int16_t app_x(uint8_t app){
    if(app==UOS_APP_MINES) return mine_x;
    if(app==UOS_APP_2048) return p2048_x;
    return calc_x;
}
static int16_t app_y(uint8_t app){
    if(app==UOS_APP_MINES) return mine_y;
    if(app==UOS_APP_2048) return p2048_y;
    return calc_y;
}
static void app_set_xy(uint8_t app,int16_t x,int16_t y){
    if(app==UOS_APP_MINES){ mine_x=x; mine_y=y; }
    else if(app==UOS_APP_2048){ p2048_x=x; p2048_y=y; }
    else{ calc_x=x; calc_y=y; }
}
static UosVmTask *app_task(uint8_t app){
    if(app==UOS_APP_MINES) return mine_task;
    if(app==UOS_APP_2048) return p2048_task;
    return calc_task;
}
static uint8_t app_active(uint8_t app){ return (uint8_t)(active_app==app); }

static void setpx(uint8_t row[WIN_BYTES],uint8_t x,uint8_t black){
    uint8_t mask=(uint8_t)(0x80u>>(x&7u));
    if(black) row[x>>3]|=mask; else row[x>>3]&=(uint8_t)~mask;
}
static void hline(uint8_t row[WIN_BYTES],uint8_t x0,uint8_t x1){
    uint8_t x; for(x=x0;x<x1;x++) setpx(row,x,1u);
}

static const uint8_t digit3[50] PROGMEM={
    7,5,5,5,7, 2,6,2,2,7, 7,1,7,4,7, 7,1,7,1,7, 5,5,7,1,1,
    7,4,7,1,7, 7,4,7,5,7, 7,1,1,1,1, 7,5,7,5,7, 7,5,7,1,7
};
static uint8_t glyph3(char c,uint8_t r){
    if(r>=5u) return 0;
    if(c>='0' && c<='9') return pgm_read_byte(&digit3[(uint8_t)(c-'0')*5u+r]);
    switch(c){
        case 'A': { static const uint8_t g[5]={2,5,7,5,5}; return g[r]; }
        case 'B': { static const uint8_t g[5]={6,5,6,5,6}; return g[r]; }
        case 'C': { static const uint8_t g[5]={7,4,4,4,7}; return g[r]; }
        case 'E': { static const uint8_t g[5]={7,4,6,4,7}; return g[r]; }
        case 'F': { static const uint8_t g[5]={7,4,6,4,4}; return g[r]; }
        case 'I': { static const uint8_t g[5]={7,2,2,2,7}; return g[r]; }
        case 'L': { static const uint8_t g[5]={4,4,4,4,7}; return g[r]; }
        case 'M': { static const uint8_t g[5]={5,7,7,5,5}; return g[r]; }
        case 'N': { static const uint8_t g[5]={5,7,7,7,5}; return g[r]; }
        case 'X': { static const uint8_t g[5]={5,5,2,5,5}; return g[r]; }
        case '+': { static const uint8_t g[5]={0,2,7,2,0}; return g[r]; }
        case '-': { static const uint8_t g[5]={0,0,7,0,0}; return g[r]; }
        case '=': { static const uint8_t g[5]={0,7,0,7,0}; return g[r]; }
        default: return 0;
    }
}
static void draw_glyph_row(uint8_t row[WIN_BYTES],int16_t x,char c,uint8_t gr){
    uint8_t bits=glyph3(c,gr),k;
    if(x<0 || x>(WIN_W-3)) return;
    for(k=0;k<3;k++) if(bits&(uint8_t)(4u>>k)) setpx(row,(uint8_t)(x+k),1u);
}
static void draw_text_row(uint8_t row[WIN_BYTES],int16_t x,const char *s,uint8_t gr){
    while(*s){ draw_glyph_row(row,x,*s++,gr); x=(int16_t)(x+4); }
}
static void frame_row(uint8_t row[WIN_BYTES],uint8_t ly,
                      uint8_t x0,uint8_t y0,uint8_t x1,uint8_t y1){
    if(ly<y0 || ly>=y1) return;
    if(ly==y0 || ly==(uint8_t)(y1-1u)) hline(row,x0,x1);
    else{ setpx(row,x0,1u); setpx(row,(uint8_t)(x1-1u),1u); }
}
static void button_row(uint8_t row[WIN_BYTES],uint8_t ly,
                       uint8_t x,uint8_t y,uint8_t w,uint8_t h,char label){
    uint8_t gx,gy;
    frame_row(row,ly,x,y,(uint8_t)(x+w),(uint8_t)(y+h));
    gy=(uint8_t)(y+((h-5u)>>1));
    if(ly<gy || ly>=gy+5u) return;
    gx=(uint8_t)(x+((w-3u)>>1));
    draw_glyph_row(row,gx,label,(uint8_t)(ly-gy));
}
static void value_text(char out[6],uint16_t v){
    uint16_t d=10000u; uint8_t i,started=0;
    for(i=0;i<5;i++){
        uint8_t n=0;
        while(v>=d){ v=(uint16_t)(v-d); ++n; }
        if(n || started || i==4u){ out[i]=(char)('0'+n); started=1u; }
        else out[i]=' ';
        d=(uint16_t)(d/10u);
    }
    out[5]=0;
}

static void build_chrome(uint8_t app,uint8_t ly,uint8_t row[WIN_BYTES],const char *title){
    uint8_t x;
    memset(row,0,WIN_BYTES);
    if(ly==0u || ly==1u || ly==WIN_H-1u || ly==WIN_H-2u) memset(row,0xff,WIN_BYTES);
    else{
        setpx(row,0,1u); setpx(row,1,1u);
        setpx(row,WIN_W-2u,1u); setpx(row,WIN_W-1u,1u);
    }
    if(ly>=2u && ly<12u && app_active(app)){
        uint8_t pat=(ly&1u)?0x00u:0xaau;
        for(x=2;x<WIN_W-2u;x++) if(pat&(uint8_t)(0x80u>>(x&7u))) setpx(row,x,1u);
    }
    if(ly==12u) hline(row,2,WIN_W-2u);
    if(ly>=4u && ly<9u){
        int16_t tx=(int16_t)((WIN_W-(int16_t)(4u*4u-1u))/2);
        for(x=(uint8_t)(tx-2);x<(uint8_t)(tx+18);x++) setpx(row,x,0u);
        draw_text_row(row,tx,title,(uint8_t)(ly-4u));
    }
}

static void build_calc_row(uint8_t ly,uint8_t row[WIN_BYTES]){
    char value[6];
    build_chrome(UOS_APP_CALCULATOR,ly,row,"CALC");
    frame_row(row,ly,6,17,106,35);
    if(ly>=23u && ly<28u){ value_text(value,calc_value); draw_text_row(row,83,value,(uint8_t)(ly-23u)); }
    button_row(row,ly,6,39,21,16,'7'); button_row(row,ly,31,39,21,16,'8');
    button_row(row,ly,56,39,21,16,'9'); button_row(row,ly,81,39,21,16,'+');
    button_row(row,ly,6,59,21,16,'4'); button_row(row,ly,31,59,21,16,'5');
    button_row(row,ly,56,59,21,16,'6'); button_row(row,ly,81,59,21,16,'-');
    button_row(row,ly,6,79,21,16,'1'); button_row(row,ly,31,79,21,16,'2');
    button_row(row,ly,56,79,21,16,'3'); button_row(row,ly,81,79,21,16,'C');
    button_row(row,ly,6,99,46,16,'0'); button_row(row,ly,56,99,46,16,'=');
}

static uint8_t mine_at(uint8_t idx){ return (uint8_t)(idx==2u || idx==7u || idx==13u); }
static uint8_t mine_count(uint8_t idx){
    int8_t x=(int8_t)(idx&3u),y=(int8_t)(idx>>2); uint8_t n=0; int8_t dx,dy;
    for(dy=-1;dy<=1;dy++) for(dx=-1;dx<=1;dx++){
        int8_t xx=(int8_t)(x+dx),yy=(int8_t)(y+dy);
        uint8_t ni;
        if((dx==0 && dy==0) || xx<0 || xx>=4 || yy<0 || yy>=4) continue;
        ni=(uint8_t)((uint8_t)yy*4u+(uint8_t)xx);
        if(mine_at(ni)) ++n;
    }
    return n;
}
static void cell_setpx(uint8_t out[2],uint8_t x){ out[x>>3]|=(uint8_t)(0x80u>>(x&7u)); }
static void build_mine_cell_row(uint8_t idx,uint8_t r,uint8_t out[2]){
    uint8_t state=mine_cells[idx],k,bits=0;
    out[0]=out[1]=0;
    if(r==0u || r==15u){ out[0]=out[1]=0xffu; return; }
    cell_setpx(out,0); cell_setpx(out,15);
    if(r<5u || r>=10u) return;
    if(state==2u) bits=glyph3('F',(uint8_t)(r-5u));
    else if(state==3u) bits=glyph3('X',(uint8_t)(r-5u));
    else if(state==1u){ uint8_t n=mine_count(idx); if(n) bits=glyph3((char)('0'+n),(uint8_t)(r-5u)); }
    for(k=0;k<3u;k++) if(bits&(uint8_t)(4u>>k)) cell_setpx(out,(uint8_t)(6u+k));
}
static void build_mine_row(uint8_t ly,uint8_t row[WIN_BYTES]){
    build_chrome(UOS_APP_MINES,ly,row,"MINE");
    if(ly>=MINE_BOARD_Y && ly<MINE_BOARD_Y+MINE_CELL*MINE_ROWS){
        uint8_t br=(uint8_t)((ly-MINE_BOARD_Y)/MINE_CELL);
        uint8_t cr=(uint8_t)((ly-MINE_BOARD_Y)&(MINE_CELL-1u));
        uint8_t c;
        for(c=0;c<4u;c++){
            uint8_t cell[2]; uint8_t off=(uint8_t)((MINE_BOARD_X+c*MINE_CELL)>>3);
            build_mine_cell_row((uint8_t)(br*4u+c),cr,cell);
            row[off]=cell[0]; row[(uint8_t)(off+1u)]=cell[1];
        }
    }
    if(ly>=104u && ly<109u){
        draw_text_row(row,25,"A",(uint8_t)(ly-104u));
        draw_text_row(row,45,"B",(uint8_t)(ly-104u));
        draw_text_row(row,61,"F",(uint8_t)(ly-104u));
    }
}
static uint16_t p2048_value(uint8_t e){
    if(!e) return 0u;
    if(e>15u) e=15u;
    return (uint16_t)(1u<<e);
}
static void build_2048_row(uint8_t ly,uint8_t row[WIN_BYTES]){
    uint8_t rr,cc;
    build_chrome(UOS_APP_2048,ly,row,"2048");
    for(rr=0;rr<P2048_ROWS;rr++) for(cc=0;cc<P2048_COLS;cc++){
        uint8_t x=(uint8_t)(P2048_BOARD_X+cc*P2048_CELL);
        uint8_t y=(uint8_t)(P2048_BOARD_Y+rr*P2048_CELL);
        frame_row(row,ly,x,y,(uint8_t)(x+P2048_CELL),(uint8_t)(y+P2048_CELL));
        if(ly>=y+7u && ly<y+12u){
            uint8_t e=p2048_cells[(uint8_t)(rr*4u+cc)];
            if(e){
                char v[6]; uint8_t first=0u,n; int16_t tx;
                value_text(v,p2048_value(e));
                while(first<4u && v[first]==' ') ++first;
                n=(uint8_t)(5u-first);
                tx=(int16_t)(x+(P2048_CELL-(uint8_t)(n*4u-1u))/2u);
                draw_text_row(row,tx,&v[first],(uint8_t)(ly-y-7u));
            }
        }
    }
}
static void build_app_row(uint8_t app,uint8_t ly,uint8_t row[WIN_BYTES]){
    if(app==UOS_APP_MINES) build_mine_row(ly,row);
    else if(app==UOS_APP_2048) build_2048_row(ly,row);
    else build_calc_row(ly,row);
}

static uint8_t try_write_full_row(uint8_t app,uint8_t ly,int16_t x,int16_t y){
    uint8_t row[WIN_BYTES]; uint8_t bx=(uint8_t)((uint16_t)x>>3);
    build_app_row(app,ly,row);
    return UosSpiTryWrite(UZEOS_FB_BANK,(uint16_t)(fb_row_addr((uint16_t)(y+ly))+bx),row,WIN_BYTES);
}
static uint8_t try_restore_row(uint8_t ly,int16_t x,int16_t y){
    uint8_t row[WIN_BYTES]; uint8_t bx=(uint8_t)((uint16_t)x>>3);
    memset(row,desktop_pattern[(uint8_t)(y+ly)&7u],WIN_BYTES);
    return UosSpiTryWrite(UZEOS_FB_BANK,(uint16_t)(fb_row_addr((uint16_t)(y+ly))+bx),row,WIN_BYTES);
}
static uint8_t try_write_mine_cell_row(uint8_t idx,uint8_t r){
    uint8_t cell[2]; uint8_t col=(uint8_t)(idx&3u),rr=(uint8_t)(idx>>2);
    uint16_t x=(uint16_t)(mine_x+MINE_BOARD_X+(uint16_t)col*MINE_CELL);
    uint16_t y=(uint16_t)(mine_y+MINE_BOARD_Y+(uint16_t)rr*MINE_CELL+r);
    build_mine_cell_row(idx,r,cell);
    return UosSpiTryWrite(UZEOS_FB_BANK,(uint16_t)(fb_row_addr(y)+(x>>3)),cell,2u);
}
static uint8_t try_write_2048_board_row(uint8_t r){
    uint8_t row[WIN_BYTES];
    uint8_t ly=(uint8_t)(P2048_BOARD_Y+r);
    uint16_t y=(uint16_t)(p2048_y+ly);
    build_2048_row(ly,row);
    return UosSpiTryWrite(UZEOS_FB_BANK,
        (uint16_t)(fb_row_addr(y)+((uint16_t)(p2048_x+P2048_BOARD_X)>>3)),
        &row[P2048_BOARD_X>>3],P2048_BOARD_BYTES);
}

static void begin_job(uint8_t type,uint8_t app){
    UosCursorHide();
    memset(&job,0,sizeof(job));
    job.type=type; job.app=app;
}
static void finish_job(void){
    job.type=JOB_NONE;
    UosCursorShow();
}
static void begin_move(uint8_t app,int16_t nx,int16_t ny){
    begin_job(JOB_MOVE,app);
    job.ox=app_x(app); job.oy=app_y(app); job.nx=nx; job.ny=ny;
}

uint8_t UosWindowServerBusy(void){ return (uint8_t)(job.type!=JOB_NONE); }
uint8_t UosWindowServerActiveApp(void){ return active_app; }

static uint8_t server_may_draw(void){
    if(uos_spi_video_request || uos_spi_video_active) return 0u;
    if(UosAudioIsEnabled() && !uos_audio_bank_ready) return 0u;
    return 1u;
}

static void service_job(void){
    uint8_t budget=WS_ROWS_PER_SERVICE;
    while(job.type!=JOB_NONE && budget && server_may_draw()){
        uint8_t ok=0;
        switch(job.type){
            case JOB_MOVE:
                if(job.phase==0u){
                    ok=try_restore_row(job.row,job.ox,job.oy);
                    if(ok && ++job.row>=WIN_H){
                        app_set_xy(job.app,job.nx,job.ny);
                        job.phase=1u; job.row=0u;
                    }
                }else{
                    ok=try_write_full_row(job.app,job.row,job.nx,job.ny);
                    if(ok && ++job.row>=WIN_H) finish_job();
                }
                break;
            case JOB_FOCUS: {
                uint8_t app=(job.phase==0u)?UOS_APP_CALCULATOR:
                            ((job.phase==1u)?UOS_APP_MINES:UOS_APP_2048);
                uint8_t ly=(uint8_t)(2u+job.row);
                ok=try_write_full_row(app,ly,app_x(app),app_y(app));
                if(ok && ++job.row>=11u){
                    if(job.phase<2u){ ++job.phase; job.row=0u; }
                    else finish_job();
                }
                break;
            }
            case JOB_CALC_CONTENT:
                ok=try_write_full_row(UOS_APP_CALCULATOR,(uint8_t)(17u+job.row),calc_x,calc_y);
                if(ok && ++job.row>=18u) finish_job();
                break;
            case JOB_MINE_CELL:
                ok=try_write_mine_cell_row(job.cell,job.row);
                if(ok && ++job.row>=MINE_CELL) finish_job();
                break;
            case JOB_MINE_FULL:
                ok=try_write_full_row(UOS_APP_MINES,job.row,mine_x,mine_y);
                if(ok && ++job.row>=WIN_H) finish_job();
                break;
            case JOB_2048_BOARD:
                ok=try_write_2048_board_row(job.row);
                if(ok && ++job.row>=P2048_CELL*P2048_ROWS) finish_job();
                break;
            default: finish_job(); ok=1u; break;
        }
        if(!ok) break;
        --budget;
    }
}

static uint8_t in_app(uint8_t app,int16_t x,int16_t y){
    int16_t wx=app_x(app),wy=app_y(app);
    return (uint8_t)(x>=wx && x<wx+WIN_W && y>=wy && y<wy+WIN_H);
}
static char calc_button(int16_t sx,int16_t sy){
    int16_t x=(int16_t)(sx-calc_x),y=(int16_t)(sy-calc_y); uint8_t row,col;
    static const char labels[3][4]={{'7','8','9','+'},{'4','5','6','-'},{'1','2','3','C'}};
    if(y>=39 && y<95){
        if(y<55) row=0; else if(y>=59 && y<75) row=1; else if(y>=79 && y<95) row=2; else return 0;
        if(x>=6 && x<27) col=0; else if(x>=31 && x<52) col=1;
        else if(x>=56 && x<77) col=2; else if(x>=81 && x<102) col=3; else return 0;
        return labels[row][col];
    }
    if(y>=99 && y<115){ if(x>=6 && x<52) return '0'; if(x>=56 && x<102) return '='; }
    return 0;
}
static int8_t mine_cell_at(int16_t sx,int16_t sy){
    int16_t x=(int16_t)(sx-mine_x-MINE_BOARD_X),y=(int16_t)(sy-mine_y-MINE_BOARD_Y);
    if(x<0 || y<0 || x>=MINE_CELL*MINE_COLS || y>=MINE_CELL*MINE_ROWS) return -1;
    return (int8_t)(((uint8_t)y>>4)*4u+((uint8_t)x>>4));
}
static uint8_t in_2048_board(int16_t sx,int16_t sy){
    int16_t x=(int16_t)(sx-p2048_x-P2048_BOARD_X);
    int16_t y=(int16_t)(sy-p2048_y-P2048_BOARD_Y);
    return (uint8_t)(x>=0 && y>=0 && x<P2048_CELL*P2048_COLS && y<P2048_CELL*P2048_ROWS);
}

static void set_focus(uint8_t app){
    uint8_t old=active_app;
    if(old==app) return;
    active_app=app;
    if(old!=UOS_APP_NONE) UosVmPostMessage(app_task(old),UOS_MSG_DEACTIVATE,0);
    if(app!=UOS_APP_NONE) UosVmPostMessage(app_task(app),UOS_MSG_ACTIVATE,0);
    begin_job(JOB_FOCUS,UOS_APP_NONE);
}

void UosWindowServerInit(UosVmTask *calculator,UosVmTask *mines,UosVmTask *puzzle2048){
    uint8_t row[WIN_BYTES],ly;
    calc_task=calculator; mine_task=mines; p2048_task=puzzle2048;
    calc_x=256; calc_y=18; mine_x=8; mine_y=18; p2048_x=136; p2048_y=18;
    calc_value=0; memset(mine_cells,0,sizeof(mine_cells)); memset(p2048_cells,0,sizeof(p2048_cells));
    active_app=UOS_APP_CALCULATOR; primary_old=0; dragging=0; job.type=JOB_NONE;

    /* Startup is before timed scanout, so draw both windows synchronously once. */
    for(ly=0;ly<WIN_H;ly++){
        build_calc_row(ly,row);
        UosSpiWrite(UZEOS_FB_BANK,(uint16_t)(fb_row_addr((uint16_t)(calc_y+ly))+((uint16_t)calc_x>>3)),row,WIN_BYTES);
        build_mine_row(ly,row);
        UosSpiWrite(UZEOS_FB_BANK,(uint16_t)(fb_row_addr((uint16_t)(mine_y+ly))+((uint16_t)mine_x>>3)),row,WIN_BYTES);
        build_2048_row(ly,row);
        UosSpiWrite(UZEOS_FB_BANK,(uint16_t)(fb_row_addr((uint16_t)(p2048_y+ly))+((uint16_t)p2048_x>>3)),row,WIN_BYTES);
    }
    UosVmPostMessage(calc_task,UOS_MSG_ACTIVATE,0);
    UosVmPostMessage(mine_task,UOS_MSG_DEACTIVATE,0);
    UosVmPostMessage(p2048_task,UOS_MSG_DEACTIVATE,0);
}

uint8_t UosWindowServerSubmitDraw(UosVmTask *task){
    uint8_t p=0,need=0,cell=0xffu,multi=0;
    if(!task || UosWindowServerBusy()) return 0u;
    while(p<task->draw_len){
        uint8_t cmd=task->draw[p++];
        if(task->id==UOS_APP_CALCULATOR && cmd==UOS_DRAW_NUMBER){
            uint8_t lo,hi;
            if((uint8_t)(task->draw_len-p)<4u) break;
            p=(uint8_t)(p+2u); /* x,y are retained in ABI but fixed by this port */
            lo=task->draw[p++]; hi=task->draw[p++];
            calc_value=(uint16_t)lo|((uint16_t)hi<<8); need=JOB_CALC_CONTENT;
        }else if(task->id==UOS_APP_MINES && cmd==UOS_DRAW_MINE_CELL){
            uint8_t idx,state;
            if((uint8_t)(task->draw_len-p)<2u) break;
            idx=task->draw[p++]; state=task->draw[p++];
            if(idx<16u){ mine_cells[idx]=state; if(cell!=0xffu) multi=1u; cell=idx; need=JOB_MINE_CELL; }
        }else if(task->id==UOS_APP_MINES && cmd==UOS_DRAW_MINES){
            uint8_t i;
            if((uint8_t)(task->draw_len-p)<16u) break;
            for(i=0;i<16u;i++) mine_cells[i]=task->draw[p++];
            need=JOB_MINE_FULL;
        }else if(task->id==UOS_APP_2048 && cmd==UOS_DRAW_2048){
            uint8_t i;
            if((uint8_t)(task->draw_len-p)<16u) break;
            for(i=0;i<16u;i++) p2048_cells[i]=task->draw[p++];
            need=JOB_2048_BOARD;
        }else break;
    }
    task->draw_len=0;
    if(!need) return 0u;
    if(need==JOB_MINE_CELL && multi) need=JOB_MINE_FULL;
    begin_job(need,task->id);
    if(need==JOB_MINE_CELL) job.cell=cell;
    return 1u;
}

void UosWindowServerService(const UosPointerInput *input){
    uint8_t primary,secondary; int16_t px,py; uint8_t hit=UOS_APP_NONE;
    if(job.type!=JOB_NONE){ service_job(); return; }
    if(!input) return;

    px=UosCursorX(); py=UosCursorY();
    primary=(uint8_t)((input->buttons&UOS_POINTER_PRIMARY)!=0u);
    secondary=(uint8_t)((input->buttons&UOS_POINTER_SECONDARY)!=0u);
    if(in_app(UOS_APP_CALCULATOR,px,py)) hit=UOS_APP_CALCULATOR;
    else if(in_app(UOS_APP_MINES,px,py)) hit=UOS_APP_MINES;
    else if(in_app(UOS_APP_2048,px,py)) hit=UOS_APP_2048;

    /* Global focus escape. Shoulder buttons are consumed by the server before
     * any application-specific face-button mapping, so an app can never trap
     * focus. L = previous window, R = next window. */
    if(input->raw_pressed&(BTN_SL|BTN_SR)){
        uint8_t next=active_app;
        if(input->raw_pressed&BTN_SR){
            if(next==UOS_APP_CALCULATOR) next=UOS_APP_MINES;
            else if(next==UOS_APP_MINES) next=UOS_APP_2048;
            else next=UOS_APP_CALCULATOR;
        }else{
            if(next==UOS_APP_CALCULATOR) next=UOS_APP_2048;
            else if(next==UOS_APP_2048) next=UOS_APP_MINES;
            else next=UOS_APP_CALCULATOR;
        }
        set_focus(next);
        primary_old=primary;
        return;
    }

    /* Joypad-only 2048 controls use the face-button diamond while the pointer
     * is over the active board: X=up, Y=left, B=down, A=right. D-pad remains
     * exclusively cursor motion. A/B outside the board remain pointer clicks. */
    if(active_app==UOS_APP_2048 && in_2048_board(px,py)){
        uint8_t dir=0u;
        if(input->raw_pressed&BTN_Y) dir=1u;
        else if(input->raw_pressed&BTN_A) dir=2u;
        else if(input->raw_pressed&BTN_X) dir=3u;
        else if(input->raw_pressed&BTN_B) dir=4u;
        if(dir){ UosVmPostMessage(p2048_task,UOS_MSG_KEY,dir); primary_old=primary; return; }
    }

    if(input->pressed&UOS_POINTER_PRIMARY){
        if(hit==UOS_APP_NONE) set_focus(UOS_APP_NONE);
        else{
            if(active_app!=hit) set_focus(hit);
            if(py<app_y(hit)+WIN_TITLE_H){
                dragging=1u; drag_app=hit;
                drag_dx=(int16_t)(px-app_x(hit)); drag_dy=(int16_t)(py-app_y(hit));
            }else if(hit==UOS_APP_CALCULATOR){
                char k=calc_button(px,py); if(k) UosVmPostMessage(calc_task,UOS_MSG_KEY,(uint8_t)k);
            }else if(hit==UOS_APP_MINES){
                int8_t c=mine_cell_at(px,py); if(c>=0) UosVmPostMessage(mine_task,UOS_MSG_KEY,(uint8_t)c);
            }
        }
    }
    if((input->pressed&UOS_POINTER_SECONDARY) && hit==UOS_APP_MINES){
        int8_t c;
        if(active_app!=UOS_APP_MINES) set_focus(UOS_APP_MINES);
        c=mine_cell_at(px,py);
        if(c>=0) UosVmPostMessage(mine_task,UOS_MSG_KEY,(uint16_t)(0x80u|(uint8_t)c));
    }

    if(!primary && primary_old && dragging){
        int16_t nx=(int16_t)(px-drag_dx),ny=(int16_t)(py-drag_dy);
        uint8_t app=drag_app;
        int16_t minx=(app==UOS_APP_MINES)?MINE_MIN_X:
                       ((app==UOS_APP_2048)?P2048_MIN_X:CALC_MIN_X);
        int16_t maxx=(app==UOS_APP_MINES)?MINE_MAX_X:
                       ((app==UOS_APP_2048)?P2048_MAX_X:CALC_MAX_X);
        dragging=0u;
        nx=clamp16(nx,minx,maxx); ny=clamp16(ny,WIN_MIN_Y,WIN_MAX_Y);
        nx=(int16_t)((nx+4)&~7); nx=clamp16(nx,minx,maxx);
        if(nx!=app_x(app) || ny!=app_y(app)) begin_move(app,nx,ny);
    }
    primary_old=primary;
    (void)secondary;
}

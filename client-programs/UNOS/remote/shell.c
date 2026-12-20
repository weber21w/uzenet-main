/* Local UNOS desktop and Start/Remote menus. Networking never owns this UI.
 * Menu save-under and hidden remote output use SPI RAM, not AVR SRAM. */
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <string.h>
#include "shell.h"
#include "desktop.h"
#include "protocol.h"
#include "stream.h"
#include "radio.h"
#include "../cursor.h"
#include "../uos_spi.h"
#include "../gfx/uos_gfx.h"

enum { IDLE,LOCAL,SAVE,MENU,RESTORE,CLEAR,COMPOSE,PRESENT,OUTLINE };
enum { HOME=1,FILES,REMOTE,PAN_X,PAN_Y,SAVE_FILE,ABOUT,APP=16 };
typedef struct {uint8_t id;char name[12];} RemoteApp;
static const RemoteApp apps[] PROGMEM={
#define UOS_REMOTE_APP(id,request,label) {id,label},
#include "apps.inc"
#undef UOS_REMOTE_APP
};
#define APP_COUNT (sizeof(apps)/sizeof(apps[0]))
typedef char menu_registry_fits[(APP_COUNT<=6)?1:-1];
static const char roots[][13] PROGMEM={"Desktop","Files/editor","Remote >","Pan across","Pan down","Save / URL","About UNOS"};
static const char statuses[][19] PROGMEM={"UzeNet connecting","UzeNet online","UzeNet retrying","Opening remote app","Remote unavailable"};
static uint8_t job,row,menu,submenu,hover,subhover,remote,wanted,armed,network,about,action;
static uint8_t app_error;
static uint8_t release_guard;
static uint8_t pending_remote,clear_back;
static uint8_t radio_ui;
/* Window geometry is in 8px cells. Content stays in the SPI backing plane;
 * native chrome and drag outlines never enter the remote graphics stream. */
static uint8_t win[4],restore_win[4],draft[4],outline[4],drag,drag_x,drag_y,end_row;
static uint8_t line[62];
static uint8_t windowed(void){return wanted && UosDesktopBackend()==3;}

static void pixel(uint8_t x,uint8_t color){
    uint8_t shift=(3u-(x&3u))*2u;
    line[x>>2]=(line[x>>2]&~(3u<<shift))|(color<<shift);
}
static void fill(uint8_t x,uint8_t width,uint8_t color){while(width--)pixel(x++,color);}
static void box(uint8_t y,uint8_t x,uint8_t top,uint8_t width,uint8_t height,uint8_t color){
    if(y>=top && y<(uint16_t)top+height)fill(x,width,(y==top || y==top+height-1u)?0:color);
    if(y>=top && y<(uint16_t)top+height){pixel(x,0);pixel(x+width-1u,0);}
}
static void text(uint8_t y,uint8_t x,uint8_t top,const char *p,uint8_t color){
    uint8_t c,g[5],gx,gy;
    if(y<top || y>=top+7u)return;
    gy=y-top;
    while((c=pgm_read_byte(p++)) && x<244){
        UosGfxGlyph((char)c,g);
        for(gx=0;gx<5 && x+gx<248;gx++)if(g[gx]&(1u<<gy))pixel(x+gx,color);
        x+=6;
    }
}
static void radio_text(uint8_t y,uint8_t x,uint8_t top,uint8_t index,uint8_t length){
    char value[32];uint8_t i,g[5],gx;
    if(y<top || y>=top+7u)return;
    UosRadioLabel(index,value,length);
    for(i=0;value[i];i++){
        UosGfxGlyph(value[i],g);
        for(gx=0;gx<5;gx++)if(g[gx]&(1u<<(y-top)))pixel(x+i*6u+gx,0);
    }
}
static void radio_row(uint8_t y){
    uint8_t i,x,top;
    box(y,16,24,216,112,1);
    if(y>=25 && y<33)fill(17,214,3);
    text(y,23,26,PSTR("UzeNet Radio"),1);text(y,220,26,PSTR("X"),1);
    radio_text(y,24,39,6,32);radio_text(y,24,51,7,32);
    for(i=0;i<6;i++){
        x=i&1u?128:24;top=64+(i/2u)*13u;
        box(y,x,top,96,12,2);radio_text(y,x+5u,top+3u,i,15);
    }
    box(y,24,108,63,14,2);box(y,92,108,44,14,2);
    box(y,142,108,35,14,2);box(y,183,108,35,14,2);
    text(y,29,112,UosRadioPaused()?PSTR("Resume"):UosRadioActive()?PSTR("Pause"):PSTR("Play"),0);
    text(y,99,112,PSTR("Stop"),0);text(y,146,112,PSTR("Vol-"),0);text(y,187,112,PSTR("Vol+"),0);
    radio_text(y,24,126,8,32);
}
static void local_row(uint8_t y){
    memset(line,(y&1u)?0xee:0xbb,sizeof line);
    if(y<14){memset(line,0x55,sizeof line);if(y==13)memset(line,0,sizeof line);}
    text(y,8,3,PSTR("UNOS"),0);text(y,90,3,PSTR("Native desktop"),0);
    box(y,20,30,26,30,1);box(y,24,34,18,3,2);box(y,24,41,18,3,2);box(y,24,48,18,3,2);
    text(y,18,66,PSTR("Files"),1);
    box(y,88,30,26,30,1);text(y,98,40,PSTR("?"),0);text(y,86,66,PSTR("About"),1);
    text(y,8,126,PSTR("Start > Remote for apps"),1);
    if(about){
        box(y,42,40,164,65,1);if(y>=42 && y<54)fill(44,160,3);
        text(y,50,44,PSTR("UzenetOS"),1);text(y,52,62,PSTR("Native desktop"),0);
        text(y,52,76,PSTR("128K / 4MB SPI RAM"),0);text(y,52,90,PSTR("Network in background"),0);
    }
    if(radio_ui)radio_row(y);
}
static void taskbar(uint8_t y){
    if(y<144)return;
    memset(line,0xaa,sizeof line);if(y==144)memset(line,0x55,sizeof line);
    box(y,2,145,43,14,1);text(y,8,148,PSTR("Start"),0);
    text(y,56,148,statuses[app_error?4:(network==1 && wanted && !remote?3:network)],0);
    if(UosRadioActive())text(y,238,148,PSTR("R"),0);
}
static void menu_row(uint8_t y){
    uint8_t i,top;
    if(!menu)return;
    box(y,4,46,104,88,2);
    for(i=0;i<7;i++){
        top=48+i*12u;
        if(hover==i+1u && y>=top && y<top+12u)fill(6,100,3);
        text(y,10,top+2u,roots[i],hover==i+1u?1:0);
    }
    if(submenu){
        box(y,108,70,136,APP_COUNT*12u+4u,2);
        for(i=0;i<APP_COUNT;i++){
            top=72+i*12u;
            if(subhover==i+1u && y>=top && y<top+12u)fill(110,132,3);
            text(y,116,top+2u,apps[i].name,subhover==i+1u?1:0);
        }
    }
}
static void window_row(uint8_t y){
    uint8_t x=win[0]*8u,top=win[1]*8u,w=win[2]*8u,h=win[3]*8u;
    if(y<top || y>=top+h)return;
    box(y,x,top,w,h,1);
    if(y>=top+8u && y<top+h-8u)
        UosSpiRead(0,UOS_STREAM_BACK+(uint16_t)y*62u+(win[0]+1u)*2u,line+(win[0]+1u)*2u,(win[2]-2u)*2u);
    if(y<top+8u){
        fill(x+1u,w-2u,3);text(y,x+5u,top+1u,PSTR("Lynx"),1);
        text(y,x+w-21u,top+1u,PSTR("[]"),1);text(y,x+w-7u,top+1u,PSTR("X"),1);
    }
    if(y>=top+h-7u){pixel(x+w-3u-(y-(top+h-7u)),0);pixel(x+w-3u,0);}
}
static void xor_outline(uint8_t y,const uint8_t *r){
    uint8_t left=r[0]*2u,right=(r[0]+r[2])*2u-1u,i;
    if(!r[2] || y<r[1]*8u || y>=(r[1]+r[3])*8u)return;
    if(y==r[1]*8u || y==(r[1]+r[3])*8u-1u)for(i=left;i<=right;i++)line[i]^=0xff;
    else{line[left]^=0xc0;line[right]^=3;}
}
static void start_job(uint8_t next){UosCursorHide();job=next;row=0;}
static void commit_window(void){
    UosDesktopRelease();UosDesktopWindow(win[0],win[1],win[2],win[3]);
    /* Geometry commits force a complete repair on the server. Preserve the
     * ordered stream and old backing pixels until those repairs arrive. */
    start_job(COMPOSE);
}
static void home(void){
    radio_ui=0;
    wanted=armed=remote=menu=submenu=pending_remote=clear_back=0;UosDesktopRelease();UosStreamSetBase(UOS_STREAM_BACK);start_job(LOCAL);
}
static void execute(uint8_t value){
    app_error=0;
    if(value==APP+4){about=0;home();radio_ui=1;UosRadioOpen();}
    else if(value==HOME){about=0;home();}
    else if(value==ABOUT){about=1;home();}
    else if(value==FILES || value>=APP){
        radio_ui=0;
        release_guard=1;
        wanted=1;armed=0;remote=0;menu=submenu=pending_remote=0;about=0;clear_back=1;
        UosDesktopSelect(value==FILES?2:value-APP);UosStreamSetBase(UOS_STREAM_BACK);start_job(LOCAL);
        if(windowed()){win[0]=2;win[1]=3;win[2]=27;win[3]=14;memcpy(restore_win,win,4);UosDesktopWindow(2,3,27,14);}
    }else if(value==PAN_X || value==PAN_Y)UosDesktopPan(value==PAN_Y);
    else if(value==SAVE_FILE && UosDesktopBackend()>=2)UosDesktopKey(19);
}
static void close_menu(uint8_t next_action){
    release_guard=1;
    action=next_action;submenu=menu=0;
    if(!remote && pending_remote && wanted && armed && next_action<APP && next_action!=HOME && next_action!=FILES && next_action!=ABOUT){
        remote=1;pending_remote=clear_back=0;start_job(windowed()?COMPOSE:RESTORE);return;
    }
    start_job(windowed()?COMPOSE:(remote?RESTORE:LOCAL));
}
static void open_menu(void){
    UosDesktopRelease();menu=1;submenu=hover=subhover=0;
    start_job(windowed()?COMPOSE:(remote?SAVE:MENU));
}
void UosShellInit(void){
    menu=submenu=hover=subhover=remote=wanted=armed=network=about=action=app_error=release_guard=pending_remote=clear_back=0;
    drag=0;memset(outline,0,4);
    radio_ui=0;
    UosStreamSetBase(UOS_STREAM_BACK);start_job(LOCAL);
}
uint8_t UosShellBusy(void){return job!=IDLE;}
uint8_t UosShellWantsRemote(void){return wanted;}
void UosShellSession(void){if(wanted)armed=1;}
void UosShellRemoteBegin(void){
    if(wanted && armed && !remote){
        if(menu){pending_remote=1;return;}
        pending_remote=clear_back=0;remote=1;start_job(windowed()?COMPOSE:CLEAR);
    }
}
void UosShellNetwork(uint8_t value){
    if(value==network)return;
    network=value;
    if(value==2 && remote){remote=armed=0;UosStreamSetBase(UOS_STREAM_BACK);start_job(LOCAL);}
    else if(!remote && !menu && job==IDLE)start_job(LOCAL);
}
void UosShellRemoteError(void){app_error=1;home();}
void UosShellService(void){
    uint16_t addr;
    uint8_t done;
    if(!job){
        if(radio_ui && UosRadioChanged()){start_job(LOCAL);}
    }
    if(!job){
        if(!windowed() || !remote || menu || drag || !UosStreamDamage(&row,&end_row))return;
        if(row<win[1]*8u+8u)row=win[1]*8u+8u;
        if(end_row>=(win[1]+win[3])*8u-8u)end_row=(win[1]+win[3])*8u-9u;
        if(row>end_row)return;
        UosCursorHide();job=PRESENT;
    }
    if(!UosSpiCanStart())return;
    addr=(uint16_t)row*62u;
    if(job==PRESENT){
        UosSpiRead(0,UOS_STREAM_BACK+addr+(win[0]+1u)*2u,line,(win[2]-2u)*2u);
        UosSpiWrite(0,addr+(win[0]+1u)*2u,line,(win[2]-2u)*2u);
    }else if(job==OUTLINE){
        UosSpiRead(0,addr,line,62);xor_outline(row,outline);xor_outline(row,draft);UosSpiWrite(0,addr,line,62);
    }else if(job==SAVE){UosSpiRead(0,addr,line,62);UosSpiWrite(0,UOS_STREAM_BACK+addr,line,62);}
    else if(job==RESTORE){UosSpiRead(0,UOS_STREAM_BACK+addr,line,62);UosSpiWrite(0,addr,line,62);}
    else if(job==CLEAR){memset(line,0,sizeof line);UosSpiWrite(0,addr,line,62);}
    else{
        if(job==LOCAL && clear_back){memset(line,0,sizeof line);UosSpiWrite(0,UOS_STREAM_BACK+addr,line,62);}
        if(windowed()){local_row(row);if(remote)window_row(row);}
        else if(remote)UosSpiRead(0,UOS_STREAM_BACK+addr,line,62);else local_row(row);
        if(menu || !remote || windowed())taskbar(row);
        menu_row(row);UosSpiWrite(0,addr,line,62);
    }
    if(++row<(job==PRESENT?end_row+1u:160u))return;
    done=job;job=IDLE;
    if(done==LOCAL)clear_back=0;
    if(done==OUTLINE)memcpy(outline,draft,4);
    if(done==SAVE){UosStreamSetBase(UOS_STREAM_BACK);start_job(MENU);return;}
    if(done==RESTORE || done==CLEAR)UosStreamSetBase(windowed()?UOS_STREAM_BACK:0);
    UosCursorShow();
    if(action){done=action;action=0;execute(done);}
}
uint8_t UosShellInput(const UosPointerInput *p){
    uint8_t x=(uint8_t)UosCursorX(),y=(uint8_t)UosCursorY(),h=0,s=0,sub;
    if(job)return 1;
    if(drag){
        int16_t a=(int16_t)(x/8u)-drag_x,b=(int16_t)(y/8u)-drag_y;
        if(!(p->buttons&1u)){
            memcpy(win,draft,4);memset(outline,0,4);drag=0;release_guard=1;commit_window();return 1;
        }
        if(drag==1){
            a+=win[0];b+=win[1];if(a<0)a=0;if(a>31-win[2])a=31-win[2];
            if(b<2)b=2;
            if(b>18-win[3])b=18-win[3];
            draft[0]=a;draft[1]=b;
        }else{
            a+=win[2];b+=win[3];if(a<20)a=20;if(a>31-win[0])a=31-win[0];
            if(b<10)b=10;
            if(b>18-win[1])b=18-win[1];
            draft[2]=a;draft[3]=b;
        }
        if(memcmp(outline,draft,4))start_job(OUTLINE);
        return 1;
    }
    if(release_guard){if(p->buttons&3u)return 1;release_guard=0;}
    if(p->raw_pressed&BTN_START){if(menu)close_menu(0);else open_menu();return 1;}
    if(menu){
        sub=submenu;
        if(x>=4 && x<108 && y>=48 && y<132){h=(y-48)/12u+1u;sub=h==REMOTE;}
        else if(sub && x>=108 && x<244 && y>=72 && y<72+APP_COUNT*12u)s=(y-72)/12u+1u;
        if(p->pressed&UOS_POINTER_PRIMARY){
            if(s)close_menu(APP+pgm_read_byte(&apps[s-1u].id));
            else if(h==REMOTE)sub=1;
            else close_menu(h);
            return 1;
        }
        if(h!=hover || s!=subhover || sub!=submenu){hover=h;subhover=s;submenu=sub;start_job(MENU);}
        return 1;
    }
    if(windowed() && remote){
        if(p->raw_pressed&BTN_SELECT){home();return 1;}
        if((p->pressed&1u) && y>=144 && x<46){open_menu();return 1;}
        if(x>=win[0]*8u && x<(win[0]+win[2])*8u && y>=win[1]*8u && y<(win[1]+win[3])*8u){
            if((p->pressed&1u) && y<win[1]*8u+8u){
                if(x>=(win[0]+win[2])*8u-9u){home();return 1;}
                if(x>=(win[0]+win[2])*8u-25u){
                    if(win[0]==0 && win[1]==2 && win[2]==31 && win[3]==16)memcpy(win,restore_win,4);
                    else{memcpy(restore_win,win,4);win[0]=0;win[1]=2;win[2]=31;win[3]=16;}
                    release_guard=1;commit_window();return 1;
                }
                drag=1;
            }else if((p->pressed&1u) && x>=(win[0]+win[2])*8u-16u && y>=(win[1]+win[3])*8u-8u)drag=2;
            else if(y>=win[1]*8u+8u && y<(win[1]+win[3])*8u-8u && x>=(win[0]+1u)*8u && x<(win[0]+win[2]-1u)*8u)return 0;
            if(drag){
                UosDesktopRelease();drag_x=x/8u;drag_y=y/8u;memcpy(draft,win,4);memset(outline,0,4);start_job(OUTLINE);
            }
            return 1;
        }
        if((p->pressed&1u) && x>=12 && x<62 && y>=24 && y<78)execute(FILES);
        return 1;
    }
    if(remote && UosDesktopBackend()==2 && (p->pressed&1u) && y>=8 && y<16 && x>=224){execute(APP+3);return 1;}
    if(!remote){
        if(radio_ui){
            if(p->raw_pressed&BTN_SELECT){home();return 1;}
            if(p->pressed&UOS_POINTER_PRIMARY){
                if(y>=144 && x<46)open_menu();
                else if(y>=24 && y<34 && x>=216){home();}
                else if(y>=64 && y<103 && x>=24 && x<224 && (x<120 || x>=128)){
                    UosRadioPreset((y-64)/13u*2u+(x>=128?2:1));start_job(LOCAL);
                }else if(y>=108 && y<122){
                    if(x>=24 && x<87)UosRadioPause();
                    else if(x>=92 && x<136)UosRadioStop();
                    else if(x>=142 && x<177)UosRadioVolume(-10);
                    else if(x>=183 && x<218)UosRadioVolume(10);
                    start_job(LOCAL);
                }
            }
            return 1;
        }
        if(p->pressed&UOS_POINTER_PRIMARY){
            if(y>=144 && x<46)open_menu();
            else if(x>=12 && x<62 && y>=24 && y<78)execute(FILES);
            else if(x>=80 && x<126 && y>=24 && y<78){about=!about;start_job(LOCAL);}
        }
        return 1;
    }
    return 0;
}

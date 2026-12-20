#include <string.h>
#include "Rooms.h"
#include "Network.h"
#include "spiram.h"
#define META (US_ROOMS_BASE + US_ROOMS_MAX * US_ROOM_BYTES)
enum { COUNT, SELECTED, CHOSEN, PENDING, SEQUENCE, AGE_LO, AGE_HI,
       READY, STATUS, CHANGED, REQUEST, META_BYTES };
enum { OFFLINE, LOADING, LIVE, EMPTY, SELECTING, CHOSEN_OK, ERROR, BUSY, TIMEOUT };
static __attribute__((noinline)) u8 get(u8 field){return SpiRamReadU8(0,META+field);}
static __attribute__((noinline)) void set(u8 field,u8 value){SpiRamWriteU8(0,META+field,value);}
static void status(u8 value){set(STATUS,value);set(CHANGED,1);}
static void age_reset(void){set(AGE_LO,0);set(AGE_HI,0);}
u8 Rooms_Count(void){return get(COUNT);}
u8 Rooms_Selected(void){return get(SELECTED);}
u8 Rooms_Chosen(void){return get(CHOSEN);}
void Rooms_Init(void){for(u8 i=0;i<META_BYTES;i++)set(i,0);}
void Rooms_Read(u8 index,us_room_t *room){
    memset(room,0,sizeof(*room));
    if(index<Rooms_Count()){
        SpiRamReadInto(0,US_ROOMS_BASE+(u16)index*US_ROOM_BYTES,room,US_ROOM_BYTES);
        room->id=index+1;
    }
}
void Rooms_Move(s8 delta){
    if(get(PENDING))return;
    s16 next=(s16)Rooms_Selected()+delta;
    if(next>=0 && next<Rooms_Count()){set(SELECTED,(u8)next);set(CHANGED,1);}
}
static u8 send(u8 op,u8 len,u8 *cmd){
    if(!Uzenet_IsNetReady()){status(OFFLINE);return 0;}
    cmd[0]=op;cmd[1]=UB_VERSION;cmd[2]=get(REQUEST)+1;
    if(!Uzenet_TrySendTunnelFrame(UB_TUNNEL,cmd,len)){age_reset();status(BUSY);return 0;}
    set(REQUEST,cmd[2]);set(PENDING,op);age_reset();return 1;
}
void Rooms_Refresh(void){
    u8 cmd[3];
    if(get(PENDING))return;
    if(send(UB_LIST,3,cmd)){
        set(COUNT,0);set(SELECTED,0);set(CHOSEN,0);set(SEQUENCE,0);status(LOADING);
    }
}
void Rooms_Select(void){
    us_room_t room;u8 cmd[11];
    if(get(PENDING))return;
    if(!Rooms_Count()){status(EMPTY);return;}
    Rooms_Read(Rooms_Selected(),&room);
    if(room.state!=UB_WAITING && room.state!=UB_JOINABLE){status(ERROR);return;}
    memcpy(cmd+3,room.match,8);
    if(send(UB_SELECT,11,cmd)){set(CHOSEN,0);status(SELECTING);}
}
static void fail(u8 reason){
    if(get(PENDING)==UB_LIST)set(COUNT,0);
    set(PENDING,0);age_reset();status(reason);
}
void Rooms_OnFrame(u16 src,u8 len){
    if(!get(PENDING) || !len)return;
    u8 op=SpiRamReadU8(UN_SPIRAM_BANK,src);
    if(op=='S' && len>=2 && SpiRamReadU8(UN_SPIRAM_BANK,src+1)==1){fail(ERROR);return;}
    if(op!=UB_LIST_REPLY && op!=UB_SELECT_REPLY)return;
    if(len<4){fail(ERROR);return;}
    if(SpiRamReadU8(UN_SPIRAM_BANK,src+1)!=UB_VERSION){fail(ERROR);return;}
    if(SpiRamReadU8(UN_SPIRAM_BANK,src+2)!=get(REQUEST))return;
    if(SpiRamReadU8(UN_SPIRAM_BANK,src+3)!=UB_OK){fail(ERROR);return;}
    if(op==UB_LIST_REPLY && get(PENDING)==UB_LIST){
        if(len<7){fail(ERROR);return;}
        u8 seq=SpiRamReadU8(UN_SPIRAM_BANK,src+4);
        u8 more=SpiRamReadU8(UN_SPIRAM_BANK,src+5);
        u8 count=SpiRamReadU8(UN_SPIRAM_BANK,src+6);
        if(seq!=get(SEQUENCE) || more>1 || (u16)len!=7u+(u16)count*US_ROOM_BYTES ||
           (u16)Rooms_Count()+count>US_ROOMS_MAX){fail(ERROR);return;}
        for(u8 i=0;i<count;i++){
            us_room_t room;
            SpiRamReadInto(UN_SPIRAM_BANK,src+7+(u16)i*US_ROOM_BYTES,&room,US_ROOM_BYTES);
            if(room.state>UB_SYNCING || !room.slots || room.slots>4 ||
               room.players+room.bots>room.slots){fail(ERROR);return;}
            u8 n=Rooms_Count();
            SpiRamWriteFrom(0,US_ROOMS_BASE+(u16)n*US_ROOM_BYTES,&room,US_ROOM_BYTES);set(COUNT,n+1);
        }
        set(SEQUENCE,seq+1);age_reset();
        if(!more){set(PENDING,0);status(Rooms_Count()?LIVE:EMPTY);}
    }else if(op==UB_SELECT_REPLY && get(PENDING)==UB_SELECT){
        if(len!=12){fail(ERROR);return;}
        us_room_t room;Rooms_Read(Rooms_Selected(),&room);
        for(u8 i=0;i<8;i++)if(SpiRamReadU8(UN_SPIRAM_BANK,src+4+i)!=room.match[i]){fail(ERROR);return;}
        set(CHOSEN,Rooms_Selected()+1);set(PENDING,0);age_reset();status(CHOSEN_OK);
    }
}
u8 Rooms_Tick(u8 active){
    u8 ready=Uzenet_IsNetReady();
    if(ready!=get(READY)){
        Rooms_Init();set(READY,ready);status(OFFLINE);
        if(ready)Rooms_Refresh();
    }
    if(ready){
        u16 age=(u16)get(AGE_LO)+((u16)get(AGE_HI)<<8);
        if(age<6000u)age++;
        set(AGE_LO,(u8)age);set(AGE_HI,(u8)(age>>8));
        if(get(PENDING) && age>=600u)fail(TIMEOUT);
        else if(Rooms_Chosen() && age>=6000u){set(CHOSEN,0);status(TIMEOUT);}
        else if(active && !get(PENDING) && !Rooms_Chosen() &&
            ((age>=300u && (get(STATUS)==LIVE || get(STATUS)==EMPTY)) ||
             (age>=60u && get(STATUS)==BUSY)))Rooms_Refresh();
    }
    u8 changed=get(CHANGED);set(CHANGED,0);return changed;
}
const char *Rooms_Status_P(void){
    switch(get(STATUS)){
    case LOADING:return PSTR("Loading current matches...");
    case LIVE:return PSTR("(Start) select/play  (Y) refresh");
    case EMPTY:return PSTR("No matches. Start a game elsewhere; (Y) refreshes.");
    case SELECTING:return PSTR("Selecting this match...");
    case CHOSEN_OK:return PSTR("Selected. (Start) plays; seat checked on game entry.");
    case ERROR:return PSTR("Unavailable/denied or old server. (Y) refreshes.");
    case BUSY:return PSTR("Network busy; retry shortly.");
    case TIMEOUT:return PSTR("No reply/selection expired. (Y) refreshes.");
    default:return PSTR("Waiting for UzeNet; check UNTool.");
    }
}

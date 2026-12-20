#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "Rooms.h"
#include "Network.h"
static u8 ram[65536],ready,blocked,tx[11],txlen;
u8 SpiRamReadU8(u8 bank,u16 addr){(void)bank;return ram[addr];}
void SpiRamWriteU8(u8 bank,u16 addr,u8 value){(void)bank;ram[addr]=value;}
void SpiRamReadInto(u8 bank,u16 addr,void *dst,u16 len){(void)bank;memcpy(dst,ram+addr,len);}
void SpiRamWriteFrom(u8 bank,u16 addr,void *src,u16 len){(void)bank;memcpy(ram+addr,src,len);}
u8 Uzenet_IsNetReady(void){return ready;}
u8 Uzenet_TrySendTunnelFrame(u8 tid,const void *src,u8 len){
    assert(tid==UB_TUNNEL);if(blocked)return 0;
    assert(len==3 || len==11);txlen=len;memcpy(tx,src,len);
    assert(tx[0]==UB_LIST || tx[0]==UB_SELECT);assert(tx[1]==UB_VERSION);return 1;
}
static void frame(const u8 *data,u8 len){memcpy(ram+0x2400,data,len);Rooms_OnFrame(0x2400,len);}
static void page(u8 seq,u8 more,const u8 *records,u8 count){
    u8 p[255]={UB_LIST_REPLY,UB_VERSION,tx[2],UB_OK,seq,more,count};
    if(count)memcpy(p+7,records,count*UB_RECORD_BYTES);
    frame(p,7+count*UB_RECORD_BYTES);
}
static void connect(void){ready=0;Rooms_Tick(1);ready=1;Rooms_Tick(1);
    assert(txlen==3 && tx[0]==UB_LIST);}
int main(void){
    u8 records[2*UB_RECORD_BYTES]={0};
    memcpy(records,"MATCH001JOUST780",16);records[16]=UB_JOINABLE;records[17]=1;records[18]=2;
    memcpy(records+20,"MATCH002SFA2NET1",16);records[36]=UB_PLAYING;records[37]=2;records[38]=2;
    Rooms_Init();connect();page(0,1,records,1);
    Rooms_Select();assert(txlen==3); /* incomplete lists cannot select */
    page(1,0,records+20,1);assert(Rooms_Count()==2);
    us_room_t r;Rooms_Read(0,&r);assert(r.id==1 && !memcmp(r.rom,"JOUST780",8));
    Rooms_Move(1);Rooms_Select();assert(txlen==3 && !Rooms_Chosen());
    Rooms_Move(-1);Rooms_Select();assert(txlen==11 && tx[0]==UB_SELECT && !memcmp(tx+3,"MATCH001",8));
    Rooms_Move(1);assert(Rooms_Selected()==0);
    u8 ack[12]={UB_SELECT_REPLY,UB_VERSION,tx[2],UB_OK};memcpy(ack+4,"MATCH001",8);
    ack[2]--;frame(ack,12);assert(!Rooms_Chosen()); /* stale reply ignored */
    ack[2]++;frame(ack,12);assert(Rooms_Chosen()==1 && strstr(Rooms_Status_P(),"Selected"));
    for(unsigned i=0;i<6000;i++)Rooms_Tick(0);
    assert(!Rooms_Chosen() && strstr(Rooms_Status_P(),"expired"));
    Rooms_Refresh();page(1,0,records,1);assert(!Rooms_Count()); /* missing first page */
    Rooms_Refresh();u8 bad[]={UB_LIST_REPLY,UB_VERSION,tx[2],0,0,0,2};frame(bad,sizeof(bad));assert(!Rooms_Count());
    Rooms_Refresh();u8 old[]={0x81,0,0,0,0};frame(old,sizeof(old));
    assert(strstr(Rooms_Status_P(),"Loading")); /* old format has no fallback */
    page(0,0,NULL,0);assert(!Rooms_Count() && strstr(Rooms_Status_P(),"No matches"));
    for(unsigned i=0;i<300;i++)Rooms_Tick(1);
    assert(strstr(Rooms_Status_P(),"Loading"));
    u8 denial[]={UB_LIST_REPLY,UB_VERSION,tx[2],UB_DENIED,0,0,0};frame(denial,7);assert(!Rooms_Count());
    Rooms_Refresh();for(unsigned i=0;i<600;i++)Rooms_Tick(0);assert(strstr(Rooms_Status_P(),"No reply"));
    blocked=1;Rooms_Refresh();assert(strstr(Rooms_Status_P(),"busy"));blocked=0;
    for(unsigned i=0;i<60;i++)Rooms_Tick(1);
    assert(strstr(Rooms_Status_P(),"Loading"));
    for(u8 seq=0;seq<32;seq++)page(seq,seq<31,records,1);
    assert(Rooms_Count()==32);Rooms_Move(1);assert(Rooms_Selected()==1);
    connect();page(0,0,records,1);Rooms_Select();ack[2]=tx[2];ack[4]='X';frame(ack,12);assert(!Rooms_Chosen());
    ready=0;Rooms_Tick(1);
    assert(!Rooms_Count() && strstr(Rooms_Status_P(),"Waiting"));
    puts("PASS: current match browser, explicit version/request IDs, pagination, admission states, selection expiry, stale/old frames, timeout and reconnect");
}

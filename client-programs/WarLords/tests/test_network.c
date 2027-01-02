#include <assert.h>
#include <stdio.h>
#include <string.h>
#define WL_HOST_TEST 1
#include "../Uzenet.c"
static uint8_t queue[512],last[26];static unsigned qh,qt,last_n,requests,received;
static UnRx request_rx;
extern uint16_t test_fields;extern u8 spi[65536];
void um_drive(uint8_t b){(void)b;}uint8_t um_pin(void){return 1;}
void UnPa7Release(void){}
void un_put(uint8_t b){assert(qh<sizeof queue);queue[qh++]=b;}
s8 UartSendChar(u8 b){u8 n=un_receive(&request_rx,b);if(n){last_n=n;memcpy(last,request_rx.data,n);requests++;}return 0;}
s16 UartReadChar(void){return qt<qh?queue[qt++]:-1;}
u8 UartUnreadCount(void){return qh-qt;}
void InitUartRxBuffer(void){qh=qt=0;}void InitUartTxBuffer(void){}
u8 WarlordsNetBuild(void){const u8 body[]={0x7e,0x7d,3,4};Uzenet_TxWrite(0,body,4);return 4;}
void WarlordsNetReceive(u8 source,u8 n){assert(source==2 && n==4);u8 body[4];Uzenet_RxRead(0,body,4);assert(!memcmp(body,(u8[]){5,6,7,8},4));received++;}
static void reply(uint8_t status,const uint8_t*p,uint8_t n){
    qh=qt=0;uint8_t data[24]={net.serial.tag,status};if(n)memcpy(data+2,p,n);
    assert(un_send(UM_REPLY,data,n+2));
    for(unsigned i=0;i<10;i++)Uzenet_Poll();
}
static void flush(void){for(unsigned i=0;i<10;i++)Uzenet_Poll();}
static void enter(unsigned count,unsigned mask){
    Uzenet_Begin(count,0);net.serial.phase=UM_READY;flush();
    assert(last_n==24 && last[2]==UM_START && !memcmp(last+3,"WARLORD2",8));
    assert(last[19]==count && last[20]==4 && last[21]==(UM_DEFER|2) && !last[22] && !last[23]);
    uint8_t room[7]={mask,15,2,0x7e,0x7d,3,4};reply(UM_OK,room,7);
    assert(Uzenet_Phase()==QN_ROOM && Uzenet_LocalMask()==mask && Uzenet_Seed()==0x04037d7e);
}
int main(void){
    Uzenet_Init();enter(2,5);Uzenet_Play();flush();assert(last[2]==UM_CHAT_BEGIN && last[3]==10 && last[4]==QN_CHANNEL && last[5]==4);
    uint8_t saved[26];memcpy(saved,last,last_n);unsigned before=requests;
    test_fields+=20;flush();assert(requests==before+1 && !memcmp(saved,last,last_n));
    reply(UM_OK,0,0);flush();assert(last[2]==UM_CHAT_READ);
    reply(0,0,0);flush();assert(last[2]==UM_CHAT_WRITE && !memcmp(last+3,(u8[]){0x7e,0x7d,3,4},4));
    reply(UM_OK,0,0);flush();assert(last[2]==UM_CHAT_READ);
    u8 inbound[]={2,5,QN_CHANNEL,4,0,5,6,7,8};reply(UM_OK,inbound,sizeof inbound);flush();
    assert(received==1 && last[2]==UM_CHAT_NEXT);reply(UM_OK,0,0);assert(received==1);
    enter(1,1);Uzenet_Play();flush();reply(UM_OK,0,0);flush();
    u8 malformed[]={2,1,QN_CHANNEL,4,1,5,6,7};reply(UM_OK,malformed,sizeof malformed);
    assert(Uzenet_Phase()==QN_FAILED);
    Uzenet_Begin(1,0);net.serial.phase=UM_READY;flush();reply(UM_ERROR,(uint8_t[]){3},1);
    assert(Uzenet_Phase()==QN_MATCH && !net.op);before=requests;test_fields+=16;flush();assert(requests>before);
    enter(1,1);Uzenet_Play();Uzenet_Seal();flush();
    for(unsigned i=0;i<40 && net.finish!=3;i++){
        if(net.op==UM_CHAT_STATUS)reply(UM_OK,(u8[]){0},1);
        else if(net.op==UM_CHAT_READ || net.op==UM_CHAT_NEXT)reply(0,0,0);
        else reply(UM_OK,0,0);
        flush();
    }
    assert(net.finish==3 && Uzenet_Phase()==QN_PLAY);
    for(unsigned i=0;i<4;i++){
        if(net.op==UM_CHAT_STATUS)reply(UM_OK,(u8[]){0},1);else reply(0,0,0);
        flush();assert(Uzenet_Phase()==QN_PLAY);
    }
    Uzenet_Resume();assert(!net.finish && !net.leave);Uzenet_Seal();
    for(unsigned i=0;i<40 && net.finish!=3;i++){
        if(net.op==UM_CHAT_STATUS)reply(UM_OK,(u8[]){0},1);
        else if(net.op==UM_CHAT_READ || net.op==UM_CHAT_NEXT)reply(0,0,0);else if(net.op)reply(UM_OK,0,0);test_fields+=2;flush();
    }
    Uzenet_Finish();
    for(unsigned i=0;i<240 && Uzenet_Phase()!=QN_FINISHED;i++){
        if(net.op==UM_CHAT_STATUS)reply(UM_OK,(u8[]){0},1);else reply(0,0,0);test_fields+=2;flush();
    }
    assert(Uzenet_Phase()==QN_FINISHED);
    Uzenet_Begin(1,1);net.serial.phase=UM_READY;flush();
    uint32_t classic_compat;memcpy(&classic_compat,last+11,4);assert(classic_compat==(WL_NETWORK_COMPAT^0x9e3779b9UL));
    puts("PASS independent UART-v4: zero-window START, multi-local destination masks, immutable retries, reliable chunk assembly, single consumption, malformed offsets and receive-capable sealed shutdown");
}

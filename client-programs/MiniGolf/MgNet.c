/* UART v4 reliable OOB messages. No speculative input or frame lockstep. */
#include "MgNet.h"
#include "network/un_minimal.h"
#include "network/un_cancel.h"
#include "network/compat.h"
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#endif

static struct {
    UnMinimal serial;
    u8 request[26], tx[MG_NET_MAX], rx[MG_NET_MAX];
    u8 phase,seat,op,txLength,txOffset,chunk,txStage;
    u8 rxLength,rxOffset,rxReady,reading,ready;
    u8 control[MG_NET_MAX],controlLength,preview[16],previewLength;
    u8 chat[MG_NET_MAX],chatLength;
    char names[2][21];
    u8 namesKnown,nameSeat;
    u16 sentAt,started,lastPoll,previewAt;
} net;
static u16 now(void){ return (u16)(GetVsyncCounter()*17u); }
u8 um_write(u8 b){ return UartSendChar(b)==0; }
void um_drive(u8 low){
#ifdef __AVR__
    PORTA&=(u8)~_BV(PA7);
    if(low) DDRA|=_BV(PA7); else DDRA&=(u8)~_BV(PA7);
#else
    (void)low;
#endif
}
u8 um_pin(void){
#ifdef __AVR__
    return (PINA&_BV(PA7))!=0;
#else
    return 1;
#endif
}
static void uart(void){
#ifdef __AVR__
    UCSR0B=0;UCSR0A=_BV(U2X0);UBRR0H=0;UBRR0L=30;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
#endif
    InitUartRxBuffer();InitUartTxBuffer();
#ifdef __AVR__
    UCSR0B=_BV(RXEN0)|_BV(TXEN0);
#endif
}
static void fail(void){ um_flow(&net.serial,0);net.phase=MG_NET_ERROR; }
static u8 request(u8 op,const u8 *p,u8 n){
    if(net.serial.pending || net.serial.length)return 0;
    net.request[2]=op;
    if(n)memcpy(net.request+3,p,n);
    if(!um_request(&net.serial,net.request,n))return 0;
    net.op=op;net.sentAt=net.serial.since=now();return 1;
}
void MgNetBegin(void){
    memset(&net,0,sizeof net);uart();
    memcpy(net.names[0],"Player 1",9);memcpy(net.names[1],"Player 2",9);
    net.phase=MG_NET_ENTER;net.started=now();
    um_reconnect(&net.serial,now(),13,2);
}
u8 MgNetPhase(void){return net.phase;}
u8 MgNetSeat(void){return net.seat;}
u8 MgNetBusy(void){return net.txLength || net.controlLength;}
const char *MgNetName(u8 seat){return net.names[seat&1u];}
u8 MgNetSend(const u8 *p,u8 n){
    if(net.phase!=MG_NET_PLAY || net.controlLength || !n || n>MG_NET_MAX)return 0;
    memcpy(net.control,p,n);net.controlLength=n;return 1;
}
u8 MgNetChat(const char *text,u8 length){
    if(net.phase!=MG_NET_PLAY || net.chatLength || !length || length>35)return 0;
    net.chat[0]=9;net.chat[1]=length;memcpy(net.chat+2,text,length);net.chatLength=length+2;return 1;
}
u8 MgNetChatBusy(void){return net.chatLength || (net.txLength && net.tx[0]==9);}
void MgNetPreview(const u8 *p,u8 n){
    if(net.phase==MG_NET_PLAY && n==16){memcpy(net.preview,p,n);net.previewLength=n;}
}
void MgNetDiscardPreview(void){net.previewLength=0;}
static void load_next(u16 time){
    if(net.txLength)return;
    u8 n=net.controlLength;
    if(n){memcpy(net.tx,net.control,n);net.controlLength=0;}
    else if(net.chatLength){n=net.chatLength;memcpy(net.tx,net.chat,n);net.chatLength=0;}
    else if(net.previewLength && (u16)(time-net.previewAt)>=100u){
        n=net.previewLength;memcpy(net.tx,net.preview,n);net.previewLength=0;net.previewAt=time;
    }
    if(n){net.txLength=n;net.txOffset=net.txStage=0;}
}
u8 MgNetReceive(u8 *p){
    if(!net.rxReady)return 0;
    u8 n=net.rxLength;memcpy(p,net.rx,n);net.rxReady=net.rxLength=net.rxOffset=0;return n;
}
static void accept(u8 n){
    u8 *v=net.serial.rx.data,status=v[2];
    if(n<3 || v[0]!=UM_REPLY || (status&(UM_ERROR|UM_REPAIR))){fail();return;}
    if(!(status&UM_OK)){
        if(status&~UM_OOB)fail();
        else if(net.op==UM_CHAT_READ && n!=3)fail();
        return;
    }
    switch(net.op){
    case UM_START:case UM_POLL:
        if(n!=10 || (v[3]!=1 && v[3]!=2) || v[4]!=3 || v[5]!=2){fail();break;}
        net.seat=v[3]-1;net.ready=1;break;
    case UM_BARRIER:
        if(n!=3){fail();break;}
        net.phase=MG_NET_NAMES;net.started=now();net.lastPoll=now()-100u;break;
    case UM_DISPLAY_NAME:
        if(n<5 || v[3]!=net.nameSeat || v[4]>20 || n!=5u+v[4]){fail();break;}
        if(v[4]){
            for(u8 i=0;i<v[4];i++)net.names[net.nameSeat][i]=(v[5+i]>=32 && v[5+i]<=126)?v[5+i]:'?';
            net.names[net.nameSeat][v[4]]=0;
        }
        net.namesKnown|=1u<<net.nameSeat;break;
    case UM_CHAT_BEGIN:
        if(n!=3){fail();break;}
        net.txStage=1;break;
    case UM_CHAT_WRITE:
        if(n!=3){fail();break;}
        net.txOffset+=net.chunk;
        if(net.txOffset==net.txLength)net.txStage=2;
        break;
    case UM_CHAT_STATUS:
        if(n!=4 || v[3]>2){fail();break;}
        if(!v[3] && net.txStage==2)net.txLength=net.txStage=0;
        break;
    case UM_CHAT_READ:case UM_CHAT_NEXT:
        if(n==3){
            if(net.op!=UM_CHAT_NEXT || !net.reading || net.rxOffset!=net.rxLength){fail();break;}
            net.reading=0;net.rxReady=1;break;
        }
        if(n<9 || v[3]!=(1u<<(net.seat^1u)) || v[4]!=(1u<<net.seat) ||
           v[5]!=0x47 || !v[6] || v[6]>MG_NET_MAX || v[7]!=net.rxOffset ||
           (net.reading && v[6]!=net.rxLength) || n-8u>v[6]-v[7]){fail();break;}
        net.rxLength=v[6];memcpy(net.rx+net.rxOffset,v+8,n-8);
        net.rxOffset+=n-8;net.reading=1;break;
    default:fail();break;
    }
}
void MgNetPoll(void){
    if(net.phase==MG_NET_OFF || net.phase==MG_NET_ERROR)return;
    u16 time=now();
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));um_poll(&net.serial,time,16);
    for(u8 budget=64;budget && !IsUartRxBufferEmpty();budget--){
        s16 b=UartReadChar();if(b<0)break;
        u8 n=um_byte(&net.serial,(u8)b);if(n)accept(n);
        if(net.phase==MG_NET_ERROR)return;
    }
    um_flow(&net.serial,(u8)(63u-UartUnreadCount()));time=now();
    if(net.serial.phase==UM_FAULT){fail();return;}
    if(net.phase!=MG_NET_PLAY && (u16)(time-net.started)>60000u){fail();return;}
    if(net.serial.pending){
        if((u16)(time-net.sentAt)>5000u){fail();return;}
        if((u16)(time-net.serial.since)>=250u && um_retry(&net.serial))net.serial.since=time;
        return;
    }
    if(net.serial.length || net.serial.phase!=UM_READY)return;
    if(net.phase==MG_NET_ENTER){
        u8 p[21];memcpy(p,"MINIGLF1",8);
        u32 compat=MG_NET_COMPAT;
        memcpy(p+8,&compat,4);memset(p+12,0,4);
        p[16]=1;p[17]=2;p[18]=2;p[19]=p[20]=0;
        if(request(UM_START,p,21))net.phase=MG_NET_MATCH;
    }else if(net.phase==MG_NET_MATCH){
        if(net.ready){u8 label=1;request(UM_BARRIER,&label,1);}
        else request(UM_POLL,0,0);
    }else if(net.phase==MG_NET_NAMES){
        if(net.namesKnown==3 || (u16)(time-net.started)>=20000u)net.phase=MG_NET_PLAY;
        else if((u16)(time-net.lastPoll)>=100u){
            net.nameSeat=(net.namesKnown&1u)?1:0;
            u8 args[2]={net.nameSeat,20};request(UM_DISPLAY_NAME,args,2);net.lastPoll=time;
        }
    }else{
    load_next(time);
    if(net.reading)request(UM_CHAT_NEXT,0,0);
    else if(!net.rxReady && (u16)(time-net.lastPoll)>=100u){
        net.lastPoll=time;request(UM_CHAT_READ,0,0);
    }else if(net.txLength){
        if(!net.txStage){u8 p[3]={(u8)(1u<<(net.seat^1u)),0x47,net.txLength};request(UM_CHAT_BEGIN,p,3);}
        else if(net.txStage==1){
            net.chunk=net.txLength-net.txOffset;if(net.chunk>18)net.chunk=18;
            request(UM_CHAT_WRITE,net.tx+net.txOffset,net.chunk);
        }else request(UM_CHAT_STATUS,0,0);
    }else if((u16)(time-net.lastPoll)>=250u)request(UM_CHAT_STATUS,0,0);
    }
}
void MgNetWaitVsync(void){u16 f=GetVsyncCounter();while(GetVsyncCounter()==f)MgNetPoll();}
void MgNetClose(void){
    if(net.phase && UM_CANCEL_KERNEL(&net.serial,63u)){uart();net.phase=0;return;}
    if(net.phase){
        um_abort(&net.serial);
#ifdef __AVR__
        PORTD&=(u8)~_BV(PD3);DDRD|=_BV(PD3);WaitVsync(2);DDRD&=(u8)~_BV(PD3);
#endif
    }
    uart();net.phase=0;
}

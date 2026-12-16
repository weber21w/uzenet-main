#include "pool_net.h"
#if POOL_UZENET
#include <string.h>
#include "network/vendor/un_minimal.h"
#include "pool_net_compat.h"

static UnMinimal link;
static uint8_t body[25], phase, seat, error, op, reusable, cancelled;
static uint16_t activity, closing, poll_at;

static uint8_t Idle(void){return !(link.pending || link.length);}
static void Fail(uint8_t reason){
    error=reason; phase=PN_FAILED; reusable=0;
    um_abort(&link); PoolNet_Uart(0);
}
static uint8_t Request(uint8_t command,uint8_t size,uint16_t now){
    body[2]=command;
    if(!um_request(&link,body,size))return 0;
    op=command;link.since=now;return 1;
}
void PoolNet_Init(void){PoolNet_Uart(0);um_drive(0);phase=PN_OFF;}
void PoolNet_Start(uint16_t now,uint8_t race){
    uint8_t reuse=reusable;reusable=0;
    PoolNet_Uart(0);um_start(&link,now,13,2);
    if(reuse)link.phase=UM_READY;
    memset(body,0,sizeof body);
    memcpy(body+3,"UZE8BALL",8);
    /* Keep the room key zero for public matchmaking. The selected race is
     * part of compatibility, rather than accidentally selecting a private room. */
    uint32_t compat=POOL_NET_COMPAT ^ ((uint32_t)race*0x9e3779b9UL);
    memcpy(body+11,&compat,4);
    body[19]=1;body[20]=2;body[21]=0x44; /* deferred 32-bit pad + relative mouse input */
    body[22]=0;body[23]=0; /* zero delay, zero prediction/rollback */
    phase=PN_ENTER;error=0;seat=255;activity=poll_at=now;
}
void PoolNet_Close(uint16_t now){
    if(phase==PN_OFF || phase==PN_CLOSING)return;
    if(link.phase!=UM_READY){
        um_abort(&link);PoolNet_Uart(0);PoolNet_Reset();
        phase=PN_OFF;reusable=0;return;
    }
    phase=PN_CLOSING;closing=now;cancelled=0;link.pending=0;
}
uint8_t PoolNet_Phase(void){return phase;}
uint8_t PoolNet_Seat(void){return seat;}
uint8_t PoolNet_Error(void){return error;}

static void Accept(uint8_t n,uint16_t now){
    const uint8_t *p=link.rx.data;
    if(phase==PN_CLOSING){
        if(n==2 && p[0]==UN_CANCEL_REPLY && p[1]){cancelled=1;reusable=p[1]==1;}
        return;
    }
    if(n==11 && p[0]==0x80)return; /* validated by um_byte */
    if(n<3 || p[0]!=UM_REPLY){Fail(1);return;}
    uint8_t status=p[2] & (uint8_t)~UM_OOB;
    if(status==UM_ERROR){Fail(n==4?p[3]:1);return;}
    if(status!=0 && status!=UM_OK){Fail(2);return;} /* never accept predictions */
    if(status==0){
        if(n!=3){Fail(3);return;}
        if(op==UM_START || op==UM_POLL)phase=PN_MATCH;
        else if(op==UM_EXCHANGE || op==UM_DISPLAY_NAME)phase=PN_READY;
        else if(op==UM_BARRIER)phase=PN_BARRIER;
        else if(op!=UM_CHECK){Fail(4);return;}
        poll_at=now;return; /* WAIT is a completed transaction, with a new tag next time. */
    }
    activity=now;
    if(op==UM_START || op==UM_POLL){
        if(n!=10 || (p[3]!=1 && p[3]!=2) || p[4]!=3 || p[5]!=4){Fail(5);return;}
        seat=p[3]-1;phase=PN_READY;
    }else if(op==UM_EXCHANGE){
        if(n!=11){Fail(6);return;}
        phase=PN_RUN; /* retain rx bytes until the game consumes this grant */
    }else if(op==UM_CHECK){
        if(n!=3){Fail(7);return;}
        phase=PN_READY;
    }else if(op==UM_DISPLAY_NAME){
        if(n<5 || p[3]!=body[3] || p[4]>20 || n!=5+p[4]){Fail(13);return;}
        for(uint8_t i=5;i<n;i++)if(p[i]<32 || p[i]>126){Fail(13);return;}
        phase=PN_NAME; /* Read before another request can reuse the RX buffer. */
    }else if(op==UM_BARRIER){
        if(n!=3){Fail(14);return;}
        phase=PN_READY;
    }else Fail(8);
}
void PoolNet_Pump(uint16_t now){
    if(phase==PN_OFF || phase==PN_FAILED)return;
    if(PoolNet_IoError()){Fail(9);return;}
    um_poll(&link,now,32);
    PoolNet_Uart(link.phase>=UM_ENTRY && link.phase<=UM_READY);
    if(link.phase==UM_FAULT){Fail(10);return;}
    if(phase!=PN_RUN && phase!=PN_NAME){
        for(uint8_t budget=32;budget--;){
            int16_t byte=PoolNet_Read();if(byte<0)break;
            uint8_t n=um_byte(&link,(uint8_t)byte);
            if(n)Accept(n,now);
            if(phase==PN_RUN || phase==PN_NAME || phase==PN_FAILED)break;
        }
    }
    if(phase==PN_FAILED)return;
    if(link.phase==UM_FAULT){Fail(10);return;}
    /* One outstanding request. The RX ring holds a maximally escaped name
     * reply (50 bytes) plus the negotiated 13-byte firmware tail. */
    um_flow(&link,(phase==PN_RUN || phase==PN_NAME)?0:PoolNet_Free());
    if(phase==PN_CLOSING){
        if((cancelled && !link.length) || (uint16_t)(now-closing)>=2000){
            um_abort(&link);PoolNet_Uart(0);
            if(!reusable)PoolNet_Reset();
            phase=PN_OFF;return;
        }
        if(!cancelled && Idle())um_cancel(&link,body);
    }else if((phase==PN_ENTER && (uint16_t)(now-activity)>=10000) ||
             (phase!=PN_ENTER && phase!=PN_MATCH && (uint16_t)(now-activity)>=15000)){
        Fail(11);return;
    }
    if(link.pending){
        if((uint16_t)(now-link.since)>=250 && um_retry(&link))link.since=now;
        return;
    }
    if(!Idle() || link.phase!=UM_READY)return;
    if(phase==PN_ENTER){if(Request(UM_START,21,now))phase=PN_MATCH;}
    else if(phase==PN_MATCH && (uint16_t)(now-poll_at)>=100){
        Request(UM_POLL,0,now);poll_at=now;
    }else if(phase==PN_BARRIER && (uint16_t)(now-poll_at)>=17){
        Request(UM_BARRIER,1,now);poll_at=now;
    }else if(phase==PN_CHECK && (uint16_t)(now-poll_at)>=17)Request(UM_CHECK,4,now);um_poll(&link,now,32);
}
uint8_t PoolNet_Input(uint16_t now,uint32_t local,uint32_t pads[2]){
    if(phase==PN_RUN && Idle()){
        const uint8_t *p=link.rx.data+3;
        memcpy(pads,p,8);
        phase=PN_READY;return 1;
    }
    if(phase==PN_READY && Idle()){
        memcpy(body+3,&local,4);
        if(Request(UM_EXCHANGE,4,now)){
            phase=PN_WAIT;
            /* Put the request on the UART before game/bitmap work starts. */
            um_poll(&link,now,32);
        }
    }
    return 0;
}
uint8_t PoolNet_Name(uint16_t now,uint8_t player,char name[21]){
    if(phase==PN_NAME && Idle()){
        uint8_t n=link.rx.data[4];
        for(uint8_t i=0;i<n;i++){
            uint8_t ch=link.rx.data[5+i];
            name[i]=ch>='a' && ch<='z'?ch-32:ch;
        }
        name[n]=0;phase=PN_READY;return 1;
    }
    if(phase==PN_READY && Idle() && (uint16_t)(now-poll_at)>=100){
        body[3]=player;body[4]=20;
        if(Request(UM_DISPLAY_NAME,2,now))phase=PN_WAIT;
    }
    return 0;
}
uint8_t PoolNet_Begin(uint16_t now){
    if(phase==PN_READY && Idle()){
        if(op==UM_BARRIER)return 1;
        body[3]=0x38; /* pre-match name card complete on both consoles */
        if(Request(UM_BARRIER,1,now)){phase=PN_BARRIER;poll_at=now;}
    }
    return 0;
}
void PoolNet_Check(uint16_t now,uint32_t hash){
    if(phase!=PN_READY || !Idle()){Fail(12);return;}
    memcpy(body+3,&hash,4);phase=PN_CHECK;poll_at=now;
    Request(UM_CHECK,4,now);um_poll(&link,now,32);
}
#endif

#include "link-config.h"
#if GAUNTLET_LINK_CABLE
asm(".global gauntlet_link_cable\n.set gauntlet_link_cable,1");
#else
asm(".global gauntlet_link_cable\n.set gauntlet_link_cable,0");
#endif
#if GAUNTLET_UZENET
#include "network/online.inc"
#elif GAUNTLET_LINK_CABLE
/* Two-console UART link. Identical ROM/protocol required, 115200 8N1.
 * Deterministic input lockstep; mutable SPI state on join includes every changed
 * wall, door, pickup, actor and in-flight operation. The joining console loads
 * matching base assets from SD before accepting the mutable snapshot. */
#include "link.h"
#include "monsters.h"
#include "default/level.h"
#include "audio/2a03.h"
#include "spi-small.h"
#include <avr/interrupt.h>
extern u16 GameCrc16(u16 crc,u8 value);
#include <string.h>
extern u16 BlockCrc(u16 crc,const u8 *buffer,u16 count);
extern volatile u8 s240_enabled,s240_busy;
extern GAME_STATE u8 gauntlet_level;
extern u8 s240_workspace[],s240_pair_lut[],s240_lut[];
extern GAME_STATE u16 gauntlet_asset_crc;
extern void GameError(u8 code);
volatile u8 link_rx[32],link_rx_head,link_rx_large;
volatile u8 link_tx[10],link_tx_left;
static u8 rx_tail,used;
/* Three bytes per scanline page are outside both descriptors and pixels.
 * Cold protocol fields use the upper pages, beyond the SD loader scratch. */
extern u8 *LinkPacket(u8 index);
/* Keep constant fields direct; share variable-index row-gap addressing. */
#define packet(i) (*(__builtin_constant_p(i)?&s240_workspace[((i)/3)*256+((i)%3==2?255:93+(i)%3)]:LinkPacket(i)))
#define age (*(u16 *)(void *)(s240_workspace+4*256+93))
#define nonce (*(u16 *)(void *)(s240_workspace+5*256+93))
#define peer_nonce (*(u16 *)(void *)(s240_workspace+6*256+93))
#define seen (*(u16 *)(void *)(s240_workspace+7*256+93))
volatile u8 link_state,link_error;
volatile u16 link_frame,link_retries,link_block;
static u16 sent,local_input,last_input;
static u8 input_latched;
/* Read-only local display preview; these remain transport-owned samples. */
asm(".global local_input,input_latched");
enum {HELLO=0x41,JOIN,BEGIN,ACK,BLOCK,DONE,INPUT};
#define LINK_VERSION (59+!GAUNTLET_PASSWORDS) /* Includes the cosmetic bank clock; password modes have different state layouts. */
#define SNAPSHOT_BYTES 30592UL
#define BLOCKS (SNAPSHOT_BYTES/128)
#define BEGIN_SEQ 65535
#define DONE_SEQ 65534
static u32 SnapshotAddress(u16 seq){
    u16 offset=seq*128;
    /* Base map and NES RAM form one contiguous range. Select an adjusted
     * base once, retaining the original 16-bit offset wrap. */
    _Static_assert(LEVEL_NES_RAM==LEVEL_BASE_MAP+16384,"Snapshot ranges must be adjacent");
    u32 base=offset<7680?4128UL:offset<11904?11840UL-7680:
        offset<30336?LEVEL_BASE_MAP-11904:120000UL-30336;
    return base+offset;
}
/* Read the ISR ring before the hardware FIFO. Foreground also polls hardware
 * during the equalization lines where the HSYNC porch isn't executed. */
static u16 Clock(void){u8 flags=SREG;cli();u16 t=GetVsyncCounter();SREG=flags;return t;}
static s16 Byte(void){
    u8 flags=SREG;cli();s16 b=-1;
    if(rx_tail!=link_rx_head){b=link_rx_large?s240_lut[rx_tail]:link_rx[rx_tail&31];++rx_tail;}
    else if(UCSR0A&(1<<RXC0))b=UDR0;
    SREG=flags;return b;
}
static void RxMode(u8 large){
    u8 flags=SREG;cli();link_rx_large=large;link_rx_head=rx_tail=used=0;SREG=flags;
}
/* Discovery must never wedge local play on a stalled/disconnected UART.
 * CUzeBox's transmit deadline can stall when its 32-bit cycle counter wraps.
 * Two video frames far exceed one 115200-baud packet; reset and let CRC/retry
 * recover any interrupted linked transfer. No watchdog/reset of game state. */
static void TxReady(void){
    u16 start=Clock();
    while(link_tx_left||!(UCSR0A&(1<<UDRE0))){
        if((u16)(Clock()-start)>=2){
            u8 flags=SREG;cli();link_tx_left=0;UCSR0B=0;
            UCSR0B=(1<<RXEN0)|(1<<TXEN0);SREG=flags;++link_retries;break;
        }
    }
}
static void SendByte(u8 b){TxReady();UDR0=b;}
static void Send(u8 type,u16 seq,u16 a,u16 b){
    TxReady();
    /* Wire order is reversed in the ISR queue. Fill once, then CRC that
     * same byte sequence instead of selecting a field on each loop turn. */
    link_tx[9]=0xa7;link_tx[8]=type;
    link_tx[7]=seq;link_tx[6]=seq>>8;
    link_tx[5]=a;link_tx[4]=a>>8;
    link_tx[3]=b;link_tx[2]=b>>8;
    u16 crc=0xffff;
    for(u8 i=10;--i>=2;)crc=GameCrc16(crc,link_tx[i]);
    link_tx[1]=crc;link_tx[0]=crc>>8;link_tx_left=10;
}
static u16 Word(u8 i){return packet(i)|((u16)packet(i+1)<<8);}
static u8 __attribute__((noinline)) Receive(void){
    s16 b;
    while((b=Byte())>=0){
        if(!used&&b!=0xa7)continue;
        packet(used)=b;++used;
        if(used==10){
            used=0;u16 crc=0xffff;
            for(u8 i=0;i<8;++i)crc=GameCrc16(crc,packet(i));
            if(crc==Word(8))return packet(1);
            ++link_retries;
            /* A nonce or CRC may contain the marker. Keep the next candidate
             * header after a damaged/partial packet instead of staying offset. */
            u8 i=1;while(i<10&&packet(i)!=0xa7)++i;
            while(i<10){packet(used)=packet(i);++used;++i;}
        }
    }
    return 0;
}
static u8 Wait(u8 type,u16 seq,u8 frames){
    u16 start=Clock();
    do {if(Receive()==type&&Word(2)==seq)return 1;}
    while((u16)(Clock()-start)<frames);
    return 0;
}
static u8 Exchange(u8 type,u16 seq,u16 a,u16 b){
    for(u8 tries=0;tries<10;++tries){
        Send(type,seq,a,b);if(Wait(ACK,seq,type==BEGIN?120:12))return 1;++link_retries;
    }
    return 0;
}
static u8 RawRead(u8 *dst,u16 n){
    u16 start=Clock();
    while(n){s16 b=Byte();if(b>=0){*dst++=b;--n;start=Clock();}
        else if((u16)(Clock()-start)>12)return 0;}
    return 1;
}
static void Drain(void){
    u16 start=Clock();while((u16)(Clock()-start)<2)if(Byte()>=0)start=Clock();used=0;
}
static u8 Snapshot(u8 host){
    s240_enabled=0;SetRenderingParameters(36,1);s240_busy=0;ApuSilence();WaitVsync(1);RxMode(1);
    u8 *buffer=s240_pair_lut;u16 seq=0;link_block=0;
    if(host){
        if(view_player){
            PlayerSwap();Shot temporary=shots[0];shots[0]=shots[1];shots[1]=temporary;view_player=0;
        }
        if(player_count==1)PlayerJoin();MonstersSave();
        if(!Exchange(BEGIN,BEGIN_SEQ,gauntlet_level,gauntlet_asset_crc))return 0;
        while(seq<BLOCKS){
            u32 offset=SnapshotAddress(seq);u16 crc=0xffff;
            SpiRamReadInto(offset>>16,offset,buffer,128);
            crc=BlockCrc(crc,buffer,128);
            u8 ok=0;
            for(u8 retry=0;retry<10&&!ok;++retry){
                Send(BLOCK,seq,0,0);
                for(u8 i=0;i<128;++i)SendByte(buffer[i]);
                SendByte(crc);SendByte(crc>>8);
                ok=Wait(ACK,seq,12);if(!ok)++link_retries;
            }
            if(!ok)return 0;++seq;link_block=seq;
        }
        if(!Exchange(DONE,DONE_SEQ,0,0))return 0;
    }else{
        /* BEGIN is already validated. The client stays black until a complete
         * ordered image arrives. A failed partial transfer is never simulated. */
        u8 level=Word(4);u16 crc=Word(6);
        link_block=crc;
        if(!LinkLoadLevel(level,crc)){link_error=3;return 0;}
        link_block=0;
        RxMode(1);Send(ACK,BEGIN_SEQ,0,0);
        u16 last=Clock();
        while(1){
            u8 type=Receive();
            if(type==BEGIN){Send(ACK,BEGIN_SEQ,0,0);last=Clock();}
            else if(type==BLOCK){
                u16 incoming=Word(2);
                if(!RawRead(buffer,130)){Drain();continue;}
                u16 crc=0xffff;crc=BlockCrc(crc,buffer,128);
                if(crc!=(buffer[128]|((u16)buffer[129]<<8))){++link_retries;Drain();continue;}
                if(incoming==seq&&seq<BLOCKS){
                    u32 offset=SnapshotAddress(seq);SpiRamWriteFrom(offset>>16,offset,buffer,128);++seq;link_block=seq;
                }
                if(incoming<seq)Send(ACK,incoming,0,0);
                last=Clock();
            }else if(type==DONE&&Word(2)==DONE_SEQ&&seq==BLOCKS){Send(ACK,DONE_SEQ,0,0);break;}
            if((u16)(Clock()-last)>180)return 0;
        }
        MonstersLoad();LinkRebuildWorld();
    }
    view_player=!host;link_frame=0;input_latched=0;link_state=3;
    RxMode(0);if(!LinkVideoRestore()){link_error=3;return 0;}seen=Clock();link_error=0;
    asm volatile(".global gauntlet_link_ready\ngauntlet_link_ready:" ::: "memory");
    return 1;
}
/* All three client entry paths use the same recovery behavior. */
static void __attribute__((noinline)) ClientSnapshot(void){
    if(!Snapshot(0)){
        link_state=4;
        if(!link_error)link_error=1;
        GameError(link_error==3?9:10);
    }
}
static void __attribute__((noinline)) SendJoin(void){
    Send(JOIN,peer_nonce,nonce,player_class);
}
void LinkInit(void){
    UCSR0B=0;UCSR0A=1<<U2X0;UBRR0H=0;UBRR0L=30;
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    age=0;nonce=TCNT1^0x9b37;seen=Clock();sent=seen-32;
}
void LinkResume(void){
    /* Blocking SD/video work is not evidence of a disconnected peer. */
    if(link_state==3){seen=Clock();sent=seen-4;}
}
/* A menu has no live world to advertise. It can still discover and join an
 * existing game; two idle title screens wait until one starts a game. */
u8 LinkMenuTick(void){
    u16 now=Clock();u8 type;
    while((type=Receive())){
        if(type==HELLO&&Word(2)==LINK_VERSION){
            peer_nonce=Word(6);link_state=2;
            SendJoin();sent=seen=now;
        }else if(type==BEGIN&&link_state==2){
            ClientSnapshot();
            return 1;
        }
    }
    if(link_state==2){
        if((u16)(now-seen)>180)link_state=0;
        else if((u16)(now-sent)>=32){SendJoin();sent=now;}
    }
    return 0;
}
u8 LinkTick(u16 *p1,u16 *p2){
    u16 now=Clock();
    if(link_state==4){
        /* Join interrupted: keep partial world unavailable; rediscover host. */
        if((u16)(now-sent)>=32){SendJoin();sent=now;}
        if(Receive()==BEGIN)ClientSnapshot();
        return 0;
    }
    if(link_state!=3){
        if(age!=65535)++age;
        if((u16)(now-sent)>=32){Send(link_state==2?JOIN:HELLO,link_state==2?peer_nonce:LINK_VERSION,link_state==2?nonce:age,link_state==2?player_class:nonce);sent=now;}
        u8 type;
        while((type=Receive())){
            if(type==HELLO&&Word(2)==LINK_VERSION){
                u16 remote_age=Word(4),remote_nonce=Word(6);
                if(remote_age>age||(remote_age==age&&remote_nonce>nonce)){
                    peer_nonce=remote_nonce;link_state=2;SendJoin();sent=now;seen=now;
                }else if(remote_age==age&&remote_nonce==nonce){nonce^=TCNT1^ReadJoypad(0);}
            }else if(type==JOIN&&Word(2)==nonce&&link_state!=2){
                peer_nonce=Word(4);if(player_count==1)PlayerSetOtherClass(Word(6));link_state=1;
                if(!Snapshot(1)){link_state=0;link_error=1;RxMode(0);LinkVideoRestore();}
                return 0;
            }else if(type==BEGIN&&link_state==2){
                ClientSnapshot();return 0;
            }
        }
        if(link_state==2){if((u16)(now-seen)>180)link_state=0;return 0;}
        if(view_player){*p2=*p1;*p1=0;}
        return 1;
    }
    if(!input_latched){local_input=*p1;input_latched=1;sent=now-4;}
    if((u16)(now-sent)>=4){Send(INPUT,link_frame,local_input,0);sent=now;}
    u8 type;
    /* Brief receive window usually completes the full-duplex exchange in the
     * current blanking interval. Waiting frames keep the last picture intact. */
    u16 spins=0;
    do {
        while((type=Receive())){
            if(type==DONE&&Word(2)==DONE_SEQ){Send(ACK,DONE_SEQ,0,0);continue;}
            if(type==INPUT){
                u16 seq=Word(2);seen=now;
                if(seq==(u16)(link_frame-1)){Send(INPUT,seq,last_input,0);continue;}
                if(seq==link_frame){
                    u16 remote=Word(4);
                    if(view_player){*p1=remote;*p2=local_input;}else{*p1=local_input;*p2=remote;}
                    last_input=local_input;++link_frame;input_latched=0;return 1;
                }
            }else if(type==HELLO){link_state=0;input_latched=0;sent=now-32;return 0;}
        }
    }while(++spins<4000);
    if((u16)(now-seen)>120){link_state=0;input_latched=0;link_error=2;sent=now-32;}
    return 0;
}



#else
#include "link-offline.inc"
#endif

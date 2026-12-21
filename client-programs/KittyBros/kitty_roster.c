/* Pre-match UI metadata is kept in the two hidden VRAM rows. No permanent
 * name matrix is allocated in SRAM. Tagged UART requests remain immutable. */
#ifdef __AVR__
#pragma GCC optimize ("no-tree-switch-conversion")
#endif
#include <string.h>
#include <uzebox.h>
#include "kitty_network.h"
#include "kitty_transport.h"
#include "kitty_roster.h"
enum { R_OWN=1,R_OWN_WAIT,R_READ,R_READ_WAIT,R_NAME,
       R_EXCHANGE,R_EXCHANGE_WAIT,R_INPUT,R_SETTLE,R_FLUSH,R_FLUSH_WAIT,
       R_DRAIN,R_DONE,R_JOIN };
typedef struct {
    uint8_t request[11],bundle[24];
    uint8_t base,stage,peer,offset,total,known,ready,held,generation,second,all,delay,flush,ready_mask,column;
    uint16_t since;
} KittyRoster;
typedef char RosterFitsHiddenRows[sizeof(KittyRoster)<=60?1:-1];
#define roster (*(KittyRoster *)(vram+24*30))
#define serial kittyTransport.online.serial
static uint16_t now(void) { return (uint16_t)(GetVsyncCounter()*17u); }
static uint8_t idle(void) { return !serial.pending && !serial.length; }
static uint8_t is_drop(void) { return roster.base==KT_DROP; }
static void raster(uint8_t lines) {
#ifdef __AVR__
    SetRenderingParameters(FIRST_RENDER_LINE,lines);
#else
    SetRenderingParameters(0,lines);
#endif
}
uint8_t kr_glyph(uint8_t ch) {
    if(ch>='a' && ch<='z') ch-='a'-'A';
    if((ch>='A' && ch<='Z') || (ch>='0' && ch<='9') || ch==' ' ||
       ch=='.' || ch==':' || ch=='/' || ch=='!' || ch=='-') return ch;
    return '-';
}
uint8_t kr_transport(void) { return roster.base; }
static void fail(void) {
    uint8_t base=roster.base;
    kr_close();um_abort(&serial);
    if(base==KT_DROP)kittyTransport.drop.phase=KD_FAILED;
    else {kittyTransport.online.pad.phase=UMP_FAILED;kittyTransport.online.error=10;}
}
uint8_t kr_begin(uint8_t secondary[KR_NAME_WIDTH],uint8_t want_second) {
    if(!idle() || (kittyTransportMode!=KT_DROP && kittyTransportMode!=KT_ONLINE))return 0;
    uint8_t base=kittyTransportMode;
    uint8_t all=base==KT_DROP?kittyTransport.drop.active:(1<<kittyTransport.online.pad.all_bytes)-1;
    uint8_t delay=base==KT_DROP?kittyTransport.drop.work.run.delay:kittyTransport.online.preview_prefix;
    memset(&roster,0,sizeof(roster));roster.base=base;roster.all=all;
    roster.delay=delay;roster.second=want_second;
    roster.held=1;roster.since=now();roster.column=255;
    roster.stage=base==KT_DROP?R_OWN:R_READ;
    roster.peer=base==KT_DROP?kn_seat():0;
    memset(roster.bundle,' ',24);memcpy(roster.bundle+14,secondary,10);
    kittyTransportMode=KT_ROSTER;raster(192);return 1;
}
void kr_close(void) {
    kittyTransportMode=roster.base;
    if(is_drop())kittyTransport.drop.last_reply=now();
    else kittyTransport.online.last_reply=now();
    memset(vram+24*30,128,60);raster(208);
}
uint8_t kr_action(void) {
    if(kittyTransportMode!=KT_ROSTER || !idle())return 0;
    if(roster.stage==R_NAME)return KR_NAME;
    if(roster.stage==R_INPUT)return KR_INPUT;
    if(roster.stage==R_DONE)return KR_DONE;
    if(roster.stage==R_JOIN)return KR_JOIN;
    return 0;
}
uint8_t *kr_data(void) {return (roster.stage==R_INPUT || (is_drop() && roster.stage==R_NAME))?serial.rx.data+3:roster.bundle;}
uint8_t kr_peer(void) {return is_drop()?roster.column:roster.peer;}
uint8_t kr_ready(void) {return roster.ready_mask;}
uint8_t kr_known(void) {return roster.known;}
uint8_t kr_all(void) {return roster.all;}
void kr_input(uint8_t start) {
    if(start && !roster.held && roster.known==roster.all)roster.ready=1;
    roster.held=start;
}
static void next_peer(void) {
    roster.offset=0;
    if(++roster.peer>=4) {roster.peer=0;roster.stage=R_EXCHANGE;}
    else roster.stage=R_READ;
}
void kr_next(uint8_t owners_changed) {
    if(!idle())return;
    if(roster.stage==R_NAME) {
        if(is_drop()) {
            if(++roster.column==20) {roster.known=roster.all;roster.flush=roster.delay;}
            roster.stage=R_EXCHANGE;
        } else {roster.known|=1<<roster.peer;next_peer();}
    }
    else if(roster.stage==R_INPUT) {
        if(owners_changed) {
            roster.known=roster.ready=roster.ready_mask=0;roster.generation^=2;
            roster.column=255;roster.flush=roster.delay;
            roster.peer=roster.offset=0;roster.stage=is_drop()?R_EXCHANGE:R_READ;
        } else if(roster.known==roster.all && roster.ready_mask==roster.all)
            roster.stage=R_SETTLE;
        else {roster.peer=roster.offset=0;roster.stage=is_drop()?R_EXCHANGE:R_READ;}
    }
}
void kr_handoff(void) {if(roster.stage==R_JOIN && idle()) {kr_close();kd_roster_join(5);}}
void kr_end(void) {if(roster.stage==R_DONE && idle())kr_close();}
static uint8_t request(uint8_t op,uint8_t n) {
    roster.request[2]=op;
    if(!um_request(&serial,roster.request,n))return 0;
    roster.since=serial.since=now();return 1;
}
static void own_complete(void) {
    /* Stream the two names in frozen lockstep grants. Firmware name services
     * can retain an initial broadcast to empty capacity seats during admission;
     * gameplay grants provide reliable membership-scoped delivery instead. */
    roster.offset=0;roster.flush=roster.delay;roster.column=255;roster.stage=R_EXCHANGE;
}
static void accept(uint8_t n) {
    uint8_t *v=serial.rx.data;
    if(v[0]!=UM_REPLY || (v[2]&(UM_ERROR|UM_REPAIR))) {fail();return;}
    if(v[2]==UM_JOINING && is_drop() && (roster.stage==R_EXCHANGE_WAIT || roster.stage==R_FLUSH_WAIT)) {
        /* Admission interrupts the roster too; normal frozen transfer will
         * rebuild names afterwards, before anyone can enter gameplay. */
        if(n!=5) {fail();return;}
        roster.stage=R_JOIN;return;
    }
    if(roster.stage==R_OWN_WAIT || roster.stage==R_READ_WAIT) {
        uint8_t own=roster.stage==R_OWN_WAIT;
        if(n==3 && !v[2]) {if(own)roster.stage=R_OWN;else next_peer();return;}
        if(v[2]!=UM_OK || n<6 || v[3]!=roster.peer || v[4]>24 || v[5]!=roster.offset ||
           roster.offset>v[4] || n!=6+((v[4]-roster.offset)>4?4:v[4]-roster.offset)) {fail();return;}
        roster.total=v[4];
        for(uint8_t i=0;i<n-6;i++) {
            uint8_t at=roster.offset+i;
            if(own) {if(at<10)roster.bundle[4+at]=kr_glyph(v[6+i]);}
            else if(at<24)roster.bundle[at]=v[6+i];
        }
        roster.offset+=n-6;
        if(own && (roster.offset>=10 || roster.offset>=roster.total))own_complete();
        else if(!own && (roster.offset>=roster.total || (!is_drop() && roster.offset>=10))) {
            roster.stage=R_NAME;
        } else roster.stage=own?R_OWN:R_READ;
    } else if(roster.stage==R_EXCHANGE_WAIT || roster.stage==R_FLUSH_WAIT) {
        if(n!=7 || v[2]!=UM_OK) {fail();return;}
        if(roster.stage==R_FLUSH_WAIT) {
            roster.stage=--roster.flush?R_FLUSH:R_DRAIN;
        } else if(is_drop() && roster.column<20) {
            roster.stage=R_NAME;
        } else if(is_drop() && roster.column==255) {
            if(roster.flush)roster.flush--;
            if(!roster.flush)roster.column=0;
            roster.stage=R_EXCHANGE;
        } else if(is_drop() && roster.flush) {
            roster.flush--;roster.stage=R_EXCHANGE;
        } else {
            roster.ready_mask=0;
            for(uint8_t i=0;i<4;i++)if((roster.all&(1<<i)) &&
                (v[3+i]&3)==(roster.generation|1))roster.ready_mask|=1<<i;
            roster.stage=R_INPUT;
        }
    } else if(roster.stage==R_SETTLE || roster.stage==R_DRAIN) {
        if(n!=3 || v[2]!=UM_OK) {fail();return;}
        if(roster.stage==R_SETTLE) {roster.flush=roster.delay;roster.stage=R_FLUSH;}
        else roster.stage=R_DONE;
    } else fail();
}
void kr_poll(void) {
    uint16_t time=now();
    uint8_t hold=roster.stage==R_NAME || roster.stage==R_INPUT || roster.stage==R_DONE || roster.stage==R_JOIN;
    um_flow(&serial,hold?0:(uint8_t)(31-UartUnreadCount()));um_poll(&serial,time,32);
    if(serial.phase==UM_FAULT) {fail();return;}
    if(!hold)while(!IsUartRxBufferEmpty()) {
        int16_t b=UartReadChar();if(b<0)break;
        uint8_t n=um_byte(&serial,b);if(!n)continue;
        accept(n);
        if(kittyTransportMode!=KT_ROSTER || roster.stage==R_NAME || roster.stage==R_INPUT ||
           roster.stage==R_DONE || roster.stage==R_JOIN)return;
    }
    if(idle()) {
        if(roster.stage==R_OWN || roster.stage==R_READ) {
            if(roster.stage==R_READ && (!(roster.all&(1<<roster.peer)) || (roster.known&(1<<roster.peer))))next_peer();
            else {
                if(roster.stage==R_READ && !roster.offset)memset(roster.bundle,' ',24);
                roster.request[3]=roster.peer;roster.request[4]=roster.offset;roster.request[5]=4;
                if(request(UM_NAME_GET,3))roster.stage=roster.stage==R_OWN?R_OWN_WAIT:R_READ_WAIT;
            }
        } else if(roster.stage==R_EXCHANGE || roster.stage==R_FLUSH) {
            uint8_t count=is_drop()?1:kittyTransport.online.pad.local_bytes;
            uint8_t value=roster.stage==R_FLUSH?0:roster.generation|roster.ready|(roster.second?128:0);
            if(is_drop() && !roster.known && roster.stage!=R_FLUSH) {
                uint8_t at=roster.offset;
                value=roster.bundle[4+at];
            }
            for(uint8_t i=0;i<count;i++)roster.request[3+i]=value;
            if(request(UM_EXCHANGE,count)) {
                if(is_drop() && !roster.known && roster.stage==R_EXCHANGE && roster.offset<19)roster.offset++;
                roster.stage=roster.stage==R_FLUSH?R_FLUSH_WAIT:R_EXCHANGE_WAIT;
            }
        } else if(roster.stage==R_SETTLE || roster.stage==R_DRAIN)request(UM_SETTLE,0);
    }
    if(serial.pending && !serial.length && (uint16_t)(time-serial.since)>=250)
        if(um_retry(&serial))serial.since=time;
    if(serial.pending && (uint16_t)(time-roster.since)>15000)fail();
}

/* Real portable v4 transport + real KittyBros adapter against a modeled ESP
 * UART endpoint. No socket, provisioning, firmware flashing or cloud access. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../kitty_network.c"

static unsigned millis,rxHead,rxTail,txHead,txTail,atStep,atUsed,entered;
static uint8_t rxWire[32],txWire[8],seatMask,muteAt,wrongRoom,badPad,badCheck;
static uint8_t dropEnabled,didDrop,lastTag,lastReply[24],lastRequest[26];
static uint8_t lastReplyN,lastRequestN,discard;
static unsigned granted,applied,checks,retries;
static uint8_t grantedPads[4];
static uint8_t testDelay,localCount,totalCount,submittedSamples[160][2];
static unsigned matchAt;
static uint8_t matchReleased,takeoverEnabled,forceFallback;
static unsigned baudRequests,cancelRequests;
static uint8_t retriedBaud;

static uint8_t rosterFixture,rosterQueue[8];
static unsigned rosterGrants;
static UnRx command;
uint8_t vram[780];
uint16_t GetVsyncCounter(void) { return (uint16_t)(millis/17); }
uint8_t UartUnreadCount(void) { return (uint8_t)((rxHead-rxTail)&31); }
uint8_t IsUartRxBufferEmpty(void) { return rxHead==rxTail; }
uint8_t IsUartTxBufferEmpty(void) { return txHead==txTail; }
void InitUartRxBuffer(void) { rxHead=rxTail=0; }
void InitUartTxBuffer(void) { txHead=txTail=0; }
static void wireTick(void);
void WaitVsync(uint8_t n) { while(n--) {millis+=17;wireTick();} }
void SetRenderingParameters(uint8_t first,uint8_t lines) { (void)first;(void)lines; }
int16_t UartReadChar(void) {
    if(rxHead==rxTail) return -1;
    uint8_t b=rxWire[rxTail]; rxTail=(rxTail+1)&31; return b;
}
int8_t UartSendChar(uint8_t b) {
    unsigned next=(txHead+1)&7;
    if(next==txTail) return -1;
    txWire[txHead]=b; txHead=next; return 0;
}
void um_drive(uint8_t low) { (void)low; }
uint8_t um_pin(void) { return net.serial.phase!=UM_LOW_ACK || muteAt==1 || (muteAt==254 && millis<4000); }
void un_put(uint8_t b) {
    if(discard) return;
    unsigned next=(rxHead+1)&31; assert(next!=rxTail);
    rxWire[rxHead]=b; rxHead=next;
}
static void reply(void) {
    if(lastRequest[2]==UM_START && (millis<matchAt || (muteAt==253 && millis<12000))) return;
    assert(un_send(UM_REPLY,lastReply,lastReplyN));
}
static void request(uint8_t n) {
    uint8_t *v=command.data;
    if(v[0]==UN_CANCEL) {
        assert(n==1);cancelRequests++;uint8_t ok=1;
        assert(un_send(UN_CANCEL_REPLY,&ok,1));lastTag=0;return;
    }
    if(v[0]==UN_SET_BAUD) {
        assert((n==7 && v[5]==12 && v[6]==UN_SET_BAUD_FLAG_LINK_START) || n==5);
        uint32_t rate=(uint32_t)v[1]|(uint32_t)v[2]<<8|(uint32_t)v[3]<<16|(uint32_t)v[4]<<24;
        assert(rate==(n==7?149148UL:115200UL));
        baudRequests++;
        if(muteAt==3)return;
        uint8_t baudReply[5]={v[1],v[2],v[3],v[4],12};
        if(muteAt==4 || (forceFallback && rate==149148UL)) {
            uint8_t err[2]={UN_SET_BAUD,1};assert(un_send(UN_ERROR,err,2));
            if(forceFallback && !retriedBaud) {assert(um_retry(&net.serial));retriedBaud=1;}
        }
        else assert(un_send(UN_SET_BAUD_REPLY,baudReply,5));
        return;
    }
    assert(v[0]==UM_REQUEST && n>=3);
    if(v[1]==lastTag) {
        assert(n==lastRequestN && !memcmp(v,lastRequest,n));
        retries++; reply(); return;
    }
    assert(v[1]==(uint8_t)(lastTag+1)); lastTag=v[1];
    memcpy(lastRequest,v,n); lastRequestN=n;
    memset(lastReply,0,sizeof(lastReply)); lastReply[0]=lastTag; lastReply[1]=UM_OK;
    if(rosterFixture && v[2]==UM_NAME_GET) {
        static const char *const names[]={"Alice-uzenet","Bob","charlie.long.name",""};
        assert(n==6 && v[3]<4 && v[5]==4);
        unsigned total=strlen(names[v[3]]),offset=v[4],count=total-offset;
        assert(offset<=total);if(count>4)count=4;
        lastReply[2]=v[3];lastReply[3]=total;lastReply[4]=offset;
        memcpy(lastReply+5,names[v[3]]+offset,count);lastReplyN=5+count;
    } else if(rosterFixture && v[2]==UM_EXCHANGE) {
        assert(n==3+localCount && (localCount==1 || v[3]==v[4]));
        rosterQueue[rosterGrants&7]=v[3];
        uint8_t value=rosterGrants<testDelay?0:rosterQueue[(rosterGrants-testDelay)&7];
        for(unsigned i=0;i<4;i++)lastReply[2+i]=value;
        lastReplyN=6;rosterGrants++;
    } else if(rosterFixture && v[2]==UM_SETTLE) {
        assert(n==3);lastReplyN=2;
    } else if(v[2]==UM_START) {
        assert(n==24 && !memcmp(v+3,"KITTYBR1",8));
        uint32_t compat=(uint32_t)v[11]|(uint32_t)v[12]<<8|(uint32_t)v[13]<<16|(uint32_t)v[14]<<24;
        assert(compat==KITTY_NET_COMPAT);
        assert(v[19]==localCount && v[20]==totalCount && v[21]==(0x80|UM_DEFER|1));
        assert(v[22]==(UM_AUTO_DELAY|4) && v[23]==0);
        lastReply[2]=wrongRoom==1?16:seatMask; lastReply[3]=(1<<totalCount)-1; lastReply[4]=1;
        lastReply[5]=0x78; lastReply[6]=0x56; lastReply[7]=0x34; lastReply[8]=0x12;
        lastReplyN=9;
    } else if(v[2]==UM_NET_STATUS) {
        assert(n==3);
        lastReply[2]=4; lastReply[5]=seatMask; lastReply[6]=(1<<totalCount)-1; lastReply[9]=wrongRoom==2?8:testDelay;
        // Worst escaping of both timing metrics still fits the startup RX ring.
        lastReply[14]=lastReply[16]=0x7d; lastReply[15]=lastReply[17]=0x7e;
        lastReplyN=22;
    } else if(v[2]==UM_EXCHANGE) {
        assert(n==3+localCount);
        assert(totalCount==2?(!(v[3]&0x70) || v[3]&128):!(v[3]&~15));
        uint8_t seat=0,mask=seatMask; while(!(mask&1)) { mask>>=1; seat++; }
        memcpy(submittedSamples[granted],v+3,localCount);
        memset(grantedPads,0,4);
        for(uint8_t i=0;i<totalCount;i++) {
            uint8_t own=i>=seat && i<seat+localCount;
            grantedPads[i]=own?(granted<testDelay?0:submittedSamples[granted-testDelay][i-seat]):((granted+i)&1?KN_RIGHT:KN_LEFT|KN_JUMP);
            lastReply[2+i]=grantedPads[i];
        }
        if(badPad) lastReply[2+totalCount-1]=totalCount==2?0x10:0x80;
        lastReplyN=2+totalCount; granted++;
        if(dropEnabled && !didDrop && granted==11) { didDrop=1; discard=1; }
    } else if(v[2]==UM_CHECK) {
        assert(n==7 && granted==applied && (applied&31)==0);
        uint32_t h=(uint32_t)v[3]|(uint32_t)v[4]<<8|(uint32_t)v[5]<<16|(uint32_t)v[6]<<24;
        assert(h==0x31410000UL+applied); checks++;
        lastReplyN=2;
        if(dropEnabled && checks==1) lastReply[1]=0; // metadata WAIT, new tag required
        if(badCheck) { lastReply[1]=UM_ERROR; lastReply[2]=6; lastReplyN=3; }
    } else assert(0);
    reply(); discard=0;
}
static void wireTick(void) {
    if(matchAt && !matchReleased && millis>=matchAt && lastTag==1) {
        reply(); matchReleased=1;
    }
    for(unsigned i=0;i<6 && txTail!=txHead;i++) {
        uint8_t b=txWire[txTail]; txTail=(txTail+1)&7;
        uint8_t n=un_receive(&command,b);
        if(n)request(n);
    }
    if(net.serial.phase==UM_ENTRY && !entered) {
        const uint8_t p[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        assert(un_send(0x80,p,10)); entered=1;atStep=5;
    }
}
static void scenario(uint8_t seat,uint8_t local,uint8_t total,unsigned wait,uint8_t drop,uint8_t mute,uint8_t roomFault,uint8_t padFault,uint8_t checksumFault) {
    uint8_t setup[25],localPads[2]={KN_LEFT,KN_RIGHT|KN_JUMP};
    localCount=local; totalCount=total; matchAt=wait; matchReleased=0;
    millis=rxHead=rxTail=txHead=txTail=atStep=atUsed=entered=0;
    granted=applied=checks=retries=0;
    didDrop=lastTag=discard=0; memset(&command,0,sizeof(command));
    seatMask=seat; dropEnabled=drop; muteAt=mute; wrongRoom=roomFault; badPad=padFault; badCheck=checksumFault;
    testDelay=1; for(uint8_t mask=seat;mask>1;mask>>=1) testDelay++;
    uint8_t loaded=0,stepped=0;
    um_session_reusable=0;kn_begin(setup,local,total);
    for(;millis<matchAt+40000 && applied<140 && kn_phase()!=KN_ERROR;millis++) {
        /* Approximate video blocking: UART hardware runs throughout the
         * frame; foreground service has only its last three milliseconds. */
        if(millis%17>=14) kn_poll();
        wireTick();
        if(millis%17>=14) kn_poll();
        if(millis%17) continue;
        if(!loaded && kn_room_ready()) {
            uint8_t index=0,mask=seat; while(!(mask&1)) { mask>>=1; index++; }
            assert(kn_seat()==index && kn_local_count()==local && kn_player_count()==total); loaded=1;
            uint8_t port=0;
            for(uint8_t i=0;i<4;i++) {
                assert(kn_local_port(i)==((seat&(1<<i))?port:255));
                if(seat&(1<<i)) port++;
            }
            memset(setup,0xa5,sizeof(setup)); // caller can reclaim START workspace now
            assert(kn_advance(localPads,0));
        }
        if(loaded && kn_phase()==KN_RUN) {
            if(!stepped) {
                uint8_t p[4]; kn_inputs(p);
                assert(granted==applied+1 && !memcmp(p,grantedPads,4));
                applied++; kn_stepped(); stepped=1;
                unsigned first=applied>testDelay?applied-testDelay:0;
                assert(kn_preview_count()==applied-first);
                for(unsigned i=first;i<applied;i++) for(uint8_t port=0;port<local;port++)
                    assert(kn_preview_input(i-first,port)==(submittedSamples[i][port]&15));
                if(takeoverEnabled) for(unsigned i=first;i<applied;i++)
                    assert(kn_preview_input(i-first,1)==((submittedSamples[i][0]>>4)&7));
            }
            localPads[0]=applied&1?KN_JUMP:KN_RIGHT; localPads[1]=applied&1?KN_LEFT:KN_JUMP;
            if(takeoverEnabled && applied>=20) localPads[0]|=128|((applied&7)<<4);
            if(kn_advance(localPads,0x31410000UL+applied)) stepped=0;
        }
    }
    if(mute<253 || roomFault || padFault || checksumFault) {
        assert(kn_phase()==KN_ERROR);
        if(mute<253) assert(!applied);
        if(roomFault || padFault) assert(!applied);
        if(checksumFault) assert(applied==64 && checks==1);
    } else {
        assert(applied==140 && checks==(drop?3u:2u) && granted==applied);
        if(drop) assert(didDrop && retries>=1);
    }
    kn_close(); assert(kn_phase()==KN_OFF);
}
static void renewalAndStall(void) {
    uint8_t setup[25];
    millis=rxHead=rxTail=txHead=txTail=0;
    kn_begin(setup,2,4);
    net.boot=0; ump_begin(&net.serial,&net.pad,setup,0,7,2);
    net.serial.phase=UM_READY; net.serial.tag=1; net.serial.pending=1;
    net.pad.phase=UMP_CONNECT;
    const uint8_t expired[3]={1,UM_ERROR,4}; // Real endpoint UE_BACKEND, e.g. expired lease.
    assert(un_send(UM_REPLY,expired,3));
    kn_poll();
    assert(kn_phase()==KN_BOOT && !kn_error());
    assert(setup[19]==2 && setup[20]==4 && !memcmp(setup+3,"KITTYBR1",8));
    kn_close();
    // A running session still detects lost transport rather than waiting forever.
    kn_begin(setup,1,2); net.boot=0;
    net.serial.phase=UM_READY; net.pad.phase=UMP_WAIT;
    net.last_reply=now(); millis+=16000; kn_poll();
    assert(kn_phase()==KN_ERROR && kn_error()==11);
    kn_close();
}
static void dropBootstrap(void) {
    uint8_t setup[25];
    millis=rxHead=rxTail=txHead=txTail=atStep=atUsed=entered=0;
    muteAt=255;matchAt=0;
    um_session_reusable=0;kn_begin(setup,2,0);
    assert(setup[19]==1 && setup[20]==4 && setup[21]==0x11 && setup[22]==2);
    for(;millis<10000 && !kn_dropin();millis++) {
        kn_poll();wireTick();kn_poll();
    }
    assert(kn_dropin() && kn_local_count()==2 && setup[21]==0x51 && atStep==5);
    kittyTransport.drop.serial.phase=UM_READY;
    kittyTransport.drop.phase=KD_DOWNLOAD;
    kittyTransport.drop.last_reply=now();millis+=31000;kn_poll();
    assert(kn_phase()==KN_ERROR); // A stalled handoff cannot resume partial state.
    kn_close();assert(kn_phase()==KN_OFF);
}
static void fixedRoster(uint8_t local,uint8_t delay) {
    uint8_t secondary[10]={0},names=0,done=0;
    millis=rxHead=rxTail=txHead=txTail=lastTag=discard=0;
    matchAt=0;atStep=5;entered=1;dropEnabled=0;
    rosterFixture=1;rosterGrants=0;localCount=local;testDelay=delay;
    memset(&command,0,sizeof(command));memset(&kittyTransport,0,sizeof(kittyTransport));
    kittyTransportMode=KT_ONLINE;net.serial.phase=UM_READY;
    net.pad.phase=UMP_ROOM;net.pad.local_bytes=local;net.pad.all_bytes=4;
    net.seat=local==2?6:8;net.ready=2;net.preview_prefix=delay;
    assert(kr_begin(secondary,0) && kn_phase()==KN_LOBBY);
    for(;millis<26000 && !done;millis++) {
        kn_poll();wireTick();kn_poll();
        if(millis%17)continue;
        /* Start held during loading cannot silently approve the roster. */
        kr_input(millis<1000 || millis>=22000);
        uint8_t action=kr_action();
        if(action==KR_NAME) {
            names|=1<<kr_peer();
            if(!kr_peer())assert(!memcmp(kr_data(),"Alice-uzen",10));
            kr_next(0);
        } else if(action==KR_INPUT) {
            assert(millis>=22000 || !kr_ready());kr_next(0);
        } else if(action==KR_DONE) {
            assert(millis>=22000 && names==15 && kr_ready()==15);
            kr_end();done=1;
        }
    }
    assert(done && kn_room_ready() && kn_preview_count()==0 && kn_preview_prefix()==delay);
    for(unsigned i=0;i<delay;i++)assert(!rosterQueue[(rosterGrants-1-i)&7]);
    kn_poll();assert(kn_phase()==KN_ROOM);kn_close();assert(kn_phase()==KN_OFF);
    rosterFixture=0;
}
static void warmReuse(void) {
    assert(um_session_reusable);uint8_t setup[25];
    unsigned before=baudRequests;unsigned start=millis;
    kn_begin(setup,localCount,totalCount);
    assert(net.boot==3 && net.serial.phase==UM_READY);
    for(;millis<start+3000 && !kn_room_ready();millis++) {kn_poll();wireTick();kn_poll();}
    assert(kn_room_ready() && baudRequests==before);
    kn_close();assert(kn_phase()==KN_OFF && um_session_reusable && cancelRequests);
}
int main(void) {
    scenario(1,1,4,0,1,255,0,0,0); scenario(2,1,4,0,0,255,0,0,0);
    scenario(4,1,4,0,0,255,0,0,0); scenario(8,1,4,0,0,255,0,0,0);
    scenario(1,1,2,180000,1,255,0,0,0); scenario(2,1,2,0,0,255,0,0,0);
    scenario(3,2,4,180000,1,255,0,0,0); scenario(12,2,4,0,0,255,0,0,0);
    scenario(6,2,4,0,0,255,0,0,0);
    scenario(1,1,4,0,0,1,0,0,0); scenario(1,1,4,0,0,3,0,0,0);
    scenario(1,1,4,0,0,4,0,0,0);
    scenario(1,1,4,0,0,255,1,0,0); scenario(3,2,4,0,0,255,1,0,0);
    scenario(1,1,4,0,0,255,0,1,0); scenario(1,1,2,0,0,255,0,1,0);
    scenario(1,1,4,0,0,255,0,0,1); scenario(1,1,4,0,0,255,2,0,0);
    scenario(1,1,2,0,0,254,0,0,0); scenario(3,2,4,0,0,253,0,0,0);
    scenario(3,2,2,0,0,255,0,0,0);
    takeoverEnabled=1; scenario(1,1,2,0,1,255,0,0,0); takeoverEnabled=0;
    forceFallback=1;scenario(1,1,4,0,0,255,0,0,0);
    assert(kn_link_divider==30 && retriedBaud);warmReuse();forceFallback=0;
    puts("PASS: binary baud/link warm start, rejected-fast-baud fallback, successful cancel and reset-free rejoin");
    renewalAndStall();dropBootstrap();
    fixedRoster(1,1);fixedRoster(2,3);
    assert(kr_glyph(0xc3)=='-' && kr_glyph('_')=='-' && kr_glyph('z')=='Z');
    puts("PASS: saved-name roster, four-seat local layouts, held-Start guard, 22-second ready wait and neutral queue drain");
    puts("PASS: v4 bootstrap, 2/4 cats on 2/4 consoles, three-minute matchmaking across clock wrap, lost-reply idempotence, checksums, encoded companion takeover, solo two-human Room, bad metadata/input, absent-module timeout and local-play exit");
}

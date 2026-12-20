#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "UzeNet.h"
#include "vendor/uzenet/un_minimal.h"
#include "network_compat.h"

/* Model the actual 63/15 usable UART slots, not an unbounded fake UART. */
uint8_t DDRA, PORTA, DDRD, PORTD, UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;
static uint8_t rx[64], tx[16], rh, rt, th, tt;
static uint16_t vsync;
static UnRx request_rx;
static uint8_t encoded[128], response[26], last_request[26];
static unsigned enc_len, enc_at, response_len, last_len;
static uint8_t last_tag,local_slot,active_mask=15,ready_mask,round_phase;
static uint16_t epoch;
static uint32_t snapshots,starts,retries,cancels,entries,votes;
static bool drive_low,pulsed,ack_low,no_module,mute,drop_next,corrupt_next;
static bool malformed,unsupported,backend_error,hold_matching;
static uint16_t pulse_at;
static unsigned write_limit=255;

uint16_t GetVsyncCounter(void){ return vsync; }
void InitUartRxBuffer(void){ rh = rt = 0; }
void InitUartTxBuffer(void){ th = tt = 0; }
u8 UartUnreadCount(void){ return (rh - rt) & 63; }
s16 UartReadChar(void){
    if(rh == rt) return -1;
    uint8_t b = rx[rt]; rt = (rt + 1) & 63; return b;
}
s8 UartSendChar(u8 b){
    uint8_t next = (th + 1) & 15;
    if(next == tt || !write_limit) return -1;
    write_limit--; tx[th] = b; th = next; return 0;
}
static void enqueue(uint8_t b){
    assert(enc_len < sizeof encoded); encoded[enc_len++] = b;
}
void un_put(uint8_t b){ enqueue(b); }
static void reply(const uint8_t *p, uint8_t n){
    assert(enc_at == enc_len);
    enc_at = enc_len = 0;
    if(mute || drop_next){ drop_next = false; return; }
    if(hold_matching && p[0] == UM_REPLY) return;
    assert(un_send(p[0], p + 1, n - 1));
    if(corrupt_next){
        /* Damage a status byte; CRC must reject the entire grant. */
        assert(enc_len > 4); encoded[3] ^= 1; corrupt_next = false;
    }
}
static void process_request(uint8_t n){
    const uint8_t* p=request_rx.data;
    if(p[0]==UN_CANCEL){
        assert(n==1);cancels++;const uint8_t clean[]={UN_CANCEL_REPLY,1};
        reply(clean,sizeof clean);last_tag=0;return;
    }
    assert(p[0]==UM_REQUEST);
    if(p[1]==last_tag){
        assert(n==last_len && !memcmp(p,last_request,n));retries++;reply(response,response_len);return;
    }
    assert(p[1]==(uint8_t)(last_tag+1));last_tag=p[1];last_len=n;memcpy(last_request,p,n);
    response[0]=UM_REPLY;response[1]=p[1];response[2]=UM_OK;
    if(p[2]==UM_START || p[2]==UM_POLL){
        if(p[2]==UM_START){
            const uint8_t compat[]={UFORACE_NET_COMPAT_BYTES};
            assert(n==24 && !memcmp(p+3,"UFORACE2",8) && !memcmp(p+11,compat,4));
            assert(!p[15] && !p[16] && !p[17] && !p[18]);
            assert(p[19]==1 && p[20]==4 && p[21]==0x21 && !p[22] && !p[23]);
            starts++;round_phase=0;epoch=0;ready_mask=0;
        }else assert(n==3);
        response[3]=malformed?16:1<<local_slot;response[4]=active_mask;response[5]=1;
        response[6]=0x12;response[7]=0x34;response[8]=0x56;response[9]=0x78;response_len=10;
    }else if(p[2]==UM_LOBBY){
        assert(n==6 && p[3]<=3);
        assert(!p[3] || ((uint16_t)p[4]|(uint16_t)p[5]<<8)==epoch);
        if(p[3]){
            votes++;
            if(p[3]==1){assert(!round_phase);round_phase=1;epoch++;}
            if(p[3]==2){assert(round_phase==1);round_phase=2;}
            if(p[3]==3){assert(round_phase==2);round_phase=0;}
        }
        response[3]=active_mask;response[4]=0;response[5]=round_phase;response[6]=ready_mask;
        response[7]=epoch;response[8]=epoch>>8;response_len=9;
    }else{
        assert(p[2]==UM_SNAPSHOT && (n==3 || n==17));
        snapshots++;response[3]=active_mask;response[4]=round_phase;
        response[5]=epoch;response[6]=epoch>>8;response_len=7;
        if(n==17){memcpy(response+7,p+3,14);response_len=21;}
    }
    if(backend_error){response[2]=UM_ERROR;response[3]=4;response_len=4;}
    reply(response,response_len);
}
static void service_module(void){
    /* One module UART worker pass, respecting the AVR's open-drain Ready. */
    while(tt != th){
        uint8_t b = tx[tt]; tt = (tt + 1) & 15;
        uint8_t n = un_receive(&request_rx, b);
        if(n) process_request(n);
    }
    if(drive_low && !mute){
        for(unsigned budget = 6; budget-- && enc_at < enc_len;){
            uint8_t next = (rh + 1) & 63;
            assert(next != rt); rx[rh] = encoded[enc_at++]; rh = next;
        }
    }
    write_limit = 255;
}
void um_drive(uint8_t low){
    if(low && !drive_low) pulse_at = vsync;
    if(!low && drive_low && (uint16_t)(vsync - pulse_at) >= 2 && !pulsed){
        pulsed = true; ack_low = true;
    }
    drive_low = low != 0;
    if(low) DDRA |= 128;
    else DDRA &= 127;
    PORTA &= 127; /* Open drain: no AVR pull-up. */
}
uint8_t um_pin(void){
    if(no_module || !pulsed) return 1;
    if(ack_low){ ack_low = false; return 0; }
    const uint8_t entered[] = {0x80,'U','N',4,2,0xe5,1,0,7,6,40};
    uint8_t bad[sizeof entered]; memcpy(bad, entered, sizeof bad);
    if(unsupported) bad[3] = 3;
    reply(bad, sizeof bad); entries++; pulsed = false; return 1;
}
static void tick(void){
    vsync++;
    service_module(); UzeNet_Update(); service_module(); UzeNet_Pump(); service_module();
}
void WaitVsync(uint8_t n){
    /* Stop's own pump services UART; do not reenter the game update. */
    while(n--){ vsync++; service_module(); }
}
static void reset_fixture(uint8_t slot){
    rh = rt = th = tt = 0; enc_len = enc_at = 0;
    memset(&request_rx, 0, sizeof request_rx);
    last_tag = 0; local_slot = slot;
    drive_low = pulsed = ack_low = no_module = mute = drop_next = corrupt_next = false;
    malformed = unsupported = backend_error = hold_matching = false;
    DDRD |= 8; PORTD &= (uint8_t)~8; /* Cable/cold start invalidates warm state. */
}
static void connect_game(void){
    UzeNet_Start();
    for(unsigned tries=0;tries<2200 && !UzeNet_MatchStarted() && !UzeNet_HasError();tries++)tick();
    assert(!UzeNet_HasError() && UzeNet_MatchStarted());
    assert(UzeNet_GetLocalSlot() == local_slot && UzeNet_GetSeed() == 0x4c44);
    assert(UBRR0H == 0 && UBRR0L == 61 && !(PORTA & 128));
    UzeNet_BeginLevel();
}
static void action(uint8_t a,uint8_t phase){
    UzeNet_Action(a);
    for(unsigned tries=0;tries<120;tries++){tick();if(UzeNet_RoundPhase()==phase)return;}
    assert(!"lobby action timed out");
}
static void snapshot(unsigned counter){
    uint8_t v[14],out[14];
    for(unsigned i=0;i<14;i++)v[i]=(counter*37+i*13)&255;
    v[0]=local_slot;
    for(unsigned tries=0;!UzeNet_SendSnapshot(v);tries++){tick();assert(tries<120);}
    /* The caller may change its capture while a retry is outstanding. */
    memset(v,0,14);
    for(unsigned tries=0;!UzeNet_TakeSnapshot(out);tries++){tick();assert(tries<120);}
    assert(out[0]==local_slot);
    for(unsigned i=1;i<14;i++)assert(out[i]==(uint8_t)(counter*37+i*13));
    assert(!UzeNet_HasError());
}
int main(void){
    PORTA=255;UzeNet_Stop();assert(!(PORTA&128) && !(DDRA&128));
    for(uint8_t slot=0;slot<4;slot++){
        reset_fixture(slot);connect_game();action(1,1);action(2,2);
        for(unsigned n=0;n<70000;n++){
            if(n%997==100)drop_next=true;
            if(n%991==200)corrupt_next=true;
            snapshot(n);
        }
        action(3,0);action(1,1);assert(UzeNet_Epoch()==2);action(2,2);snapshot(0);
        unsigned before=entries;UzeNet_Stop();connect_game();assert(entries==before);UzeNet_Stop();
    }
    assert(retries>100 && snapshots>=280000);
    reset_fixture(0); no_module = true; UzeNet_Start();
    for(unsigned i = 0; i < 250; i++) tick();
    assert(UzeNet_GetError() == UZENET_ERROR_NO_ESP); UzeNet_Stop();
    reset_fixture(0); unsupported = true; UzeNet_Start();
    for(unsigned i = 0; i < 250 && !UzeNet_HasError(); i++) tick();
    assert(UzeNet_GetError() == UZENET_ERROR_PROTOCOL); UzeNet_Stop();
    reset_fixture(0); malformed = true; UzeNet_Start();
    for(unsigned i = 0; i < 250 && !UzeNet_HasError(); i++) tick();
    assert(UzeNet_HasError()); UzeNet_Stop();
    reset_fixture(0); backend_error = true; UzeNet_Start();
    for(unsigned i = 0; i < 250 && !UzeNet_HasError(); i++) tick();
    assert(UzeNet_HasError()); UzeNet_Stop();
    /* A pending late join can outlive a whole race; the module owns its
     * authenticated lease, so START must not have the former 30s deadline. */
    reset_fixture(0);hold_matching=true;UzeNet_Start();
    for(unsigned i=0;i<4000;i++)tick();
    assert(!UzeNet_HasError());UzeNet_Stop();hold_matching=false;
    reset_fixture(0); connect_game(); mute = true;
    UzeNet_Action(1);
    for(unsigned i = 0; i < 350; i++) tick();
    assert(UzeNet_GetError() == UZENET_ERROR_CLOSED); UzeNet_Stop();
    assert((DDRD & 8) && !(PORTD & 8) && !(DDRA & 128));
    printf("Profile 8 UART-v4: four slots, 280000 opaque snapshots, lobby epochs, immutable retries, CRC loss, bounded rings, warm cancel/rejoin and faults OK (%u starts, %u cancels)\n",(unsigned)starts,(unsigned)cancels);
    return 0;
}

/* The live music stream (audio/JnbAudio.c and audio/jnb_stream.h) against a
 * model of the UART, the PA7 gate, the module's render time and playback.
 * Each reply carries on a counter, so any lost, repeated or invented sample
 * breaks the count. The game never helps: what it does with its frame time, or
 * whether it finishes a frame at all, must not matter. See audio-test. */
#include <stdint.h>
#include <stddef.h>
#define __AVR__ 1
#define JNB_UZENET 1
#define JNB_STREAM_REFERENCE 1
#define M18_ASM_BLIT 0
#define M18_RAM_TILES 36
#define M18_MAX_SPLITS 1
#define _BV(b) (1u<<(b))
enum{PA7=7,PD1=1,RXEN0=4,TXEN0=3};
uint8_t PORTA,DDRA,PORTD,DDRD,UCSR0B;
#define WaitVsync StubWaitVsync /* the stub declares another argument type */
#include <uzebox.h>
#undef WaitVsync
#include "../audio/JnbAudio.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
volatile uint8_t GPIOR0,GPIOR1,GPIOR2,m18_loading_raster;
volatile u8 uart_rx_buf[64],uart_rx_head,uart_rx_tail,uart_tx_buf[64],uart_tx_head,uart_tx_tail;
uint8_t rcproam_vm_ram_tiles[M18_RAM_TILES*64];
u8 jnb_un_active,jnb_un_stage;
static uint8_t ram[65536];

/* Clocks. Row 0 is the first line after the 168 of the picture, 94 the first
 * line of it. The UART holds two bytes and a third in its shift register. */
enum{LINE=1820,FIELD=262,PICTURE=94,BYTE=960,SLOT2=52};
static uint64_t now,line;
static uint8_t wire[4096],fifo[3],request[7];
static unsigned w_head,w_tail,fifo_n,req_n,received,drop_at;
static uint64_t ready_at,next_byte,tx_free;
static unsigned held,breaks,played,lost,requests,render_lines=22;
static uint8_t expect,made;static int synced;static unsigned online; /* most update frames in a field */
static uint8_t net_body[64];static unsigned net_made,net_seen,net_cut,net_at;
static int gated; /* the module heeds PA7 only inside a network session */

static void wire_put(uint8_t b){
    if(w_head==w_tail)w_head=w_tail=0;
    assert(w_tail<sizeof wire);wire[w_tail++]=b;
}
static void module_byte(uint8_t b){
    if(req_n==7){for(unsigned i=1;i<7;i++)request[i-1]=request[i];req_n=6;}
    request[req_n++]=b;
    if(req_n==7 && request[0]==0xA6 && request[1]==0x7A && request[2]==4 && request[5]==0xFF){
        uint8_t n=request[3];req_n=0;requests++;
        assert(n && n<=JNB_ASK_MAX);
        if(w_head==w_tail)ready_at=now+(uint64_t)render_lines*LINE;
        wire_put(0xA6);wire_put(0xF0);wire_put((uint8_t)(n+4));
        for(unsigned i=0;i<4;i++)wire_put(0x7E); /* header bytes may be anything */
        for(unsigned i=0;i<n;i++)wire_put(made++);
    }
}
/* An update frame of 28 bytes, like the room's, with bytes that look like music. */
static uint8_t frame_byte(uint8_t seq,unsigned i){
    static const uint8_t head[3]={0x31,0xA6,0xF0};
    return i<3u?head[i]:i==3u?(uint8_t)(seq&0x3Fu):(uint8_t)((seq*7u+i*5u)&0x3Fu);
}
static void put_frame(void){
    wire_put(0x7E);for(unsigned i=0;i<26;i++)wire_put(frame_byte((uint8_t)net_made,i));
    wire_put(0x7E);net_made++;
}
/* As un_receive() does: a delimiter both ends and opens a frame. What did not
 * fit may only cut a frame short, never join two or damage one. */
static void read_frames(void){
    while(uart_rx_tail!=uart_rx_head){
        uint8_t b=uart_rx_buf[uart_rx_tail];uart_rx_tail=(uint8_t)((uart_rx_tail+1u)&63u);
        if(b!=0x7E){assert(net_at<26);net_body[net_at++]=b;continue;}
        for(unsigned i=0;i<net_at;i++)assert(net_body[i]==frame_byte(net_at>3?net_body[3]:0,i));
        if(net_at==26)net_seen++;else net_cut+=net_at>0;
        net_at=0;
    }
}
static void uart_until(uint64_t end){
    for(;;){
        uint64_t at=next_byte>ready_at?next_byte:ready_at;
        if(at<now)at=now;
        if(w_head==w_tail || (gated && !(DDRA&_BV(PA7))) || at>end)break;
        now=at;next_byte=at+BYTE;received++;
        uint8_t b=wire[w_head++];
        if(received==drop_at || fifo_n==3)lost++;
        else fifo[fifo_n++]=b;
    }
    now=end;
}
static void slot(void){
    if(fifo_n){uint8_t b=fifo[0];fifo[0]=fifo[1];fifo[1]=fifo[2];fifo_n--;jnb_stream_rx(b);}
    else if(now>=tx_free){
        int b=jnb_stream_tx();
        if(b>=0){tx_free=(tx_free+BYTE>now?tx_free:now)+BYTE;module_byte((uint8_t)b);}
    }
}
/* The line interrupt: two UART slots, then play. */
static void one_line(void){
    uart_until(line*LINE);slot();uart_until(line*LINE+SLOT2);slot();
    uint8_t rd=GPIOR0;
    if(rd==jnb_audio_write)held++;
    else{
        uint8_t v=jnb_audio_ring[rd];GPIOR0=rd+1u;played++;
        if(synced && v!=expect)breaks++;
        expect=(uint8_t)(v+1u);
    }
    line++;
}
static void to_row(unsigned row){do one_line();while(line%FIELD!=row);}
u8 jnb_tx_put(u8 b){
    uint8_t n=(uint8_t)((uart_tx_head+1u)&63u);
    if(n==uart_tx_tail){one_line();return 0;}
    uart_tx_buf[uart_tx_head]=b;uart_tx_head=n;return 1;
}
s16 UartReadChar(void){one_line();return -1;}
u8 UartUnreadCount(void){return (uint8_t)((uart_rx_head-uart_rx_tail)&63u);}
u16 GetVsyncCounter(void){return (u16)(line/FIELD);}
void WaitVsync(int n){while(n--)to_row(0);}
void JnbNetSetBaud(u8 u){(void)u;}
void SpiRamReadInto(uint8_t b,uint16_t a,void *d,uint16_t n){(void)b;memcpy(d,ram+a,n);}
void SpiRamWriteFrom(uint8_t b,uint16_t a,void *s,uint16_t n){(void)b;memcpy(ram+a,s,n);}
static uint16_t pos;
void SpiRamSeqReadStart(uint8_t b,uint16_t a){(void)b;pos=a;}
uint8_t SpiRamSeqReadU8(void){return ram[pos++];}
void SpiRamSeqReadEnd(void){}
uint8_t SpiRamReadU8(uint8_t b,uint16_t a){(void)b;return ram[a];}
uint8_t SpiRamInitGetSize(void){return 2;}
void M18BootFsSharedSpiIdle(void){}
void M18BootFsSpiRamEarlySetup(void){}
uint8_t M18BootFsMount(M18FsState *f){(void)f;return 0;}
uint8_t M18BootFsOpenSelf(M18FsState *f){(void)f;return 0;}
uint8_t M18BootFsSkipSectors(M18FsState *f,uint16_t n){(void)f;(void)n;return 0;}
uint8_t M18FSNextSector(M18FsState *f){(void)f;return 1;}
uint8_t M18FSReadSector(M18FsState *f){(void)f;return 1;}

static void field(unsigned i){
    if(online){
        /* Bunched updates, and a game that reads them once a field, late. */
        unsigned n=i*7u%(online+1u);
        if(n)put_frame();
        to_row(30);
        while(n>1u){put_frame();n--;}
        to_row(60+i%30);read_frames();
    }
    if(i%5!=3)JnbAudioFill(); /* every fifth game frame overruns */
    to_row(0);
}
static unsigned fields(unsigned n){held=breaks=played=lost=0;for(unsigned i=0;i<n;i++)field(i);return held;}
int main(void){
    setvbuf(stdout,NULL,_IONBF,0);
    AudioState s;memset(&s,0,sizeof s);memcpy(ram+JNB_AUDIO_STATE,&s,sizeof s);
    jnb_music_available=1u;to_row(0);JnbAudioInit();
    assert(GPIOR2==JNB_RX_NET && (DDRA&_BV(PA7)));
    fields(6);synced=1;
    for(render_lines=10;render_lines<=50;render_lines+=10){
        assert(!fields(300));
        printf("module takes %u lines: %u played of %u, %u held, %u breaks, %u bytes lost\n",render_lines,played,300u*FIELD,held,breaks,lost);
        assert(played==300u*FIELD && !breaks && !lost);
    }
    render_lines=22;fields(2);
    /* One byte lost anywhere in a reply is made good by the next request. */
    unsigned worst=0,total=0,splits=0;
    for(unsigned at=1;at<=140;at++){
        drop_at=received+at;fields(4);assert(lost==1);if(held>worst)worst=held;
        total+=held>0;if(breaks>splits)splits=breaks;
        assert(!fields(4) && !breaks);
    }
    printf("one byte lost: heard as a hold in %u of 140 places, at most %u lines and %u skips\n",total,worst,splits);
    assert(worst<FIELD/2 && splits<=12);
    /* Offline noise nobody reads must not hold the sender. */
    for(unsigned i=0;i<20;i++){for(unsigned k=0;k<40;k++)wire_put(0x55);assert(!fields(2));}
    /* An effect is added to the music, sample for sample, once. The module
     * answers in 7 lines (measured in cuzebox-ex). One three times slower may
     * leave short holes when a field mixes only twice, but loses none of it. */
    for(unsigned slow=0;slow<2;slow++){
        render_lines=slow?22u:7u;
        static uint8_t sum[4096];unsigned n=0;synced=0;
        uint16_t a=pgm_read_word(jnb_sfx_off),z=pgm_read_word(jnb_sfx_off+1);
        for(unsigned i=a;i<z;i++)ram[i]=136;  /* +8, mixed at 3/4: +6 */
        JnbAudioSfx(0);
        uint8_t clean=(uint8_t)(expect);
        for(unsigned f=0;f<15;f++){
            for(unsigned l=0;l<FIELD;l++){
                if(l==2 || l==80)JnbAudioFill(); /* both ends of a rebuild */
                uint8_t rd=GPIOR0,v=jnb_audio_ring[rd];one_line();
                assert(GPIOR0==(uint8_t)(rd+1u));
                unsigned up=(uint8_t)(v-clean);clean++;
                assert(up==0 || up==6 || v==255);
                /* 2: full scale already, so the effect cannot show there */
                if(n<sizeof sum)sum[n++]=(uint8_t)(up?1u:v==255?2u:0u);
            }
        }
        unsigned on=0,first=n,last=0;
        for(unsigned i=0;i<n;i++)if(sum[i]==1u){if(i<first)first=i;last=i;}
        for(unsigned i=first;i<=last;i++)on+=sum[i]!=0u;
        printf("effect, module takes %u lines: %u samples of %u within %u, from line %u\n",render_lines,on,z-a,last-first+1u,first);
        assert(on+1u>=(unsigned)(z-a) && on<=(unsigned)(z-a)+4u && first<FIELD);
        assert(last-first+1u<=(unsigned)(z-a)+(slow?256u:0u));
        synced=0;fields(1);synced=1;
    }
    /* A song change goes out between requests and frames. */
    JnbAudioMusic(1);assert(!fields(4) && !breaks);
    assert(((AudioState *)(void *)(ram+JNB_AUDIO_STATE))->song==1u);
    /* Online: the same stream shares the wire with network frames. */
    ((AudioState *)(void *)(ram+JNB_AUDIO_STATE))->cp_mode=2u;gated=1;jnb_un_active=1;jnb_un_stage=JNB_NET_PLAY;
    uart_rx_tail=uart_rx_head;
    for(online=2;online<=4;online++){
        fields(4);net_made=net_seen=net_cut=0;
        assert(!fields(600));
        printf("online, up to %u updates a field: %u played of %u, %u held, %u breaks, %u bytes lost; %u of %u updates whole, %u cut\n",
               online,played,600u*FIELD,held,breaks,lost,net_seen,net_made,net_cut);
        assert(played==600u*FIELD && !breaks && !lost && (DDRA&_BV(PA7)));
        assert(net_seen+2u>=net_made*(online==2?100u:online==3?70u:50u)/100u);
    }
    puts("PASS live music fills every line of every field, in order");
    return 0;
}

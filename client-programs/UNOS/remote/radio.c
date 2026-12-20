/* Native control surface for the existing UzeNet Radio v5 C server. Audio
 * uses tunnel 1 alongside GUI tunnel 9. Idle/paused audio is centered locally;
 * no network audio is requested or synthesized while stopped. */
#include <avr/pgmspace.h>
#include <string.h>
#include "radio.h"
#include "radio_client_protocol.h"
#include "protocol.h"
#include "memory.h"
#include "uart.h"
#include "../uos_spi.h"
/* The mixer service must also run inside a long RX burst. This call is
 * non-recursive: it only reads committed PCM, never the producer's chunk. */
void UosAudioService(void);

#define LABEL_BASE 0x6800u
#define LABEL_SIZE 32u
enum { SELECT_STOP=1,WAIT_STOP,CREDIT,PLAY,PAUSE,RESUME,STOP,RESUME_SEND };
uint32_t uos_radio_capacity,uos_radio_buffered,uos_radio_received;
uint16_t uos_radio_underruns,uos_radio_drops;
static uint32_t radio_base,read_at,write_at;
static uint16_t radio_ticks,report_at,hello_at;
static uint8_t opened,connected_before,setup,desired,accept_audio,started,preset,pending,volume,volume_dirty,changed;

static void label(uint8_t index,const uint8_t *src,uint8_t n){
    uint8_t data[LABEL_SIZE],i;
    memset(data,0,sizeof data);
    if(n>=sizeof data)n=sizeof data-1u;
    for(i=0;i<n;i++)data[i]=(src[i]>=32 && src[i]<=126)?src[i]:'?';
    UosAudioService();
    UosSpiWrite(0,LABEL_BASE+(uint16_t)index*LABEL_SIZE,data,sizeof data);changed=1;
}
static void status(const char *message){
    uint8_t data[LABEL_SIZE],i=0;
    do{data[i]=pgm_read_byte(message+i);}while(data[i] && ++i<sizeof data-1u);
    label(8,data,i);
}
void UosRadioLabel(uint8_t index,char *dst,uint8_t n){
    if(!n)return;
    if(n>LABEL_SIZE)n=LABEL_SIZE;
    UosSpiRead(0,LABEL_BASE+(uint16_t)index*LABEL_SIZE,dst,n);dst[n-1u]=0;
}
static void flush(void){read_at=write_at=uos_radio_buffered=0;started=0;}
uint8_t UosRadioInit(void){
    uint8_t i;radio_base=0;opened=connected_before=setup=desired=accept_audio=started=pending=0;
    preset=1;volume=100;volume_dirty=0;radio_ticks=report_at=hello_at=0;changed=1;
    uos_radio_received=0;uos_radio_underruns=uos_radio_drops=0;
    uos_radio_capacity=uos_memory.banks>=64?1048576UL:16384UL;
    radio_base=UosMemoryAlloc(uos_radio_capacity);flush();
    for(i=0;i<9;i++)label(i,(const uint8_t*)"",0);
    for(i=0;i<6;i++){uint8_t text[]={'P','r','e','s','e','t',' ','1'};text[7]+=i;label(i,text,sizeof text);}
    status(PSTR("Choose a preset to play"));return radio_base!=0;
}
void UosRadioOpen(void){opened=1;if(setup==255)setup=0;changed=1;}
uint8_t UosRadioActive(void){return opened && desired==1 && connected_before;}
uint8_t UosRadioPaused(void){return desired==2;}
uint8_t UosRadioChanged(void){uint8_t value=changed;changed=0;return value;}
void UosRadioPreset(uint8_t value){
    if(value<1 || value>6 || !radio_base)return;
    opened=1;preset=value;desired=1;accept_audio=0;flush();pending=SELECT_STOP;
    status(PSTR("Tuning..."));
}
void UosRadioPause(void){
    if(desired==2){desired=1;pending=RESUME;status(PSTR("Buffering..."));}
    else if(desired==1){desired=2;accept_audio=0;pending=PAUSE;flush();status(PSTR("Paused"));}
    else UosRadioPreset(preset);
}
void UosRadioStop(void){desired=accept_audio=0;pending=STOP;flush();status(PSTR("Stopped"));}
void UosRadioVolume(int8_t delta){
    int16_t next=(int16_t)volume+delta;
    volume=next<0?0:next>150?150:next;
    volume_dirty=1;
}
static void command(const char *text){
    uint8_t *out=uos_remote.request,n=0,c;
    while((c=pgm_read_byte(text++)) && n<21)out[2+n++]=c;
    out[0]=0xf1;out[1]=n;uos_remote.tx_pos=0;uos_remote.request_len=n+2u;
}
static void number(uint8_t value){
    uint8_t *out=uos_remote.request,n=uos_remote.request_len;
    if(value>=100){out[n++]='1';value-=100;out[n++]='0'+value/10;}
    else if(value>=10)out[n++]='0'+value/10;
    out[n++]='0'+value%10;out[1]=n-2u;uos_remote.request_len=n;
}
static void report(void){
    uint8_t *out=uos_remote.request,i;uint32_t value;
    out[0]=0xf1;out[1]=16;out[2]='B';
    value=uos_radio_buffered;for(i=0;i<3;i++){out[3+i]=value;value>>=8;}
    value=uos_radio_capacity;for(i=0;i<3;i++){out[6+i]=value;value>>=8;}
    out[9]=uos_radio_underruns;out[10]=uos_radio_underruns>>8;
    out[11]=uos_radio_drops;out[12]=uos_radio_drops>>8;
    out[13]=started|(desired==2?2:0);
    value=uos_radio_received;for(i=0;i<4;i++){out[14+i]=value;value>>=8;}
    uos_remote.request_len=18;uos_remote.tx_pos=0;report_at=radio_ticks;
}
uint8_t UosRadioService(uint8_t connected){
    ++radio_ticks;
    if(!connected){
        if(connected_before){setup=accept_audio=0;flush();status(PSTR("Radio reconnecting"));}
        connected_before=0;return 0;
    }
    connected_before=1;
    if(!opened || !radio_base)return 0;
    if(setup==255)return 0;
    if(uos_remote.tx_pos<uos_remote.request_len && uos_remote.request[0]==0xf1){UosRemoteTransmit();return 1;}
    if(uos_remote.waiting || uos_remote.tx_pos<uos_remote.request_len)return 0;
    if(!setup){
        command(PSTR("Hello 5 0FFF"));setup=1;hello_at=radio_ticks;uos_radio_received=0;
    }else if(setup==1){
        if((uint16_t)(radio_ticks-hello_at)>180){setup=255;desired=accept_audio=pending=0;flush();status(PSTR("Radio unavailable / permission"));}
        return 0;
    }else if(setup==2){command(PSTR("Buttons"));++setup;}
    else if(setup==3){command(PSTR("Settings"));++setup;}
    else if(setup==4){command(PSTR("SetFrameSamples 240"));++setup;}
    else if(setup==5){
        /* Disable a visualization left enabled by another Radio client. */
        uos_remote.request[0]=0xf1;uos_remote.request[1]=2;uos_remote.request[2]='G';uos_remote.request[3]=0;
        uos_remote.request_len=4;uos_remote.tx_pos=0;++setup;
    }
    else if(pending==SELECT_STOP){command(PSTR("Stop"));pending=WAIT_STOP;hello_at=radio_ticks;}
    else if(pending==WAIT_STOP){
        if((uint16_t)(radio_ticks-hello_at)>180){pending=SELECT_STOP;status(PSTR("Waiting for Radio"));}
        return 0;
    }else if(pending==CREDIT){report();pending=PLAY;}
    else if(pending==PLAY){command(PSTR("ButtonPlay "));number(preset);pending=0;}
    else if(pending==PAUSE){command(PSTR("Pause"));pending=0;}
    else if(pending==RESUME){report();pending=RESUME_SEND;}
    else if(pending==RESUME_SEND){command(PSTR("Resume"));pending=0;}
    else if(pending==STOP){command(PSTR("Stop"));pending=0;}
    else if(volume_dirty){command(PSTR("SetVolume "));number(volume);volume_dirty=0;}
    else if(desired==1 && (uint16_t)(radio_ticks-report_at)>=30)report();
    else return 0;
    UosRemoteTransmit();return 1;
}
typedef struct {uint8_t data[32],length;} PcmSink;
static void write_chunk(PcmSink *sink){
    uint8_t n=sink->length;uint32_t left=uos_radio_capacity-write_at;
    UosAudioService();
    if(n>left)n=left;
    UosMemoryWrite(radio_base+write_at,sink->data,n);
    if(n<sink->length)UosMemoryWrite(radio_base,sink->data+n,sink->length-n);
    write_at=(write_at+sink->length)&(uos_radio_capacity-1u);sink->length=0;
}
static void write_pcm(void *opaque,uint8_t sample){
    PcmSink *sink=opaque;sink->data[sink->length++]=sample;
    if(sink->length==sizeof sink->data)write_chunk(sink);
}
void UosRadioReceive(const uint8_t *p,uint8_t n){
    if(!opened || !radio_base || !n)return;
    if(p[0]=='V'){
        if(n==8 && p[1]==5 && p[2]==5 && p[3]==80 && p[4]==0xff && p[5]==0x0f && p[6]==1 && p[7]==4){
            if(setup==1){setup=2;if(desired==1)pending=SELECT_STOP;}
        }else{setup=255;desired=accept_audio=0;flush();status(PSTR("Incompatible Radio server"));}
    }else if(p[0]=='A'){
        PcmSink sink;uint8_t count,bits;
        if(n<6 || n>80 || p[2]<1 || p[2]>4 || !p[1] || p[1]>240 ||
           n!=5u+((uint16_t)p[1]*p[2]+7u)/8u || p[4]<2 || p[4]>127){++uos_radio_drops;return;}
        uos_radio_received+=p[1];
        if(!accept_audio || desired!=1)return;
        if(p[1]>uos_radio_capacity-uos_radio_buffered){++uos_radio_drops;return;}
        sink.length=0;count=ur_decode_audio_packet(p,n,write_pcm,&sink,&bits);
        if(sink.length)write_chunk(&sink);
        uos_radio_buffered+=count;
    }else if(p[0]=='Q' && n>=2 && p[1]<6)label(p[1],p+2,n-2u);
    else if(p[0]=='N')label(6,p+1,n-1u);
    else if(p[0]=='M')label(7,p+1,n-1u);
    else if(p[0]=='P' && n==6 && p[2]<=150 && !volume_dirty)volume=p[2];
    else if(p[0]=='S' && n>=2){
        if(p[1]==3){
            accept_audio=0;flush();
            if(pending==WAIT_STOP)pending=CREDIT;
            else if(!pending)desired=0;
        }else if(p[1]==0 && n>=9 && !memcmp(p+2,"PLAYING",7) && desired==1)accept_audio=1;
        else if(p[1]==1){
            desired=accept_audio=0;pending=0;flush();
            if(n>=18 && !memcmp(p+2,"HELLO 5 REQUIRED",16))setup=0;
        }
        label(8,p+2,n-2u);
    }
}
void UosRadioRender(volatile uint8_t *dst,uint16_t samples){
    uint16_t n=samples,first;
    if(desired!=1 || !accept_audio || (!started && uos_radio_buffered<4096u)){
        while(samples--)*dst++=128;
        return;
    }
    started=1;
    if(n>uos_radio_buffered)n=uos_radio_buffered;
    first=n;if(first>uos_radio_capacity-read_at)first=uos_radio_capacity-read_at;
    UosMemoryRead(radio_base+read_at,(void*)dst,first);
    if(first<n)UosMemoryRead(radio_base,(void*)(dst+first),n-first);
    read_at=(read_at+n)&(uos_radio_capacity-1u);uos_radio_buffered-=n;
    dst+=n;samples-=n;
    if(samples){++uos_radio_underruns;started=0;while(samples--)*dst++=128;}
}

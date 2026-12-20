#include "vsync_ticks.h"
#include "flash_text.h"
#include "serial_dump.h"
#include "untool_version.h"
#include "platform_sd.h"
#include "platform_uart.h"
#include <string.h>
#include <avr/pgmspace.h>
typedef struct __attribute__((packed)) {
    u32 start,limit,next,session,dropped,sequence,gap_pending;
    u16 file;
    u8 head,tail,records,active,error,uart_faults;
} DumpState;
static DumpState state;
static u8 length,kind,faults,busy;
static u16 packet_tick;
#if SERIAL_DUMP_RING_ONLY
/* Ring-only build (ENROLL, whose network chain needs the RAM): records into
 * the SPI RAM ring exactly as the full build does, but never writes the SD
 * card, so it needs only the 32-byte record buffer instead of a 512-byte
 * sector. The next full build to run resumes the saved state and flushes the
 * ring (96 sectors, about 34 KB of UART data) to the card. */
static u8 packet[32];
#else
static u8 sector[512];
/* Foreground only: commit the small pending record before reusing its bytes
 * as SD scratch. This saves another permanent 32 bytes of AVR SRAM. */
#define packet sector
#endif
static u16 ticks(void){return VsyncTicks();}
static void put32(u8* p,u32 n){for(u8 i=0;i<4;i++){p[i]=n;n>>=8;}}
static u32 get32(const u8* p){return (u32)p[0]|(u32)p[1]<<8|(u32)p[2]<<16|(u32)p[3]<<24;}
static u32 crc_add(u32 c,const u8* p,u16 n){while(n--){c^=*p++;for(u8 b=0;b<8;b++)c=c&1?(c>>1)^0xEDB88320UL:c>>1;}return c;}
static void checkpoint(void){
    u8 h[8]={'U','Z','S','1',0,0,0,0};
    u32 c=~crc_add(~(u32)0,(const u8*)&state,sizeof(state));put32(h+4,c);
    SpiRamWriteU8(1,DUMP_STATE_ADDR,0);
    SpiRamWriteFrom(1,DUMP_STATE_ADDR+8,&state,sizeof(state));
    SpiRamWriteFrom(1,DUMP_STATE_ADDR,h,sizeof(h));
}
u8 SerialDumpEnabled(void){return state.active;}
u8 SerialDumpError(void){return state.error;}
u16 SerialDumpFile(void){return state.file;}
/* Seal one ring sector. No SD access occurs in UART byte hooks. */
static void seal(void){
    if(!state.records)return;
    SpiRamWriteU8(1,(u16)state.head*512+20,state.records);
    state.head=(state.head+1)%DUMP_RING_SECTORS;state.records=0;
}
static void record(void){
    if(!length)return;
    if((state.head+1)%DUMP_RING_SECTORS==state.tail)goto dropped;
    if(state.gap_pending){
        u8 gap[32]={0};u16 t=ticks();gap[0]=t;gap[1]=t>>8;gap[2]=DUMP_GAP;gap[3]=4;
        put32(gap+4,state.sequence++);put32(gap+8,state.gap_pending);state.gap_pending=0;
        SpiRamWriteFrom(1,(u16)state.head*512+32+(u16)state.records*32,gap,32);
        if(++state.records==15)seal();
        if((state.head+1)%DUMP_RING_SECTORS==state.tail)goto dropped;
    }
    packet[0]=packet_tick;packet[1]=packet_tick>>8;packet[2]=kind;packet[3]=length;
    put32(packet+4,state.sequence++);
    memset(packet+8+length,0,24-length);
    SpiRamWriteFrom(1,(u16)state.head*512+32+(u16)state.records*32,packet,32);
    length=0;if(++state.records==15)seal();
    return;
dropped:
    if(kind==DUMP_RX||kind==DUMP_TX){
        u32 n=state.dropped+length;state.dropped=n>=state.dropped?n:~(u32)0;
        n=state.gap_pending+length;state.gap_pending=n>=state.gap_pending?n:~(u32)0;
    }
    length=0;
}
void SerialDumpByte(u8 type,u8 value){
    if(!state.active)return;
    if(type!=kind||length==24)record();
    if(!length){kind=type;packet_tick=ticks();}
    packet[8+length++]=value;
    if(length==24)record();
}
void SerialDumpEvent(u8 type,const void* data,u8 n){
    if(!state.active)return;
    record();kind=type;packet_tick=ticks();if(n>24)n=24;
    memcpy(packet+8,data,n);length=n;record();
}
void SerialDumpBaud(u32 baud){SerialDumpEvent(DUMP_BAUD,&baud,4);faults=0;}
static void __attribute__((noinline)) fault_changed(u8 flags){
    u8 added=flags&~faults;faults=flags;
    if(state.active)state.uart_faults|=flags;
    if(added)SerialDumpEvent(DUMP_UART_FAULT,&added,1);
}
/* EspUartGet calls this for every byte and every empty poll. Keep the
 * unchanged case frameless: a function using the shared call prologue waits
 * for an HSYNC window (VideoSyncFence), which capped UART reads near 5 KiB/s. */
void SerialDumpFault(u8 flags){
    if(flags==faults && !(state.active && (flags&~state.uart_faults)))return;
    fault_changed(flags);
}
#if SERIAL_DUMP_RING_ONLY
static u8 flush_one(void){return 0;}
#else
static void frame(u8 records,u8 flags){
    memset(sector,0,32);memcpy_P(sector,PSTR("UZSDMP01"),8);
    put32(sector+8,state.session);put32(sector+12,state.next);put32(sector+16,UNTOOL_BUILD);
    sector[20]=records;sector[22]=flags;sector[23]=state.uart_faults;put32(sector+24,state.dropped);
    memset(sector+32+(u16)records*32,0,480-(u16)records*32);
    u32 c=crc_add(~(u32)0,sector,28);c=crc_add(c,sector+32,480);put32(sector+28,~c);
}
static u8 flush_one(void){
    if(state.tail==state.head)return 0;
    /* Detect a removed/replaced card or overwritten log before raw writes.
     * Never change Petit FatFs's firmware/update file or its seek position. */
    if(!SerialDumpReadSector(state.start,sector,32)||memcmp_P(sector,PSTR("UZSDMP01"),8)||
       get32(sector+8)!=state.session||get32(sector+12)!=0)goto failed;
    if(state.next>=state.limit){state.error=DUMP_ERROR_FULL;state.active=0;checkpoint();return 0;}
    SpiRamReadInto(1,(u16)state.tail*512,sector,512);
    u8 count=sector[20];if(!count||count>15)goto failed;
    u8 data_frame=0;
    for(u8 n=0;n<count;n++)if(sector[32+(u16)n*32+2]==DUMP_RX||sector[32+(u16)n*32+2]==DUMP_TX)data_frame=1;
    frame(count,state.next+1==state.limit?DUMP_ERROR_FULL:0);
    u16 start=ticks();
    if(!SerialDumpWriteSector(state.start+state.next,sector))goto failed;
    state.next++;state.tail=(state.tail+1)%DUMP_RING_SECTORS;
    if(state.next==state.limit){state.error=DUMP_ERROR_FULL;state.active=0;}
    else{
        u16 elapsed=ticks()-start;
        if(elapsed&&data_frame)SerialDumpEvent(DUMP_SD_DELAY,&elapsed,2);
    }
    checkpoint();return 1;
failed:
    state.error=DUMP_ERROR_IO;state.active=0;checkpoint();return 0;
}
#endif
void SerialDumpPoll(void){
    if(!state.active||busy||!SerialDumpUartIdle())return;
    u8 idle=(length||state.records)&&(u16)(ticks()-packet_tick)>=60;
    if(state.head==state.tail&&!idle)return;
    busy=1;
    record();
    if(state.head==state.tail&&idle)seal();
    if(state.head!=state.tail)flush_one();
    busy=0;
}
void SerialDumpFlush(void){
    if(!state.active||busy)return;
    busy=1;record();seal();
    while(state.active&&state.tail!=state.head)if(!flush_one())break;
    /* SD-delay records produced by this final flush stay in RAM until the
     * next poll/handoff. They must not generate an endless flush loop. */
    record();seal();busy=0;checkpoint();
}
#if SERIAL_DUMP_RING_ONLY
u8 SerialDumpStart(u32 start,u32 capacity,u16 file,u32 session){(void)start;(void)capacity;(void)file;(void)session;return 0;}
u8 SerialDumpClearFile(u32 start,u32 capacity,void (*progress)(u16,u16)){(void)start;(void)capacity;(void)progress;return 0;}
#else
u8 SerialDumpStart(u32 start,u32 capacity,u16 file,u32 session){
    if(state.active)return 0;
    memset(&state,0,sizeof(state));length=kind=faults=busy=0;
    if(!start||capacity<2||capacity>DUMP_FILE_SECTORS||start>~(u32)0-capacity||!file||file>9999||!session)return 0;
    state.start=start;state.limit=capacity;state.session=session;state.file=file;
    frame(0,0);
    if(!SerialDumpWriteSector(start,sector)){state.error=DUMP_ERROR_IO;return 0;}
    state.next=1;state.active=1;SerialDumpEvent(DUMP_START,&file,2);checkpoint();return 1;
}
u8 SerialDumpClearFile(u32 start,u32 capacity,void (*progress)(u16,u16)){
    if(state.active||!start||capacity>DUMP_FILE_SECTORS||start>~(u32)0-capacity)return 0;
    /* f_expand leaves allocation contents undefined. Clear them before a log
     * becomes shareable, including after an interrupted capture. */
    memset(sector,0,512);
    for(u32 n=0;n<capacity;n++){
        if(!SerialDumpWriteSector(start+n,sector))return 0;
        if(progress&&(!(n&31)||n+1==capacity))progress(n+1,capacity);
    }
    return 1;
}
#endif
void SerialDumpSave(u8 action){
    if(!state.active){if(state.error)checkpoint();return;}
    EspUartFlushRx();SerialDumpFlush();SerialDumpEvent(DUMP_HANDOFF,&action,1);SerialDumpFlush();checkpoint();
}
void SerialDumpResume(u8 valid){
    memset(&state,0,sizeof(state));length=kind=faults=busy=0;
    if(!valid){SpiRamWriteU8(1,DUMP_STATE_ADDR,0);return;}
    u8 h[8];SpiRamReadInto(1,DUMP_STATE_ADDR,h,8);
    if(memcmp_P(h,PSTR("UZS1"),4))return;
    SpiRamReadInto(1,DUMP_STATE_ADDR+8,&state,sizeof(state));
    if(get32(h+4)!=~crc_add(~(u32)0,(const u8*)&state,sizeof(state))||state.active>1||state.head>=DUMP_RING_SECTORS||state.tail>=DUMP_RING_SECTORS||state.records>14||(state.active&&state.records)||
       !state.start||state.limit<2||state.limit>DUMP_FILE_SECTORS||!state.next||state.next>state.limit||state.start>~(u32)0-state.limit||!state.file||state.file>9999||!state.session){
        memset(&state,0,sizeof(state));state.error=DUMP_ERROR_STATE;return;
    }
    if(state.active){
#if !SERIAL_DUMP_RING_ONLY
        if(!EspSdMount()){state.active=0;state.error=DUMP_ERROR_IO;return;}
#endif
        u8 enter=0;SerialDumpEvent(DUMP_HANDOFF,&enter,1);
    }
}
void SerialDumpStop(void){
    if(state.active){u8 end=1;SerialDumpEvent(DUMP_END,&end,1);SerialDumpFlush();}
    state.active=0;checkpoint();
}
u8 SerialDumpRamInit(void){return state.active?1:SpiRamInit();}

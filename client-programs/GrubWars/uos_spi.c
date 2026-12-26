#include <stdint.h>
#include <spiram.h>
#include "uos_spi.h"
#include "uos_audio.h"

volatile uint8_t uos_spi_video_request;
volatile uint8_t uos_spi_video_active;
volatile uint8_t uos_spi_busy;
volatile uint8_t uos_spi_faults;
volatile uint16_t uos_spi_transactions;
volatile uint16_t uos_spi_yields;

void UosSpiInit(void){
    uos_spi_video_request=0;
    uos_spi_video_active=0;
    uos_spi_busy=0;
    uos_spi_faults=0;
    uos_spi_transactions=0;
    uos_spi_yields=0;
}

uint8_t UosSpiCanStart(void){
    return (uint8_t)(!uos_spi_video_request && !uos_spi_video_active && !uos_spi_busy);
}

void UosSpiWaitSafe(void){
    while(uos_spi_video_request || uos_spi_video_active){
        /* Active video executes inside the interrupt and foreground resumes
         * only after it has released the bus. */
    }
    /* Always service the 15.7 kHz audio bank immediately after VBlank resumes
     * so audio never slows down or stutters during heavy SPI bursts! */
    UosAudioService();
}

static uint8_t try_read_atomic(uint8_t bank,uint16_t addr,void *dst,uint16_t len){
    if(!len) return 1;
    if(len>UOS_SPI_ATOMIC_MAX || !UosSpiCanStart()) return 0;
    uos_spi_busy=1;
    ++uos_spi_transactions;
    SpiRamReadInto(bank,addr,dst,len);
    uos_spi_busy=0;
    return 1;
}

static uint8_t try_write_atomic(uint8_t bank,uint16_t addr,const void *src,uint16_t len){
    if(!len) return 1;
    if(len>UOS_SPI_ATOMIC_MAX || !UosSpiCanStart()) return 0;
    uos_spi_busy=1;
    ++uos_spi_transactions;
    SpiRamWriteFrom(bank,addr,(void *)src,len);
    uos_spi_busy=0;
    return 1;
}

uint8_t UosSpiTryRead(uint8_t bank,uint16_t addr,void *dst,uint16_t len){
    return try_read_atomic(bank,addr,dst,len);
}
uint8_t UosSpiTryWrite(uint8_t bank,uint16_t addr,const void *src,uint16_t len){
    return try_write_atomic(bank,addr,src,len);
}

void UosSpiRead(uint8_t bank,uint16_t addr,void *dst,uint16_t len){
    uint8_t *p=(uint8_t *)dst;
    while(len){
        uint16_t n=len>UOS_SPI_CHUNK_BYTES?UOS_SPI_CHUNK_BYTES:len;
        UosSpiWaitSafe();
        while(!try_read_atomic(bank,addr,p,n)) UosSpiWaitSafe();
        { uint16_t next=(uint16_t)(addr+n); if(next<addr) ++bank; addr=next; }
        p+=n; len=(uint16_t)(len-n);
        if(uos_spi_video_request){ ++uos_spi_yields; UosSpiWaitSafe(); }
    }
}

void UosSpiWrite(uint8_t bank,uint16_t addr,const void *src,uint16_t len){
    const uint8_t *p=(const uint8_t *)src;
    while(len){
        uint16_t n=len>UOS_SPI_CHUNK_BYTES?UOS_SPI_CHUNK_BYTES:len;
        UosSpiWaitSafe();
        while(!try_write_atomic(bank,addr,p,n)) UosSpiWaitSafe();
        { uint16_t next=(uint16_t)(addr+n); if(next<addr) ++bank; addr=next; }
        p+=n; len=(uint16_t)(len-n);
        if(uos_spi_video_request){ ++uos_spi_yields; UosSpiWaitSafe(); }
    }
}

static void reader_open(UosSpiSeqReader *r){
    UosSpiWaitSafe();
    while(!UosSpiCanStart()) UosSpiWaitSafe();
    uos_spi_busy=1;
    ++uos_spi_transactions;
    SpiRamSeqReadStart(r->bank,r->addr);
    r->open=1;
    r->chunk_left=UOS_SPI_CHUNK_BYTES;
}
void UosSpiSeqReaderInit(UosSpiSeqReader *r,uint8_t bank,uint16_t addr){
    r->bank=bank; r->addr=addr; r->open=0; r->chunk_left=0;
}
uint8_t UosSpiSeqReaderU8(UosSpiSeqReader *r){
    uint8_t v;
    if(!r->open) reader_open(r);
    v=SpiRamSeqReadU8();
    ++r->addr;
    if(!r->addr) ++r->bank;
    if(r->chunk_left) --r->chunk_left;
    if(!r->chunk_left || uos_spi_video_request){
        SpiRamSeqReadEnd();
        r->open=0;
        uos_spi_busy=0;
        if(uos_spi_video_request){ ++uos_spi_yields; UosSpiWaitSafe(); }
    }
    return v;
}
void UosSpiSeqReaderEnd(UosSpiSeqReader *r){
    if(r->open){ SpiRamSeqReadEnd(); r->open=0; uos_spi_busy=0; }
}

static void writer_open(UosSpiSeqWriter *w){
    UosSpiWaitSafe();
    while(!UosSpiCanStart()) UosSpiWaitSafe();
    uos_spi_busy=1;
    ++uos_spi_transactions;
    SpiRamSeqWriteStart(w->bank,w->addr);
    w->open=1;
    w->chunk_left=UOS_SPI_CHUNK_BYTES;
}
void UosSpiSeqWriterInit(UosSpiSeqWriter *w,uint8_t bank,uint16_t addr){
    w->bank=bank; w->addr=addr; w->open=0; w->chunk_left=0;
}
void UosSpiSeqWriterBytes(UosSpiSeqWriter *w,const uint8_t *src,uint16_t len){
    while(len--){
        if(!w->open) writer_open(w);
        SpiRamSeqWriteU8(*src++);
        ++w->addr;
        if(!w->addr) ++w->bank;
        if(w->chunk_left) --w->chunk_left;
        if(!w->chunk_left || uos_spi_video_request){
            SpiRamSeqWriteEnd(); w->open=0; uos_spi_busy=0;
            if(uos_spi_video_request){ ++uos_spi_yields; UosSpiWaitSafe(); }
        }
    }
}
void UosSpiSeqWriterEnd(UosSpiSeqWriter *w){
    if(w->open){ SpiRamSeqWriteEnd(); w->open=0; uos_spi_busy=0; }
}

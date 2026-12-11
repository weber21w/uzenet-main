#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define UR_RADIO_DYNAMIC_LAYOUT
#include "../radio_jitter_layout.h"
uint32_t ur_radio_ram_bytes=131072UL;
static uint32_t jitter_head,jitter_count,write_at;
static uint8_t ram[131072];
static uint8_t selected;
static void service_audio_bank(void){assert(!selected);}
static void SpiRamSeqWriteStart(uint8_t bank,uint16_t offset){assert(!selected);selected=1;write_at=((uint32_t)bank<<16)|offset;}
static void SpiRamSeqWriteU8(uint8_t value){assert(selected && write_at<UR_RADIO_JITTER_BYTES);ram[write_at++]=value;}
static void SpiRamSeqWriteEnd(void){assert(selected);selected=0;}
void RadioSpiWritePcm(const uint8_t *source,uint8_t count,uint8_t repeat)
{
    while(count--){SpiRamSeqWriteU8(*source);if(repeat)SpiRamSeqWriteU8(*source);++source;}
}
#include "../radio_pcm_sink.h"
int main(void)
{
    const uint32_t starts[]={0,1,65504,65505,65534,65535,65536,119648,119649,119678,119679};
    for(unsigned direct=0;direct<2;++direct)
    for(unsigned repeat=0;repeat<2;++repeat)
    for(unsigned j=0;j<sizeof(starts)/sizeof(starts[0]);++j)
    for(unsigned n=1;n<=240;++n){
        memset(ram,0xa5,sizeof(ram));jitter_head=starts[j];jitter_count=0;
        if(direct){
            uint8_t samples[240];for(unsigned i=0;i<n;++i)samples[i]=(uint8_t)(i*13+7);
            spi_write_samples(samples,(uint8_t)n,(uint8_t)repeat);
        }else{
            spi_sink_t sink={{0},0,(uint8_t)repeat};
            for(unsigned i=0;i<n;++i)spi_sample_sink(&sink,(uint8_t)(i*13+7));
            if(sink.count)spi_flush_samples(&sink);
        }
        /* Native47 always writes one PCM byte per sample, including calls
         * through the retained sink ABI's historical repeat argument. */
        uint32_t ticks=n,at=starts[j];
        assert(jitter_count==ticks && jitter_head==(at+ticks)%UR_RADIO_JITTER_BYTES && !selected);
        for(unsigned i=0;i<n;++i){
            assert(ram[at]==(uint8_t)(i*13+7));at=(at+1)%UR_RADIO_JITTER_BYTES;
        }
        assert(ram[at]==0xa5);assert(ram[UR_RADIO_JITTER_BYTES]==0xa5);
    }
    /* Consecutive blocks preserve the native timeline across ring wrap. */
    jitter_head=UR_RADIO_JITTER_BYTES-3;jitter_count=0;
    spi_sink_t high={{0},0,0},low={{0},0,1};
    spi_sample_sink(&high,10);spi_flush_samples(&high);
    spi_sample_sink(&low,20);spi_sample_sink(&low,30);spi_flush_samples(&low);
    assert(jitter_count==3 && jitter_head==0);
    assert(ram[UR_RADIO_JITTER_BYTES-3]==10 && ram[UR_RADIO_JITTER_BYTES-2]==20 && ram[UR_RADIO_JITTER_BYTES-1]==30);
    puts("PASS: native47 PCM blocks, retained sink ABI, all packet lengths, bank/ring boundaries and canaries");
}

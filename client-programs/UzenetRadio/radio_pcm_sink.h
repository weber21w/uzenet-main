#ifndef RADIO_PCM_SINK_H
#define RADIO_PCM_SINK_H
/* Batch decoded samples so SPI setup/state checks are paid per small block,
 * rather than for every DAC tick. Low-rate samples are duplicated by the
 * assembly writer; rate boundaries therefore stay on the PCM timeline. */
void RadioSpiWritePcm(const uint8_t *samples,uint8_t count,uint8_t repeat);
typedef struct { uint8_t samples[16], count, repeat; } spi_sink_t;

static void spi_write_samples(const uint8_t *source,uint8_t remaining,uint8_t repeat)
{
    repeat=0u;
    while(remaining){
        uint32_t boundary=(jitter_head & 0xffff0000UL)+UR_RADIO_SPI_BANK_BYTES;
        if(boundary>UR_RADIO_JITTER_BYTES)boundary=UR_RADIO_JITTER_BYTES;
        uint32_t left=boundary-jitter_head;
        uint8_t count=remaining;
        if((uint16_t)count*(repeat+1u)>left)count=(uint8_t)(left>>repeat);
        if(!count){
            /* An odd high-rate tail may leave just one byte before a bank or
             * ring boundary. Split this one duplicated low-rate sample. */
            for(uint8_t i=0;i<2u;++i){
                SpiRamSeqWriteStart(ur_radio_spi_bank(jitter_head),ur_radio_spi_offset(jitter_head));
                SpiRamSeqWriteU8(*source);
                SpiRamSeqWriteEnd();
                if(++jitter_head==UR_RADIO_JITTER_BYTES)jitter_head=0u;
            }
            jitter_count+=2u;
            ++source;--remaining;
        }else{
            SpiRamSeqWriteStart(ur_radio_spi_bank(jitter_head),ur_radio_spi_offset(jitter_head));
            RadioSpiWritePcm(source,count,repeat);
            SpiRamSeqWriteEnd();
            uint16_t ticks=(uint16_t)count*(repeat+1u);
            jitter_head+=ticks;jitter_count+=ticks;
            if(jitter_head==UR_RADIO_JITTER_BYTES)jitter_head=0u;
            source+=count;remaining-=count;
        }
    }
    service_audio_bank();
}
static void spi_flush_samples(spi_sink_t *s)
{
    spi_write_samples(s->samples,s->count,s->repeat);
    s->count=0u;
}
static inline __attribute__((always_inline)) void spi_sample_sink(void *opaque,uint8_t sample)
{
    spi_sink_t *s=(spi_sink_t *)opaque;
    s->samples[s->count++]=sample;
    if(s->count==sizeof(s->samples))spi_flush_samples(s);
}
#endif

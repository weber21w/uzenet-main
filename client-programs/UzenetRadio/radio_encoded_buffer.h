#ifndef RADIO_ENCODED_BUFFER_H
#define RADIO_ENCODED_BUFFER_H

/* Native47's full 240-sample frames cost at most 128 stored bytes, including
 * the length byte. Keep the transport's existing decoded-sample credit, but
 * reserve every in-flight frame at that worst-case size. Neither ISR nor
 * decoder consumes from the producer's partially written record. */
#define RADIO_ENCODED_SAMPLES 240u
#define RADIO_ENCODED_MAX_RECORD 128u
enum { RADIO_ENCODED_OK, RADIO_ENCODED_FORMAT, RADIO_ENCODED_CRC,
       RADIO_ENCODED_FULL };

void RadioSpiWritePcm(const uint8_t *,uint8_t,uint8_t);
const uint8_t *RadioDecode4Ram(const uint8_t *,uint8_t,uint8_t *,uint8_t *);
const uint8_t *RadioDecodeLowRam(const uint8_t *,uint8_t,uint8_t *,uint8_t *);

static uint8_t encoded_state[8],encoded_remaining,encoded_length;
static uint8_t encoded_packet[127];
static const uint8_t *encoded_packed;

static void radio_encoded_reset(void)
{
    encoded_remaining=0u;
}

static uint32_t radio_encoded_free(void)
{
    /* One byte stays unused, so equal pointers mean an empty ring. The
     * partially decoded front record remains occupied until its last sample. */
    return jitter_head>=jitter_tail ?
        UR_RADIO_JITTER_BYTES-(jitter_head-jitter_tail)-1u :
        jitter_tail-jitter_head-1u;
}

static uint32_t radio_encoded_capacity(void)
{
    uint32_t capacity=jitter_count+(radio_encoded_free()/RADIO_ENCODED_MAX_RECORD)*
        RADIO_ENCODED_SAMPLES;
    /* The existing service accepts at most 4M decoded samples of credit,
     * even when a larger chip could retain more compressed audio. */
    return capacity>UR_RADIO_MAX_RAM_BYTES?UR_RADIO_MAX_RAM_BYTES:capacity;
}

static void radio_encoded_write_bytes(const uint8_t *p,uint8_t n)
{
    while(n){
        uint8_t chunk=(uint8_t)ur_radio_jitter_chunk(jitter_head,n);
        SpiRamSeqWriteStart(ur_radio_spi_bank(jitter_head),ur_radio_spi_offset(jitter_head));
        /* This is the existing hardware-qualified 21-cycle writer. */
        RadioSpiWritePcm(p,chunk,0u);
        SpiRamSeqWriteEnd();
        jitter_head=ur_radio_jitter_advance(jitter_head,chunk);
        p+=chunk;n-=chunk;
    }
}

static uint8_t __attribute__((noinline)) radio_encoded_validate(const uint8_t *p,uint8_t n)
{
    if(n<8u || p[0]!='A' || p[1]!=RADIO_ENCODED_SAMPLES ||
       p[2]<0x41u || p[2]>0x44u || p[4]<2u || p[4]>127u ||
       n!=7u+30u*(p[2]&15u))return RADIO_ENCODED_FORMAT;
    return ur_audio47_crc(p,n-2u)==((uint16_t)p[n-2u]|((uint16_t)p[n-1u]<<8)) ?
        RADIO_ENCODED_OK : RADIO_ENCODED_CRC;
}

static uint8_t radio_encoded_store(const uint8_t *p,uint8_t n)
{
    uint8_t result=radio_encoded_validate(p,n);
    if(result!=RADIO_ENCODED_OK)return result;
    if(radio_encoded_free()<(uint16_t)n+1u)return RADIO_ENCODED_FULL;
    radio_encoded_write_bytes(&n,1u);
    radio_encoded_write_bytes(p,n);
    jitter_count+=RADIO_ENCODED_SAMPLES;
    return RADIO_ENCODED_OK;
}

static uint8_t radio_encoded_load(void)
{
    encoded_length=SpiRamReadU8(ur_radio_spi_bank(jitter_tail),ur_radio_spi_offset(jitter_tail));
    if(encoded_length<8u || encoded_length>=RADIO_ENCODED_MAX_RECORD)return 0u;
    uint32_t pos=ur_radio_jitter_advance(jitter_tail,1u);
    uint8_t left=encoded_length,*dst=encoded_packet;
    while(left){
        uint8_t chunk=(uint8_t)ur_radio_jitter_chunk(pos,left);
        SpiRamReadInto(ur_radio_spi_bank(pos),ur_radio_spi_offset(pos),dst,chunk);
        pos=ur_radio_jitter_advance(pos,chunk);left-=chunk;dst+=chunk;
    }
    if(radio_encoded_validate(encoded_packet,encoded_length)!=RADIO_ENCODED_OK)return 0u;
    encoded_state[0]=encoded_packet[3];encoded_state[1]=encoded_packet[4];
    encoded_state[2]=encoded_state[3]=encoded_state[4]=0u;
    encoded_state[5]=encoded_packet[2]&15u;encoded_state[6]=encoded_state[7]=0u;
    encoded_remaining=RADIO_ENCODED_SAMPLES;
    encoded_packed=encoded_packet+5u;
    return 1u;
}

static uint8_t radio_encoded_read_samples(uint8_t *dst,uint16_t wanted)
{
    if(wanted>jitter_count)return 0u;
    while(wanted){
        if(!encoded_remaining && !radio_encoded_load()){
            /* Do not decode corrupted SPI data into loud PWM noise. The
             * caller silences the entire destination bank on failure. */
            jitter_head=jitter_tail=jitter_count=0u;
            radio_encoded_reset();
            return 0u;
        }
        uint8_t bits=encoded_state[5],n=encoded_remaining;
        if(n>wanted)n=(uint8_t)wanted;
        encoded_packed=bits==4u ? RadioDecode4Ram(encoded_packed,n,encoded_state,dst) :
                                RadioDecodeLowRam(encoded_packed,n,encoded_state,dst);
        encoded_remaining-=n;jitter_count-=n;spectrum_played+=n;
        dst+=n;wanted-=n;
        if(!encoded_remaining)
            jitter_tail=ur_radio_jitter_advance(jitter_tail,(uint16_t)encoded_length+1u);
    }
    return 1u;
}
#endif

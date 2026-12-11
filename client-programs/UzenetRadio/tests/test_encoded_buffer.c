/* Actual FIFO/credit implementation with an independent packet decoder and
 * a byte-addressed SPI model. AVR assembly parity is tested separately. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../radio_jitter_layout.h"
#include "../radio_client_protocol.h"
#include "uzenet-radio-protocol.h"
#include "../../../uzenet-common/uzenet-radio-pcm.h"

static uint8_t ram[UR_RADIO_JITTER_BYTES];
static uint32_t jitter_head,jitter_tail,jitter_count,spectrum_played,spi;
static void SpiRamSeqWriteStart(uint8_t bank,uint16_t at){spi=((uint32_t)bank<<16)|at;}
static void SpiRamSeqWriteEnd(void){}
static void SpiRamReadInto(uint8_t bank,uint16_t at,uint8_t *dst,uint16_t n){uint32_t a=((uint32_t)bank<<16)|at;assert(a+n<=sizeof ram);memcpy(dst,ram+a,n);}
static uint8_t SpiRamReadU8(uint8_t bank,uint16_t at){uint32_t a=((uint32_t)bank<<16)|at;assert(a<sizeof ram);return ram[a];}
void RadioSpiWritePcm(const uint8_t *p,uint8_t n,uint8_t repeat){assert(!repeat && spi+n<=sizeof ram);memcpy(ram+spi,p,n);spi+=n;}
#include "../radio_encoded_buffer.h"

static uint8_t reference[240];
static unsigned ref_at;
static void collect(void *unused,uint8_t sample){(void)unused;assert(ref_at<240);reference[ref_at++]=sample;}
static const uint8_t *mock_decode(const uint8_t *packed,uint8_t n,uint8_t *state,uint8_t *dst)
{
    if(encoded_remaining==240u){
        uint8_t p[127];
        for(unsigned i=0;i<encoded_length;++i)p[i]=ram[(jitter_tail+1u+i)%sizeof ram];
        ref_at=0;
        assert(ur_decode_audio_packet(p,encoded_length,collect,NULL,NULL)==240u && ref_at==240u);
    }
    memcpy(dst,reference+240u-encoded_remaining,n);
    unsigned used=((unsigned)n*state[5]+7u-state[7])/8u;
    assert(packed+used<=encoded_packet+encoded_length-2u);
    state[7]=(uint8_t)(state[7]+used*8u-n*state[5]);return packed+used;
}
const uint8_t *RadioDecode4Ram(const uint8_t *p,uint8_t n,uint8_t *state,uint8_t *dst){assert(state[5]==4);return mock_decode(p,n,state,dst);}
const uint8_t *RadioDecodeLowRam(const uint8_t *p,uint8_t n,uint8_t *state,uint8_t *dst){assert(state[5]>=1 && state[5]<=3);return mock_decode(p,n,state,dst);}

static uint32_t rng=0x815703u;
static uint32_t random32(void){rng=rng*1664525u+1013904223u;return rng;}
static unsigned packet(uint8_t bits,uint8_t *p)
{
    uint8_t pcm[240];static uzenet_radio_adpcm_state_t enc={128,2};
    for(unsigned i=0;i<240;++i)pcm[i]=(uint8_t)(random32()>>24);
    unsigned n=(unsigned)uzenet_radio_adpcm_encode_packet(&enc,0x40u|bits,pcm,240,p,144);
    assert(n==7u+30u*bits);return n;
}
static void reset(uint32_t position)
{
    memset(ram,0,sizeof ram);jitter_head=jitter_tail=position;
    jitter_count=spectrum_played=0;radio_encoded_reset();
}

typedef struct {uint8_t bytes[144],pcm[240],len;} pending_t;
static pending_t pending[1024];
static uint8_t expected[1048576];
static void randomized_credit(uint32_t position)
{
    reset(position);unsigned ph=0,pt=0,eh=0,et=0;
    uint32_t sent=UINT32_MAX-12000u,ack=sent,reported_ack=sent;
    uint32_t reported=0,capacity=radio_encoded_capacity();
    uint32_t consumed=0,received=0;
    for(unsigned step=0;step<45000;++step){
        /* Real sample credit with delayed reports and arbitrary future depths.
         * Every reservation must still fit when it actually reaches SPI RAM. */
        uint32_t occupied=reported+(uint32_t)(sent-reported_ack);
        uint32_t ceiling=capacity-capacity/32u;
        if((random32()&3u) && occupied<=ceiling && 240u<=ceiling-occupied){
            assert((ph+1u)%1024u!=pt);pending_t *p=&pending[ph];
            p->len=(uint8_t)packet(1u+(random32()&3u),p->bytes);
            assert(uzenet_radio_adpcm_decode_packet(p->bytes,p->len,p->pcm,240,NULL,NULL)==240u);
            ph=(ph+1u)%1024u;sent+=240u;
        }
        if(ph!=pt && (random32()&3u)){
            pending_t *p=&pending[pt];
            assert(radio_encoded_store(p->bytes,p->len)==RADIO_ENCODED_OK);
            for(unsigned i=0;i<240;++i){assert((eh+1u)%sizeof expected!=et);expected[eh]=p->pcm[i];eh=(eh+1u)%sizeof expected;}
            pt=(pt+1u)%1024u;ack+=240u;received+=240u;
        }
        uint16_t count=(uint16_t)(1u+(random32()%264u));
        if(jitter_count>=count && (random32()&3u)){
            uint8_t out[264];assert(radio_encoded_read_samples(out,count));
            for(unsigned i=0;i<count;++i){assert(et!=eh && out[i]==expected[et]);et=(et+1u)%sizeof expected;}
            consumed+=count;
        }
        if(!(random32()&7u)){
            reported=jitter_count;capacity=radio_encoded_capacity();reported_ack=ack;
        }
        assert(jitter_head<sizeof ram && jitter_tail<sizeof ram);
        assert(jitter_count==received-consumed);
    }
    assert(consumed>1000000u);
}

int main(void)
{
    uint8_t p[144],out[264];
    for(uint8_t bits=1;bits<=4;++bits){
        reset(0);unsigned n=packet(bits,p),count=0;
        while(radio_encoded_free()>=n+1u){assert(radio_encoded_store(p,n)==RADIO_ENCODED_OK);++count;}
        assert(radio_encoded_store(p,n)==RADIO_ENCODED_FULL);
        assert(jitter_count==count*240u && jitter_count>=229920u);
        printf("%u-bit maximum retained PCM samples: %lu\n",bits,(unsigned long)jitter_count);
    }
    reset(0);unsigned n=packet(4,p);p[n-1]^=1;
    assert(radio_encoded_store(p,n)==RADIO_ENCODED_CRC && !jitter_count);
    p[n-1]^=1;p[1]=239;
    assert(radio_encoded_store(p,n)==RADIO_ENCODED_FORMAT && !jitter_count);
    n=packet(4,p);assert(radio_encoded_store(p,n)==RADIO_ENCODED_OK);
    ram[10]^=1;assert(!radio_encoded_read_samples(out,120));assert(!jitter_count);
    /* Both kinds of address boundary can occur inside header/data/CRC. */
    const uint32_t positions[]={0,65534u,65531u,UR_RADIO_JITTER_BYTES-2u,UR_RADIO_JITTER_BYTES-31u};
    for(unsigned i=0;i<sizeof positions/sizeof *positions;++i)randomized_credit(positions[i]);
    puts("PASS: actual encoded FIFO, all depths, partial banks, CRC damage, full capacity, delayed/wrapped credit, 64KiB and ring boundaries");
}

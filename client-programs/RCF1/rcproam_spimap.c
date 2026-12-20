/* Pass224 foreground SPI-RAM map access (see rcproam_spimap.h). */
#include <avr/io.h>
#include <defines.h>
#include "rcproam_spimap.h"
#include "rcp_tracks.h"

extern volatile uint8_t sync_phase;                     /* kernel: 1 = HSync */
extern volatile uint8_t spiram_adpcm_spi_transaction_open;

uint16_t rcp_spi_wait_loops;

/* Clock budget for one run: gate exit + CS + READ + 3 address bytes + n data
 * bytes, each ~25 clocks with the inlined transfer (16 shift + poll + store
 * + loop). Pass225: the old 140+24n under-counted a non-inlined xfer() call
 * (~38 clocks/byte); a 16-byte window read then ran into the HSync ISR and
 * its last byte came back as the mixer's SPDR. Budget with margin. */
#define RCP_SPI_FIXED   200u
#define RCP_SPI_PERBYTE 32u
/* Pipelined reads take at most 24 clocks per byte at the configured SPI
 * rate. Keep two extra clocks per byte and the existing fixed gate margin. */
#define RCP_SPI_READ_PERBYTE 26u
/* The HSync ISR is pending for a few clocks after the compare; never start
 * a transaction there. */
#define RCP_SPI_MIN_TCNT 48u

void RcpWaitHsyncWindow(uint16_t need){
    /* Pass225: race-free. The flags and Timer1 are sampled between two
     * Timer1 reads; if the HSync ISR ran in between (it can open an audio
     * READ, setting transaction_open, after the flag was read as 0), the
     * second read has wrapped or jumped and the sample is discarded. The
     * Pass224 gate read the flag before Timer1 and could start a map read
     * inside an open audio transaction (broke the music stream).
     * Pass226: also require the full-line Timer1 period (see below). */
    for(;;){
        uint16_t t1=TCNT1;
        /* OCR1A check: the last post-equalizing pulse sets sync_phase=1
         * while Timer1 still runs at the double VSync rate (OCR1A =
         * HDRIVE_CL_TWICE) until the next ISR restores it, so for that
         * half line the HSync interrupt comes ~910 clocks early. */
        uint8_t ok=(uint8_t)(sync_phase && !spiram_adpcm_spi_transaction_open &&
                             OCR1A==HDRIVE_CL);
        uint16_t t2=TCNT1;
        if(ok && t1>=RCP_SPI_MIN_TCNT && t2>=t1 && (uint16_t)(t2-t1)<64u &&
           t2<HDRIVE_CL && (uint16_t)(HDRIVE_CL-t2)>need) return;
        rcp_spi_wait_loops++;
    }
}

static inline __attribute__((always_inline)) uint8_t xfer(uint8_t v){
    SPDR=v;
    while(!(SPSR&_BV(SPIF))){}
    return SPDR;
}

static void read_run(uint8_t bank,uint16_t a,uint8_t n,uint8_t *dst){
    RcpWaitHsyncWindow((uint16_t)(RCP_SPI_FIXED+(uint16_t)n*RCP_SPI_READ_PERBYTE));
    (void)SPSR; (void)SPDR;          /* drop a stale SPIF left by the mixer */
    PORTA&=(uint8_t)~_BV(PA4);
    xfer(0x03u);
    xfer(bank);
    xfer((uint8_t)(a>>8));
    xfer((uint8_t)a);
    if(n){
        /* Start the next transfer before storing the completed byte. Polling
         * still observes SPIF; no fixed-delay assumption replaces it. */
        __asm__ volatile(
            "out %[data],%[dummy]\n"
            "1: in __tmp_reg__,%[status]\n"
            "sbrs __tmp_reg__,7\n"
            "rjmp 1b\n"
            "in __tmp_reg__,%[data]\n"
            "dec %[count]\n"
            "breq 2f\n"
            "out %[data],%[dummy]\n"
            "st %a[dest]+,__tmp_reg__\n"
            "rjmp 1b\n"
            "2: st %a[dest]+,__tmp_reg__\n"
            : [count] "+&r" (n), [dest] "+&e" (dst)
            : [data] "I" (_SFR_IO_ADDR(SPDR)),
              [status] "I" (_SFR_IO_ADDR(SPSR)), [dummy] "r" ((uint8_t)0xffu)
            : "r0", "cc", "memory");
    }
    PORTA|=_BV(PA4);
}

static void write_run(uint8_t bank,uint16_t a,uint8_t n,const uint8_t *src){
    RcpWaitHsyncWindow((uint16_t)(RCP_SPI_FIXED+(uint16_t)n*RCP_SPI_PERBYTE));
    (void)SPSR; (void)SPDR;
    PORTA&=(uint8_t)~_BV(PA4);
    xfer(0x02u);
    xfer(bank);
    xfer((uint8_t)(a>>8));
    xfer((uint8_t)a);
    while(n--) xfer(*src++);
    PORTA|=_BV(PA4);
}

/* Pass232: general gated SPI RAM access, split into short runs so each fits
 * one HSync window (runs never cross a 64 KiB bank). */
#define RCP_SPI_RUN 16u
void RcpSpiRead(uint32_t addr,uint16_t n,uint8_t *dst){
    while(n){
        uint8_t k=(uint8_t)(n>RCP_SPI_RUN?RCP_SPI_RUN:n);
        uint16_t lo=(uint16_t)addr;
        if((uint16_t)(lo+k)<lo && (uint16_t)(lo+k)) k=(uint8_t)(0u-lo);
        read_run((uint8_t)(addr>>16),lo,k,dst);
        addr+=k; dst+=k; n=(uint16_t)(n-k);
    }
}
void RcpSpiWrite(uint32_t addr,uint16_t n,const uint8_t *src){
    while(n){
        uint8_t k=(uint8_t)(n>RCP_SPI_RUN?RCP_SPI_RUN:n);
        uint16_t lo=(uint16_t)addr;
        if((uint16_t)(lo+k)<lo && (uint16_t)(lo+k)) k=(uint8_t)(0u-lo);
        write_run((uint8_t)(addr>>16),lo,k,src);
        addr+=k; src+=k; n=(uint16_t)(n-k);
    }
}

void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst){
    read_run(rcp_track_bank,(uint16_t)((uint16_t)ty*RCP_MAP_W+tx),n,dst);
}
void RcpTrackRead(uint16_t address,uint8_t n,uint8_t *dst){
    read_run(rcp_track_bank,address,n,dst);
}

void RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *dst){
    /* Quad copy in the selected track's second 64 KiB bank. */
    read_run((uint8_t)(rcp_track_bank+1u),(uint16_t)(((uint16_t)oy*RCP_MAP_W+ox)<<2),16u,dst);
}

void RcpMapReadHeads(uint8_t ox,uint8_t oy,uint8_t *dst){
    read_run((uint8_t)(rcp_track_bank+1u),(uint16_t)(((uint16_t)oy*RCP_MAP_W+ox)<<2),8u,dst);
}

uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty){
    uint8_t v;
    read_run((uint8_t)(rcp_track_bank+1u),(uint16_t)(((uint16_t)ty*RCP_MAP_W+tx)<<2),1,&v);
    return v;
}

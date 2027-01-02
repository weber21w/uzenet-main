/* Display/streaming adapted from UzeSonic16. Audio paths deliberately omitted.
 * 128x128 packed 4bpp, true SPI RAM double buffering. */
#include "QbertCoproc.h"
#include "QbertDamage.h"
#include "QbertSpans.h"
#include "network/QbertNet.h"
#include "data/QbertCoprocAssets.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "platform/un_coproc_boot.h"
#define SPIRAM_CS_PORT PORTA
#define SPIRAM_CS_DDR DDRA
#define SPIRAM_CS_BIT 4
#define SD_CS_PORT PORTD
#define SD_CS_DDR DDRD
#define SD_CS_BIT 6
#define UCP_SYNC 0xA5u
#define UCP_SHORT 0xA6u
#define UCP_FLAG_NO_ACK 1u
#define UCP_FLAG_NO_CRC 4u
#define CMD_PING 1u
#define CMD_ARENA_RESET 2u
#define CMD_ARENA_LOAD 3u
#define CMD_SET_BAUD 0x14u
#define CMD_FB_CONFIG 0x20u
#define CMD_FB_DRAW 0x21u
#define CMD_FB_READ_LINES 0x22u
#define RSP_PONG 0x81u
#define RSP_ACK 0x82u
#define RSP_FB_LINES 0xA0u
#define FB_FMT_4BPP 3u
#define FB_PACK_RLE 1u
#define FB_PACK_DIRTY_RLE 5u
#define FB_PACK_SPAN_RLE 7u
#define FB_FLAG_KEEP_PREV 16u
#define FB_FLAG_PACK4 64u
/* The ISR owns an explicitly packed SRAM block, including both aligned LUTs. */
extern volatile u16 g_audio_rpos;
extern u8 g_pal_hi[256],g_row_io[128];
uint8_t g_jitter_base=255;
extern volatile u8 g_wr_row_ready,g_wr_row_y;
extern volatile u8 g_wr_x,g_wr_len;
extern volatile u8 g_wr_aux_ready,g_wr_consumer,g_wr_alt_y,g_wr_alt_x,g_wr_alt_len;
static u8 write_slot;
static uint8_t g_seq=1,g_fb_resync_frames;
/* Low bits: NEED=1, COPIED=2, NEW=4. Bit 3 is a known-empty front row;
 * bit 4 tracks the next image; bit 5 requests an exact emptiness check.
 * Unknown rows always take full scanout. */
extern volatile u8 g_row_status[128],g_repair_active;
extern volatile u8 g_repair_limit;
QbertSpan g_repair_spans[128];
/* Decoded payload, repair writes, replaced repair bytes, emptiness reads. */
u16 qbert_cp_transfer[4];
extern volatile u8 g_display_row,g_copy_row_ready;
extern volatile u8 g_aux_enabled,g_aux_ready,g_aux_row,g_aux_cursor;
extern u8 g_row_aux[64];
static u8 rows_planned;
static u8 rows_force;
static uint8_t cp_recv_hdr_fast(uint8_t *,uint16_t *,uint8_t *);
uint8_t qbert_cp_ready,qbert_cp_error;
uint8_t qbert_cp_rows_last;
u8 qbert_cp_decode_debug[6];
u8 qbert_cp_row_or;
u8 qbert_verify_request,qbert_verify_error;
u16 qbert_verify_bytes;
static u8 verify_mode;
static u8 history_only;
extern volatile u8 g_cp_receiving;
/* After Flush, this command buffer becomes the exact incoming span map.
 * Local background work advances simulation only; it never submits drawing. */
static union {u8 commands[192];QbertSpan incoming[128];} work;
#define ops work.commands
static uint8_t op_count;
static u8 cp_online;
static u8 cache_build;
static u16 cache_length;
/* LDI16 r1,2; LD16 r2,[0]; FB_DRAW; HALT. Data starts with its length. */
static const u16 board_program[] PROGMEM={0x2100,2,0x9200,2,0};

/* Setup and drawing share the UART with lockstep only at complete records.
 * While rendering, no next INPUT request has been issued to the module. */
static inline uint8_t spi_xfer(uint8_t b) {
    SPDR = b;
    if(UCSR0A&_BV(RXC0))QbertUartPoll();
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

void spiram_hw_init(void) {
    SD_CS_DDR  |= (1 << SD_CS_BIT);
    SD_CS_PORT |= (1 << SD_CS_BIT);

    SPIRAM_CS_DDR  |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    GPIOR0&=~1;

    DDRB  |= (1 << PB4) | (1 << PB5) | (1 << PB7);
    DDRB  &= ~(1 << PB6);
    PORTB |= (1 << PB4);

    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);

    /* Sequential mode */
    GPIOR0|=1;
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x01u); /* WRMR */
    spi_xfer(0x40u); /* Sequential */
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    GPIOR0&=~1;

    /* Clear both 8 KiB framebuffers (0x0000..0x3FFF) to color 0 (sky blue!) */
    GPIOR0|=1;
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u); /* WRITE */
    spi_xfer(0x00u);
    spi_xfer(0x00u);
    spi_xfer(0x00u);
    for (uint16_t i = 0; i < 16384u; i++) {
        spi_xfer(0x00u);
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    GPIOR0&=~1;
}

void cp_set_palette(const uint8_t pal16[16]) {
    for (uint16_t i = 0; i < 256u; i++) {
        g_pal_hi[i] = pal16[i >> 4];
    }
}

void cp_set_palette_P(const uint8_t *pal16_pgm) {
    uint8_t pal[16];
    for (uint8_t i = 0; i < 16u; i++) {
        pal[i] = pgm_read_byte(pal16_pgm + i);
    }
    cp_set_palette(pal);
}

static inline uint8_t in_safe_vblank_now(void) {
    /* Leave enough time to finish a row before the next active scanline. */
    uint8_t hi = *((volatile uint8_t *)&g_scanline + 1);
    if (hi) return 1u;
    uint8_t lo = *((volatile uint8_t *)&g_scanline);
    if(lo >= 250u || lo <= 18u)return 1;
    if(lo<26)return 0;
    extern const u8 qbert_scanline_map[] PROGMEM;
    u8 y=pgm_read_byte(qbert_scanline_map+lo-26)&127;
    if(y>121)return 0;
    /* Six entirely black source rows leave at least ten physical lines
     * free of scanout SPI traffic, enough for a complete read/write repair. */
    return (g_row_status[y]&g_row_status[y+1]&g_row_status[y+2]&g_row_status[y+3]&
        g_row_status[y+4]&g_row_status[y+5]&8)!=0;
}
static u8 in_safe_repair_now(u8 width) {
    if(width>16)return in_safe_vblank_now();
    u8 hi=*((volatile u8 *)&g_scanline+1);
    if(hi)return 1;
    u8 lo=*((volatile u8 *)&g_scanline);
    if(lo>=250 || lo<=18)return 1;
    if(lo<26)return 0;
    extern const u8 qbert_scanline_map[] PROGMEM;
    u8 y=pgm_read_byte(qbert_scanline_map+lo-26)&127;
    /* Two short SPI transactions fit comfortably inside the following
     * three black source rows, including an interrupt at either boundary. */
    return y<126 && (g_row_status[y]&g_row_status[y+1]&g_row_status[y+2]&8);
}
static u8 in_swap_vblank_now(void){
    u8 saved=SREG;cli();u16 line=g_scanline;SREG=saved;
    return line>=250 || line<=18;
}



uint8_t cp_in_safe_vblank(void) {
    return in_safe_vblank_now();
}

static inline void tx_u8(uint8_t b) {
    QbertUartQueue(b);
}



static void rx_flush(void) {
    uint8_t saved=SREG;cli();
    g_uart_rx_head = 0;
    g_uart_rx_tail = 0;
    while (UCSR0A & (1 << RXC0)) {
        uint8_t d = UDR0;
        (void)d;
    }
    SREG=saved;
}

/* ISR owns the scanline/free-space gate. Reopen it only at a new receive
 * window; the common path is a ring byte plus an inexpensive RXC test. */
static inline __attribute__((always_inline)) void PollHardwareRx(void) {
    if(UCSR0A&_BV(RXC0))QbertUartPoll();
}
static void ResumeReceive(void) {
    g_cp_receiving=1;
    if((u8)(g_uart_rx_tail-g_uart_rx_head-1)>48 && g_scanline>=16 && g_scanline<250)
        DDRA|=_BV(PA7);
    else DDRA&=~_BV(PA7);
}
static inline __attribute__((always_inline)) uint8_t fast_rx_u8(uint8_t *out) {
    if(!g_cp_receiving)ResumeReceive();
    PollHardwareRx();
    uint8_t t=g_uart_rx_tail;
    if(t==g_uart_rx_head) {
        uint16_t guard=60000u;
        do {
            QbertUartPoll(); /* Also finish a queued request before its reply. */
            if(!--guard)return 0;
        } while(t==g_uart_rx_head);
    }
    *out=g_uart_rx_buf[t];g_uart_rx_tail=t+1;
    return 1;
}

static uint8_t rx_u8(uint8_t *out, uint16_t timeout_ticks) {
    while (timeout_ticks--) {
        uint16_t inner = 240u;
        while (inner--) {
            QbertUartPoll();
            uint8_t t = g_uart_rx_tail;
            if (t != g_uart_rx_head) {
                *out = g_uart_rx_buf[t];
                g_uart_rx_tail = (uint8_t)(t + 1u);
                /* The online PONG is already at the fast shared baud.
                 * Drain before the C return/caller setup consumes a full
                 * character time, even before framebuffer flow is enabled. */
                PollHardwareRx();
                return 1u;
            }
        }
    }
    return 0u;
}

static void cp_send_short(uint8_t op, const uint8_t *payload, uint8_t len) {
    tx_u8(UCP_SHORT);
    tx_u8(op);
    tx_u8(len);
    for (uint8_t i = 0; i < len; i++) {
        tx_u8(payload[i]);
    }
}

static void cp_send_pkt(uint8_t op, uint8_t flags, const uint8_t *payload, uint16_t len) {
    tx_u8(UCP_SYNC);
    tx_u8(op);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(len & 0xFFu));
    tx_u8((uint8_t)(len >> 8));
    for (uint16_t i = 0; i < len; i++) {
        tx_u8(payload[i]);
    }
}

static void cp_send_pkt_P(uint8_t op, uint8_t flags,
                          const uint8_t *hdr, uint8_t hdr_len,
                          const uint8_t *pgm_data, uint16_t pgm_len) {
    uint16_t total = (uint16_t)hdr_len + pgm_len;
    tx_u8(UCP_SYNC);
    tx_u8(op);
    tx_u8(g_seq++);
    tx_u8((uint8_t)(flags | UCP_FLAG_NO_CRC));
    tx_u8((uint8_t)(total & 0xFFu));
    tx_u8((uint8_t)(total >> 8));
    for (uint8_t i = 0; i < hdr_len; i++) tx_u8(hdr[i]);
    for (uint16_t i = 0; i < pgm_len; i++) tx_u8(pgm_read_byte(pgm_data + i));
}

static u8 HeaderByte(u8 *out,u16 timeout,u8 fast) {
    for(u16 count=0;count<512;count++) {
        u8 b;
        if(!(fast?fast_rx_u8(&b):rx_u8(&b,timeout)))return 0;
        if(cp_online && b==0x7e) {
            QbertNetMuxByte(b);
            do {
                if(!(fast?fast_rx_u8(&b):rx_u8(&b,timeout)))return 0;
                QbertNetMuxByte(b);
            } while(b!=0x7e);
            continue;
        }
        *out=b;PollHardwareRx();return 1;
    }
    return 0;
}
static uint8_t cp_recv_hdr(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags, uint16_t timeout) {
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 512u; tries++) {
        if (!HeaderByte(&b, timeout,0)) return 0u;
        if (b == UCP_SYNC) {
            uint8_t op, seq, fl, lo, hi;
            if (!rx_u8(&op, timeout)) return 0u;
            if (!rx_u8(&seq, timeout)) return 0u;
            if (!rx_u8(&fl, timeout)) return 0u;
            if (!rx_u8(&lo, timeout)) return 0u;
            if (!rx_u8(&hi, timeout)) return 0u;
            *out_op = op;
            *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!rx_u8(&op, timeout)) return 0u;
            if (!rx_u8(&len8, timeout)) return 0u;
            *out_op = op;
            *out_flags = UCP_FLAG_NO_CRC;
            *out_len = len8;
            return 1u;
        }
    }
    return 0u;
}

static void cp_skip_bytes(uint16_t n, uint8_t flags) {
    uint8_t b;
    if (!(flags & UCP_FLAG_NO_CRC)) n++;
    while (n--) {
        if (!rx_u8(&b, 40u)) break;
    }
}



static uint8_t cp_ping(void) {
    cp_send_pkt(CMD_PING, 0, NULL, 0);
    uint8_t op = 0, fl = 0;
    uint16_t len = 0;
    if (!cp_recv_hdr(&op, &len, &fl, 80u)) return 0u;
    cp_skip_bytes(len, fl);
    return (op == RSP_PONG) ? 1u : 0u;
}

static void cp_arena_upload_P(uint8_t slot_id, uint8_t buf_type,
                              uint16_t total_bytes, uint16_t dst_off,
                              const uint8_t *pgm_src, uint16_t chunk_total) {
    uint16_t sent = 0;
    while (sent < chunk_total) {
        uint16_t n = chunk_total - sent;
        if (n > 240u) n = 240u;
        uint8_t hdr[6] = {
            slot_id,
            buf_type,
            (uint8_t)((dst_off + sent) & 0xFFu),
            (uint8_t)((dst_off + sent) >> 8),
            (uint8_t)(total_bytes & 0xFFu),
            (uint8_t)(total_bytes >> 8)
        };
        cp_send_pkt_P(CMD_ARENA_LOAD, UCP_FLAG_NO_ACK, hdr, 6, pgm_src + sent, n);
        sent += n;
    }
}

static void spiram_write_row_direct(uint8_t y,u8 x,u8 width,const u8 *src,u8 step) {
    if(!width)return;
    const u8 *last=src+(width-1)*step;
    uint16_t off = (uint16_t)y * FB_ROW_BYTES+x;
    if (!g_fb_front_idx) off |= 0x2000u;
    (void)SPSR;
    (void)SPDR;
    GPIOR0|=1;
    SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT);
    spi_xfer(0x02u);
    spi_xfer(0x00u);
    spi_xfer((uint8_t)(off >> 8));
    spi_xfer((uint8_t)(off & 0xFFu));
    for (;;) {
        SPDR = *src;
        /* Receive useful UART work overlaps the SPI shifter's wait. The
         * common poll also guards the next scanline interrupt boundary. */
        PollHardwareRx();
        while (!(SPSR & (1 << SPIF))) { }
        if(src==last)break;
        src+=step;
    }
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    GPIOR0&=~1;
}
static u8 SlotReady(u8 slot){return slot?g_wr_aux_ready:g_wr_row_ready;}
static void WriteQueuedSlot(void){
    PollHardwareRx();
    u8 slot=g_wr_consumer;
    if(!SlotReady(slot))return;
    u8 y=slot?g_wr_alt_y:g_wr_row_y,x=slot?g_wr_alt_x:g_wr_x;
    u8 width=slot?g_wr_alt_len:g_wr_len;
    if(slot)g_wr_aux_ready=0;else g_wr_row_ready=0;
    spiram_write_row_direct(y,x,width,slot?g_row_aux:g_row_io+1,slot?1:2);
    g_wr_consumer=slot^1;
}

static void FinishAuxRepair(void) {
    g_aux_enabled=0;
    while(g_aux_ready){
        QbertUartPoll();
        if(!in_safe_vblank_now())continue;
        u8 y=g_aux_row;u16 off=(u16)y*64;
        if(!g_fb_front_idx)off|=0x2000;
        g_aux_ready=0;
        (void)SPSR;(void)SPDR;GPIOR0|=1;SPIRAM_CS_PORT&=~_BV(SPIRAM_CS_BIT);
        spi_xfer(2);spi_xfer(0);spi_xfer(off>>8);spi_xfer(off);
        for(u8 i=0;i<64;i++){spi_xfer(g_row_aux[i]);PollHardwareRx();}
        SPIRAM_CS_PORT|=_BV(SPIRAM_CS_BIT);GPIOR0&=~1;g_row_status[y]=(g_row_status[y]&~7)|3;
    }
}

static uint8_t cp_recv_hdr_fast(uint8_t *out_op, uint16_t *out_len, uint8_t *out_flags) {
    PollHardwareRx();
    uint8_t b = 0;
    for (uint16_t tries = 0; tries < 256u; tries++) {
        if (!HeaderByte(&b, 0,1)) return 0u;
        if (b == UCP_SYNC) {
            uint8_t op, seq, fl, lo, hi;
            if (!fast_rx_u8(&op) || !fast_rx_u8(&seq) || !fast_rx_u8(&fl) ||
                !fast_rx_u8(&lo) || !fast_rx_u8(&hi)) return 0u;
            *out_op = op;
            *out_flags = fl;
            *out_len = (uint16_t)lo | ((uint16_t)hi << 8);
            return 1u;
        }
        if (b == UCP_SHORT) {
            uint8_t op, len8;
            if (!fast_rx_u8(&op) || !fast_rx_u8(&len8)) return 0u;
            *out_op = op;
            *out_flags = UCP_FLAG_NO_CRC;
            *out_len = len8;
            return 1u;
        }
    }
    return 0u;
}

static inline __attribute__((always_inline)) u8 RowByte(u16 *rem,u8 *v) {
    if(!*rem||!fast_rx_u8(v))return 0;
    --*rem;return 1;
}
#include "QbertRle.h"
static void CopyFrontRow(u8 y);
static void RepairForSpan(u8 y,u8 x,u8 width);
static void ClassifyCleanUntil(u8 end) {
    PollHardwareRx();
    for(u8 y=g_repair_limit;y<end;y++){
        if((g_row_status[y]&7)==1)qbert_cp_transfer[1]+=g_repair_spans[y].len;
        if(!(y&1))PollHardwareRx();
    }
    g_repair_limit=end;
}
static void CompareFrontRow(u8 y,u8 x,u8 width) {
    g_cp_receiving=0;DDRA&=~_BV(PA7);QbertUartSettle();
    while(!in_safe_vblank_now())QbertUartPoll();
    u16 off=(u16)y*64+x;if(g_fb_front_idx)off|=0x2000;
    (void)SPSR;(void)SPDR;GPIOR0|=1;SPIRAM_CS_PORT&=~_BV(SPIRAM_CS_BIT);
    spi_xfer(3);spi_xfer(0);spi_xfer(off>>8);spi_xfer(off);
    for(u8 i=0;i<width;i++)if(spi_xfer(255)!=g_row_io[i*2+1])qbert_verify_error=1;
    SPIRAM_CS_PORT|=_BV(SPIRAM_CS_BIT);GPIOR0&=~1;qbert_verify_bytes+=width;
}
static inline u8 decode_one_row_to_back(uint8_t y,uint16_t *rem,u8 x,u8 width) {
    if(verify_mode){
        if(!DecodeRow(rem,width))return 0;
        if((g_row_status[y]&8)&&qbert_cp_row_or)qbert_verify_error=3;
        CompareFrontRow(y,x,width);return 1;
    }
    g_cp_receiving=0;DDRA&=~_BV(PA7);PollHardwareRx();
    u8 slot=write_slot;
    while(SlotReady(slot)) {
        g_cp_receiving=0;DDRA&=~_BV(PA7);
        PollHardwareRx();
        if(in_safe_vblank_now()) {
            PollHardwareRx();WriteQueuedSlot();
        }else QbertBackgroundWork();
    }
    if((g_row_status[y]&3)==1){
        QbertSpan old=g_repair_spans[y];
        if(x<=old.x && x+width>=old.x+old.len){
            qbert_cp_transfer[2]+=old.len;g_row_status[y]|=3;
        }
        PollHardwareRx();
    }
    if(!DecodeRowTo(rem,width,slot)){qbert_cp_error=0xf3;return 0;}
    g_cp_receiving=0;DDRA&=~_BV(PA7);PollHardwareRx();
    if(qbert_cp_row_or)g_row_status[y]&=~(16|32);
    else if(!x && width==64)g_row_status[y]=(g_row_status[y]&~32)|16;
    else if(!(g_row_status[y]&16))g_row_status[y]|=32;
    g_row_status[y]|=4;
    work.incoming[y].x=x;work.incoming[y].len=width;
    PollHardwareRx();
    qbert_cp_transfer[0]+=width;
    g_repair_limit=y+1;
    if(slot){g_wr_alt_x=x;g_wr_alt_len=width;g_wr_alt_y=y;g_wr_aux_ready=1;}
    else{g_wr_x=x;g_wr_len=width;g_wr_row_y=y;g_wr_row_ready=1;}
    write_slot=slot^1;
    return 1;
}

static void FinishRowWrites(void) {
    g_cp_receiving=0;DDRA&=~_BV(PA7);
    while(g_wr_row_ready || g_wr_aux_ready) {
        PollHardwareRx();
        if(in_safe_vblank_now()) {
            PollHardwareRx();WriteQueuedSlot();
        }else QbertBackgroundWork();
    }
}

static void FinishTransmit(void) {
    /* A field boundary can be less than one character away. Drain the
     * software queue and the hardware shifter before changing UART baud. */
    while(g_uart_tx_head!=g_uart_tx_tail)QbertUartPoll();
    while(!(UCSR0A&_BV(TXC0)))QbertUartPoll();
}

static u8 ConfigureLocked(void) {
    cp_send_pkt(CMD_ARENA_RESET,UCP_FLAG_NO_ACK,0,0);
    cp_arena_upload_P(0,6,sizeof(cp_art),0,cp_art,sizeof(cp_art));
    cp_arena_upload_P(1,0,sizeof(cp_font),0,cp_font,sizeof(cp_font));
    cp_arena_upload_P(2,0,sizeof(cp_cube_masks),0,cp_cube_masks,sizeof(cp_cube_masks));
    cp_arena_upload_P(3,0,sizeof(cp_long_masks),0,cp_long_masks,sizeof(cp_long_masks));
    cp_arena_upload_P(4,0,sizeof(board_program),0,(const u8 *)board_program,sizeof(board_program));
    static const u8 zero[2] PROGMEM={0,0};
    cp_arena_upload_P(5,0,QBERT_BOARD_CACHE_BYTES+2,0,zero,2);
    u8 vm_config[8]={4,5,0,0,(QBERT_BOARD_CACHE_BYTES+2)&255,(QBERT_BOARD_CACHE_BYTES+2)>>8,0,0};
    cp_send_pkt(0x30,UCP_FLAG_NO_ACK,vm_config,sizeof(vm_config));
    /* A 512-byte reply cap bounds scratch, leaving room for ESP history
     * alongside either the local cache arena or the fixed online arena. */
    u8 flags=FB_FLAG_PACK4|FB_FLAG_KEEP_PREV;
    u8 cfg[20]={FB_W,0,FB_H,0,FB_FMT_4BPP,0,flags,0};
    cp_send_pkt(CMD_FB_CONFIG,0,cfg,sizeof(cfg));
    u8 op,fl;u16 n;
    if(!cp_recv_hdr(&op,&n,&fl,100)){qbert_cp_error=0xf1;return 0;}
    if(op!=RSP_ACK){qbert_cp_error=op;cp_skip_bytes(n,fl);return 0;}
    cp_skip_bytes(n,fl);
    /* The current firmware gates each <=8-byte TX burst on PA7. */
    u8 flow[4]={0,8,0,0};
    cp_send_pkt(0x15,UCP_FLAG_NO_ACK,flow,4);
    g_repair_active=0;g_repair_limit=0;g_aux_enabled=0;g_aux_ready=0;
    g_wr_row_ready=0;g_wr_aux_ready=0;g_wr_consumer=0;write_slot=0;
    /* Both SPI banks start cleared. Bit 3 is front empty, bit 4 is next
     * empty; only complete zero rows may establish that knowledge. */
    memset((void *)g_row_status,24,sizeof(g_row_status));
    g_fb_resync_frames=0;rows_planned=0;cache_build=0;cache_length=0;
    op_count=0;return 1;
}
static u8 Configure(void) {
    u8 saved=SREG;cli();
    /* A new ESP framebuffer/history starts at zero. Online re-entry still
     * has menu pixels in SPI RAM; span writes cannot assume those are zero. */
    spiram_hw_init();
    u8 ok=ConfigureLocked();
    SREG=saved;return ok;
}
u8 QbertCoprocBegin(u8 online) {
    qbert_cp_ready=0;qbert_cp_error=0;cp_online=online;
    DDRA&=~_BV(PA7);PORTA&=~_BV(PA7);
    if(online) {
        DDRA|=_BV(PA7); /* UART-v4 READY is active low. */
        /* Enter the online coprocessor mux at an idle UART-v4 boundary.
         * SET_BAUD changes the whole shared UART; Room remains connected. */
        u32 baud=QBERT_COPROC_BAUD;
        u8 req[8]={0};memcpy(req,&baud,4);
        cp_send_pkt(CMD_SET_BAUD,UCP_FLAG_NO_ACK,req,8);
        FinishTransmit();
        WaitVsync(6);
        ucp_boot_set_uart(QBERT_COPROC_UBRR,QBERT_COPROC_U2X);rx_flush();
        u8 pong=0;
        for(u8 attempt=0;attempt<3&&!pong;attempt++) {
            pong=cp_ping();
            if(!pong){WaitVsync(2);rx_flush();}
        }
        if(!pong){qbert_cp_error=0xf2;return 0;}
    } else {
        u8 result=ucp_boot_open_exact(QBERT_COPROC_BAUD,QBERT_COPROC_UBRR,QBERT_COPROC_U2X,
            CP_ASSET_ARENA_BYTES+((sizeof(board_program)+3)&~3u)+((QBERT_BOARD_CACHE_BYTES+5)&~3u),0,0);
        if(result!=UCP_BOOT_OK){qbert_cp_error=result;return 0;}
        rx_flush();
    }
    if(!Configure())return 0;
    cp_set_palette_P(cp_palette);
    if(online)DDRA&=~_BV(PA7);
    qbert_cp_ready=online?2:1;
    return 1;
}
void QbertCoprocExit(void) {
    QbertCoprocFlush();
    cp_send_pkt(0xff,UCP_FLAG_NO_ACK,0,0);
    FinishTransmit();
    WaitVsync(1);ucp_boot_set_uart(185,0);rx_flush();
    qbert_cp_ready=0;
}
static void CacheWrite(u16 offset,const u8 *data,u8 n) {
    u8 header[6]={5,0,offset,offset>>8,(QBERT_BOARD_CACHE_BYTES+2)&255,(QBERT_BOARD_CACHE_BYTES+2)>>8};
    tx_u8(UCP_SYNC);tx_u8(CMD_ARENA_LOAD);tx_u8(g_seq++);
    tx_u8(UCP_FLAG_NO_ACK|UCP_FLAG_NO_CRC);tx_u8(n+6);tx_u8(0);
    for(u8 i=0;i<6;i++)tx_u8(header[i]);
    for(u8 i=0;i<n;i++)tx_u8(data[i]);
}
static void RunCache(void) {
    const u8 step[12]={0,4,0,0,0,0,0,0,0,0,1,0};
    cp_send_pkt(0x31,UCP_FLAG_NO_ACK,step,sizeof(step));
}
static void ReplayCache(void) {
    u8 length[2]={cache_length,cache_length>>8};CacheWrite(0,length,2);RunCache();
}
void QbertCoprocFlush(void) {
    if(op_count&&qbert_cp_ready) {
        if(cache_build==1 && cache_length+op_count>QBERT_BOARD_CACHE_BYTES) {
            ReplayCache();cache_build=2;
        }
        if(cache_build==1){CacheWrite(cache_length+2,ops,op_count);cache_length+=op_count;}
        else cp_send_pkt(CMD_FB_DRAW,UCP_FLAG_NO_ACK,ops,op_count);
    }
    op_count=0;
}
void QbertCoprocBoardBegin(void){QbertCoprocFlush();cache_length=0;cache_build=1;}
u8 QbertCoprocBoardEnd(void){QbertCoprocFlush();u8 ok=cache_build==1;if(ok)ReplayCache();cache_build=0;return ok;}
void QbertCoprocBoardReplay(void){QbertCoprocFlush();RunCache();}
void QbertCoprocCommand(const void *p,u8 n) {
    if(!qbert_cp_ready)return;
    if(op_count+n>sizeof(ops))QbertCoprocFlush();
    memcpy(ops+op_count,p,n);op_count+=n;
}
void QbertCoprocFrameStart(u8 full){(void)full;rows_planned=0;}
void QbertCoprocDirty(s16 y,u16 h){(void)y;(void)h;}
void QbertCoprocPlanRows(void) {
    if(rows_planned)return;
    rows_force=g_fb_resync_frames!=0;
    if(g_fb_resync_frames)g_fb_resync_frames--;
    rows_planned=1;
}
u8 QbertCoprocRowChanged(s16 y,u16 h){(void)y;(void)h;return 1;}
void QbertCoprocClearRows(u8 colour) {
    u8 p[2]={1,colour};QbertCoprocCommand(p,sizeof(p));
}
/* One request emits exact changed byte spans and omits clean chunks. Only
 * classify rows for repair after their incoming coverage is known. */
static u8 StreamActualRows(u8 mode) {
    const u8 req[12]={0,0,128,0,16,mode,0,0,64,0,0x20|(mode!=FB_PACK_RLE),0};
    cp_send_short(0x27,req,sizeof(req));
    u8 cursor=0;
    while(cursor<128) {
        u8 op=0,fl=0,h[8];u16 len=0;
        if(!cp_recv_hdr_fast(&op,&len,&fl) || op!=RSP_FB_LINES || len<8)return 0;
        for(u8 i=0;i<8;i++)if(!fast_rx_u8(h+i))return 0;
        u8 y=h[0],count=h[2];u16 rem=len-8;
        if(h[1]||h[3]||y<cursor||y>128||count>16||y+count>128||h[7]!=mode)return 0;
        if(!history_only && !verify_mode)ClassifyCleanUntil(y);
        if(!count) {
            if(rem || !(fl&UCP_FLAG_NO_CRC))cp_skip_bytes(rem,fl);
            return y==128;
        }
        if(history_only){cp_skip_bytes(rem,fl);cursor=y+count;continue;}
        u16 bits=65535;
        if(mode!=FB_PACK_RLE){
            u8 lo,hi=0;
            if(!RowByte(&rem,&lo) || (count>8 && !RowByte(&rem,&hi)))return 0;
            bits=lo|((u16)hi<<8);
        }
        for(u8 i=0;i<count;i++,y++,bits>>=1) {
            PollHardwareRx();
            if(bits&1) {
                u8 x=0,width=64;
                if(mode==FB_PACK_SPAN_RLE){
                    if(!RowByte(&rem,&x)||!RowByte(&rem,&width)||!width||x+width>64)return 0;
                }
                if(!decode_one_row_to_back(y,&rem,x,width))return 0;
                PollHardwareRx();
                qbert_cp_rows_last++;
            }else ClassifyCleanUntil(y+1);
            PollHardwareRx();
        }
        PollHardwareRx();
        if(rem || !(fl&UCP_FLAG_NO_CRC))cp_skip_bytes(rem,fl);
        cursor=y;
    }
    return 1;
}
static u8 StreamChangedRows(void) {
    QbertCoprocPlanRows();
    u8 force=rows_force;
    g_cp_receiving=0;DDRA&=~_BV(PA7);QbertUartSettle();
    FinishAuxRepair();
    qbert_cp_rows_last=0;memset(qbert_cp_transfer,0,sizeof(qbert_cp_transfer));
    u8 mode=force?FB_PACK_RLE:FB_PACK_SPAN_RLE;
    if(!StreamActualRows(mode))return 0;
    if(force){
        /* Plain RLE does not advance firmware history. After repairing a
         * failed transfer, consume one span stream to synchronize it. */
        FinishRowWrites();g_cp_receiving=0;DDRA&=~_BV(PA7);QbertUartSettle();
        history_only=1;u8 synced=StreamActualRows(FB_PACK_SPAN_RLE);history_only=0;
        if(!synced)return 0;
    }
    return 1;
}
void QbertCoprocVerifyFront(void) {
    u8 saved=qbert_cp_rows_last;
    qbert_verify_error=0;qbert_verify_bytes=0;verify_mode=1;
    if(!StreamActualRows(FB_PACK_RLE))qbert_verify_error=2;
    verify_mode=0;qbert_cp_rows_last=saved;
    g_cp_receiving=0;DDRA&=~_BV(PA7);QbertUartSettle();
}
static void CopyFrontSpan(u8 y,u8 x,u8 width) {
    PollHardwareRx();
    if(g_row_status[y]&8){
        for(u8 i=x;i<x+width;i++){g_row_io[i*2]=0;PollHardwareRx();}
        spiram_write_row_direct(y,x,width,g_row_io+x*2,2);
        return;
    }
    u16 off=(u16)y*64+x;if(g_fb_front_idx)off|=0x2000;
    (void)SPSR;(void)SPDR;GPIOR0|=1;SPIRAM_CS_PORT&=~_BV(SPIRAM_CS_BIT);
    spi_xfer(3);spi_xfer(0);spi_xfer(off>>8);spi_xfer(off);
    u8 *dst=g_row_io+x*2;
    for(u8 i=0;i<width;i++){
        dst[0]=spi_xfer(255);dst+=2;
        PollHardwareRx();
    }
    SPIRAM_CS_PORT|=_BV(SPIRAM_CS_BIT);GPIOR0&=~1;
    spiram_write_row_direct(y,x,width,g_row_io+x*2,2);
}
static void CopyFrontRow(u8 y) {
    QbertSpan s=g_repair_spans[y];
    CopyFrontSpan(y,s.x,s.len);g_row_status[y]=(g_row_status[y]&~7)|3;
}
static void RepairForSpan(u8 y,u8 x,u8 width) {
    QbertSpan needed[2],old=g_repair_spans[y];
    u8 n=QbertSpanRepairs(old,x,width,needed),repaired=0;
    PollHardwareRx();
    for(u8 i=0;i<n;i++) {
        g_cp_receiving=0;DDRA&=~_BV(PA7);
        while(!in_safe_repair_now(needed[i].len)){PollHardwareRx();QbertBackgroundWork();}
        PollHardwareRx();
        CopyFrontSpan(y,needed[i].x,needed[i].len);repaired+=needed[i].len;
    }
    qbert_cp_transfer[1]+=repaired;
    qbert_cp_transfer[2]+=old.len-repaired;
    g_row_status[y]|=3;
}
static void CheckEmptyRow(u8 y) {
    u16 off=(u16)y*64;if(!g_fb_front_idx)off|=0x2000;
    (void)SPSR;(void)SPDR;GPIOR0|=1;SPIRAM_CS_PORT&=~_BV(SPIRAM_CS_BIT);
    spi_xfer(3);spi_xfer(0);spi_xfer(off>>8);spi_xfer(off);
    u8 nonzero=0;
    for(u8 i=0;i<64;i++){qbert_cp_transfer[3]++;if(spi_xfer(255)){nonzero=1;break;}}
    SPIRAM_CS_PORT|=_BV(SPIRAM_CS_BIT);GPIOR0&=~1;
    g_row_status[y]=(g_row_status[y]&~(16|32))|(nonzero?0:16);
}
void QbertCoprocIdleWork(void) {
    static u8 cursor;
    if(!g_repair_active || g_cp_receiving || g_wr_row_ready || g_wr_aux_ready)return;
    u8 y=cursor;cursor=(cursor+1)&127;
    if(y>=g_repair_limit)return;
    if((g_row_status[y]&7)==1){
        if(in_safe_repair_now(g_repair_spans[y].len))CopyFrontRow(y);
    }else if((g_row_status[y]&3)!=1 && (g_row_status[y]&32) && in_safe_vblank_now())CheckEmptyRow(y);
}
static void FinishBankRepair(void) {
    for(u8 y=0;y<128;y++){
        while((g_row_status[y]&3)==1) {
            if(g_row_status[y]&4){QbertSpan s=work.incoming[y];RepairForSpan(y,s.x,s.len);}
            else if(in_safe_repair_now(g_repair_spans[y].len))CopyFrontRow(y);
            else {QbertUartPoll();QbertBackgroundWork();}
        }
        while(g_row_status[y]&32) {
            if(in_safe_vblank_now())CheckEmptyRow(y);
            else {QbertUartPoll();QbertBackgroundWork();}
        }
        /* Neither ISR nor idle work can repair this completed row again. */
        if(g_row_status[y]&4)g_repair_spans[y]=work.incoming[y];
    }
}
void QbertReadbackFinished(void) __attribute__((noinline));
void QbertRepairsFinished(void) __attribute__((noinline));
void QbertReadbackFinished(void){__asm__ __volatile__("" ::: "memory");}
void QbertRepairsFinished(void){__asm__ __volatile__("" ::: "memory");}
u8 QbertCoprocPresent(void) {
    if(!qbert_cp_ready)return 0;
    g_cp_receiving=1;
    if((u8)(g_uart_rx_tail-g_uart_rx_head-1)>48 && g_scanline>=16 && g_scanline<250)
        DDRA|=_BV(PA7);
    else DDRA&=~_BV(PA7);
    QbertCoprocFlush();
    u8 ok=StreamChangedRows();
    if(!ok) {
        g_fb_resync_frames=2;
        g_cp_receiving=0;DDRA&=~_BV(PA7);return 0;
    }
    FinishRowWrites();
    QbertReadbackFinished();
    g_cp_receiving=0;DDRA&=~_BV(PA7);QbertUartSettle();
    FinishBankRepair();
    QbertRepairsFinished();
    /* Swap only after every row and coherence fixup has reached the back bank. */
    while(!in_swap_vblank_now())QbertBackgroundWork();
    g_repair_active=0;g_fb_front_idx^=1;
    for(u8 y=0;y<128;y++){
        u8 status=g_row_status[y],empty=status&16;
        g_row_status[y]=empty|(empty>>1)|((status&4)>>2);
    }
    /* The next frame must classify its spans before any old row is copied.
     * The auxiliary buffer now belongs exclusively to the second row slot. */
    g_repair_limit=0;g_copy_row_ready=0;g_repair_active=1;g_aux_enabled=0;
    g_cp_receiving=0;DDRA&=~_BV(PA7);
    return 1;
}

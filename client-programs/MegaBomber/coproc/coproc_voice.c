/* Live UzeNet Voice Chat + Port 2 UzeMic driver for MegaBomber Coprocessor.
 *
 * Uses asymmetric UART codecs on the active PA7 0x7E/0xA6 muxed link:
 *   - Uplink   (AVR -> ESP): 3,933 Hz 4-bit IMA-ADPCM from Port 2 UzeMic (<=33 B/frame)
 *   - Downlink (ESP -> AVR): 3,933 Hz signed PCM8 (<=66 B/frame) streamed directly
 *     into soundMixerCoproc.s's 64-byte uvc_ring[] with automatic -6 dB BGM ducking.
 *
 * Static SRAM cost: only 5 bytes (ring + cur + duck live in soundMixerCoproc.s).
 */
#include <avr/io.h>
#include <util/delay.h>
#include <string.h>
#include "coproc_voice.h"
#include "coproc_link.h"
#ifndef MEGABOMBER_INTRO
#include <avr/pgmspace.h>
#include "coproc_chat.h"
#endif
#include "un_voice_core.h"
#include "uzemic_protocol.h"
#include "../kernel/defines.h"
#include "../kernel/spiram.h"
#include "../scanlineMixer/coprocMixer.h"

uint8_t mb_p1_extra;
uint8_t mb_select_emote_used;

uint8_t mb_cp_voice_open;
uint8_t mb_cp_voice_talkers;
#define voice_open    mb_cp_voice_open
#define voice_talkers mb_cp_voice_talkers
static uint8_t voice_prev_select;
static uint8_t voice_tx_reset;
static uint8_t voice_idle_div;

/* Port 2 UzeBus bit-bang helpers (exact match to UzeNetWhiteBoard & CUzeboxEX). */
#define UBUS_CLK   _BV(JOYPAD_CLOCK_PIN)
#define UBUS_LATCH _BV(JOYPAD_LATCH_PIN)
#define UBUS_P2    _BV(JOYPAD_DATA2_PIN)

/* Atomic sbi/cbi PORTA UzeBus helpers so HSync PA4 (SPI RAM CS) and PA7
 * (UzeNet flow) are NEVER clobbered by a non-atomic read-modify-write! */
static void __attribute__((noinline)) ubus_start(void) {
    JOYPAD_OUT_PORT |= UBUS_CLK;
    JOYPAD_OUT_PORT &= (uint8_t)~UBUS_LATCH;
    _delay_us(2);
    JOYPAD_OUT_PORT &= (uint8_t)~UBUS_CLK;
    JOYPAD_OUT_PORT |= UBUS_LATCH;
    _delay_us(2);
    JOYPAD_OUT_PORT &= (uint8_t)~UBUS_LATCH;
    JOYPAD_OUT_PORT |= UBUS_CLK;
    _delay_us(2);
}

static uint8_t __attribute__((noinline)) ubus_xfer_p2(uint8_t tx) {
    uint8_t rx = 0u;
    for (uint8_t bit = 0u; bit < 8u; bit++) {
        if (tx & 0x80u) JOYPAD_OUT_PORT |= UBUS_LATCH;
        else            JOYPAD_OUT_PORT &= (uint8_t)~UBUS_LATCH;
        tx <<= 1;
        JOYPAD_OUT_PORT |= UBUS_CLK;
        JOYPAD_OUT_PORT &= (uint8_t)~UBUS_CLK;
        rx <<= 1;
        if (JOYPAD_IN_PORT & UBUS_P2) rx |= 1u;
        JOYPAD_OUT_PORT |= UBUS_CLK;
    }
    return rx;
}

static void __attribute__((noinline)) ubus_idle(void) {
    JOYPAD_OUT_PORT &= (uint8_t)~UBUS_LATCH;
    JOYPAD_OUT_PORT |= UBUS_CLK;
}

static uint8_t __attribute__((noinline)) ubus_cmd(uint8_t c, uint8_t arg) {
    ubus_start();
    (void)ubus_xfer_p2(c);
    uint8_t r = ubus_xfer_p2(arg);
    (void)ubus_xfer_p2(0u);
    ubus_idle();
    return r;
}

void __attribute__((noinline)) MbCoprocMicProbe(void) {
    uint8_t id = 0u;
    for (uint8_t tries = 0u; tries < 2u; tries++) {
        id = ubus_cmd(UZEMIC_CMD_PROBE, 0u);
        if (id == UZEMIC_DEVICE_ID) break;
    }
    if (id == UZEMIC_DEVICE_ID) {
        mb_cp_flags |= MB_CP_FLAG_MIC_PRESENT;
        (void)ubus_cmd(UZEMIC_CMD_CONFIG, (uint8_t)(UZEMIC_CFG_RATE_3933 | UZEMIC_CFG_RESET_BUF));
        voice_tx_reset = 1u;
    } else {
        mb_cp_flags &= (uint8_t)~MB_CP_FLAG_MIC_PRESENT;
    }
}

static void voice_set_mode(uint8_t m) {
    mb_cp_flags = (uint8_t)((mb_cp_flags & (uint8_t)~MB_CP_VOICE_MODE_MASK) |
                            ((m & 3u) << MB_CP_VOICE_MODE_SHIFT));
}

void MbCoprocVoiceOpen(uint8_t local_seat) {
    if (!MbCoprocReady() || !MbCoprocVoiceCap()) return;
    coproc_cmd_voice_open_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    cmd.mode       = UN_VOICE_MODE_UZENET_SESSION;
    cmd.uart_codec = UN_VOICE_UART_CODEC(UN_VOICE_CODEC_ADPCM4, UN_VOICE_CODEC_PCM8);
    cmd.net_codec  = UN_VOICE_CODEC_ADPCM4;
    cmd.sample_div = 4u; /* 3,933 Hz: 33 B UL / 66 B DL */
    cmd.cfg_flags  = (uint8_t)(UN_VOICE_CFG_FULL_DUPLEX | UN_VOICE_CFG_MIX_MULTI |
                               UN_VOICE_CFG_TX_VAD | UN_VOICE_CFG_ECHO_DUCK);
    /* Leave peer_id=0 and room_id=0 so UN_VOICE_MODE_UZENET_SESSION auto-binds
     * the unique room match hash and per-console un_client.peer! */
    cmd.peer_id    = 0u;

    MbCoprocTxShort(COPROC_CMD_VOICE_OPEN, &cmd, (uint8_t)sizeof(cmd));
    coproc_rsp_voice_status_t st;
    uint8_t op = 0u;
    uint16_t plen = 0u;
    if (MbCoprocRxFrame(&op, (uint8_t *)&st, sizeof(st), &plen, 80u) &&
        op == COPROC_RSP_VOICE_STATUS && plen >= sizeof(st) && st.err_code == 0u) {
        MbCoprocMicProbe();
        voice_open = 1u;
        voice_talkers = 0u;
        voice_tx_reset = 1u;
        uvc_wr = 0u; uvc_rd = 0u; uvc_cur = 0; uvc_duck = 0u;
        SpiRamWriteU8(MB_CP_SPI_BANK, MB_CP_SPI_VOICE_ADDR,
                      (uint8_t)(1u | ((local_seat & 7u) << 1)));
    }
}

void MbCoprocVoiceRestore(void) {
    if ((SpiRamReadU8(MB_CP_SPI_BANK, MB_CP_SPI_VOICE_ADDR) & 1u) &&
        MbCoprocReady() && MbCoprocVoiceCap()) {
        MbCoprocMicProbe();
        voice_open = 1u;
        voice_tx_reset = 1u;
    }
}

void MbCoprocVoiceClose(void) {
    if (voice_open && MbCoprocReady()) {
        (void)MbCoprocCmdShortAck(COPROC_CMD_VOICE_CLOSE, (const void *)0, 0u);
    }
    voice_open = 0u;
    voice_talkers = 0u;
    uvc_duck = 0u;
    SpiRamWriteU8(MB_CP_SPI_BANK, MB_CP_SPI_VOICE_ADDR, 0u);
}

uint8_t __attribute__((noinline)) MbCoprocVoiceService(uint8_t need_apu, uint8_t *apu_dst) {
    if (!voice_open || !MbCoprocReady()) return 0u;

    /* Handle SELECT release (when not used for SELECT+D-pad quick-chat) to
     * cycle voice mode: PTT -> OPEN -> MUTE */
    uint8_t sel = (uint8_t)((mb_p1_extra & MB_P1_EXTRA_SELECT) != 0u);
    if (!sel && voice_prev_select) {
        if (!mb_select_emote_used) {
            uint8_t m = (uint8_t)(MbCoprocVoiceMode() + 1u);
            if (m > MB_CP_VMODE_MUTE) m = MB_CP_VMODE_PTT;
            voice_set_mode(m);
            voice_tx_reset = 1u;
#ifndef MEGABOMBER_INTRO
            static const char k_vm[] PROGMEM = "MIC:PTT\0MIC:OPEN\0MIC:MUTE";
            MbChatShowBannerIdx(k_vm, m);
#endif
        }
        mb_select_emote_used = 0u;
    }
    voice_prev_select = sel;

    uint8_t mode = MbCoprocVoiceMode();
    uint8_t ptt  = (uint8_t)((mb_p1_extra & MB_P1_EXTRA_PTT) != 0u);
    uint8_t want_tx = (uint8_t)(MbCoprocMicPresent() &&
                                (mode == MB_CP_VMODE_OPEN || (mode == MB_CP_VMODE_PTT && ptt)));

    if (!want_tx && !(voice_talkers & 0x0Fu)) {
        if (!MbCoprocInBottomVblank() || (++voice_idle_div & 7u) != 0u) return 0u;
    } else {
        voice_idle_div = 0u;
    }

    uint8_t rx_want = (mode == MB_CP_VMODE_MUTE) ? 0u :
                      (uint8_t)(UVC_RING_MASK - (uint8_t)((uvc_wr - uvc_rd) & UVC_RING_MASK));
    uint8_t tx_n = 0u, tflags = 0u, avail = 0u;
    uint8_t op = need_apu ? COPROC_CMD_VOICE_APU_TICK : COPROC_CMD_VOICE_TICK;
    uint8_t hlen = need_apu ? (uint8_t)sizeof(coproc_cmd_voice_apu_tick_t) : 2u;

    MbCoprocWaitVblankLines(need_apu ? 12u : 10u);
    if (want_tx) {
        ubus_start();
        (void)ubus_xfer_p2(UZEMIC_CMD_READ);
        uint8_t mflags = ubus_xfer_p2(0u);
        avail = ubus_xfer_p2(0u);
        tx_n = (avail > 36u) ? 36u : avail;
        tflags = (uint8_t)((mflags & (UZEMIC_FLAG_TX_RESET | UZEMIC_FLAG_HAS_STATE)) |
                           UN_VOICE_TX_PTT);
        if (voice_tx_reset) {
            tflags |= UN_VOICE_TX_RESET;
            voice_tx_reset = 0u;
        }
    } else {
        voice_tx_reset = 1u;
    }
    MbCoprocTxShortBegin(op, (uint8_t)(hlen + tx_n));
    MbCoprocTxRawU8(tflags);
    MbCoprocTxRawU8(rx_want);
    if (need_apu) {
        static const uint8_t k_va_tail[6] PROGMEM = {
            168u, 0u, COPROC_APU_OUT_MONO_ADPCM4_FAST16, COPROC_APU_RENDER_VM_TICK, 0u, 0u
        };
        for (uint8_t i = 0u; i < 6u; i++) MbCoprocTxRawU8(pgm_read_byte(&k_va_tail[i]));
    }
    if (want_tx) {
        for (uint8_t i = 0u; i < tx_n; i++) MbCoprocTxRawU8(ubus_xfer_p2(0u));
        if (avail > 36u) (void)ubus_xfer_p2(UZEMIC_CMD_END);
        ubus_idle();
    }

    uint8_t st_talk[2] = { 0u, 0u };
    uint8_t rx_rc = MbCoprocRxVoiceApu(st_talk, (uint8_t)(mode == MB_CP_VMODE_MUTE),
                                       need_apu ? apu_dst : (uint8_t *)0);
    if (!rx_rc) return 1u;
    voice_talkers = st_talk[1];
    if (want_tx && tx_n) voice_talkers |= UN_VOICE_TALKER_LOCAL;
    uvc_duck = (uint8_t)((mode != MB_CP_VMODE_MUTE && (st_talk[0] & UN_VOICE_ST_DUCK_GAME)) ? 1u : 0u);
    return rx_rc;
}

#ifndef MEGABOMBER_INTRO
#include <avr/pgmspace.h>
#include "../kernel/videoMode3/videoMode3.h"
#if MAP == 1
#include "../data/graphics/map1/tileoffsets.inc"
#elif MAP == 2
#include "../data/graphics/map2/tileoffsets.inc"
#elif MAP == 9
#include "../data/graphics/map9/tileoffsets.inc"
#elif MAP == 27
#include "../data/graphics/map27/tileoffsets.inc"
#endif

extern unsigned char ram_tiles[];
extern struct BgRestoreStruct ram_tiles_restore[];
extern unsigned char ram_tiles_limit;
extern unsigned char free_tile_index;
extern unsigned char RamTileForAddr(unsigned int addr);
extern void CopyTileToRam(unsigned char romTile, unsigned char ramTile);

uint8_t mb_spk_mask;
static uint8_t  spk_n;
static uint16_t spk_addr[4];

/* 8x8 top-layer speaker icon: {mask, fill} per row.
 * Black 1px outline (mask & ~fill), white cone (x=0..4), bright green/yellow
 * pulsing sound wave arc (x=5..7). */
static const uint8_t mb_spk_rows[16] PROGMEM = {
    0x18u, 0x00u,
    0x3Cu, 0x10u,
    0xFEu, 0x34u,
    0xFFu, 0x72u,
    0xFFu, 0x72u,
    0xFEu, 0x34u,
    0x3Cu, 0x10u,
    0x18u, 0x00u
};

void __attribute__((noinline)) MbCoprocBeginSpeakers(uint8_t local_mask) {
    spk_n = 0u;
    uint8_t t = voice_talkers;
    uint8_t m = (uint8_t)(t & 0x0Fu);
    if (t & UN_VOICE_TALKER_LOCAL)
        m |= local_mask ? local_mask : 1u;
    mb_spk_mask = m;
}

void __attribute__((noinline)) MbCoprocQueueSpeaker(uint8_t tx, uint8_t ty) {
    if (spk_n < 4u)
        spk_addr[spk_n++] = (uint16_t)ty * VRAM_TILES_H + tx;
}

void __attribute__((noinline)) MbCoprocQueuePlayerSpeaker(uint8_t px, uint8_t py, uint8_t occ) {
    uint8_t tx = (uint8_t)((uint8_t)(px + 8u) >> 3);
    if (tx >= VRAM_TILES_H) tx = VRAM_TILES_H - 1u;
    uint8_t ty_b = (uint8_t)((uint8_t)(py + 23u) >> 3);
    if (py < 16u) occ = 1u;
#if MAP == 1 || MAP == 2 || MAP == 9 || MAP == 27
    if (!occ) {
        uint8_t vt = vram[(uint16_t)(uint8_t)((uint8_t)(py - 8u) >> 3) * VRAM_TILES_H + tx];
        if (vt >= RAM_TILES_COUNT) {
            uint8_t ht = (uint8_t)(vt - RAM_TILES_COUNT);
#if MAP == 2
            if (ht >= (SPECIAL_START + 8) && ht <= (SPECIAL_START + 43)) occ = 1u;
#elif MAP == 9
            if (ht >= SPECIAL_FOREGROUND_START && ht <= SPECIAL_FOREGROUND_END) occ = 1u;
#elif MAP == 27
            if (ht >= SOUTH_IGLOO_TILE_START && ht <= SOUTH_IGLOO_TILE_END) occ = 1u;
#else
            if (ht >= SPECIAL_OCCLUSION_START && ht <= SPECIAL_OCCLUSION_END) occ = 1u;
#endif
        }
    }
#endif
    uint8_t ty = (occ && ty_b < VRAM_TILES_V) ? ty_b : (uint8_t)((uint8_t)(py - 16u) >> 3);
    MbCoprocQueueSpeaker(tx, ty);
}

void __attribute__((noinline)) MbCoprocDrawSpeakers(uint8_t alt) {
    uint8_t n = spk_n;
    if (!n) return;
    uint8_t wave = alt ? 0x3Fu : 0x38u; /* yellow / bright green pulse */

    for (uint8_t i = 0u; i < n; i++) {
        uint16_t addr = spk_addr[i];
        uint8_t rt = RamTileForAddr(addr);
        uint8_t nf = free_tile_index;
        if (rt == 255u) {
            uint8_t bt = vram[addr];
            if (bt < RAM_TILES_COUNT || nf >= ram_tiles_limit) continue;
            rt = nf++;
            struct BgRestoreStruct *rp = &ram_tiles_restore[rt];
            rp->addr = addr;
            rp->tileIndex = bt;
            CopyTileToRam(bt, rt);
        }
        const uint8_t *sp = mb_spk_rows;
        uint8_t *dst = ram_tiles + ((uint16_t)rt * 64u);
        for (uint8_t y = 8u; y; y--) {
            uint8_t k = pgm_read_byte(sp++);
            uint8_t f = pgm_read_byte(sp++);
            for (uint8_t x = 8u; x; x--) {
                if (k & 0x80u)
                    *dst = (f & 0x80u) ? ((x > 3u) ? 0xFFu : wave) : 0x00u;
                dst++;
                k <<= 1;
                f <<= 1;
            }
        }
        free_tile_index = nf;
    }
}
#endif

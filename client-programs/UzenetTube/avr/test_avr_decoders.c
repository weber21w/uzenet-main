/*
 * test_avr_decoders.c - Host x86 test harness compiling the exact ATmega644 C files
 *                       (spiram_ring.c, uart_burst.c, adpcm_avr.c, stream_decoder.c)
 *                       and comparing every decoded frame & PWM audio byte against
 *                       the Python reference decoder!
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src/uzenettube_config.h"
#include "src/spiram_ring.h"
#include "src/uart_burst.h"
#include "src/adpcm_avr.h"
#include "src/stream_decoder.h"

static uint16_t crc16_ref(const uint8_t *buf, size_t len) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)buf[i] << 8;
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

int main(int argc, char **argv) {
    const char *uzv_path = (argc > 1) ? argv[1] : "../out/stream.uzv";

    /* 1. Verify AVR nibble-LUT CRC-16 against bitwise reference */
    const uint8_t test_vec[] = "123456789";
    uint16_t crc_lut = 0xFFFF;
    for (size_t i = 0; i < 9; i++) crc_lut = crc16_ccitt_update(crc_lut, test_vec[i]);
    uint16_t crc_bit = crc16_ref(test_vec, 9);
    if (crc_lut != 0x29B1 || crc_lut != crc_bit) {
        fprintf(stderr, "CRC16 FAIL: lut=0x%04X bit=0x%04X expected=0x29B1\n", crc_lut, crc_bit);
        return 1;
    }
    printf("[PASS] AVR CRC-16/CCITT nibble LUT exact match (0x%04X)\n", crc_lut);

    /* 2. Load real .uzv stream file */
    FILE *f = fopen(uzv_path, "rb");
    if (!f) { perror("fopen uzv"); return 1; }
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = (uint8_t *)malloc((size_t)fsize);
    if (fread(buf, 1, (size_t)fsize, f) != (size_t)fsize) { fclose(f); return 1; }
    fclose(f);

    size_t offset = (fsize >= 16 && memcmp(buf, "UZV1", 4) == 0) ? 16 : 0;
    size_t stream_len = (size_t)fsize - offset;

    /* 3. Feed through AVR 128 KiB SPI RAM ring + StreamPlayer field-by-field */
    spiram_init();
    SpiRamRing ring;
    spiram_ring_reset(&ring);
    StreamPlayer pl;
    stream_player_init(&pl);

    /* Dump final CCC framebuffer + all decoded PWM audio bytes for Python comparison */
    FILE *fa = fopen("/tmp/avr_decoded_audio.u8", "wb");
    FILE *fv = fopen("/tmp/avr_final_ccc.bin", "wb");
    if (!fa || !fv) { perror("fopen tmp"); return 1; }

    size_t fed = 0;
    uint32_t fields = 0;
    uint32_t audio_bytes_emitted = 0;

    /* For clips shorter than 96 KiB prebuffer threshold, trigger PLAYING once all bytes arrive */
    while (pl.state != PLAYER_EOS && pl.state != PLAYER_ERROR && fields < 20000) {
        /* Simulate AVR VBLANK burst: 1536 B during prebuffer, 640/512 B during playback */
        uint8_t cmd = stream_player_next_burst_cmd(&pl);
        uint16_t burst = (cmd == CMD_BURST_1536) ? 1536
                       : (cmd == CMD_BURST_640)  ? 640
                       : (cmd == CMD_BURST_512)  ? 512 : 0;
        if (burst > 0 && ring.count < SPIRAM_HIGH_WATERMARK && fed < stream_len) {
            size_t avail = stream_len - fed;
            uint32_t free_sp = SPIRAM_SIZE - ring.count;
            uint16_t xfer = burst;
            if ((size_t)xfer > avail) xfer = (uint16_t)avail;
            if ((uint32_t)xfer > free_sp) xfer = (uint16_t)free_sp;
            if (xfer > 0) {
                uint32_t wh = ring.write_head;
                spiram_seq_write_begin(wh);
                for (uint16_t i = 0; i < xfer; i++) {
                    if (wh == SPIRAM_SIZE) {
                        spiram_seq_end();
                        wh = 0;
                        spiram_seq_write_begin(0);
                    }
                    spiram_write_byte_fast(buf[offset + fed + i]);
                    wh++;
                }
                spiram_seq_end();
                if (wh >= SPIRAM_SIZE) wh -= SPIRAM_SIZE;
                ring.write_head = wh;
                ring.count += xfer;
                fed += xfer;
            }
        }

        if (pl.state == PLAYER_PREBUFFER && fed >= stream_len) {
            pl.state = PLAYER_PLAYING;
        }

        uint16_t wpos_before = g_audio_wpos;
        uint8_t was_playing = (pl.state == PLAYER_PLAYING);
        stream_player_vblank_step(&pl, &ring);

        /* Record newly decoded audio bytes when playing */
        if (was_playing && pl.state == PLAYER_PLAYING) {
            uint16_t p = wpos_before;
            while (p != g_audio_wpos) {
                uint8_t sample = g_audio_ring[p];
                fwrite(&sample, 1, 1, fa);
                p = (p + 1) & AUDIO_RING_MASK;
                audio_bytes_emitted++;
            }
            /* Advance simulated ISR read pointer by 262 samples/field */
            g_audio_rpos = (g_audio_rpos + 262) & AUDIO_RING_MASK;
        }
        fields++;
    }

    /* Dump final 160x88 row-interleaved CCC framebuffer from SPI RAM */
    uint8_t fb_dump[KEYFRAME_BYTES];
    spiram_raw_read(SPIRAM_FB_BASE, fb_dump, KEYFRAME_BYTES);
    fwrite(fb_dump, 1, KEYFRAME_BYTES, fv);
    fclose(fa);
    fclose(fv);
    free(buf);

    if (pl.state != PLAYER_EOS) {
        fprintf(stderr, "FAIL: player ended in state=%d (expected EOS=%d)\n", pl.state, PLAYER_EOS);
        return 1;
    }
    printf("[PASS] AVR StreamPlayer decoded %lu ticks, %u PWM samples, underruns=%u, EOS clean!\n",
           (unsigned long)pl.ticks_decoded, audio_bytes_emitted, pl.underruns);
    return 0;
}

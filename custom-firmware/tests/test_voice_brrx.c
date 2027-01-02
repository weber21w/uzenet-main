/*
 *  Host unit test for UzeNet Voice Coprocessor BRR2 / BRR2_F01 / BRR3 codecs
 *  (UN_VOICE_CODEC_BRR2=5, UN_VOICE_CODEC_BRR3=6, UN_VOICE_CODEC_BRR2_F01=7).
 *
 *  Verifies:
 *    1. Unified BRR2 / BRR2_F01 / BRR3 block encode/decode bit-exactness & SNR
 *    2. BRR2_F01 zero-overflow invariant (no clamping needed on AVR decoder)
 *    3. Full-duplex un_voice_tick + UV3 relay pack/unpack across asymmetric codecs
 *    4. Non-block-aligned uplink fragment buffering (ul_brr_frag[7])
 *    5. UN_VOICE_RX_AUTO 60-frame exact fractional block cadence (zero drift)
 *    6. UN_VOICE_TX_HAS_STATE state seeding & ESP-flash BRR2/BRR3 clip looping
 */
#include "un_relay.h"
#include "un_voice_core.h"
#include "uzenet_coproc.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    uint8_t pkts[32][UN_VOICE_UDP_MAX_PKT];
    uint16_t lens[32];
    unsigned count;
    const uint8_t *flash_data;
    uint32_t flash_len;
} TestHarness;

static void on_send_udp(void *u, const uint8_t *pkt, uint16_t len) {
    TestHarness *h = (TestHarness *)u;
    assert(h->count < 32u && len <= UN_VOICE_UDP_MAX_PKT);
    memcpy(h->pkts[h->count], pkt, len);
    h->lens[h->count] = len;
    h->count++;
}

static int on_flash_read(void *u, uint32_t off, uint8_t *dst, uint16_t len) {
    TestHarness *h = (TestHarness *)u;
    if (!h->flash_data || off + len > h->flash_len) return -1;
    memcpy(dst, h->flash_data + off, len);
    return 0;
}

static int32_t isin_q15(uint32_t phase_q8) {
    static const int16_t qsin[17] = {
        0, 3212, 6393, 9512, 12539, 15446, 18204, 20787,
        23170, 25329, 27245, 28898, 30273, 31356, 32137, 32609, 32767
    };
    uint32_t idx = (phase_q8 >> 2) & 63u;
    uint32_t q = idx >> 4;
    uint32_t p = idx & 15u;
    if (q == 0u) return qsin[p];
    if (q == 1u) return qsin[16u - p];
    if (q == 2u) return -qsin[p];
    return -qsin[16u - p];
}

static int16_t ref_pred_f1(int8_t s1) {
    int16_t q = (s1 < 0) ? (int16_t)(-((-(int16_t)s1 + 15) >> 4))
                         : (int16_t)((int16_t)s1 >> 4);
    return (int16_t)s1 - q;
}

static void test_brr2_f01_zero_overflow(void) {
    int8_t e1 = 0, e2 = 0, d1 = 0, d2 = 0;
    uint32_t prng = 0x2468ACE1u;

    for (unsigned blk = 0; blk < 32u; ++blk) {
        int16_t in16[16], out16[16];
        uint8_t wire5[5];
        for (unsigned k = 0; k < 16u; ++k) {
            if (blk < 8u) {
                in16[k] = ((k & 3u) < 2u) ? 32767 : -32768;
            } else if (blk < 16u) {
                unsigned idx = blk * 16u + k;
                in16[k] = (int16_t)((isin_q15((idx * 520u * 256u) / 7867u) * 32000) >> 15);
            } else {
                prng ^= prng << 13; prng ^= prng >> 17; prng ^= prng << 5;
                in16[k] = (int16_t)prng;
            }
        }
        un_voice_brrx_enc_block(in16, &e1, &e2, wire5, UN_VOICE_CODEC_BRR2_F01);
        assert((wire5[0] & 3u) <= 1u); /* f0 or f1 only */

        /* Explicitly verify zero-clamp decoder never overflows int8 [-128..127] */
        uint8_t step = (uint8_t)(wire5[0] >> 2);
        uint8_t filt = (uint8_t)(wire5[0] & 1u);
        int16_t dd1 = (int16_t)((step + 1u) >> 1);
        int16_t dd3 = (int16_t)(step + dd1);
        int16_t dl[4] = { (int16_t)(-dd3), (int16_t)(-dd1), dd1, dd3 };
        int8_t cs1 = d1;
        for (unsigned k = 0; k < 16u; ++k) {
            uint8_t c = (uint8_t)((wire5[1u + (k >> 2)] >> ((k & 3u) << 1)) & 3u);
            int16_t pr = filt ? ref_pred_f1(cs1) : 0;
            int16_t v = pr + dl[c];
            assert(v >= -128 && v <= 127);
            cs1 = (int8_t)v;
        }

        un_voice_brrx_dec_block(wire5, &d1, &d2, out16, 0u);
        assert(e1 == d1 && e2 == d2 && cs1 == d1);
    }
}

static void test_brr2_and_brr3_snr(void) {
    const uint8_t codecs[2] = { UN_VOICE_CODEC_BRR2, UN_VOICE_CODEC_BRR3 };
    const uint64_t min_ratio[2] = { 60ULL, 250ULL }; /* >= 17.8 dB BRR2, >= 24.0 dB BRR3 */

    for (unsigned ci = 0; ci < 2u; ++ci) {
        uint8_t codec = codecs[ci];
        uint8_t is_brr3 = (codec == UN_VOICE_CODEC_BRR3) ? 1u : 0u;
        int8_t e1 = 0, e2 = 0, d1 = 0, d2 = 0;
        uint64_t sig_p = 0u, err_p = 0u;

        for (unsigned blk = 0; blk < 48u; ++blk) {
            int16_t in16[16], out16[16];
            uint8_t wire[7];
            for (unsigned k = 0; k < 16u; ++k) {
                unsigned idx = blk * 16u + k;
                int32_t s = ((isin_q15((idx * 220u * 256u) / 7867u) * 16000) >> 15) +
                            ((isin_q15((idx * 690u * 256u) / 7867u) * 8000) >> 15);
                in16[k] = (int16_t)s;
            }
            un_voice_brrx_enc_block(in16, &e1, &e2, wire, codec);
            un_voice_brrx_dec_block(wire, &d1, &d2, out16, is_brr3);
            assert(e1 == d1 && e2 == d2);
            for (unsigned k = 0; k < 16u; ++k) {
                int64_t ref = (int64_t)in16[k];
                int64_t diff = ref - (int64_t)out16[k];
                sig_p += (uint64_t)(ref * ref);
                err_p += (uint64_t)(diff * diff);
            }
        }
        assert(sig_p > min_ratio[ci] * (err_p + 1ULL));
    }
}

static void test_end_to_end_uv3_and_auto_cadence(void) {
    const struct { uint8_t ul, net, dl; } modes[3] = {
        { UN_VOICE_CODEC_PCM8, UN_VOICE_CODEC_BRR2, UN_VOICE_CODEC_PCM8 },
        { UN_VOICE_CODEC_BRR2, UN_VOICE_CODEC_BRR2, UN_VOICE_CODEC_BRR2_F01 },
        { UN_VOICE_CODEC_BRR2, UN_VOICE_CODEC_BRR3, UN_VOICE_CODEC_BRR3 }
    };

    for (unsigned m = 0; m < 3u; ++m) {
        un_voice_ctx_t tx_v, rx_v;
        TestHarness h_tx = {0}, h_rx = {0};
        un_voice_plat_t p_tx = { &h_tx, on_send_udp, NULL };
        un_voice_plat_t p_rx = { &h_rx, on_send_udp, NULL };
        int8_t ul_s1 = 0, ul_s2 = 0, dl_s1 = 0, dl_s2 = 0;
        uint8_t ul_pend[8];
        unsigned ul_pend_n = 0u;
        int max_peak = 0;
        unsigned rx_samples = 0u;

        un_voice_init(&tx_v, &p_tx);
        un_voice_init(&rx_v, &p_rx);
        un_voice_open(&tx_v, UN_VOICE_MODE_ROOM_UDP,
                      UN_VOICE_UART_CODEC(modes[m].ul, modes[m].dl),
                      modes[m].net, 2u, UN_VOICE_CFG_FULL_DUPLEX | UN_VOICE_CFG_MIX_MULTI,
                      0x55AA1234u, 0u, 5000u, 5001u);
        un_voice_open(&rx_v, UN_VOICE_MODE_ROOM_UDP,
                      UN_VOICE_UART_CODEC(modes[m].ul, modes[m].dl),
                      modes[m].net, 2u, UN_VOICE_CFG_FULL_DUPLEX | UN_VOICE_CFG_MIX_MULTI,
                      0x55AA1234u, 1u, 5001u, 5000u);

        for (unsigned fr = 0; fr < 24u; ++fr) {
            uint32_t now_ms = 1000u + fr * 17u;
            uint8_t tx_buf[144], rx_buf[144];
            uint8_t tx_n = 0u, st = 0u, talk = 0u;

            if (modes[m].ul == UN_VOICE_CODEC_PCM8) {
                for (unsigned k = 0; k < 131u; ++k) {
                    unsigned idx = fr * 131u + k;
                    int8_t s = (int8_t)((isin_q15((idx * 440u * 256u) / 7867u) * 96) >> 15);
                    tx_buf[tx_n++] = (uint8_t)s;
                }
            } else {
                uint8_t blk_bytes[40];
                for (unsigned b = 0; b < 8u; ++b) {
                    int16_t pcm[16];
                    for (unsigned k = 0; k < 16u; ++k) {
                        unsigned idx = fr * 128u + b * 16u + k;
                        pcm[k] = (int16_t)((isin_q15((idx * 440u * 256u) / 7867u) * 24000) >> 15);
                    }
                    un_voice_brrx_enc_block(pcm, &ul_s1, &ul_s2, blk_bytes + b * 5u, UN_VOICE_CODEC_BRR2);
                }
                memcpy(tx_buf, ul_pend, ul_pend_n);
                tx_n = (uint8_t)ul_pend_n;
                memcpy(tx_buf + tx_n, blk_bytes, 37u); /* Intentional non-5B split */
                tx_n = (uint8_t)(tx_n + 37u);
                memcpy(ul_pend, blk_bytes + 37u, 3u);
                ul_pend_n = 3u;
            }

            (void)un_voice_tick(&tx_v, (fr == 0u) ? UN_VOICE_TX_RESET : 0u,
                                0u, tx_buf, tx_n, &st, &talk, NULL, 0u, now_ms);

            for (unsigned p = 0; p < h_tx.count; ++p) {
                uint8_t uv3_rec[UV3_VOICE_MAX_REC];
                uint8_t uv_back[UN_VOICE_UDP_MAX_PKT];
                assert((h_tx.pkts[p][7] & 0x07u) == modes[m].net);
                uint8_t rn = uv3_pack_voice_from_uv(h_tx.pkts[p], h_tx.lens[p], uv3_rec);
                assert(rn > UV3_VOICE_HDR_SIZE);
                uint16_t un = uv3_unpack_voice_to_uv(uv3_rec, rn, 0x55AA1234u, uv_back, sizeof(uv_back));
                assert(un == h_tx.lens[p] && memcmp(uv_back, h_tx.pkts[p], un) == 0);
                un_voice_rx_udp(&rx_v, uv_back, un, now_ms);
            }
            h_tx.count = 0u;

            uint8_t rx_n = un_voice_tick(&rx_v, 0u, UN_VOICE_RX_AUTO,
                                         NULL, 0u, &st, &talk, rx_buf, sizeof(rx_buf), now_ms);
            if (rx_n > 0u) {
                assert((st & UN_VOICE_ST_RX_ACTIVE) != 0u);
                if (st & UN_VOICE_ST_RX_RESET) { dl_s1 = 0; dl_s2 = 0; }
                if (modes[m].dl == UN_VOICE_CODEC_PCM8) {
                    for (unsigned i = 0; i < rx_n; ++i) {
                        int v = (int)(int8_t)rx_buf[i];
                        if (v < 0) v = -v;
                        if (v > max_peak) max_peak = v;
                        rx_samples++;
                    }
                } else {
                    uint8_t is_b3 = (modes[m].dl == UN_VOICE_CODEC_BRR3) ? 1u : 0u;
                    uint8_t blk_b = is_b3 ? 7u : 5u;
                    assert((rx_n % blk_b) == 0u);
                    for (unsigned off = 0; off < rx_n; off += blk_b) {
                        int16_t out16[16];
                        un_voice_brrx_dec_block(rx_buf + off, &dl_s1, &dl_s2, out16, is_b3);
                        for (unsigned k = 0; k < 16u; ++k) {
                            int v = (int)(out16[k] >> 8);
                            if (v < 0) v = -v;
                            if (v > max_peak) max_peak = v;
                            rx_samples++;
                        }
                    }
                }
            }
        }
        assert(max_peak >= 55 && rx_samples >= 1500u);
    }

    /* 60-frame UN_VOICE_RX_AUTO exact fractional rate + BRR2/BRR3 flash clip loop + TX_HAS_STATE */
    {
        un_voice_ctx_t v;
        uint8_t clip_brr[5u * 6u];
        int8_t cs1 = 0, cs2 = 0;
        for (unsigned b = 0; b < 6u; ++b) {
            int16_t pcm[16];
            for (unsigned k = 0; k < 16u; ++k) {
                unsigned idx = b * 16u + k;
                pcm[k] = (int16_t)((isin_q15((idx * 500u * 256u) / 7867u) * 20000) >> 15);
            }
            un_voice_brrx_enc_block(pcm, &cs1, &cs2, clip_brr + b * 5u, UN_VOICE_CODEC_BRR2);
        }
        TestHarness fh = { .flash_data = clip_brr, .flash_len = sizeof(clip_brr) };
        un_voice_plat_t plat = { &fh, on_send_udp, on_flash_read };
        un_voice_init(&v, &plat);
        un_voice_open(&v, UN_VOICE_MODE_LOOPBACK,
                      UN_VOICE_UART_CODEC(UN_VOICE_CODEC_BRR2, UN_VOICE_CODEC_BRR2),
                      UN_VOICE_CODEC_BRR2, 2u, UN_VOICE_CFG_FULL_DUPLEX, 1u, 0u, 0u, 0u);
        un_voice_clip(&v, 0u, sizeof(clip_brr), UN_VOICE_CODEC_BRR2, 128u, UN_VOICE_CLIP_LOOP);

        unsigned total_blks = 0u;
        uint8_t st, talk, out[144];
        for (unsigned fr = 0; fr < 60u; ++fr) {
            uint8_t n = un_voice_tick(&v, 0u, UN_VOICE_RX_AUTO, NULL, 0u, &st, &talk, out, sizeof(out), 2000u + fr * 17u);
            assert(n == 40u || n == 45u);
            total_blks += (unsigned)(n / 5u);
        }
        assert(total_blks == 491u && v.dl_brr_frac == 4u);

        /* Verify UN_VOICE_TX_HAS_STATE seeds BRR s1/s2 */
        uint8_t tx_st[8] = { 40u, 35u, 0u, 0x01u, 0u, 0u, 0u, 0u };
        (void)un_voice_tick(&v, UN_VOICE_TX_HAS_STATE, 40u, tx_st, sizeof(tx_st), &st, &talk, out, sizeof(out), 4000u);
        assert(v.ul_brr_s1 > 0 && v.ul_brr_s1 < 40);
    }
}

int main(void) {
    test_brr2_f01_zero_overflow();
    test_brr2_and_brr3_snr();
    test_end_to_end_uv3_and_auto_cadence();
    puts("PASS: BRR2 / BRR2_F01 / BRR3 voice core codecs, zero-overflow invariant, UV3 relay, RX_AUTO cadence, clips, and TX_HAS_STATE");
    return 0;
}

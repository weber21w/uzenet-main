/* Portable bit-exact HuC6280 Soukoban World MML Sound Driver.
 * Direct translation of Bank 0C ($A000..$A310, $B0F8..$BCD0).
 * Flash-optimized for AVR ATmega644 under PCE_AVR_COMPACT=1 (verified 0 mismatches
 * across all 24 Soukoban World tracks & SFX). */
#include "pce_driver.h"
#include <string.h>

#ifdef __AVR__
#include <avr/pgmspace.h>
static const uint8_t k_oct_off[8] PROGMEM = { 240u, 0u, 24u, 48u, 72u, 96u, 120u, 144u };
#define RD_OCT_OFF(i) pgm_read_byte(&k_oct_off[(i)])
#define PCE_NOINLINE  __attribute__((noinline))
#else
static const uint8_t k_oct_off[8] = { 240u, 0u, 24u, 48u, 72u, 96u, 120u, 144u };
#define RD_OCT_OFF(i) k_oct_off[(i)]
#define PCE_NOINLINE
#endif

/* Active stream cursor for zero-argument MML/drum fetches (cuts AVR call-site
 * register shuffling by ~600 B across 40+ switch cases). */
static uint16_t *g_pc;
static uint8_t   g_hint;

static PCE_NOINLINE uint8_t rd8_ff(uint16_t addr) {
    return pce_rom_read(addr, 0xFFu);
}

static PCE_NOINLINE uint16_t rd16_h(uint16_t addr, uint8_t hint) {
    uint8_t lo = pce_rom_read(addr, hint);
    uint8_t hi = pce_rom_read((uint16_t)(addr + 1u), hint);
    return (uint16_t)lo | ((uint16_t)hi << 8);
}

static PCE_NOINLINE uint16_t rd16_ff(uint16_t addr) {
    return rd16_h(addr, 0xFFu);
}

static PCE_NOINLINE uint8_t next8(void) {
    uint16_t p = *g_pc;
    *g_pc = (uint16_t)(p + 1u);
    return pce_rom_read(p, g_hint);
}

#if PCE_COMPACT_SFX
static int8_t sfx_slot_for_hw(uint8_t hw) {
    if (hw == 2u) return 6;
    if (hw == 4u) return 7;
    if (hw == 5u) return 8;
    return -1;
}
static uint8_t hw_for_logical(uint8_t lch) {
    if (lch < 6u) return lch;
    if (lch == 6u) return 2u;
    if (lch == 7u) return 4u;
    return 5u;
}
#else
static int8_t sfx_slot_for_hw(uint8_t hw) { return (int8_t)(6u + hw); }
static uint8_t hw_for_logical(uint8_t lch) { return (lch < 6u) ? lch : (uint8_t)(lch - 6u); }
#endif

#if PCE_AVR_COMPACT
static inline uint8_t ch_get_oct(const pce_ch_t *c) { return c->oct_poct & 0x0Fu; }
static inline void    ch_set_oct(pce_ch_t *c, uint8_t v) { c->oct_poct = (uint8_t)((c->oct_poct & 0xF0u) | (v & 0x0Fu)); }
static inline uint8_t ch_get_poct(const pce_ch_t *c) { return (uint8_t)(c->oct_poct >> 4); }
static inline void    ch_set_poct(pce_ch_t *c, uint8_t v) { c->oct_poct = (uint8_t)((c->oct_poct & 0x0Fu) | ((v & 0x0Fu) << 4)); }
static inline uint8_t ch_get_vib_id2(const pce_ch_t *c) { return (uint8_t)((c->vib_penv_id & 0x1Fu) << 1); }
static inline void    ch_set_vib_raw(pce_ch_t *c, uint8_t v) { c->vib_penv_id = (uint8_t)((c->vib_penv_id & 0xE0u) | (v & 0x1Fu)); }
static inline uint8_t ch_get_penv_id2(const pce_ch_t *c) { return (uint8_t)((c->vib_penv_id >> 5) << 1); }
static inline void    ch_set_penv_raw(pce_ch_t *c, uint8_t v) { c->vib_penv_id = (uint8_t)((c->vib_penv_id & 0x1Fu) | ((v & 0x07u) << 5)); }
static inline uint8_t ch_is_ch5(uint8_t lch) { return (uint8_t)(lch == 5u || lch == 8u); }
static inline uint8_t ch5_grp(uint8_t lch) { return (lch >= 6u) ? 1u : 0u; }
static inline uint8_t ch_get_noise(const pce_driver_t *d, uint8_t lch) {
    return ch_is_ch5(lch) ? d->ch5_noise[ch5_grp(lch)] : 0u;
}
static inline void ch_set_noise(pce_driver_t *d, uint8_t lch, uint8_t v) {
    if (ch_is_ch5(lch)) d->ch5_noise[ch5_grp(lch)] = v;
}
static inline uint8_t ch_calc_out_vol(const pce_ch_t *c) {
    if (c->gate == 0u) return 0u;
    int8_t v = (int8_t)(((c->env_val >> 10) & 0x1Fu) + (uint8_t)c->vol_off);
    return (v < 0) ? 0u : (uint8_t)v;
}
#else
static inline uint8_t ch_get_oct(const pce_ch_t *c) { return c->octave; }
static inline void    ch_set_oct(pce_ch_t *c, uint8_t v) { c->octave = v; }
static inline uint8_t ch_get_poct(const pce_ch_t *c) { return c->pitch_oct; }
static inline void    ch_set_poct(pce_ch_t *c, uint8_t v) { c->pitch_oct = v; }
static inline uint8_t ch_get_vib_id2(const pce_ch_t *c) { return c->vib_id; }
static inline void    ch_set_vib_raw(pce_ch_t *c, uint8_t v) { c->vib_id = (uint8_t)(v << 1); }
static inline uint8_t ch_get_penv_id2(const pce_ch_t *c) { return c->penv_id; }
static inline void    ch_set_penv_raw(pce_ch_t *c, uint8_t v) { c->penv_id = (uint8_t)(v << 1); }
static inline uint8_t ch_get_noise(const pce_driver_t *d, uint8_t lch) { return d->ch[lch].noise; }
static inline void    ch_set_noise(pce_driver_t *d, uint8_t lch, uint8_t v) { d->ch[lch].noise = v; }
static inline uint8_t ch_calc_out_vol(const pce_ch_t *c) { return c->out_vol; }
#endif

static PCE_NOINLINE void ch_stop(pce_driver_t *d, uint8_t lch) {
    d->ch[lch].flags = 0u;
    if (lch >= 6u) {
        uint8_t hw = hw_for_logical(lch);
        if (d->ch[hw].flags) d->ch[hw].wave &= 0x7Fu;
    }
}

void pce_driver_init(pce_driver_t *d) {
    memset(d, 0, sizeof(*d));
    d->req_bgm = 0x80u;
    d->req_sfx = 0x80u;
}

void pce_driver_play(pce_driver_t *d, uint8_t id) {
    if (id >= 0x80u) {
#if PCE_AVR_COMPACT
        if (id == 0x80u || id == 0x81u) d->ctl_bgm |= 0x01u;
        if (id == 0x80u || id == 0x82u) d->ctl_sfx |= 0x01u;
#else
        if (id == 0x80u) { d->arg_bgm = 0x3Fu; d->arg_sfx = 0x3Fu; d->ctl_bgm |= 1u; d->ctl_sfx |= 1u; }
        else if (id == 0x81u) { d->arg_bgm = 0x3Fu; d->ctl_bgm |= 1u; }
        else if (id == 0x82u) { d->arg_sfx = 0x3Fu; d->ctl_sfx |= 1u; }
        else if (id == 0x83u) { d->ctl_bgm |= 2u; d->ctl_sfx |= 2u; }
        else if (id == 0x84u) { d->ctl_bgm |= 2u; }
        else if (id == 0x86u) { d->ctl_bgm |= 4u; d->ctl_sfx |= 4u; }
        else if (id == 0x87u) { d->ctl_bgm |= 4u; }
#endif
        return;
    }
    if (id >= 0x19u) return;
    uint16_t hdr_ptr = rd16_ff((uint16_t)(0xAEE1u + ((uint16_t)id << 1)));
    uint8_t hdr = rd8_ff(hdr_ptr);
    if (!(hdr & 0x80u)) {
        d->req_bgm = id;
    } else if (hdr & 0x3Fu) {
        uint8_t cur = d->req_sfx;
        if (cur & 0x80u) {
            uint8_t any = 0u;
            for (uint8_t i = 6u; i < PCE_LOGICAL_CH; i++) if (d->ch[i].flags) any = 1u;
            if (!any) { d->req_sfx = id; d->cur_sfx_id = id; return; }
            cur = d->cur_sfx_id;
        }
        if (rd8_ff((uint16_t)(0xAED9u + id)) >= rd8_ff((uint16_t)(0xAED9u + cur))) {
            d->req_sfx = id;
            d->cur_sfx_id = id;
        }
    }
}

static PCE_NOINLINE void start_track_group(pce_driver_t *d, uint8_t id, uint8_t is_sfx) {
    uint16_t hdr_ptr = rd16_ff((uint16_t)(0xAEE1u + ((uint16_t)id << 1)));
    uint8_t mask = rd8_ff(hdr_ptr);
    uint16_t off = (uint16_t)(hdr_ptr + 1u);
    for (uint8_t hw = 0u; hw < 6u; hw++) {
        uint8_t bit = mask & 1u;
        mask >>= 1;
        if (!bit) continue;
        uint16_t ch_pc = rd16_ff(off);
        off += 2u;
        int8_t slot = is_sfx ? sfx_slot_for_hw(hw) : (int8_t)hw;
        if (slot < 0) continue;
        pce_ch_t *c = &d->ch[(uint8_t)slot];
        c->flags = 1u;
        c->dur = 1u;
        c->gate = 0u;
        c->quant = 0u;
        c->vib_delay = 0u;
#if !PCE_AVR_COMPACT
        c->penv_delay = 0u;
#endif
        ch_set_poct(c, 0u);
        c->detune = 0;
        c->sweep_step = 0u;
        c->sweep_hi = 0u;
        c->mode_sp = 0u;
        c->transpose = 0;
        c->tempo_mul = 0u;
        c->pc = ch_pc;
        c->loop_pc = ch_pc;
    }
#if !PCE_AVR_COMPACT
    d->fade_rate[is_sfx] = 0;
    d->fade_sub[is_sfx] = 0u;
#endif
}

/* $BA8E: scale signed 8-bit pitch delta by (pitch_oct - octave) */
static PCE_NOINLINE int16_t scale_pitch(const pce_ch_t *c, int8_t val) {
    uint16_t u = (uint16_t)(int16_t)val;
    uint8_t po = ch_get_poct(c);
    if (po == 0u) return (int16_t)u;
    int8_t sh = (int8_t)(po - ch_get_oct(c));
    if (sh > 0) u = (uint16_t)(u << (uint8_t)sh);
    else if (sh < 0) {
        u >>= (uint8_t)(-sh);
        if (u & 0xFF00u) u |= 0xFF00u;
    }
    return (int16_t)u;
}

#if PCE_AVR_COMPACT
static PCE_NOINLINE void apply_vib(pce_ch_t *c, uint16_t *pfreq) {
    uint8_t delay = c->vib_delay;
    if (delay == 0u) return;
    if (c->gate == 2u) { c->vib_pos = 0u; c->vib_cnt = (uint8_t)(delay - 1u); }
    if (c->vib_cnt != 0u) { c->vib_cnt--; return; }
    uint16_t tp = rd16_ff((uint16_t)(0xAEB7u + ch_get_vib_id2(c)));
    uint8_t pos = c->vib_pos;
    uint8_t v = rd8_ff((uint16_t)(tp + pos));
    if (v == 0x80u) {
        if (pos == 0u) return;
        pos = 0u; v = rd8_ff(tp);
    }
    *pfreq = (uint16_t)(*pfreq + (uint16_t)scale_pitch(c, (int8_t)v));
    c->vib_pos = (uint8_t)(pos + 1u);
}
#else
/* Shared helper for pitch-envelope (loop=0) and vibrato (loop=1) tables */
static PCE_NOINLINE void apply_pmod(const pce_ch_t *c, uint16_t *pfreq, uint16_t tbl_base,
                                    uint8_t id2, uint8_t delay, uint8_t *ppos, uint8_t *pcnt,
                                    uint8_t is_loop) {
    if (delay == 0u) return;
    if (c->gate == 2u) { *ppos = 0u; *pcnt = (uint8_t)(delay - 1u); }
    if (*pcnt != 0u) { (*pcnt)--; return; }
    uint16_t tp = rd16_ff((uint16_t)(tbl_base + id2));
    uint8_t pos = *ppos;
    uint8_t v = rd8_ff((uint16_t)(tp + pos));
    if (v == 0x80u) {
        if (pos == 0u) return;
        if (is_loop) { pos = 0u; v = rd8_ff(tp); }
        else         { v = rd8_ff((uint16_t)(tp + pos - 1u)); pos--; }
    }
    *pfreq = (uint16_t)(*pfreq + (uint16_t)scale_pitch(c, (int8_t)v));
    *ppos = (uint8_t)(pos + 1u);
}
#endif

/* $B2E7: MML sequence parser for logical channel lch */
static PCE_NOINLINE void ch_parse_mml(pce_driver_t *d, uint8_t lch) {
    pce_ch_t *c = &d->ch[lch];
    if (--c->dur != 0u) return;

    g_pc = &c->pc;
    g_hint = (lch < 6u) ? lch : 0xFFu;

    for (;;) {
        uint8_t op = next8();
        if (op < 0xD0u) {
            uint8_t dur = (c->tempo_mul != 0u)
                ? (uint8_t)(((op & 0x0Fu) + 1u) * c->tempo_mul)
                : next8();
            c->dur = dur;
            uint8_t gcnt = dur;
            if (pce_rom_read(c->pc, g_hint) != 0xDAu && c->quant != 0u && !(c->quant & 0x80u)) {
                gcnt = (uint8_t)(dur - (uint8_t)(c->quant * (dur >> 3)));
            }
            c->gate_cnt = gcnt;

            uint8_t hi = op & 0xF0u;
            if (hi == 0u) {
                c->gate = 0u;
            } else {
                uint8_t x = (uint8_t)((hi - 0x10u) >> 3);
                uint8_t mode = c->mode_sp & 0xF0u;
                uint8_t oct_off = RD_OCT_OFF(ch_get_oct(c) & 7u);
                if (mode == 0x00u) {
                    if ((c->flags & 0x20u) && c->gate != 3u) c->sweep_acc = c->base_freq;
                    c->base_freq = rd16_ff((uint16_t)(0xBD04u + (uint8_t)(x + oct_off + (uint8_t)c->transpose)));
                    ch_set_noise(d, lch, 0u);
                } else if (mode == 0x10u) {
                    if (c->gate != 3u) {
                        uint16_t dpc = rd16_ff((uint16_t)(0xB008u + (uint8_t)(x + oct_off)));
#if PCE_AVR_COMPACT
                        if (ch_is_ch5(lch)) d->ch5_drum_pc[ch5_grp(lch)] = dpc;
#else
                        c->drum_pc = dpc;
#endif
                        c->sweep_len = 0u;
                        c->sweep_acc &= 0xFF00u;
                    }
                } else {
                    ch_set_noise(d, lch, (uint8_t)((((uint8_t)(x + (uint8_t)c->transpose)) >> 1) | 0x80u));
                }
                c->gate = (c->gate == 3u) ? 1u : 2u;
            }
            return;
        }

        if (op >= 0xD1u && op <= 0xD7u) { ch_set_oct(c, op & 7u); continue; }

        uint8_t sp = c->mode_sp & 0x0Fu;
#if PCE_AVR_COMPACT
        /* Pre-fetch 1-byte argument once for all 1-arg MML opcodes (cuts ~150 B AVR Flash) */
        uint8_t v = 0u;
        if (op == 0xD0u || (op >= 0xDBu && op <= 0xDFu) || op == 0xE3u ||
            (op >= 0xE5u && op <= 0xE9u) || op == 0xECu || op == 0xEDu ||
            op == 0xF4u || op == 0xF8u) {
            v = next8();
        }
        switch (op) {
        case 0xD0u: c->tempo_mul = v; break;
        case 0xD8u: ch_set_oct(c, (uint8_t)(ch_get_oct(c) + 1u)); break;
        case 0xD9u: ch_set_oct(c, (uint8_t)(ch_get_oct(c) - 1u)); break;
        case 0xDAu: c->gate = 3u; break;
        case 0xDBu:
            if (v) { c->sweep_len = v; c->flags |= 0x20u; c->base_freq = 0u; }
            else   { c->flags &= ~0x20u; c->sweep_step = 0u; c->sweep_hi = 0u; }
            break;
        case 0xDCu: c->vol_off = (int8_t)(v - 0x1Fu); break;
        case 0xDDu: c->bal = v; break;
        case 0xDEu:
            if (v) c->quant = (uint8_t)(8u - v);
            else { c->quant |= 0x80u; c->env_cnt = 0u; }
            break;
        case 0xDFu: {
            int8_t nv = (int8_t)(c->vol_off + (int8_t)v);
            if (nv > 0) nv = 0; else if (nv < -31) nv = -31;
            c->vol_off = nv;
            break;
        }
        case 0xE1u: c->pc = c->loop_pc; break;
        case 0xE2u: c->loop_pc = c->pc; break;
        case 0xE3u:
            if ((uint8_t)(sp + 3u) <= PCE_STACK_DEPTH) {
                uint8_t *st = &c->stack[sp];
                st[0] = (uint8_t)c->pc; st[1] = (uint8_t)(c->pc >> 8); st[2] = v;
                c->mode_sp += 3u;
            }
            break;
        case 0xE4u:
            if (sp >= 3u) {
                uint8_t *st = &c->stack[sp];
                if (--st[-1] != 0u) c->pc = (uint16_t)st[-3] | ((uint16_t)st[-2] << 8);
                else c->mode_sp -= 3u;
            }
            break;
        case 0xE5u: c->wave = v; break;
        case 0xE6u: {
            uint8_t id2 = (uint8_t)(v << 1);
            c->env_id = id2;
            uint16_t ep = rd16_ff((uint16_t)(0xAE21u + id2));
            c->env_rel = (rd8_ff(ep) == 0xFBu) ? (int16_t)rd16_ff((uint16_t)(ep + 1u)) : 0;
            c->env_pos = 0u;
            break;
        }
        case 0xE7u: ch_set_vib_raw(c, v); c->vib_pos = 0u; break;
        case 0xE8u: c->vib_delay = v; c->vib_cnt = (uint8_t)(v - 1u); break;
        case 0xE9u: ch_set_poct(c, v); break;
        case 0xECu: c->detune = (int8_t)v; break;
        case 0xEDu: c->sweep_step = v; c->sweep_acc = 0u; break;
        case 0xEFu: c->pc = rd16_h(c->pc, g_hint); break;
        case 0xF0u:
            if ((uint8_t)(sp + 2u) <= PCE_STACK_DEPTH) {
                uint8_t *st = &c->stack[sp];
                st[0] = (uint8_t)c->pc; st[1] = (uint8_t)(c->pc >> 8);
                c->mode_sp += 2u;
            }
            c->pc = rd16_h(c->pc, g_hint);
            break;
        case 0xF1u:
            if (sp >= 2u) {
                uint8_t *st = &c->stack[sp];
                c->pc = (uint16_t)(((uint16_t)st[-2] | ((uint16_t)st[-1] << 8)) + 2u);
                c->mode_sp -= 2u;
            }
            break;
        case 0xF4u: {
            int8_t tr = (int8_t)(v << 1);
            for (uint8_t k = 0u; k < 6u; k++) if (d->ch[k].flags) d->ch[k].transpose = tr;
            break;
        }
        case 0xF8u: c->mode_sp = (uint8_t)(sp | (v << 4)); break;
        case 0xFFu: ch_stop(d, lch); return;
        }
#else
        switch (op) {
        case 0xD0u: c->tempo_mul = next8(); break;
        case 0xD8u: ch_set_oct(c, (uint8_t)(ch_get_oct(c) + 1u)); break;
        case 0xD9u: ch_set_oct(c, (uint8_t)(ch_get_oct(c) - 1u)); break;
        case 0xDAu: c->gate = 3u; break;
        case 0xDBu: {
            uint8_t v = next8();
            if (v) { c->sweep_len = v; c->flags |= 0x20u; c->base_freq = 0u; }
            else   { c->flags &= ~0x20u; c->sweep_step = 0u; c->sweep_hi = 0u; }
            break;
        }
        case 0xDCu: c->vol_off = (int8_t)(next8() - 0x1Fu); break;
        case 0xDDu: c->bal = next8(); break;
        case 0xDEu: {
            uint8_t v = next8();
            if (v) c->quant = (uint8_t)(8u - v);
            else { c->quant |= 0x80u; c->env_cnt = 0u; }
            break;
        }
        case 0xDFu: {
            int8_t v = (int8_t)(c->vol_off + (int8_t)next8());
            if (v > 0) v = 0; else if (v < -31) v = -31;
            c->vol_off = v;
            break;
        }
        case 0xE1u: c->pc = c->loop_pc; break;
        case 0xE2u: c->loop_pc = c->pc; break;
        case 0xE3u: {
            uint8_t cnt = next8();
            if ((uint8_t)(sp + 3u) <= PCE_STACK_DEPTH) {
                c->stack[sp] = (uint8_t)c->pc; c->stack[sp + 1u] = (uint8_t)(c->pc >> 8);
                c->stack[sp + 2u] = cnt;
                c->mode_sp = (uint8_t)((c->mode_sp & 0xF0u) | (sp + 3u));
            }
            break;
        }
        case 0xE4u:
            if (sp >= 3u) {
                if (--c->stack[sp - 1u] != 0u)
                    c->pc = (uint16_t)c->stack[sp - 3u] | ((uint16_t)c->stack[sp - 2u] << 8);
                else
                    c->mode_sp = (uint8_t)((c->mode_sp & 0xF0u) | (sp - 3u));
            }
            break;
        case 0xE5u: c->wave = next8(); break;
        case 0xE6u: {
            uint8_t id2 = (uint8_t)(next8() << 1);
            c->env_id = id2;
            uint16_t ep = rd16_ff((uint16_t)(0xAE21u + id2));
            c->env_rel = (rd8_ff(ep) == 0xFBu) ? (int16_t)rd16_ff((uint16_t)(ep + 1u)) : 0;
            c->env_pos = 0u;
            break;
        }
        case 0xE7u: ch_set_vib_raw(c, next8()); c->vib_pos = 0u; break;
        case 0xE8u: { uint8_t v = next8(); c->vib_delay = v; c->vib_cnt = (uint8_t)(v - 1u); break; }
        case 0xE9u: ch_set_poct(c, next8()); break;
        case 0xEAu: ch_set_penv_raw(c, next8()); c->penv_pos = 0u; break;
        case 0xEBu: { uint8_t v = next8(); c->penv_delay = v; c->penv_cnt = (uint8_t)(v - 1u); break; }
        case 0xECu: c->detune = (int8_t)next8(); break;
        case 0xEDu: c->sweep_step = next8(); c->sweep_acc = 0u; break;
        case 0xEFu: c->pc = rd16_h(c->pc, g_hint); break;
        case 0xF0u:
            if ((uint8_t)(sp + 2u) <= PCE_STACK_DEPTH) {
                uint8_t *st = &c->stack[sp];
                st[0] = (uint8_t)c->pc; st[1] = (uint8_t)(c->pc >> 8);
                c->mode_sp += 2u;
            }
            c->pc = rd16_h(c->pc, g_hint);
            break;
        case 0xF1u:
            if (sp >= 2u) {
                uint8_t *st = &c->stack[sp];
                c->pc = (uint16_t)(((uint16_t)st[-2] | ((uint16_t)st[-1] << 8)) + 2u);
                c->mode_sp -= 2u;
            }
            break;
        case 0xF2u: c->transpose = (int8_t)(next8() << 1); break;
        case 0xF4u: {
            int8_t tr = (int8_t)(next8() << 1);
            for (uint8_t k = 0u; k < 6u; k++) if (d->ch[k].flags) d->ch[k].transpose = tr;
            break;
        }
        case 0xF8u: c->mode_sp = (uint8_t)(sp | (next8() << 4)); break;
        case 0xFFu: ch_stop(d, lch); return;
        case 0xE0u: if (!(c->flags & 0x40u)) { c->flags |= 0x40u; c->pc = c->loop_pc; } break;
        case 0xEEu: { uint8_t v = next8(); c->sweep_hi = v; c->sweep_len = v; break; }
        case 0xF3u: c->transpose = (int8_t)(c->transpose + (int8_t)(next8() << 1)); break;
        case 0xF5u: case 0xF6u: case 0xF7u: case 0xFBu: c->pc++; break;
        case 0xFCu: break;
        case 0xF9u: c->pc = (c->flags & 0x40u) ? rd16_h(c->pc, g_hint) : (uint16_t)(c->pc + 2u); break;
        case 0xFAu:
            if (sp >= 3u && c->stack[sp - 1u] == 1u) {
                c->mode_sp = (uint8_t)((c->mode_sp & 0xF0u) | (sp - 3u));
                c->pc = rd16_h(c->pc, g_hint);
            } else c->pc += 2u;
            break;
        case 0xFDu: {
            uint8_t sub = next8();
            if (sub == 0u) d->req_sfx = next8();
            else if (sub == 1u) d->req_bgm = next8();
            else if (sub == 2u) c->quant &= 0x7Fu;
            break;
        }
        case 0xFEu: {
            uint8_t v = next8();
            if (v) { uint8_t g = (lch >= 6u) ? 1u : 0u; d->fade_rate[g] = (int8_t)v; d->fade_acc[g] = 0u; }
            break;
        }
        }
#endif
    }
}

/* $B79E: Drum macro update (only when mode==0x10 and gate!=0) */
static PCE_NOINLINE void ch_update_drum(pce_driver_t *d, uint8_t lch) {
#if PCE_AVR_COMPACT
    if (lch != 5u && lch != 8u) return;
    pce_ch_t *c = &d->ch[lch];
    if ((c->mode_sp & 0xF0u) != 0x10u || c->gate == 0u) return;
    uint8_t grp = (lch == 8u) ? 1u : 0u;
    g_pc = &d->ch5_drum_pc[grp];
    uint16_t *pfreq = &d->ch5_drum_freq[grp];
    g_hint = 7u; /* Dedicated 12 B drum macro cache slot in pce_audio.c */
#else
    pce_ch_t *c = &d->ch[lch];
    if ((c->mode_sp & 0xF0u) != 0x10u || c->gate == 0u) return;
    g_pc = &c->drum_pc;
    uint16_t *pfreq = &c->freq;
    g_hint = 0xFFu;
#endif
    for (;;) {
        uint8_t b = next8();
        if (b < 0x20u) {
#if PCE_AVR_COMPACT
            d->ch5_noise[grp] = (uint8_t)(b | 0x80u);
#else
            ch_set_noise(d, lch, (uint8_t)(b | 0x80u));
#endif
            return;
        }
        uint8_t hi = b & 0xF0u;
#if PCE_AVR_COMPACT
        uint8_t v = (hi >= 0xA0u && hi <= 0xE0u) ? next8() : 0u;
        switch (hi) {
        case 0x80u: {
            uint8_t cnt = (uint8_t)(c->sweep_acc & 0xFFu);
            if (cnt == 0u) cnt = pce_rom_read(*g_pc, 7u);
            cnt--;
            c->sweep_acc = (uint16_t)((c->sweep_acc & 0xFF00u) | cnt);
            *g_pc = cnt ? rd16_h((uint16_t)(*g_pc + 1u), 7u) : (uint16_t)(*g_pc + 3u);
            break;
        }
        case 0x90u: {
            uint8_t ns = d->ch5_noise[grp];
            if (ns & 0x80u) d->ch5_noise[grp] = (uint8_t)((((ns & 0x7Fu) + c->sweep_len) & 0x1Fu) | 0x80u);
            else *pfreq = (uint16_t)((int16_t)(*pfreq) + (int16_t)(int8_t)c->sweep_len);
            return;
        }
        case 0xA0u: c->sweep_len = v; break;
        case 0xB0u:
            *pfreq = (uint16_t)(((uint16_t)(b & 0x0Fu) << 8) | v);
            d->ch5_noise[grp] = 0u;
            return;
        case 0xC0u: c->env_id = (uint8_t)(v << 1); c->env_rel = 0; break;
        case 0xD0u: c->bal = v; break;
        case 0xE0u: c->wave = v; break;
        case 0xF0u: c->gate = 0u; return;
        default: break;
        }
#else
        switch (hi) {
        case 0x70u: *g_pc = rd16_ff(*g_pc); break;
        case 0x80u: {
            uint8_t cnt = (uint8_t)(c->sweep_acc & 0xFFu);
            if (cnt == 0u) cnt = rd8_ff(*g_pc);
            cnt--;
            c->sweep_acc = (uint16_t)((c->sweep_acc & 0xFF00u) | cnt);
            *g_pc = cnt ? rd16_ff((uint16_t)(*g_pc + 1u)) : (uint16_t)(*g_pc + 3u);
            break;
        }
        case 0x90u: {
            uint8_t ns = ch_get_noise(d, lch);
            if (ns & 0x80u) ch_set_noise(d, lch, (uint8_t)((((ns & 0x7Fu) + c->sweep_len) & 0x1Fu) | 0x80u));
            else *pfreq = (uint16_t)((int16_t)(*pfreq) + (int16_t)(int8_t)c->sweep_len);
            return;
        }
        case 0xA0u: c->sweep_len = next8(); break;
        case 0xB0u:
            *pfreq = (uint16_t)(((uint16_t)(b & 0x0Fu) << 8) | next8());
            ch_set_noise(d, lch, 0u);
            return;
        case 0xC0u: c->env_id = (uint8_t)(next8() << 1); c->env_rel = 0; break;
        case 0xD0u: c->bal = next8(); break;
        case 0xE0u: c->wave = next8(); break;
        case 0xF0u: c->gate = 0u; return;
        default: break;
        }
#endif
    }
}

/* $B8B5: Pitch / portamento / sweep / detune / penv / vibrato */
static PCE_NOINLINE uint16_t ch_update_pitch(pce_driver_t *d, uint8_t lch) {
    pce_ch_t *c = &d->ch[lch];
    if ((c->mode_sp & 0xF0u) != 0u) {
#if PCE_AVR_COMPACT
        return ch_is_ch5(lch) ? d->ch5_drum_freq[ch5_grp(lch)] : c->base_freq;
#else
        return c->freq;
#endif
    }
    uint16_t freq = c->base_freq;

    if (c->flags & 0x20u) {
        if (c->sweep_acc != 0u) {
            freq = c->sweep_acc;
            if (c->gate == 2u) {
                if ((int16_t)(c->sweep_acc - c->base_freq) < 0) c->sweep_len |= 0x80u;
                else c->sweep_len &= 0x7Fu;
                c->sweep_step = 0u; c->sweep_hi = 0u;
            } else {
                uint16_t acc = (uint16_t)(((uint16_t)c->sweep_hi << 8) | c->sweep_step)
                             + (uint16_t)scale_pitch(c, (int8_t)(c->sweep_len & 0x7Fu));
                uint16_t step = acc >> 1;
                uint16_t nf = (c->sweep_len & 0x80u) ? (uint16_t)(c->sweep_acc + step) : (uint16_t)(c->sweep_acc - step);
                uint8_t done = (c->sweep_len & 0x80u)
                             ? (uint8_t)(nf >= c->base_freq)
                             : (uint8_t)((int16_t)nf < (int16_t)c->base_freq);
                if (done) freq = c->base_freq;
                else { freq = nf; c->sweep_step = (uint8_t)acc; c->sweep_hi = (uint8_t)(acc >> 8); }
            }
        }
    } else if (c->sweep_step != 0u) {
        uint8_t hold = 0u;
        if (c->gate == 2u) { c->sweep_acc = 0u; c->sweep_len = c->sweep_hi; }
        else if (c->sweep_hi != 0u && --c->sweep_len == 0u) { c->sweep_len++; hold = 1u; }
        if (!hold) c->sweep_acc = (uint16_t)(c->sweep_acc + (uint16_t)scale_pitch(c, (int8_t)c->sweep_step));
        freq = (uint16_t)(freq + c->sweep_acc);
    }

    if (c->detune != 0) freq = (uint16_t)(freq + (uint16_t)scale_pitch(c, c->detune));
#if PCE_AVR_COMPACT
    apply_vib(c, &freq);
#else
    apply_pmod(c, &freq, 0xB0E7u, ch_get_penv_id2(c), c->penv_delay, &c->penv_pos, &c->penv_cnt, 0u);
    apply_pmod(c, &freq, 0xAEB7u, ch_get_vib_id2(c),  c->vib_delay,  &c->vib_pos,  &c->vib_cnt,  1u);
#endif

#if !PCE_AVR_COMPACT
    c->freq = freq;
#endif
    return freq;
}

static uint16_t env_add_clamp(uint16_t val, int16_t delta) {
    uint16_t nv = (uint16_t)(val + (uint16_t)delta);
    if (nv & 0x8000u) nv = (delta < 0) ? 0u : 0x7C00u;
    return nv;
}

/* $BACF: Volume envelope update */
static PCE_NOINLINE void ch_update_env(pce_ch_t *c) {
    if (c->gate == 0u) {
#if !PCE_AVR_COMPACT
        c->out_vol = 0u;
#endif
        return;
    }
    uint8_t load_script = 0u;
    if (c->gate & 0x80u) {
        c->env_val = env_add_clamp(c->env_val, c->env_rel);
    } else if (c->gate == 2u && !(c->quant & 0x80u)) {
        c->gate = 1u;
        c->env_pos = 0u;
        load_script = 1u;
    } else {
        if (c->gate == 2u) c->gate = 1u;
        if (--c->gate_cnt == 0u) c->gate |= 0x80u;
        if (c->env_cnt == 0u) load_script = 1u;
        else {
            c->env_val = env_add_clamp(c->env_val, c->env_step);
            if (c->env_cnt != 0xFFu) c->env_cnt--;
        }
    }

    if (load_script) {
        uint16_t ep = rd16_ff((uint16_t)(0xAE21u + c->env_id));
        uint8_t pos = c->env_pos;
        for (;;) {
            uint16_t p = (uint16_t)(ep + pos);
            uint8_t cmd = rd8_ff(p);
            if (cmd == 0xFBu) {
                pos += 3u;
            } else if (cmd == 0xFCu) {
                c->env_val = rd16_ff((uint16_t)(p + 1u));
                pos += 3u;
                p += 3u;
                cmd = rd8_ff(p);
                if (cmd >= 0xFBu) { c->env_cnt = 0u; c->env_pos = pos; break; }
                goto do_ramp;
            } else if (cmd == 0xFDu) {
                c->wave = rd8_ff((uint16_t)(p + 1u));
                pos += 2u;
            } else if (cmd >= 0xFEu) {
                c->env_cnt = 0xFFu; c->env_step = 0; break;
            } else {
            do_ramp:
                c->env_cnt = (cmd == 0u) ? 0xFFu : cmd;
                c->env_step = (int16_t)rd16_ff((uint16_t)(p + 1u));
                c->env_pos = (uint8_t)(pos + 3u);
                break;
            }
        }
    }

#if !PCE_AVR_COMPACT
    int8_t v = (int8_t)(((c->env_val >> 10) & 0x1Fu) + (uint8_t)c->vol_off);
    c->out_vol = (v < 0) ? 0u : (uint8_t)v;
#endif
}

#if !PCE_AVR_COMPACT
static void process_ctrl_one(pce_driver_t *d, uint8_t bits, uint8_t is_sfx) {
    if (bits & 0x01u) {
        uint8_t mask = is_sfx ? d->arg_sfx : d->arg_bgm;
        for (uint8_t hw = 0u; hw < 6u; hw++) {
            uint8_t bit = mask & 1u; mask >>= 1;
            if (!bit) continue;
            int8_t slot = is_sfx ? sfx_slot_for_hw(hw) : (int8_t)hw;
            if (slot >= 0 && d->ch[(uint8_t)slot].flags) ch_stop(d, (uint8_t)slot);
        }
        return;
    }
    if (bits & 0x02u) {
        if (is_sfx) {
            for (uint8_t hw = 0u; hw < 6u; hw++) {
                int8_t slot = sfx_slot_for_hw(hw);
                if (slot >= 0 && d->ch[(uint8_t)slot].flags) d->ch[hw].wave &= 0x7Fu;
            }
            d->status &= ~0x40u;
        } else d->status &= ~0x80u;
    }
    if (bits & 0x04u) {
        if (is_sfx) {
            for (uint8_t i = 6u; i < PCE_LOGICAL_CH; i++) if (d->ch[i].flags) d->ch[i].wave &= 0x7Fu;
            d->status |= 0x40u;
        } else d->status |= 0x80u;
    }
    if (bits & 0x08u) { d->fade_rate[is_sfx] = (int8_t)(is_sfx ? d->arg_sfx : d->arg_bgm); d->fade_acc[is_sfx] = 0u; }
    if (bits & 0x10u) { d->fade_sub[is_sfx] = (is_sfx ? d->arg_sfx : d->arg_bgm) & 0x1Fu; }
}
static void update_fade(pce_driver_t *d, uint8_t is_sfx) {
    int8_t rate = d->fade_rate[is_sfx];
    if (rate == 0) return;
    if (rate > 0) {
        uint8_t acc = (uint8_t)(d->fade_acc[is_sfx] + (uint8_t)rate);
        if (acc & 0x80u) { d->fade_sub[is_sfx]++; acc &= 0x7Fu; }
        d->fade_acc[is_sfx] = acc;
        if (d->fade_sub[is_sfx] >= 0x18u) {
            uint8_t lo = is_sfx ? 6u : 0u, hi = is_sfx ? PCE_LOGICAL_CH : 6u;
            for (uint8_t i = lo; i < hi; i++) if (d->ch[i].flags) ch_stop(d, i);
        }
    } else {
        uint8_t acc = (uint8_t)(d->fade_acc[is_sfx] + (uint8_t)(-rate));
        if (acc & 0x80u) {
            if (d->fade_sub[is_sfx] == 0u) { d->fade_rate[is_sfx] = 0; return; }
            d->fade_sub[is_sfx]--; acc &= 0x7Fu;
        }
        d->fade_acc[is_sfx] = acc;
    }
}
#endif

void pce_driver_tick(pce_driver_t *d) {
#if PCE_AVR_COMPACT
    if (d->ctl_sfx) { d->ctl_sfx = 0u; for (uint8_t i = 6u; i < PCE_LOGICAL_CH; i++) if (d->ch[i].flags) ch_stop(d, i); }
    if (d->ctl_bgm) { d->ctl_bgm = 0u; for (uint8_t i = 0u; i < 6u; i++) if (d->ch[i].flags) ch_stop(d, i); }
#else
    if (d->ctl_sfx) { uint8_t b = d->ctl_sfx; d->ctl_sfx = 0u; process_ctrl_one(d, b, 1u); }
    if (d->ctl_bgm) { uint8_t b = d->ctl_bgm; d->ctl_bgm = 0u; process_ctrl_one(d, b, 0u); }
#endif
    if (!(d->req_bgm & 0x80u)) { start_track_group(d, d->req_bgm, 0u); d->req_bgm |= 0x80u; d->status = (uint8_t)((d->status & 0xF0u) | 0x80u); }
    if (!(d->req_sfx & 0x80u)) { start_track_group(d, d->req_sfx, 1u); d->req_sfx |= 0x80u; d->status |= 0x40u; }

    uint16_t cur_freq[PCE_LOGICAL_CH];
    uint8_t active_mask = 0u;
    for (int8_t i = (int8_t)(PCE_LOGICAL_CH - 1u); i >= 0; i--) {
        uint8_t bit = (i >= 6) ? 0x40u : 0x80u;
        if (!(d->status & bit) || !d->ch[i].flags) continue;
        ch_parse_mml(d, (uint8_t)i);
        if (d->ch[i].flags) active_mask |= bit;
        ch_update_drum(d, (uint8_t)i);
        cur_freq[i] = ch_update_pitch(d, (uint8_t)i);
        ch_update_env(&d->ch[i]);
    }
#if !PCE_AVR_COMPACT
    if (d->status & 0x40u) update_fade(d, 1u);
    if (d->status & 0x80u) update_fade(d, 0u);
#endif

    for (uint8_t hw = 0u; hw < 6u; hw++) {
        int8_t src_idx = -1;
        uint8_t grp = 0u;
        int8_t sslot = sfx_slot_for_hw(hw);
        if (sslot >= 0 && (d->status & 0x40u)) {
#if PCE_AVR_COMPACT
            if (d->ch[(uint8_t)sslot].flags) { src_idx = sslot; grp = 1u; }
#else
            uint8_t f = d->ch[(uint8_t)sslot].flags & 0x8Fu;
            if (f != 0u && !(f & 0x80u)) { src_idx = sslot; grp = 1u; }
#endif
        }
        if (src_idx < 0 && (d->status & 0x80u)) {
#if PCE_AVR_COMPACT
            if (d->ch[hw].flags) { src_idx = (int8_t)hw; grp = 0u; }
#else
            uint8_t f = d->ch[hw].flags & 0x8Fu;
            if (f != 0u && !(f & 0x80u)) { src_idx = (int8_t)hw; grp = 0u; }
#endif
        }
        if (src_idx < 0) {
#if PCE_DIRECT_EMIT
            pce_hw_emit(hw, 0u, 0u, 0u, 0u, 0u);
#else
            d->psg[hw].ctrl = 0u;
#endif
        } else {
            pce_ch_t *src = &d->ch[(uint8_t)src_idx];
            src->wave |= 0x80u;
            uint8_t w = src->wave & 0x7Fu;
            uint8_t ns = ch_get_noise(d, (uint8_t)src_idx);
            uint8_t noise_out = (ns & 0x80u) ? ns : 0u;
            uint16_t fq = (ns & 0x80u) ? 0u : (cur_freq[(uint8_t)src_idx] & 0x0FFFu);
            int8_t v = (int8_t)ch_calc_out_vol(src);
#if !PCE_AVR_COMPACT
            v = (int8_t)(v - (int8_t)d->fade_sub[grp]);
            if (v < 0) v = 0;
#else
            (void)grp;
#endif
            uint8_t ctrl = (uint8_t)(0x80u | ((uint8_t)v & 0x1Fu));
#if PCE_DIRECT_EMIT
            pce_hw_emit(hw, ctrl, fq, src->bal, w, noise_out);
#else
            d->psg[hw].wave  = w;
            d->psg[hw].noise = noise_out;
            if (!(ns & 0x80u)) d->psg[hw].freq = fq;
            d->psg[hw].bal   = src->bal;
            d->psg[hw].ctrl  = ctrl;
#endif
        }
    }
    d->status = (uint8_t)((d->status & 0x3Fu) | active_mask);
}

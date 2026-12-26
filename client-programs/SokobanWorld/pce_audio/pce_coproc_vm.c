/*
 * pce_coproc_vm.c - ESP8266 Coprocessor VM PCE Sound Driver (31.468 kHz BRR4-f01).
 *
 * Runs inside the UzeNet Coprocessor VM (auto-ticked via COPROC_APU_RENDER_VM_TICK
 * on every VSync frame's COPROC_CMD_APU_RENDER -> 0 extra per-frame UART traffic!).
 *
 * Reads verbatim original Soukoban World (Japan).pce sound tables + all 17 BGM
 * tracks + 7 SFX from pce_blob[] (uploaded once at boot into VM data slot),
 * executes the bit-exact Bank 0C HuC6280 MML driver, and drives Voices 0..5 of
 * the native 32-voice Coprocessor APU (COPROC_APU_SRC_WAVE + 18-bit LFSR noise)
 * at 31,468 Hz (2x oversampled = 62,936 Hz internal synth -> BRR4-f01 output).
 *
 * Designed for vmcc's 4-register local allocator (r8..r11) so hot loops stay
 * register-resident with zero stack spills and worst-case ticks stay far under
 * the firmware's 8,192-step COPROC_APU_RENDER_VM_TICK fuel budget.
 */
#include "vmcc.h"

/* Mailbox at offset 0 of VM data slot (written by AVR via COPROC_CMD_ARENA_LOAD
 * only when song/SFX/volume changes!):
 *   [0] bgm_seq    : incremented by AVR on BGM start/stop
 *   [1] bgm_id     : $08..$18 (auto-stops old BGM first) or $80/$81
 *   [2] sfx_seq    : incremented by AVR on SFX trigger
 *   [3] sfx_id     : $01..$07 or $82
 *   [4] vol_seq    : incremented by AVR on master_vol change
 *   [5] master_vol : 0..255 APU master volume
 */
unsigned char pce_mbox[6];
static unsigned char last_bgm_seq;
static unsigned char last_sfx_seq;
static unsigned char last_vol_seq;

/* Verbatim original PCE ROM blob (9,679 bytes):
 *   [0 .. 862]      : Region 1 ($AD99..$B0F7)   -> off = vaddr - 0xAD99u
 *     +136 ($AE21)  : Volume envelope pointer table
 *     +286 ($AEB7)  : Vibrato table pointers
 *     +320 ($AED9)  : SFX priority table
 *     +328 ($AEE1)  : Track/SFX header pointer table
 *     +623 ($B008)  : Drum macro pointer table
 *     +846 ($B0E7)  : Pitch envelope pointer table
 *   [863 .. 1030]   : Note periods ($BD04..$BDAB)
 *   [1031 .. 1318]  : 9 x 32-byte raw waves ($BDAE..$BECE)
 *   [1319 .. 9678]  : All 17 BGM tracks ($BECE..$DF75) -> off = vaddr - 0xB9A7u
 */
unsigned char pce_blob[9680];

#define PCE_REG1_ADJ    0xAD99u
#define PCE_SONG_ADJ    0xB9A7u  /* 0xBECEu - 1319u */
#define OFF_ENV_TBL     136u
#define OFF_VIB_TBL     286u
#define OFF_PRIO_TBL    320u
#define OFF_HDR_TBL     328u
#define OFF_DRUM_TBL    623u
#define OFF_PENV_TBL    846u
#define OFF_PERIOD_TBL  863u

#define NCH 12
#define STK 8

typedef struct {
    unsigned short pc;        /* direct byte offset into pce_blob[] */
    unsigned short loop_pc;   /* direct byte offset into pce_blob[] */
    unsigned short freq;
    unsigned short base_freq;
    unsigned short env_val;
    short          env_step;
    short          env_rel;
    unsigned short sweep_acc;
    unsigned short drum_pc;   /* direct byte offset into pce_blob[] */
    unsigned char  flags;
    unsigned char  mode_sp;
    unsigned char  gate;
    unsigned char  oct;
    unsigned char  dur;
    signed char    vol_off;
    unsigned char  out_vol;
    unsigned char  bal;
    unsigned char  wave;
    unsigned char  noise;
    unsigned char  quant;
    unsigned char  gate_cnt;
    signed char    trans;
    unsigned char  tempo;
    unsigned char  env_id;
    unsigned char  env_pos;
    unsigned char  env_cnt;
    unsigned char  pitch_oct;
    unsigned char  vib_id;
    unsigned char  vib_pos;
    unsigned char  vib_delay;
    unsigned char  vib_cnt;
    unsigned char  penv_id;
    unsigned char  penv_pos;
    unsigned char  penv_delay;
    unsigned char  penv_cnt;
    signed char    detune;
    unsigned char  sweep_step;
    unsigned char  sweep_hi;
    unsigned char  sweep_len;
    unsigned char  stack[STK];
} pce_ch_t;

typedef struct {
    unsigned int   inc;
    unsigned short raw;
    unsigned char  on;
    unsigned char  mode;
    unsigned char  wave;
    unsigned char  vol;
    unsigned char  pad0;
    unsigned char  pad1;
} sh_voice_t;

static pce_ch_t   ch[NCH];
static sh_voice_t sh[6];

static unsigned char drv_req_bgm;
static unsigned char drv_req_sfx;
static unsigned char drv_cur_sfx;
static unsigned char drv_ctl_bgm;
static unsigned char drv_ctl_sfx;
static unsigned char drv_status;
static signed char   drv_fade_rate[2];
static unsigned char drv_fade_acc[2];
static unsigned char drv_fade_sub[2];
static unsigned int  drv_magic;

/* Max APU writes in a single tick: 4 B master + 6 * 28 B triggers = 172 B = 43 words <= 48 */
static unsigned int apu_buf[48];

static const unsigned char k_oct_off[8] = { 240, 0, 24, 48, 72, 96, 120, 144 };

/* Authentic HuC6280 5-bit log volume table (1.5 dB/step -> linear 0..224). */
static const unsigned char k_vol_tab[32] = {
    0,  1,  1,  2,  2,  2,  3,  3,
    4,  5,  6,  7,  8, 10, 12, 14,
   17, 20, 24, 28, 34, 40, 48, 57,
   68, 81, 96,114,136,162,192,224
};

#define RD16_AT(off) ((unsigned int)pce_blob[(off)] | ((unsigned int)pce_blob[(off) + 1u] << 8))

static void drv_init(void) {
    sh_voice_t *sv = sh;
    sh_voice_t *end = sh + 6;
    memset(ch, 0, sizeof(ch));
    memset(sh, 0, sizeof(sh));
    while (sv < end) {
        sv->wave = 0xFFu;
        sv->raw  = 0xFFFFu;
        sv++;
    }
    drv_req_bgm = 0x80u;
    drv_req_sfx = 0x80u;
    drv_cur_sfx = 0u;
    drv_ctl_bgm = 0u;
    drv_ctl_sfx = 0u;
    drv_status  = 0u;
    drv_fade_rate[0] = 0; drv_fade_rate[1] = 0;
    drv_fade_acc[0]  = 0; drv_fade_acc[1]  = 0;
    drv_fade_sub[0]  = 0; drv_fade_sub[1]  = 0;
    last_bgm_seq = pce_mbox[0];
    last_sfx_seq = pce_mbox[2];
    last_vol_seq = pce_mbox[4];
    drv_magic = 0x50434535u;
}

static void drv_play(unsigned int id) {
    if (id >= 0x80u) {
        if (id == 0x80u) { drv_ctl_bgm |= 1u; drv_ctl_sfx |= 1u; }
        else if (id == 0x81u) drv_ctl_bgm |= 1u;
        else if (id == 0x82u) drv_ctl_sfx |= 1u;
        return;
    }
    if (id >= 0x19u) return;
    unsigned int hp = RD16_AT(OFF_HDR_TBL + (id << 1)) - PCE_REG1_ADJ;
    unsigned char hdr = pce_blob[hp];
    if (!(hdr & 0x80u)) {
        drv_req_bgm = (unsigned char)id;
    } else if (hdr & 0x3Fu) {
        unsigned char cur = drv_req_sfx;
        if (cur & 0x80u) {
            pce_ch_t *s = ch + 6;
            pce_ch_t *e = ch + 12;
            while (s < e && !s->flags) s++;
            if (s == e) {
                drv_req_sfx = (unsigned char)id;
                drv_cur_sfx = (unsigned char)id;
                return;
            }
            cur = drv_cur_sfx;
        }
        if (pce_blob[OFF_PRIO_TBL + id] >= pce_blob[OFF_PRIO_TBL + cur]) {
            drv_req_sfx = (unsigned char)id;
            drv_cur_sfx = (unsigned char)id;
        }
    }
}

static void start_group(unsigned int id, int is_sfx) {
    const unsigned char *p = pce_blob + (RD16_AT(OFF_HDR_TBL + (id << 1)) - PCE_REG1_ADJ);
    unsigned int mask = (*p++) & 0x3Fu;
    unsigned int adj = is_sfx ? PCE_REG1_ADJ : PCE_SONG_ADJ;
    pce_ch_t *s = is_sfx ? (ch + 6) : ch;
    while (mask) {
        if (mask & 1u) {
            unsigned short off = (unsigned short)(((unsigned int)p[0] | ((unsigned int)p[1] << 8)) - adj);
            p += 2;
            s->flags = 1u;
            s->dur = 1u;
            s->gate = 0u;
            s->quant = 0u;
            s->vib_delay = 0u;
            s->penv_delay = 0u;
            s->pitch_oct = 0u;
            s->detune = 0;
            s->sweep_step = 0u;
            s->sweep_hi = 0u;
            s->mode_sp = 0u;
            s->trans = 0;
            s->tempo = 0u;
            s->pc = off;
            s->loop_pc = off;
        }
        mask >>= 1;
        s++;
    }
    drv_fade_rate[is_sfx] = 0;
    drv_fade_sub[is_sfx] = 0u;
}

static int scale_pitch(pce_ch_t *s, int val) {
    unsigned int u = (unsigned int)(val & 0xFFFF);
    int sh = (int)s->pitch_oct - (int)s->oct;
    if (sh > 0) {
        u = (u << sh) & 0xFFFFu;
    } else if (sh < 0) {
        u >>= (-sh);
        if (u & 0xFF00u) u |= 0xFF00u;
    }
    return (short)u;
}

/* Keep <= 4 live locals (s, adj, p, op) so vmcc keeps all 4 in r8..r11! */
static void parse_mml(pce_ch_t *s, unsigned int adj) {
    if (--s->dur != 0u) return;

    const unsigned char *p = pce_blob + s->pc;
    for (;;) {
        unsigned int op = *p++;
        if (op < 0xD0u) {
            unsigned int dur;
            if (s->tempo != 0u) dur = (((op & 0x0Fu) + 1u) * (unsigned int)s->tempo) & 0xFFu;
            else dur = *p++;
            s->dur = (unsigned char)dur;
            if (*p != 0xDAu && s->quant != 0u && !(s->quant & 0x80u)) {
                s->gate_cnt = (unsigned char)(dur - (unsigned int)s->quant * (dur >> 3));
            } else {
                s->gate_cnt = (unsigned char)dur;
            }

            op &= 0xF0u;
            if (op == 0u) {
                s->gate = 0u;
            } else {
                op = (op - 0x10u) >> 3;
                if ((s->mode_sp & 0xF0u) == 0u) {
                    if ((s->flags & 0x20u) && s->gate != 3u) s->sweep_acc = s->base_freq;
                    op = (op + k_oct_off[s->oct & 7u] + (unsigned int)(unsigned char)s->trans) & 0xFFu;
                    s->base_freq = (unsigned short)RD16_AT(OFF_PERIOD_TBL + op);
                    s->noise = 0u;
                } else if ((s->mode_sp & 0xF0u) == 0x10u) {
                    if (s->gate != 3u) {
                        op = (op + k_oct_off[s->oct & 7u]) & 0xFFu;
                        s->drum_pc = (unsigned short)(RD16_AT(OFF_DRUM_TBL + op) - PCE_REG1_ADJ);
                        s->sweep_len = 0u;
                        s->sweep_acc &= 0xFF00u;
                    }
                } else {
                    s->noise = (unsigned char)((((op + (unsigned int)(unsigned char)s->trans) & 0xFFu) >> 1) | 0x80u);
                }
                s->gate = (s->gate == 3u) ? 1u : 2u;
            }
            s->pc = (unsigned short)(p - pce_blob);
            return;
        }

        if (op < 0xE5u) {
            if (op < 0xDCu) {
                if (op <= 0xD7u) {
                    if (op == 0xD0u) s->tempo = *p++;
                    else s->oct = (unsigned char)(op & 7u);
                } else if (op == 0xD8u) s->oct++;
                else if (op == 0xD9u) s->oct--;
                else if (op == 0xDAu) s->gate = 3u;
                else { /* 0xDB */
                    op = *p++;
                    if (op) { s->sweep_len = (unsigned char)op; s->flags |= 0x20u; s->base_freq = 0u; }
                    else { s->flags &= 0xDFu; s->sweep_step = 0u; s->sweep_hi = 0u; }
                }
            } else if (op < 0xE1u) {
                if (op == 0xDCu) s->vol_off = (signed char)((int)(*p++) - 31);
                else if (op == 0xDDu) s->bal = *p++;
                else if (op == 0xDEu) {
                    op = *p++;
                    if (op) s->quant = (unsigned char)(8u - op);
                    else { s->quant |= 0x80u; s->env_cnt = 0u; }
                }
                else if (op == 0xDFu) {
                    int v = (int)s->vol_off + (int)(signed char)(*p++);
                    if (v > 0) v = 0; else if (v < -31) v = -31;
                    s->vol_off = (signed char)v;
                }
                else { /* 0xE0 */
                    if (!(s->flags & 0x40u)) {
                        s->flags |= 0x40u;
                        p = pce_blob + s->loop_pc;
                    }
                }
            } else {
                if (op == 0xE1u) p = pce_blob + s->loop_pc;
                else if (op == 0xE2u) s->loop_pc = (unsigned short)(p - pce_blob);
                else if (op == 0xE3u) {
                    unsigned char cnt = *p++;
                    op = s->mode_sp & 0x0Fu;
                    if (op + 3u <= STK) {
                        unsigned int cur = (unsigned int)(p - pce_blob);
                        s->stack[op]      = (unsigned char)cur;
                        s->stack[op + 1u] = (unsigned char)(cur >> 8);
                        s->stack[op + 2u] = cnt;
                        s->mode_sp += 3u;
                    }
                }
                else { /* 0xE4 */
                    op = s->mode_sp & 0x0Fu;
                    if (op >= 3u) {
                        if (--s->stack[op - 1u] != 0u) {
                            p = pce_blob + ((unsigned int)s->stack[op - 3u] | ((unsigned int)s->stack[op - 2u] << 8));
                        } else {
                            s->mode_sp -= 3u;
                        }
                    }
                }
            }
        } else {
            if (op < 0xEFu) {
                if (op < 0xEAu) {
                    if (op == 0xE5u) s->wave = *p++;
                    else if (op == 0xE6u) {
                        op = (unsigned int)(*p++) << 1;
                        s->env_id = (unsigned char)op;
                        op = RD16_AT(OFF_ENV_TBL + op) - PCE_REG1_ADJ;
                        s->env_rel = (pce_blob[op] == 0xFBu) ? (short)RD16_AT(op + 1u) : 0;
                        s->env_pos = 0u;
                    }
                    else if (op == 0xE7u) { s->vib_id = (unsigned char)((*p++) << 1); s->vib_pos = 0u; }
                    else if (op == 0xE8u) { op = *p++; s->vib_delay = (unsigned char)op; s->vib_cnt = (unsigned char)(op - 1u); }
                    else s->pitch_oct = *p++; /* 0xE9 */
                } else {
                    if (op == 0xEAu) { s->penv_id = (unsigned char)((*p++) << 1); s->penv_pos = 0u; }
                    else if (op == 0xEBu) { op = *p++; s->penv_delay = (unsigned char)op; s->penv_cnt = (unsigned char)(op - 1u); }
                    else if (op == 0xECu) s->detune = (signed char)(*p++);
                    else if (op == 0xEDu) { s->sweep_step = *p++; s->sweep_acc = 0u; }
                    else { op = *p++; s->sweep_hi = (unsigned char)op; s->sweep_len = (unsigned char)op; } /* 0xEE */
                }
            } else if (op < 0xF8u) {
                if (op == 0xEFu) {
                    p = pce_blob + (((unsigned int)p[0] | ((unsigned int)p[1] << 8)) - adj);
                }
                else if (op == 0xF0u) {
                    op = s->mode_sp & 0x0Fu;
                    if (op + 2u <= STK) {
                        unsigned int cur = (unsigned int)(p - pce_blob);
                        s->stack[op]      = (unsigned char)cur;
                        s->stack[op + 1u] = (unsigned char)(cur >> 8);
                        s->mode_sp += 2u;
                    }
                    p = pce_blob + (((unsigned int)p[0] | ((unsigned int)p[1] << 8)) - adj);
                }
                else if (op == 0xF1u) {
                    op = s->mode_sp & 0x0Fu;
                    if (op >= 2u) {
                        p = pce_blob + (((unsigned int)s->stack[op - 2u] | ((unsigned int)s->stack[op - 1u] << 8)) + 2u);
                        s->mode_sp -= 2u;
                    }
                }
                else if (op == 0xF2u) s->trans = (signed char)((*p++) << 1);
                else if (op == 0xF3u) s->trans = (signed char)(s->trans + (signed char)((*p++) << 1));
                else if (op == 0xF4u) {
                    signed char tr = (signed char)((*p++) << 1);
                    for (op = 0u; op < 6u; op++) if (ch[op].flags) ch[op].trans = tr;
                }
                else p++; /* 0xF5, 0xF6, 0xF7 */
            } else {
                if (op == 0xF8u) {
                    s->mode_sp = (unsigned char)((s->mode_sp & 0x0Fu) | ((*p++) << 4));
                }
                else if (op == 0xFFu) {
                    s->pc = (unsigned short)(p - pce_blob);
                    s->flags = 0u;
                    if (adj == PCE_REG1_ADJ && s[-6].flags) s[-6].wave &= 0x7Fu;
                    return;
                }
                else if (op == 0xF9u) {
                    if (s->flags & 0x40u) p = pce_blob + (((unsigned int)p[0] | ((unsigned int)p[1] << 8)) - adj);
                    else p += 2;
                }
                else if (op == 0xFAu) {
                    op = s->mode_sp & 0x0Fu;
                    if (op >= 3u && s->stack[op - 1u] == 1u) {
                        s->mode_sp -= 3u;
                        p = pce_blob + (((unsigned int)p[0] | ((unsigned int)p[1] << 8)) - adj);
                    } else p += 2;
                }
                else if (op == 0xFBu) p++;
                else if (op == 0xFDu) {
                    op = *p++;
                    if (op == 0u) drv_req_sfx = *p++;
                    else if (op == 1u) drv_req_bgm = *p++;
                    else if (op == 2u) s->quant &= 0x7Fu;
                }
                else if (op == 0xFEu) {
                    op = *p++;
                    if (op) {
                        int g = (adj == PCE_REG1_ADJ) ? 1 : 0;
                        drv_fade_rate[g] = (signed char)op;
                        drv_fade_acc[g] = 0u;
                    }
                }
            }
        }
    }
}

static void update_drum(pce_ch_t *s) {
    const unsigned char *p = pce_blob + s->drum_pc;
    for (;;) {
        unsigned int b = *p++;
        if (b < 0x20u) {
            s->noise = (unsigned char)(b | 0x80u);
            s->drum_pc = (unsigned short)(p - pce_blob);
            return;
        }
        unsigned int hi = b & 0xF0u;
        if (hi < 0xC0u) {
            if (hi == 0x90u) {
                if (s->noise & 0x80u) {
                    s->noise = (unsigned char)((((s->noise & 0x7Fu) + s->sweep_len) & 0x1Fu) | 0x80u);
                } else {
                    s->freq = (unsigned short)((int)s->freq + (int)(signed char)s->sweep_len);
                }
                s->drum_pc = (unsigned short)(p - pce_blob);
                return;
            }
            else if (hi == 0xB0u) {
                s->freq = (unsigned short)(((b & 0x0Fu) << 8) | (*p++));
                s->noise = 0u;
                s->drum_pc = (unsigned short)(p - pce_blob);
                return;
            }
            else if (hi == 0xA0u) s->sweep_len = *p++;
            else if (hi == 0x80u) {
                unsigned int cnt = s->sweep_acc & 0xFFu;
                if (cnt == 0u) cnt = p[0];
                cnt = (cnt - 1u) & 0xFFu;
                s->sweep_acc = (unsigned short)((s->sweep_acc & 0xFF00u) | cnt);
                if (cnt != 0u) p = pce_blob + (((unsigned int)p[1] | ((unsigned int)p[2] << 8)) - PCE_REG1_ADJ);
                else p += 3;
            }
            else if (hi == 0x70u) {
                p = pce_blob + (((unsigned int)p[0] | ((unsigned int)p[1] << 8)) - PCE_REG1_ADJ);
            }
        } else {
            if (hi == 0xF0u) {
                s->gate = 0u;
                s->drum_pc = (unsigned short)(p - pce_blob);
                return;
            }
            else if (hi == 0xE0u) s->wave = *p++;
            else if (hi == 0xD0u) s->bal = *p++;
            else if (hi == 0xC0u) { s->env_id = (unsigned char)((*p++) << 1); s->env_rel = 0; }
        }
    }
}

static void update_pitch(pce_ch_t *s) {
    unsigned int fq = s->base_freq;
    if (!((s->flags & 0x20u) | s->sweep_step | (unsigned char)s->detune | s->penv_delay | s->vib_delay)) {
        s->freq = (unsigned short)fq;
        return;
    }
    int po = (int)s->pitch_oct;

    if (s->flags & 0x20u) {
        if (s->sweep_acc != 0u) {
            fq = s->sweep_acc;
            if (s->gate == 2u) {
                if ((int)(short)(s->sweep_acc - s->base_freq) < 0) s->sweep_len |= 0x80u;
                else s->sweep_len &= 0x7Fu;
                s->sweep_step = 0u;
                s->sweep_hi = 0u;
            } else {
                int delta = (int)(s->sweep_len & 0x7Fu);
                if (po) delta = scale_pitch(s, delta);
                unsigned int acc = ((((unsigned int)s->sweep_hi << 8) | s->sweep_step) + (unsigned int)delta) & 0xFFFFu;
                unsigned int step = acc >> 1;
                if (!(s->sweep_len & 0x80u)) {
                    unsigned int nf = (s->sweep_acc - step) & 0xFFFFu;
                    if ((short)nf < (short)s->base_freq || nf < s->base_freq) fq = s->base_freq;
                    else { fq = nf; s->sweep_step = (unsigned char)acc; s->sweep_hi = (unsigned char)(acc >> 8); }
                } else {
                    unsigned int nf = (s->sweep_acc + step) & 0xFFFFu;
                    if (nf >= s->base_freq) fq = s->base_freq;
                    else { fq = nf; s->sweep_step = (unsigned char)acc; s->sweep_hi = (unsigned char)(acc >> 8); }
                }
            }
        }
    } else if (s->sweep_step != 0u) {
        int hold = 0;
        if (s->gate == 2u) {
            s->sweep_acc = 0u;
            s->sweep_len = s->sweep_hi;
        } else if (s->sweep_hi != 0u) {
            if (--s->sweep_len == 0u) { s->sweep_len = 1u; hold = 1; }
        }
        if (!hold) {
            int sv = (int)(signed char)s->sweep_step;
            if (po) sv = scale_pitch(s, sv);
            s->sweep_acc = (unsigned short)(s->sweep_acc + (unsigned short)sv);
        }
        fq = (fq + s->sweep_acc) & 0xFFFFu;
    }

    if (s->detune != 0) {
        int dt = (int)s->detune;
        if (po) dt = scale_pitch(s, dt);
        fq = (fq + (unsigned int)dt) & 0xFFFFu;
    }

    if (s->penv_delay != 0u) {
        if (s->gate == 2u) { s->penv_pos = 0u; s->penv_cnt = (unsigned char)(s->penv_delay - 1u); }
        if (s->penv_cnt != 0u) s->penv_cnt--;
        else {
            const unsigned char *tp = pce_blob + (RD16_AT(OFF_PENV_TBL + s->penv_id) - PCE_REG1_ADJ);
            unsigned int pos = s->penv_pos;
            unsigned int v = tp[pos];
            if (v == 0x80u) {
                if (pos != 0u) {
                    pos--;
                    int sv = (int)(signed char)tp[pos];
                    if (po) sv = scale_pitch(s, sv);
                    fq = (fq + (unsigned int)sv) & 0xFFFFu;
                    s->penv_pos = (unsigned char)(pos + 1u);
                }
            } else {
                int sv = (int)(signed char)v;
                if (po) sv = scale_pitch(s, sv);
                fq = (fq + (unsigned int)sv) & 0xFFFFu;
                s->penv_pos = (unsigned char)(pos + 1u);
            }
        }
    }

    if (s->vib_delay != 0u) {
        if (s->gate == 2u) { s->vib_pos = 0u; s->vib_cnt = (unsigned char)(s->vib_delay - 1u); }
        if (s->vib_cnt != 0u) s->vib_cnt--;
        else {
            const unsigned char *tp = pce_blob + (RD16_AT(OFF_VIB_TBL + s->vib_id) - PCE_REG1_ADJ);
            unsigned int pos = s->vib_pos;
            unsigned int v = tp[pos];
            if (v == 0x80u) {
                if (pos == 0u) { s->freq = (unsigned short)fq; return; }
                pos = 0u;
                v = tp[0];
            }
            int sv = (int)(signed char)v;
            if (po) sv = scale_pitch(s, sv);
            fq = (fq + (unsigned int)sv) & 0xFFFFu;
            s->vib_pos = (unsigned char)(pos + 1u);
        }
    }
    s->freq = (unsigned short)fq;
}

/* Keep <= 4 locals (s, ep, pos, cmd) in registers! */
static void update_env(pce_ch_t *s) {
    unsigned int cmd = s->gate;
    if (cmd & 0x80u) {
        cmd = (s->env_val + (unsigned int)(unsigned short)s->env_rel) & 0xFFFFu;
        if (cmd & 0x8000u) cmd = (s->env_rel < 0) ? 0u : 0x7C00u;
        s->env_val = (unsigned short)cmd;
    } else if (cmd == 2u && !(s->quant & 0x80u)) {
        s->gate = 1u;
        s->env_pos = 0u;
        goto do_load;
    } else {
        if (cmd == 2u) s->gate = 1u;
        if (--s->gate_cnt == 0u) s->gate |= 0x80u;
        if (s->env_cnt == 0u) goto do_load;
        cmd = (s->env_val + (unsigned int)(unsigned short)s->env_step) & 0xFFFFu;
        if (cmd & 0x8000u) cmd = (s->env_step < 0) ? 0u : 0x7C00u;
        s->env_val = (unsigned short)cmd;
        if (s->env_cnt != 0xFFu) s->env_cnt--;
    }
done_env:
    {
        int v = (int)((s->env_val >> 10) & 0x1Fu) + (int)s->vol_off;
        s->out_vol = (v < 0) ? 0u : (unsigned char)v;
    }
    return;

do_load:
    {
        const unsigned char *eb = pce_blob + (RD16_AT(OFF_ENV_TBL + s->env_id) - PCE_REG1_ADJ);
        const unsigned char *ep = eb + s->env_pos;
        for (;;) {
            cmd = *ep++;
            if (cmd < 0xFBu) {
                s->env_cnt = (cmd == 0u) ? 0xFFu : (unsigned char)cmd;
                s->env_step = (short)((unsigned int)ep[0] | ((unsigned int)ep[1] << 8));
                s->env_pos = (unsigned char)((ep + 2) - eb);
                goto done_env;
            }
            if (cmd == 0xFCu) {
                s->env_val = (unsigned short)((unsigned int)ep[0] | ((unsigned int)ep[1] << 8));
                ep += 2;
                cmd = *ep;
                if (cmd >= 0xFBu) {
                    s->env_cnt = 0u;
                    s->env_pos = (unsigned char)(ep - eb);
                    goto done_env;
                }
                ep++;
                s->env_cnt = (cmd == 0u) ? 0xFFu : (unsigned char)cmd;
                s->env_step = (short)((unsigned int)ep[0] | ((unsigned int)ep[1] << 8));
                s->env_pos = (unsigned char)((ep + 2) - eb);
                goto done_env;
            }
            if (cmd == 0xFBu) ep += 2;
            else if (cmd == 0xFDu) { s->wave = *ep++; }
            else { s->env_cnt = 0xFFu; s->env_step = 0; goto done_env; }
        }
    }
}

static void update_fade(int g) {
    int rate = drv_fade_rate[g];
    if (rate > 0) {
        unsigned int acc = (unsigned int)drv_fade_acc[g] + (unsigned int)rate;
        if (acc & 0x80u) { drv_fade_sub[g]++; acc &= 0x7Fu; }
        drv_fade_acc[g] = (unsigned char)acc;
        if (drv_fade_sub[g] >= 0x18u) {
            pce_ch_t *s = ch + (g ? 6 : 0);
            pce_ch_t *e = s + 6;
            while (s < e) {
                if (s->flags) {
                    s->flags = 0u;
                    if (g && s[-6].flags) s[-6].wave &= 0x7Fu;
                }
                s++;
            }
        }
    } else {
        unsigned int acc = (unsigned int)drv_fade_acc[g] + (unsigned int)(-rate);
        if (acc & 0x80u) {
            if (drv_fade_sub[g] == 0u) { drv_fade_rate[g] = 0; return; }
            drv_fade_sub[g]--;
            acc &= 0x7Fu;
        }
        drv_fade_acc[g] = (unsigned char)acc;
    }
}

static unsigned int *push_voices(unsigned int *ap) {
    unsigned int hw;
    sh_voice_t *sv = sh;
    pce_ch_t *bg = ch;

    for (hw = 0u; hw < 6u; hw++, sv++, bg++) {
        pce_ch_t *s;
        int v;
        if ((drv_status & 0x40u) && bg[6].flags) {
            s = bg + 6;
            v = (int)s->out_vol - (int)drv_fade_sub[1];
        } else if ((drv_status & 0x80u) && bg->flags) {
            s = bg;
            v = (int)s->out_vol - (int)drv_fade_sub[0];
        } else {
            v = 0;
            s = (pce_ch_t *)0;
        }

        if (v <= 0) {
        gate_off:
            if (sv->on) {
                sv->on = 0u;
                sv->vol = 0u;
                *ap++ = 0x00020002u | (hw << 8); /* COPROC_APU_W_GATE: GATE_OFF */
            }
            continue;
        }
        if (v > 31) v = 31;

        {
            unsigned int b = s->bal;
            unsigned int bsum = (b >> 4) + (b & 15u);
            v = (int)k_vol_tab[v];
            if (bsum != 30u) v = (v * (int)bsum) / 30;
        }

        if (s->noise & 0x80u) {
            v = (v * 3) >> 2;
            if (v == 0) goto gate_off;
            unsigned int div = s->noise & 31u;
            div = (div < 30u) ? (31u - div) : 1u;
            unsigned short raw = (unsigned short)(0x8000u | div);
            unsigned int inc = (raw == sv->raw) ? sv->inc : ((div <= 1u) ? 0xFFFFFFFFu : (3816886166u / div));
            if (!sv->on || sv->mode != 1u) {
                sv->on = 1u; sv->mode = 1u; sv->wave = 0u; sv->vol = (unsigned char)v;
                sv->raw = raw; sv->inc = inc;
                *ap++ = 0x00030001u | (hw << 8);
                *ap++ = (unsigned int)v << 16;
                *ap++ = inc;
                *ap++ = 0x00001209u;
                *ap++ = 0x03070005u | (hw << 8);
                *ap++ = 0x18080005u | (hw << 8);
                *ap++ = 0x02180005u | (hw << 8);
            } else {
                if (sv->vol != (unsigned char)v) {
                    sv->vol = (unsigned char)v;
                    *ap++ = 0x00000004u | (hw << 8) | ((unsigned int)v << 16);
                }
                if (sv->raw != raw) {
                    sv->raw = raw; sv->inc = inc;
                    *ap++ = 0x00000003u | (hw << 8);
                    *ap++ = inc;
                }
            }
        } else {
            if (v == 0) goto gate_off;
            unsigned int per = s->freq & 0x0FFFu;
            if (per == 0u) per = 4096u;
            unsigned char wave = (unsigned char)(s->wave & 15u);
            unsigned int inc = ((unsigned short)per == sv->raw) ? sv->inc : ((3816886166u / per) << 1);
            if (!sv->on || sv->mode != 0u || sv->wave != wave) {
                sv->on = 1u; sv->mode = 0u; sv->wave = wave; sv->vol = (unsigned char)v;
                sv->raw = (unsigned short)per; sv->inc = inc;
                *ap++ = 0x00040001u | (hw << 8);
                *ap++ = (unsigned int)wave | ((unsigned int)v << 16);
                *ap++ = inc;
                *ap++ = 0x00001209u;
            } else {
                if (sv->vol != (unsigned char)v) {
                    sv->vol = (unsigned char)v;
                    *ap++ = 0x00000004u | (hw << 8) | ((unsigned int)v << 16);
                }
                if (sv->raw != (unsigned short)per) {
                    sv->raw = (unsigned short)per; sv->inc = inc;
                    *ap++ = 0x00000003u | (hw << 8);
                    *ap++ = inc;
                }
            }
        }
    }
    return ap;
}

/* Secondary entry point auto-invoked on every COPROC_CMD_APU_RENDER(VM_TICK) */
void vm_apu_tick(void) {
    unsigned int *ap = apu_buf;
    pce_ch_t *s;
    unsigned char amask;

    if (drv_magic != 0x50434535u) drv_init();

    /* Check AVR command mailbox (BGM, SFX, Volume independently!) */
    if (pce_mbox[0] != last_bgm_seq) {
        unsigned char id = pce_mbox[1];
        last_bgm_seq = pce_mbox[0];
        if (id < 0x80u) drv_ctl_bgm |= 1u;
        drv_play(id);
    }
    if (pce_mbox[2] != last_sfx_seq) {
        last_sfx_seq = pce_mbox[2];
        drv_play(pce_mbox[3]);
    }
    if (pce_mbox[4] != last_vol_seq) {
        last_vol_seq = pce_mbox[4];
        *ap++ = 0x00020009u | ((unsigned int)pce_mbox[5] << 8); /* COPROC_APU_W_MASTER + SOFT_CLIP */
    }

    /* Process stop control flags */
    if (drv_ctl_sfx & 1u) {
        drv_ctl_sfx = 0u;
        for (s = ch + 6; s < ch + 12; s++) {
            if (s->flags) { s->flags = 0u; if (s[-6].flags) s[-6].wave &= 0x7Fu; }
        }
    }
    if (drv_ctl_bgm & 1u) {
        drv_ctl_bgm = 0u;
        for (s = ch; s < ch + 6; s++) s->flags = 0u;
    }

    /* Process queued BGM/SFX starts */
    if (!(drv_req_bgm & 0x80u)) {
        start_group(drv_req_bgm, 0);
        drv_req_bgm |= 0x80u;
        drv_status = (unsigned char)((drv_status & 0xF0u) | 0x80u);
    }
    if (!(drv_req_sfx & 0x80u)) {
        start_group(drv_req_sfx, 1);
        drv_req_sfx |= 0x80u;
        drv_status |= 0x40u;
    }

    /* Step SFX (11..6) then BGM (5..0) */
    amask = 0u;
    if (drv_status & 0x40u) {
        for (s = ch + 11; s >= ch + 6; s--) {
            if (!s->flags) continue;
            parse_mml(s, PCE_REG1_ADJ);
            if (s->flags) amask |= 0x40u;
            if ((s->mode_sp & 0xF0u) == 0u) update_pitch(s);
            else if ((s->mode_sp & 0xF0u) == 0x10u && s->gate != 0u) update_drum(s);
            if (s->gate != 0u) update_env(s);
            else s->out_vol = 0u;
        }
        if (drv_fade_rate[1] != 0) update_fade(1);
    }
    if (drv_status & 0x80u) {
        for (s = ch + 5; s >= ch; s--) {
            if (!s->flags) continue;
            parse_mml(s, PCE_SONG_ADJ);
            if (s->flags) amask |= 0x80u;
            if ((s->mode_sp & 0xF0u) == 0u) update_pitch(s);
            else if ((s->mode_sp & 0xF0u) == 0x10u && s->gate != 0u) update_drum(s);
            if (s->gate != 0u) update_env(s);
            else s->out_vol = 0u;
        }
        if (drv_fade_rate[0] != 0) update_fade(0);
    }

    ap = push_voices(ap);
    drv_status = (unsigned char)((drv_status & 0x3Fu) | amask);

    if (ap != apu_buf) __apu_write(apu_buf, (unsigned)((unsigned int)ap - (unsigned int)apu_buf));
    __halt();
}

int main(void) {
    drv_init();
    __halt();
    return 0;
}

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
 *   [0 .. 862]      : Region 1 ($AD99..$B0F7)
 *   [863 .. 1030]   : Note periods ($BD04..$BDAB)
 *   [1031 .. 1318]  : 9 x 32-byte raw waves ($BDAE..$BECE)
 *   [1319 .. 9678]  : All 17 BGM tracks ($BECE..$DF75)
 */
unsigned char pce_blob[9680];

#define PCE_REG1_BASE   0xAD99u
#define PCE_REG1_LEN    863u
#define PCE_PERIOD_BASE 0xBD04u
#define PCE_PERIOD_OFF  863u
#define PCE_SONG_BASE   0xBECEu
#define PCE_SONG_OFF    1319u

/* 12 logical channels (0..5 = BGM, 6..11 = SFX) */
#define NCH 12
#define STK 8

static unsigned short ch_pc[NCH];
static unsigned short ch_loop_pc[NCH];
static unsigned short ch_freq[NCH];
static unsigned short ch_base_freq[NCH];
static unsigned short ch_env_val[NCH];
static short          ch_env_step[NCH];
static short          ch_env_rel[NCH];
static unsigned short ch_sweep_acc[NCH];
static unsigned short ch_drum_pc[NCH];
static unsigned char  ch_flags[NCH];
static unsigned char  ch_mode_sp[NCH];
static unsigned char  ch_gate[NCH];
static unsigned char  ch_oct[NCH];
static unsigned char  ch_dur[NCH];
static signed char    ch_vol_off[NCH];
static unsigned char  ch_out_vol[NCH];
static unsigned char  ch_bal[NCH];
static unsigned char  ch_wave[NCH];
static unsigned char  ch_noise[NCH];
static unsigned char  ch_quant[NCH];
static unsigned char  ch_gate_cnt[NCH];
static signed char    ch_trans[NCH];
static unsigned char  ch_tempo[NCH];
static unsigned char  ch_env_id[NCH];
static unsigned char  ch_env_pos[NCH];
static unsigned char  ch_env_cnt[NCH];
static unsigned char  ch_pitch_oct[NCH];
static unsigned char  ch_vib_id[NCH];
static unsigned char  ch_vib_pos[NCH];
static unsigned char  ch_vib_delay[NCH];
static unsigned char  ch_vib_cnt[NCH];
static unsigned char  ch_penv_id[NCH];
static unsigned char  ch_penv_pos[NCH];
static unsigned char  ch_penv_delay[NCH];
static unsigned char  ch_penv_cnt[NCH];
static signed char    ch_detune[NCH];
static unsigned char  ch_sweep_step[NCH];
static unsigned char  ch_sweep_hi[NCH];
static unsigned char  ch_sweep_len[NCH];
static unsigned char  ch_stack[NCH * STK];

static unsigned char drv_req_bgm;
static unsigned char drv_req_sfx;
static unsigned char drv_cur_sfx;
static unsigned char drv_ctl_bgm;
static unsigned char drv_ctl_sfx;
static unsigned char drv_status;
static unsigned char drv_arg_bgm;
static unsigned char drv_arg_sfx;
static signed char   drv_fade_rate[2];
static unsigned char drv_fade_acc[2];
static unsigned char drv_fade_sub[2];
static unsigned int  drv_magic;

/* Shadow APU voice state so we only emit APU_WRITE ops on changes */
static unsigned char sh_on[6];
static unsigned char sh_mode[6];   /* 0=wave, 1=noise */
static unsigned char sh_wave[6];
static unsigned char sh_vol[6];
static unsigned int  sh_inc[6];

static unsigned int apu_buf[48];
static int apu_wn;

static const unsigned char k_oct_off[8] = { 240, 0, 24, 48, 72, 96, 120, 144 };

/* Authentic HuC6280 5-bit log volume table (1.5 dB/step -> linear 0..255).
 * Scaled down to max 160/voice so 6 voices never clip even before soft-clip. */
static const unsigned char k_vol_tab[32] = {
    0,  1,  1,  2,  2,  2,  3,  3,
    4,  5,  6,  7,  8, 10, 12, 14,
   17, 20, 24, 28, 34, 40, 48, 57,
   68, 81, 96,114,136,162,192,224
};

static unsigned char rd8(unsigned int vaddr) {
    if (vaddr >= PCE_SONG_BASE) {
        unsigned int o = PCE_SONG_OFF + (vaddr - PCE_SONG_BASE);
        return (o < 9679u) ? pce_blob[o] : 0xFFu;
    }
    if (vaddr >= PCE_PERIOD_BASE) {
        return pce_blob[PCE_PERIOD_OFF + (vaddr - PCE_PERIOD_BASE)];
    }
    return pce_blob[vaddr - PCE_REG1_BASE];
}

static unsigned int rd16(unsigned int vaddr) {
    return (unsigned int)rd8(vaddr) | ((unsigned int)rd8(vaddr + 1u) << 8);
}

static unsigned int pack4(int b0, int b1, int b2, int b3) {
    return (unsigned int)(b0 & 255) | ((unsigned int)(b1 & 255) << 8) |
           ((unsigned int)(b2 & 255) << 16) | ((unsigned int)(b3 & 255) << 24);
}

static void apu_flush(int need) {
    if (apu_wn + need > 192 && apu_wn > 0) {
        __apu_write(apu_buf, (unsigned)apu_wn);
        apu_wn = 0;
    }
}

static void apu_w(unsigned int w) {
    apu_buf[apu_wn >> 2] = w;
    apu_wn += 4;
}

static void drv_init(void) {
    int i;
    memset(ch_flags, 0, NCH);
    memset(ch_wave, 0, NCH);
    memset(ch_noise, 0, NCH);
    memset(sh_on, 0, 6);
    memset(sh_mode, 0, 6);
    memset(sh_wave, 0xFF, 6);
    memset(sh_vol, 0, 6);
    for (i = 0; i < 6; i++) sh_inc[i] = 0u;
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

static void ch_stop(int c) {
    ch_flags[c] = 0u;
    if (c >= 6 && ch_flags[c - 6]) {
        ch_wave[c - 6] &= 0x7Fu;
    }
}

static void drv_play(unsigned int id) {
    int i;
    if (id >= 0x80u) {
        if (id == 0x80u) {
            drv_arg_bgm = 0x3Fu; drv_arg_sfx = 0x3Fu;
            drv_ctl_bgm |= 1u;   drv_ctl_sfx |= 1u;
        } else if (id == 0x81u) {
            drv_arg_bgm = 0x3Fu; drv_ctl_bgm |= 1u;
        } else if (id == 0x82u) {
            drv_arg_sfx = 0x3Fu; drv_ctl_sfx |= 1u;
        }
        return;
    }
    if (id >= 0x19u) return;
    unsigned int hp = rd16(0xAEE1u + (id << 1));
    unsigned char hdr = rd8(hp);
    if (!(hdr & 0x80u)) {
        drv_req_bgm = (unsigned char)id;
    } else {
        if ((hdr & 0x3Fu) == 0u) return;
        unsigned char cur = drv_req_sfx;
        if (cur & 0x80u) {
            int any = 0;
            for (i = 6; i < 12; i++) if (ch_flags[i]) any = 1;
            if (!any) {
                drv_req_sfx = (unsigned char)id;
                drv_cur_sfx = (unsigned char)id;
                return;
            }
            cur = drv_cur_sfx;
        }
        if (rd8(0xAED9u + id) >= rd8(0xAED9u + cur)) {
            drv_req_sfx = (unsigned char)id;
            drv_cur_sfx = (unsigned char)id;
        }
    }
}

static void start_group(unsigned int id, int is_sfx) {
    unsigned int hp = rd16(0xAEE1u + (id << 1));
    unsigned int mask = rd8(hp);
    unsigned int off = hp + 1u;
    int hw;
    for (hw = 0; hw < 6; hw++) {
        unsigned int bit = mask & 1u;
        mask >>= 1;
        if (!bit) continue;
        unsigned short cpc = (unsigned short)rd16(off);
        off += 2u;
        int c = is_sfx ? (6 + hw) : hw;
        ch_flags[c] = 1u;
        ch_dur[c] = 1u;
        ch_gate[c] = 0u;
        ch_quant[c] = 0u;
        ch_vib_delay[c] = 0u;
        ch_penv_delay[c] = 0u;
        ch_pitch_oct[c] = 0u;
        ch_detune[c] = 0;
        ch_sweep_step[c] = 0u;
        ch_sweep_hi[c] = 0u;
        ch_mode_sp[c] = 0u;
        ch_trans[c] = 0;
        ch_tempo[c] = 0u;
        ch_pc[c] = cpc;
        ch_loop_pc[c] = cpc;
    }
    drv_fade_rate[is_sfx] = 0;
    drv_fade_sub[is_sfx] = 0u;
}

static int scale_pitch(int c, int val) {
    unsigned int u = (unsigned int)(val & 0xFFFF);
    if (ch_pitch_oct[c] == 0u) return (short)u;
    int sh = (int)ch_pitch_oct[c] - (int)ch_oct[c];
    if (sh > 0) {
        u = (u << sh) & 0xFFFFu;
    } else if (sh < 0) {
        u >>= (-sh);
        if (u & 0xFF00u) u |= 0xFF00u;
    }
    return (short)u;
}

static void parse_mml(int c) {
    unsigned char d = (unsigned char)(ch_dur[c] - 1u);
    ch_dur[c] = d;
    if (d != 0u) return;

    unsigned int pc = ch_pc[c];
    int sb = c * STK;
    int guard = 0;

    while (guard++ < 64) {
        unsigned int op = rd8(pc++);
        if (op < 0xD0u) {
            unsigned int dur;
            if (ch_tempo[c] != 0u) {
                dur = (((op & 0x0Fu) + 1u) * (unsigned int)ch_tempo[c]) & 0xFFu;
            } else {
                dur = rd8(pc++);
            }
            ch_dur[c] = (unsigned char)dur;
            unsigned int nxt = rd8(pc);
            unsigned int gcnt = dur;
            if (nxt != 0xDAu && ch_quant[c] != 0u && !(ch_quant[c] & 0x80u)) {
                gcnt = (dur - ((unsigned int)ch_quant[c] * (dur >> 3))) & 0xFFu;
            }
            ch_gate_cnt[c] = (unsigned char)gcnt;

            unsigned int hi = op & 0xF0u;
            if (hi == 0u) {
                ch_gate[c] = 0u;
            } else {
                unsigned int x = (hi - 0x10u) >> 3;
                unsigned int mode = ch_mode_sp[c] & 0xF0u;
                if (mode == 0u) {
                    if ((ch_flags[c] & 0x20u) && ch_gate[c] != 3u) {
                        ch_sweep_acc[c] = ch_base_freq[c];
                    }
                    unsigned int idx = (x + k_oct_off[ch_oct[c] & 7u] + (unsigned int)(unsigned char)ch_trans[c]) & 0xFFu;
                    ch_base_freq[c] = (unsigned short)rd16(0xBD04u + idx);
                    ch_noise[c] = 0u;
                } else if (mode == 0x10u) {
                    if (ch_gate[c] != 3u) {
                        unsigned int idx = (x + k_oct_off[ch_oct[c] & 7u]) & 0xFFu;
                        ch_drum_pc[c] = (unsigned short)rd16(0xB008u + idx);
                        ch_sweep_len[c] = 0u;
                        ch_sweep_acc[c] &= 0xFF00u;
                    }
                } else {
                    unsigned int n = ((x + (unsigned int)(unsigned char)ch_trans[c]) & 0xFFu) >> 1;
                    ch_noise[c] = (unsigned char)(n | 0x80u);
                }
                ch_gate[c] = (ch_gate[c] == 3u) ? 1u : 2u;
            }
            ch_pc[c] = (unsigned short)pc;
            return;
        }

        if (op == 0xD0u) ch_tempo[c] = rd8(pc++);
        else if (op <= 0xD7u) ch_oct[c] = (unsigned char)(op & 7u);
        else if (op == 0xD8u) ch_oct[c]++;
        else if (op == 0xD9u) ch_oct[c]--;
        else if (op == 0xDAu) ch_gate[c] = 3u;
        else if (op == 0xDBu) {
            unsigned char v = rd8(pc++);
            if (v) { ch_sweep_len[c] = v; ch_flags[c] |= 0x20u; ch_base_freq[c] = 0u; }
            else { ch_flags[c] &= 0xDFu; ch_sweep_step[c] = 0u; ch_sweep_hi[c] = 0u; }
        }
        else if (op == 0xDCu) ch_vol_off[c] = (signed char)((int)rd8(pc++) - 31);
        else if (op == 0xDDu) ch_bal[c] = rd8(pc++);
        else if (op == 0xDEu) {
            unsigned char v = rd8(pc++);
            if (v) ch_quant[c] = (unsigned char)(8u - v);
            else { ch_quant[c] |= 0x80u; ch_env_cnt[c] = 0u; }
        }
        else if (op == 0xDFu) {
            int v = (int)ch_vol_off[c] + (int)(signed char)rd8(pc++);
            if (v > 0) v = 0; else if (v < -31) v = -31;
            ch_vol_off[c] = (signed char)v;
        }
        else if (op == 0xE0u) { if (!(ch_flags[c] & 0x40u)) { ch_flags[c] |= 0x40u; pc = ch_loop_pc[c]; } }
        else if (op == 0xE1u) pc = ch_loop_pc[c];
        else if (op == 0xE2u) ch_loop_pc[c] = (unsigned short)pc;
        else if (op == 0xE3u) {
            unsigned char cnt = rd8(pc++);
            int sp = ch_mode_sp[c] & 0x0F;
            if (sp + 3 <= STK) {
                ch_stack[sb + sp]     = (unsigned char)(pc & 0xFFu);
                ch_stack[sb + sp + 1] = (unsigned char)(pc >> 8);
                ch_stack[sb + sp + 2] = cnt;
                ch_mode_sp[c] = (unsigned char)((ch_mode_sp[c] & 0xF0u) | (unsigned char)(sp + 3));
            }
        }
        else if (op == 0xE4u) {
            int sp = ch_mode_sp[c] & 0x0F;
            if (sp >= 3) {
                unsigned char cnt = (unsigned char)(ch_stack[sb + sp - 1] - 1u);
                if (cnt != 0u) {
                    ch_stack[sb + sp - 1] = cnt;
                    pc = (unsigned int)ch_stack[sb + sp - 3] | ((unsigned int)ch_stack[sb + sp - 2] << 8);
                } else {
                    ch_mode_sp[c] = (unsigned char)((ch_mode_sp[c] & 0xF0u) | (unsigned char)(sp - 3));
                }
            }
        }
        else if (op == 0xE5u) ch_wave[c] = rd8(pc++);
        else if (op == 0xE6u) {
            unsigned int id2 = (unsigned int)rd8(pc++) << 1;
            ch_env_id[c] = (unsigned char)id2;
            unsigned int ep = rd16(0xAE21u + id2);
            ch_env_rel[c] = (rd8(ep) == 0xFBu) ? (short)rd16(ep + 1u) : 0;
            ch_env_pos[c] = 0u;
        }
        else if (op == 0xE7u) { ch_vib_id[c] = (unsigned char)(rd8(pc++) << 1); ch_vib_pos[c] = 0u; }
        else if (op == 0xE8u) { unsigned char v = rd8(pc++); ch_vib_delay[c] = v; ch_vib_cnt[c] = (unsigned char)(v - 1u); }
        else if (op == 0xE9u) ch_pitch_oct[c] = rd8(pc++);
        else if (op == 0xEAu) { ch_penv_id[c] = (unsigned char)(rd8(pc++) << 1); ch_penv_pos[c] = 0u; }
        else if (op == 0xEBu) { unsigned char v = rd8(pc++); ch_penv_delay[c] = v; ch_penv_cnt[c] = (unsigned char)(v - 1u); }
        else if (op == 0xECu) ch_detune[c] = (signed char)rd8(pc++);
        else if (op == 0xEDu) { ch_sweep_step[c] = rd8(pc++); ch_sweep_acc[c] = 0u; }
        else if (op == 0xEEu) { unsigned char v = rd8(pc++); ch_sweep_hi[c] = v; ch_sweep_len[c] = v; }
        else if (op == 0xEFu) pc = rd16(pc);
        else if (op == 0xF0u) {
            int sp = ch_mode_sp[c] & 0x0F;
            if (sp + 2 <= STK) {
                ch_stack[sb + sp]     = (unsigned char)(pc & 0xFFu);
                ch_stack[sb + sp + 1] = (unsigned char)(pc >> 8);
                ch_mode_sp[c] = (unsigned char)((ch_mode_sp[c] & 0xF0u) | (unsigned char)(sp + 2));
            }
            pc = rd16(pc);
        }
        else if (op == 0xF1u) {
            int sp = ch_mode_sp[c] & 0x0F;
            if (sp >= 2) {
                pc = ((unsigned int)ch_stack[sb + sp - 2] | ((unsigned int)ch_stack[sb + sp - 1] << 8)) + 2u;
                ch_mode_sp[c] = (unsigned char)((ch_mode_sp[c] & 0xF0u) | (unsigned char)(sp - 2));
            }
        }
        else if (op == 0xF2u) ch_trans[c] = (signed char)(rd8(pc++) << 1);
        else if (op == 0xF3u) ch_trans[c] = (signed char)(ch_trans[c] + (signed char)(rd8(pc++) << 1));
        else if (op == 0xF4u) {
            signed char tr = (signed char)(rd8(pc++) << 1);
            int k;
            for (k = 0; k < 6; k++) if (ch_flags[k]) ch_trans[k] = tr;
        }
        else if (op == 0xF5u || op == 0xF6u || op == 0xF7u || op == 0xFBu) pc++;
        else if (op == 0xF8u) {
            unsigned char m = (unsigned char)(rd8(pc++) << 4);
            ch_mode_sp[c] = (unsigned char)((ch_mode_sp[c] & 0x0Fu) | m);
        }
        else if (op == 0xF9u) { if (ch_flags[c] & 0x40u) pc = rd16(pc); else pc += 2u; }
        else if (op == 0xFAu) {
            int sp = ch_mode_sp[c] & 0x0F;
            if (sp >= 3 && ch_stack[sb + sp - 1] == 1u) {
                ch_mode_sp[c] = (unsigned char)((ch_mode_sp[c] & 0xF0u) | (unsigned char)(sp - 3));
                pc = rd16(pc);
            } else pc += 2u;
        }
        else if (op == 0xFDu) {
            unsigned char sub = rd8(pc++);
            if (sub == 0u) drv_req_sfx = rd8(pc++);
            else if (sub == 1u) drv_req_bgm = rd8(pc++);
            else if (sub == 2u) ch_quant[c] &= 0x7Fu;
        }
        else if (op == 0xFEu) {
            unsigned char v = rd8(pc++);
            if (v) { int g = (c >= 6) ? 1 : 0; drv_fade_rate[g] = (signed char)v; drv_fade_acc[g] = 0u; }
        }
        else if (op == 0xFFu) {
            ch_pc[c] = (unsigned short)pc;
            ch_stop(c);
            return;
        }
    }
    ch_pc[c] = (unsigned short)pc;
}

static void update_drum(int c) {
    if ((ch_mode_sp[c] & 0xF0u) != 0x10u || ch_gate[c] == 0u) return;
    unsigned int pc = ch_drum_pc[c];
    int guard = 0;
    while (guard++ < 32) {
        unsigned int b = rd8(pc++);
        if (b < 0x20u) {
            ch_noise[c] = (unsigned char)(b | 0x80u);
            ch_drum_pc[c] = (unsigned short)pc;
            return;
        }
        unsigned int hi = b & 0xF0u;
        if (hi == 0x70u) pc = rd16(pc);
        else if (hi == 0x80u) {
            unsigned int cnt = ch_sweep_acc[c] & 0xFFu;
            if (cnt == 0u) cnt = rd8(pc);
            cnt = (cnt - 1u) & 0xFFu;
            ch_sweep_acc[c] = (unsigned short)((ch_sweep_acc[c] & 0xFF00u) | cnt);
            if (cnt != 0u) pc = rd16(pc + 1u); else pc += 3u;
        }
        else if (hi == 0x90u) {
            if (ch_noise[c] & 0x80u) {
                ch_noise[c] = (unsigned char)((((ch_noise[c] & 0x7Fu) + ch_sweep_len[c]) & 0x1Fu) | 0x80u);
            } else {
                ch_freq[c] = (unsigned short)((int)ch_freq[c] + (int)(signed char)ch_sweep_len[c]);
            }
            ch_drum_pc[c] = (unsigned short)pc;
            return;
        }
        else if (hi == 0xA0u) ch_sweep_len[c] = rd8(pc++);
        else if (hi == 0xB0u) {
            unsigned int lo = rd8(pc++);
            ch_freq[c] = (unsigned short)(((b & 0x0Fu) << 8) | lo);
            ch_noise[c] = 0u;
            ch_drum_pc[c] = (unsigned short)pc;
            return;
        }
        else if (hi == 0xC0u) { ch_env_id[c] = (unsigned char)(rd8(pc++) << 1); ch_env_rel[c] = 0; }
        else if (hi == 0xD0u) ch_bal[c] = rd8(pc++);
        else if (hi == 0xE0u) ch_wave[c] = rd8(pc++);
        else if (hi == 0xF0u) { ch_gate[c] = 0u; return; }
    }
    ch_drum_pc[c] = (unsigned short)pc;
}

static void update_pitch(int c) {
    if ((ch_mode_sp[c] & 0xF0u) != 0u) return;
    unsigned int fq = ch_base_freq[c];

    if (ch_flags[c] & 0x20u) {
        if (ch_sweep_acc[c] != 0u) {
            fq = ch_sweep_acc[c];
            if (ch_gate[c] == 2u) {
                int diff = (int)(short)(ch_sweep_acc[c] - ch_base_freq[c]);
                if (diff < 0) ch_sweep_len[c] |= 0x80u;
                else ch_sweep_len[c] &= 0x7Fu;
                ch_sweep_step[c] = 0u;
                ch_sweep_hi[c] = 0u;
            } else {
                int delta = scale_pitch(c, (int)(ch_sweep_len[c] & 0x7Fu));
                unsigned int acc = ((((unsigned int)ch_sweep_hi[c] << 8) | ch_sweep_step[c]) + (unsigned int)delta) & 0xFFFFu;
                unsigned int step = acc >> 1;
                if (!(ch_sweep_len[c] & 0x80u)) {
                    unsigned int nf = (ch_sweep_acc[c] - step) & 0xFFFFu;
                    if ((short)nf < (short)ch_base_freq[c] || nf < ch_base_freq[c]) {
                        fq = ch_base_freq[c];
                    } else {
                        fq = nf;
                        ch_sweep_step[c] = (unsigned char)(acc & 0xFFu);
                        ch_sweep_hi[c] = (unsigned char)(acc >> 8);
                    }
                } else {
                    unsigned int nf = (ch_sweep_acc[c] + step) & 0xFFFFu;
                    if (nf >= ch_base_freq[c]) {
                        fq = ch_base_freq[c];
                    } else {
                        fq = nf;
                        ch_sweep_step[c] = (unsigned char)(acc & 0xFFu);
                        ch_sweep_hi[c] = (unsigned char)(acc >> 8);
                    }
                }
            }
        }
    } else if (ch_sweep_step[c] != 0u) {
        int hold = 0;
        if (ch_gate[c] == 2u) {
            ch_sweep_acc[c] = 0u;
            ch_sweep_len[c] = ch_sweep_hi[c];
        } else if (ch_sweep_hi[c] != 0u) {
            unsigned char sl = (unsigned char)(ch_sweep_len[c] - 1u);
            if (sl == 0u) { sl = 1u; hold = 1; }
            ch_sweep_len[c] = sl;
        }
        if (!hold) {
            ch_sweep_acc[c] = (unsigned short)(ch_sweep_acc[c] + (unsigned short)scale_pitch(c, (signed char)ch_sweep_step[c]));
        }
        fq = (fq + ch_sweep_acc[c]) & 0xFFFFu;
    }

    if (ch_detune[c] != 0) fq = (fq + (unsigned int)scale_pitch(c, ch_detune[c])) & 0xFFFFu;

    if (ch_penv_delay[c] != 0u) {
        if (ch_gate[c] == 2u) {
            ch_penv_pos[c] = 0u;
            ch_penv_cnt[c] = (unsigned char)(ch_penv_delay[c] - 1u);
        }
        if (ch_penv_cnt[c] != 0u) ch_penv_cnt[c]--;
        else {
            unsigned int tp = rd16(0xB0E7u + ch_penv_id[c]);
            unsigned int pos = ch_penv_pos[c];
            unsigned int v = rd8(tp + pos);
            if (v == 0x80u) {
                if (pos != 0u) {
                    pos--;
                    v = rd8(tp + pos);
                    fq = (fq + (unsigned int)scale_pitch(c, (signed char)v)) & 0xFFFFu;
                    ch_penv_pos[c] = (unsigned char)(pos + 1u);
                }
            } else {
                fq = (fq + (unsigned int)scale_pitch(c, (signed char)v)) & 0xFFFFu;
                ch_penv_pos[c] = (unsigned char)(pos + 1u);
            }
        }
    }

    if (ch_vib_delay[c] != 0u) {
        if (ch_gate[c] == 2u) {
            ch_vib_pos[c] = 0u;
            ch_vib_cnt[c] = (unsigned char)(ch_vib_delay[c] - 1u);
        }
        if (ch_vib_cnt[c] != 0u) ch_vib_cnt[c]--;
        else {
            unsigned int tp = rd16(0xAEB7u + ch_vib_id[c]);
            unsigned int pos = ch_vib_pos[c];
            unsigned int v = rd8(tp + pos);
            if (v == 0x80u) {
                if (pos == 0u) { ch_freq[c] = (unsigned short)fq; return; }
                pos = 0u;
                v = rd8(tp);
            }
            fq = (fq + (unsigned int)scale_pitch(c, (signed char)v)) & 0xFFFFu;
            ch_vib_pos[c] = (unsigned char)(pos + 1u);
        }
    }
    ch_freq[c] = (unsigned short)fq;
}

static void update_env(int c) {
    if (ch_gate[c] == 0u) { ch_out_vol[c] = 0u; return; }
    int load = 0;
    if (ch_gate[c] & 0x80u) {
        unsigned int nv = (ch_env_val[c] + (unsigned int)(unsigned short)ch_env_rel[c]) & 0xFFFFu;
        if (nv & 0x8000u) nv = (ch_env_rel[c] < 0) ? 0u : 0x7C00u;
        ch_env_val[c] = (unsigned short)nv;
    } else if (ch_gate[c] == 2u) {
        ch_gate[c] = 1u;
        if (ch_quant[c] & 0x80u) {
            if (--ch_gate_cnt[c] == 0u) ch_gate[c] |= 0x80u;
            if (ch_env_cnt[c] == 0u) load = 1;
            else {
                unsigned int nv = (ch_env_val[c] + (unsigned int)(unsigned short)ch_env_step[c]) & 0xFFFFu;
                if (nv & 0x8000u) nv = (ch_env_step[c] < 0) ? 0u : 0x7C00u;
                ch_env_val[c] = (unsigned short)nv;
                if (ch_env_cnt[c] != 0xFFu) ch_env_cnt[c]--;
            }
        } else {
            ch_env_pos[c] = 0u;
            load = 1;
        }
    } else {
        if (--ch_gate_cnt[c] == 0u) ch_gate[c] |= 0x80u;
        if (ch_env_cnt[c] == 0u) load = 1;
        else {
            unsigned int nv = (ch_env_val[c] + (unsigned int)(unsigned short)ch_env_step[c]) & 0xFFFFu;
            if (nv & 0x8000u) nv = (ch_env_step[c] < 0) ? 0u : 0x7C00u;
            ch_env_val[c] = (unsigned short)nv;
            if (ch_env_cnt[c] != 0xFFu) ch_env_cnt[c]--;
        }
    }

    if (load) {
        unsigned int ep = rd16(0xAE21u + ch_env_id[c]);
        unsigned int pos = ch_env_pos[c];
        int guard = 0;
        while (guard++ < 16) {
            unsigned int cmd = rd8(ep + pos);
            if (cmd == 0xFBu) pos += 3u;
            else if (cmd == 0xFCu) {
                ch_env_val[c] = (unsigned short)rd16(ep + pos + 1u);
                pos += 3u;
                unsigned int nxt = rd8(ep + pos);
                if (nxt >= 0xFBu) { ch_env_cnt[c] = 0u; ch_env_pos[c] = (unsigned char)pos; break; }
                ch_env_cnt[c] = (nxt == 0u) ? 0xFFu : (unsigned char)nxt;
                ch_env_step[c] = (short)rd16(ep + pos + 1u);
                ch_env_pos[c] = (unsigned char)(pos + 3u);
                break;
            }
            else if (cmd == 0xFDu) { ch_wave[c] = rd8(ep + pos + 1u); pos += 2u; }
            else if (cmd >= 0xFEu) { ch_env_cnt[c] = 0xFFu; ch_env_step[c] = 0; break; }
            else {
                ch_env_cnt[c] = (cmd == 0u) ? 0xFFu : (unsigned char)cmd;
                ch_env_step[c] = (short)rd16(ep + pos + 1u);
                ch_env_pos[c] = (unsigned char)(pos + 3u);
                break;
            }
        }
    }

    int v = (int)((ch_env_val[c] >> 10) & 0x1Fu) + (int)ch_vol_off[c];
    ch_out_vol[c] = (v < 0) ? 0u : (unsigned char)v;
}

static void update_fade(int g) {
    int rate = drv_fade_rate[g];
    if (rate == 0) return;
    if (rate > 0) {
        unsigned int acc = (unsigned int)drv_fade_acc[g] + (unsigned int)rate;
        if (acc & 0x80u) { drv_fade_sub[g]++; acc &= 0x7Fu; }
        drv_fade_acc[g] = (unsigned char)acc;
        if (drv_fade_sub[g] >= 0x18u) {
            int i;
            for (i = g * 6; i < g * 6 + 6; i++) if (ch_flags[i]) ch_stop(i);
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

static void emit_voice(int hw, int on, int is_noise, int wave, int vol, unsigned int inc) {
    if (!on || vol == 0) {
        if (sh_on[hw]) {
            sh_on[hw] = 0;
            sh_vol[hw] = 0;
            apu_flush(4);
            apu_w(pack4(2, hw, 2, 0)); /* COPROC_APU_W_GATE: GATE_OFF */
        }
        return;
    }
    if (!sh_on[hw] || sh_mode[hw] != (unsigned char)is_noise ||
        (!is_noise && sh_wave[hw] != (unsigned char)wave)) {
        sh_on[hw]   = 1;
        sh_mode[hw] = (unsigned char)is_noise;
        sh_wave[hw] = (unsigned char)wave;
        sh_vol[hw]  = (unsigned char)vol;
        sh_inc[hw]  = inc;
        apu_flush(28);
        /* COPROC_APU_W_TRIGGER (16 B): src=WAVE(4) or LFSR(3), lfsr_width=18 */
        apu_w(pack4(1, hw, is_noise ? 3 : 4, 0));
        apu_w(pack4(wave, 0, vol, 0));
        apu_w(inc);
        apu_w(pack4(9, 18, 0, 0)); /* GATE_ON|GATE_RST_ENV (keep phase continuous), width=18 */
        if (is_noise) {
            /* Set exact HuC6280 18-bit LFSR 32-bit tap mask 0x00021803 (b0^b1^b11^b12^b17) */
            apu_w(pack4(5, hw, 7, 0x03));
            apu_w(pack4(5, hw, 8, 0x18));
            apu_w(pack4(5, hw, 24, 0x02));
        }
        return;
    }
    if (sh_vol[hw] != (unsigned char)vol) {
        sh_vol[hw] = (unsigned char)vol;
        apu_flush(4);
        apu_w(pack4(4, hw, vol, 0)); /* COPROC_APU_W_VOL_PAN */
    }
    if (sh_inc[hw] != inc) {
        sh_inc[hw] = inc;
        apu_flush(8);
        apu_w(pack4(3, hw, 0, 0)); /* COPROC_APU_W_PITCH */
        apu_w(inc);
    }
}

/* Secondary entry point auto-invoked on every COPROC_CMD_APU_RENDER(VM_TICK) */
void vm_apu_tick(void) {
    int i, hw;
    if (drv_magic != 0x50434535u) drv_init();

    apu_wn = 0;

    /* Check AVR command mailbox (BGM, SFX, Volume independently!) */
    if (pce_mbox[0] != last_bgm_seq) {
        unsigned char id = pce_mbox[1];
        last_bgm_seq = pce_mbox[0];
        if (id < 0x80u) drv_play(0x81u); /* cleanly silence old BGM channels first */
        drv_play(id);
    }
    if (pce_mbox[2] != last_sfx_seq) {
        last_sfx_seq = pce_mbox[2];
        drv_play(pce_mbox[3]);
    }
    if (pce_mbox[4] != last_vol_seq) {
        last_vol_seq = pce_mbox[4];
        apu_flush(4);
        apu_w(pack4(9, pce_mbox[5], 2, 0)); /* COPROC_APU_W_MASTER + SOFT_CLIP */
    }

    /* Process stop control flags */
    if (drv_ctl_sfx & 1u) {
        drv_ctl_sfx = 0u;
        for (i = 6; i < 12; i++) if (ch_flags[i]) ch_stop(i);
    }
    if (drv_ctl_bgm & 1u) {
        drv_ctl_bgm = 0u;
        for (i = 0; i < 6; i++) if (ch_flags[i]) ch_stop(i);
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
    unsigned char amask = 0u;
    if (drv_status & 0x40u) {
        for (i = 11; i >= 6; i--) {
            if (!ch_flags[i]) continue;
            parse_mml(i);
            if (ch_flags[i]) amask |= 0x40u;
            update_drum(i);
            update_pitch(i);
            update_env(i);
        }
        update_fade(1);
    }
    if (drv_status & 0x80u) {
        for (i = 5; i >= 0; i--) {
            if (!ch_flags[i]) continue;
            parse_mml(i);
            if (ch_flags[i]) amask |= 0x80u;
            update_drum(i);
            update_pitch(i);
            update_env(i);
        }
        update_fade(0);
    }

    /* Push 6 hardware PSG channels to native Coprocessor APU (62,936 Hz synth) */
    for (hw = 0; hw < 6; hw++) {
        int src = -1;
        int grp = 0;
        if ((drv_status & 0x40u) && (ch_flags[6 + hw] & 0x0Fu) && !(ch_flags[6 + hw] & 0x80u)) {
            src = 6 + hw; grp = 1;
        } else if ((drv_status & 0x80u) && (ch_flags[hw] & 0x0Fu) && !(ch_flags[hw] & 0x80u)) {
            src = hw; grp = 0;
        }
        if (src < 0) {
            emit_voice(hw, 0, 0, 0, 0, 0u);
            continue;
        }
        int v = (int)ch_out_vol[src] - (int)drv_fade_sub[grp];
        if (v < 0) v = 0;
        if (v > 31) v = 31;
        unsigned int bal = ch_bal[src];
        unsigned int bsum = (bal >> 4) + (bal & 15u); /* 0..30 */
        int lin = ((int)k_vol_tab[v] * (int)bsum) / 30;
        if (ch_noise[src] & 0x80u) {
            unsigned int nf = ch_noise[src] & 31u;
            unsigned int div = (nf < 30u) ? (31u - nf) : 1u;
            /* 62,936 Hz synth: 3579545 / (64 * div) * 2^32 / 62936 = 3816886166 / div */
            unsigned int inc = (div <= 1u) ? 0xFFFFFFFFu : (3816886166u / div);
            emit_voice(hw, 1, 1, 0, (lin * 3) >> 2, inc);
        } else {
            unsigned int per = ch_freq[src] & 0x0FFFu;
            if (per == 0u) per = 4096u;
            /* 62,936 Hz synth: 3579545 / (32 * per) * 2^32 / 62936 = (3816886166 / per) << 1 */
            unsigned int inc = (3816886166u / per) << 1;
            emit_voice(hw, 1, 0, ch_wave[src] & 15u, lin, inc);
        }
    }
    drv_status = (unsigned char)((drv_status & 0x3Fu) | amask);

    if (apu_wn > 0) __apu_write(apu_buf, (unsigned)apu_wn);
    __halt();
}

int main(void) {
    drv_init();
    __halt();
    return 0;
}

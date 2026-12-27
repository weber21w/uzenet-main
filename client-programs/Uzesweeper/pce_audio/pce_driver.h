/* Portable bit-exact HuC6280 Soukoban World MML Sound Driver.
 *
 * Compiles identically for:
 *   1) Host GCC (differential verification against HuC6280 ROM execution)
 *   2) AVR ATmega644 (native 15.734 kHz 6-ch PCE PSG playback, compact 9-ch state)
 */
#ifndef PCE_DRIVER_H
#define PCE_DRIVER_H

#include <stdint.h>

/* On AVR (or when testing with -DPCE_AVR_COMPACT=1):
 * - Only hardware channels 2, 4, 5 are ever used by SFX ($01..$07) -> 9 logical ch.
 * - Drum & noise modes are only ever used on hardware ch 5 -> stored once per group.
 * - octave (0..7) + pitch_oct (0..7) packed into 1 byte; vib_id (0..16) + penv_id (0..7)
 *   packed into 1 byte; out_vol computed on the fly; psg[] omitted when PCE_DIRECT_EMIT=1.
 * Total sizeof(pce_driver_t) on AVR with PCE_DIRECT_EMIT=1: ~418 bytes! */
#if defined(__AVR__) && !defined(PCE_AVR_COMPACT)
#define PCE_AVR_COMPACT 1
#endif
#ifndef PCE_AVR_COMPACT
#define PCE_AVR_COMPACT 0
#endif
#if defined(__AVR__) && !defined(PCE_DIRECT_EMIT)
#define PCE_DIRECT_EMIT 1
#endif
#ifndef PCE_DIRECT_EMIT
#define PCE_DIRECT_EMIT 0
#endif

#if PCE_AVR_COMPACT
#define PCE_COMPACT_SFX 1
#define PCE_LOGICAL_CH  9u
#define PCE_STACK_DEPTH 6u
#else
#define PCE_COMPACT_SFX 0
#define PCE_LOGICAL_CH  12u
#define PCE_STACK_DEPTH 12u
#endif

typedef struct {
    uint16_t pc;
    uint16_t loop_pc;
#if !PCE_AVR_COMPACT
    uint16_t freq;       /* final 12-bit PSG period */
    uint16_t drum_pc;    /* drum macro PC (ch 5 only) */
#endif
    uint16_t base_freq;  /* note base period */
    uint16_t env_val;    /* 8.8 volume envelope accumulator */
    int16_t  env_step;   /* signed 8.8 ramp delta */
    int16_t  env_rel;    /* signed 8.8 release delta */
    uint16_t sweep_acc;  /* also portamento prev_freq & drum loop count (lo) */
    uint8_t  flags;      /* bit0=active, bit5=porta, bit6=loop_once */
    uint8_t  mode_sp;    /* hi4=mode(0:tone,1:drum,2:noise), lo4=stack ptr */
    uint8_t  gate;       /* 0=rest, 1=sustain, 2=new, 3=tie, 0x80|=release */
#if PCE_AVR_COMPACT
    uint8_t  oct_poct;   /* lo4=octave (0..7), hi4=pitch_oct (0..7) */
    uint8_t  vib_penv_id;/* bits0..4=vib_id_raw (0..16), bits5..7=penv_id_raw (0..7) */
#else
    uint8_t  octave;
    uint8_t  pitch_oct;
    uint8_t  out_vol;    /* 0..31 before fade */
    uint8_t  noise;      /* bit7=noise_on, bits0..4=noise_freq (ch 5 only) */
    uint8_t  vib_id;     /* index * 2 */
    uint8_t  penv_id;    /* index * 2 */
#endif
    uint8_t  dur;
    int8_t   vol_off;    /* -31..0 */
    uint8_t  bal;        /* L(hi4):R(lo4) */
    uint8_t  wave;       /* bit7=loaded, bits0..6=wave_id */
    uint8_t  quant;      /* bit7=legato, bits0..6=staccato 1/8ths */
    uint8_t  gate_cnt;
    int8_t   transpose;  /* semitones * 2 */
    uint8_t  tempo_mul;
    uint8_t  env_id;     /* index * 2 */
    uint8_t  env_pos;
    uint8_t  env_cnt;
    uint8_t  vib_pos;
    uint8_t  vib_delay;
    uint8_t  vib_cnt;
#if !PCE_AVR_COMPACT
    uint8_t  penv_pos;
    uint8_t  penv_delay;
    uint8_t  penv_cnt;
#endif
    int8_t   detune;
    uint8_t  sweep_step; /* also porta accumulator lo */
    uint8_t  sweep_hi;   /* also porta accumulator hi */
    uint8_t  sweep_len;  /* also porta speed / drum pitch delta */
    uint8_t  stack[PCE_STACK_DEPTH];
} pce_ch_t;

typedef struct {
    uint8_t  ctrl;       /* bit7=on, bits0..4=vol (0..31) */
    uint16_t freq;       /* 12-bit period (0..4095) */
    uint8_t  bal;        /* $0805 L/R balance */
    uint8_t  wave;       /* 0..8 */
    uint8_t  noise;      /* bit7=noise_on, bits0..4=freq */
} pce_psg_out_t;

typedef struct {
    pce_ch_t ch[PCE_LOGICAL_CH];
#if PCE_AVR_COMPACT
    uint16_t ch5_drum_pc[2];   /* 0=BGM ch5, 1=SFX ch5 */
    uint16_t ch5_drum_freq[2]; /* persistent drum pitch for ch5 */
    uint8_t  ch5_noise[2];     /* bit7=noise_on, bits0..4=noise_freq */
#endif
#if !PCE_DIRECT_EMIT
    pce_psg_out_t psg[6];
#endif
    uint8_t  req_bgm;      /* $3B01 (bit7=none) */
    uint8_t  req_sfx;      /* $3B02 (bit7=none) */
    uint8_t  cur_sfx_id;   /* $3B00 */
    uint8_t  ctl_bgm;      /* $3B03 */
    uint8_t  ctl_sfx;      /* $3B04 */
    uint8_t  status;       /* $3B79: bit7=bgm active, bit6=sfx active */
#if !PCE_AVR_COMPACT
    uint8_t  arg_bgm;      /* $FD */
    uint8_t  arg_sfx;      /* $FE */
    int8_t   fade_rate[2]; /* $3D4E */
    uint8_t  fade_acc[2];  /* $3D50 */
    uint8_t  fade_sub[2];  /* $3D52 */
#endif
} pce_driver_t;

/* Callback supplied by platform to read a verbatim PCE byte at HuC6280 vaddr
 * ($AD99..$B0F7, $BD04..$BDAB, $BECE..$DF75). ch_hint is 0..5 for BGM channel
 * stream reads or 0xFF for table/SFX reads (allows tiny per-ch SD caches on AVR). */
uint8_t pce_rom_read(uint16_t vaddr, uint8_t ch_hint);

#if PCE_DIRECT_EMIT
/* Direct hardware PSG emit callback (avoids 42-byte psg[6] buffer on AVR). */
void pce_hw_emit(uint8_t hw, uint8_t ctrl, uint16_t freq, uint8_t bal, uint8_t wave, uint8_t noise);
#endif

void pce_driver_init(pce_driver_t *d);
void pce_driver_play(pce_driver_t *d, uint8_t id); /* $00..$18 or $80/$81/$82 */
void pce_driver_tick(pce_driver_t *d);             /* 60 Hz VBlank tick */

#endif /* PCE_DRIVER_H */

#include "ArduGolf.h"
#include <stdlib.h>
#include "data/ArduGolfSounds.inc"
#include "data/ArduGolfControl.h"
#include "data/ArduGolfPhysics.h"
#include "data/ArduGolfTitleMenu.h"
#include "data/ArduGolfMatch.h"
#include "network/ArduGolfNet.h"
#include "network/compat.h"
#include "data/ArduGolfRaster.h"
#include "data/ArduGolfInvSqrt.inc"
#ifdef __AVR__
#include <avr/eeprom.h>
#endif


u8 * const buf = sBuffer;

st state;
u8 nframe;
u16 yaw_aim;
u8 power_aim;
u8 shots[18];
u8 leveli;
level_info_ext levelext;

dvec3 ball;
dvec3 ball_vel;
dvec3 ball_vel_ang;

dvec3 cam;
u16 yaw;
s16 pitch;

face fs[MAX_FACES];
u8 forder[MAX_FACES];
dvec2 vs[MAX_VERTS];

static u16 ag_time_ms;
static u16 ag_btns;
static bool ag_audio_enabled;
static u8 ag_impact_sfx_cooldown;
static u16 ag_save_sequence;
static u8 ag_save_active_slot;
static u16 ag_round_sequence;
static u8 ag_round_active_slot;
static bool ag_round_available;
static u8 ag_course_index, ag_course_id, ag_course_count;
static u16 ag_pack_crc;
static ag_match ag_online;
static bool ag_online_active;
static bool ag_predicting, ag_preview_bounce, ag_preview_boxes;
static bool ag_preview_enabled = true;
typedef struct __attribute__((packed)) {
    dvec3 origin;
    u16 angle;
    u8 power, course, hole;
} ag_preview_key;
static ag_preview_key ag_preview_key_saved;
static u16 ag_preview_ticks;
static u8 ag_preview_count;
static bool ag_preview_valid, ag_preview_done;
static uint8_t ag_num_levels;
static char ag_course_name[32];

#define AG_AUDIO_PREF_ENABLED  0xa5u
#define AG_AUDIO_PREF_DISABLED 0x5au
#define AG_AUDIO_MASTER_VOLUME 0x78u

static_assert(sizeof(course_save_data) == 48u, "legacy score-save layout changed");
static_assert(sizeof(ag_save_record) == 56u, "journal record layout changed");
static_assert(sizeof(ag_round_record) == 28u, "round journal layout changed");
static_assert(AG_AUDIO_EEPROM_ADDRESS < AG_SAVE_JOURNAL_ADDRESS,
              "audio preference overlaps score journal");
static_assert(AG_SAVE_JOURNAL_END <= AG_ROUND_JOURNAL_ADDRESS,
              "round journal overlaps score journal");
static_assert(AG_ALL_JOURNALS_END <= 2048u,
              "save journals must fit ATmega644 EEPROM");

static uint8_t eeprom_read(uint16_t i);
static void eeprom_update(uint16_t i, uint8_t d);

u16 time_ms(void){ return ag_time_ms; }
u16 poll_btns(void){ return ag_btns; }
void AGSetButtons(u16 btns){ ag_btns = btns; }

static void ag_apply_audio_volume(void)
{
    SetMasterVolume(ag_audio_enabled ? AG_AUDIO_MASTER_VOLUME : 0u);
}

static void ag_load_audio_on_off(void)
{
    const u8 value = eeprom_read(AG_AUDIO_EEPROM_ADDRESS);
    /* Erased or legacy EEPROM defaults to sound enabled. */
    ag_audio_enabled = (value != AG_AUDIO_PREF_DISABLED);
    ag_apply_audio_volume();
}

void save_audio_on_off(void)
{
    eeprom_update(AG_AUDIO_EEPROM_ADDRESS,
        ag_audio_enabled ? AG_AUDIO_PREF_ENABLED : AG_AUDIO_PREF_DISABLED);
}

void toggle_audio(void)
{
    ag_audio_enabled = !ag_audio_enabled;
    ag_apply_audio_volume();
    save_audio_on_off();
}

bool audio_enabled(void)
{
    return ag_audio_enabled;
}

void ag_play_sfx(ag_sfx_id effect)
{
    if(ag_predicting || !ag_audio_enabled)
        return;

    switch(effect)
    {
        case AG_SFX_SHOT:
            /* A short tonal body plus a separate noise transient. */
            TriggerFx(AG_PATCH_SHOT_BODY, 220u, true);
            TriggerFx(AG_PATCH_SHOT_CLICK, 190u, true);
            break;

        case AG_SFX_IMPACT:
            /* Prevent a resting ball from producing a rapid collision buzz. */
            if(ag_impact_sfx_cooldown != 0u)
                return;
            ag_impact_sfx_cooldown = 4u;
            TriggerFx(AG_PATCH_IMPACT, 180u, true);
            break;

        case AG_SFX_OUT_OF_BOUNDS:
            TriggerFx(AG_PATCH_OUT_OF_BOUNDS, 220u, true);
            break;

        case AG_SFX_HOLE:
            TriggerFx(AG_PATCH_HOLE, 235u, true);
            break;
    }
}

/* --- mul.cpp --- */

FORCEINLINE s16 mul_f8_s16_u8(s16 a, u8 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
                  B0
               =====
               A0*B0
            A1*B0
         ===========
            R1 R0
    */
    int16_t r;
    asm volatile(
        "mulsu %B[a], %[b]       \n\t"
        "movw  %A[r], r0         \n\t" // r = A1*B0
        "mul   %A[a], %[b]       \n\t"
        "add   %A[r], r1         \n\t" // R0 += hi(A0*B0)
        "clr   r1                \n\t"
        "adc   %B[r], r1         \n\t" // R1 += C
        : [r] "=&r" (r)
        : [a] "a"   (a),
          [b] "a"   (b)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (int16_t)((u24)((s24)(a) * b) >> 8);
#endif
}

FORCEINLINE s16 mul_f8_s16_u16(s16 a, u16 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
               B1 B0
               =====
               A0*B0
            A1*B0
            A0*B1
         A1*B1
         ===========
            R1 R0
    */
    int16_t r;
    asm volatile(
        "mulsu %B[a], %A[b]      \n\t"
        "movw  %A[r], r0         \n\t" // r = A1*B0
        "mul   %B[b], %A[a]      \n\t"
        "add   %A[r], r0         \n\t"
        "adc   %B[r], r1         \n\t" // r += A0*B1
        "mul   %B[a], %B[b]      \n\t"
        "add   %B[r], r0         \n\t" // R1 += lo(A1*B1)
        "mul   %A[a], %A[b]      \n\t"
        "add   %A[r], r1         \n\t" // R0 += hi(A0*B0)
        "clr   r1                \n\t"
        "adc   %B[r], r1         \n\t" // R1 += C
        : [r] "=&r" (r)
        : [a] "a"   (a),
          [b] "a"   (b)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (int16_t)((u24)((s24)(a) * b) >> 8);
#endif
}

FORCEINLINE s16 mul_f8_s16_s16(s16 a, s16 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
               B1 B0
               =====
               A0*B0
            A1*B0
            A0*B1
         A1*B1
         ===========
            R1 R0
    */
    int16_t r;
    asm volatile(
        "mulsu %B[a], %A[b]      \n\t"
        "movw  %A[r], r0         \n\t" // r = A1*B0
        "mulsu %B[b], %A[a]      \n\t"
        "add   %A[r], r0         \n\t"
        "adc   %B[r], r1         \n\t" // r += A0*B1
        "mul   %B[a], %B[b]      \n\t"
        "add   %B[r], r0         \n\t" // R1 += lo(A1*B1)
        "mul   %A[a], %A[b]      \n\t"
        "add   %A[r], r1         \n\t" // R0 += hi(A0*B0)
        "clr   r1                \n\t"
        "adc   %B[r], r1         \n\t" // R1 += C
        : [r] "=&r" (r)
        : [a] "a"   (a),
          [b] "a"   (b)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (int16_t)((u24)((s24)(a) * b) >> 8);
#endif
}

s16 mul_f16_s16(s16 a, s16 b)
{
    return (int16_t)((uint32_t)((int32_t)(a) * b) >> 16);
}

FORCEINLINE u16 mul_f8_u16_u8(u16 a, u8 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
                  B0
            ========
               A0*B0
            A1*B0
         ===========
            R1 R0
    */
    uint16_t r;
    asm volatile(
        "mul  %B[a], %A[b]      \n\t"
        "movw %A[r], r0         \n\t" // r = A1*B0
        "mul  %A[a], %A[b]      \n\t"
        "add  %A[r], r1         \n\t" // R0 += hi(A0*B0)
        "clr  r1                \n\t"
        "adc  %B[r], r1         \n\t" // R1 += C
        : [r] "=&r" (r)
        : [a] "r"   (a),
          [b] "r"   (b)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (uint16_t)(((u24)(a) * b) >> 8);
#endif
}

u16 mul_f8_u16_u16(u16 a, u16 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
               B1 B0
            ========
               A0*B0
            A1*B0
            A0*B1
         A1*B1
         ===========
            R1 R0
    */
    uint16_t r;
    asm volatile(
        "mul  %B[a], %A[b]      \n\t"
        "movw %A[r], r0         \n\t" // r = A1*B0
        "mul  %A[a], %B[b]      \n\t"
        "add  %A[r], r0         \n\t"
        "adc  %B[r], r1         \n\t" // r += A0*B1
        "mul  %B[a], %B[b]      \n\t"
        "add  %B[r], r0         \n\t" // R1 += lo(A1*B1)
        "mul  %A[a], %A[b]      \n\t"
        "add  %A[r], r1         \n\t" // R0 += hi(A0*B0)
        "clr  r1                \n\t"
        "adc  %B[r], r1         \n\t" // R1 += C
        : [r] "=&r" (r)
        : [a] "r"   (a),
          [b] "r"   (b)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (uint16_t)(((u24)(a) * b) >> 8);
#endif
}

FORCEINLINE s16 mul_f7_s16(s16 a, s8 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
                  B0
               =====
               A0*B0
            A1*B0
         ===========
            R1 R0
    */
    int16_t r;
    asm volatile(
        "fmuls  %B[a], %[b]       \n\t"
        "movw   %A[r], r0         \n\t" // r = (A1*B0) << 1
#if AVOID_FMULSU
        "mulsu  %[b] , %A[a]      \n\t"
        "add    r0   , r0         \n\t"
        "adc    r1   , r1         \n\t"
#else
        "fmulsu %[b] , %A[a]      \n\t"
#endif
        "clr    r0                \n\t"
        "sbc    %B[r], r0         \n\t" // R1 -= bit15(A0*B0)
        "add    %A[r], r1         \n\t" // R0 += hi((A0*B0) << 1)
        "clr    r1                \n\t"
        "adc    %B[r], r1         \n\t" // R1 += C
        : [r] "=&r" (r)
        : [a] "a"   (a),
          [b] "a"   (b)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (int16_t)((u24)((s24)(a) * b) >> 7);
#endif
}

FORCEINLINE s16 mul_f15_s16(s16 a, s16 b)
{
#if USE_AVR_INLINE_ASM
    /*
               A1 A0
               B1 B0
            ========
               A0*B0
            A1*B0
            A0*B1
         A1*B1
         ===========
         R1 R0
    */
    int16_t r;
    int8_t t;
    int8_t z = 0;
    asm volatile(
        "fmuls  %B[a], %B[b]      \n\t"
        "movw   %A[r], r0         \n\t"
        "fmul   %A[a], %A[b]      \n\t"
        "adc    %A[r], %[z]       \n\t"
        "mov    %[t] , r1         \n\t"
#if AVOID_FMULSU
        "mulsu  %B[a], %A[b]      \n\t"
        "add    r0   , r0         \n\t"
        "adc    r1   , r1         \n\t"
#else
        "fmulsu %B[a], %A[b]      \n\t"
#endif
        "sbc    %B[r], %[z]       \n\t"
        "add    %[t] , r0         \n\t"
        "adc    %A[r], r1         \n\t"
        "adc    %B[r], %[z]       \n\t"
#if AVOID_FMULSU
        "mulsu  %B[b], %A[a]      \n\t"
        "add    r0   , r0         \n\t"
        "adc    r1   , r1         \n\t"
#else
        "fmulsu %B[b], %A[a]      \n\t"
#endif
        "sbc    %B[r], %[z]       \n\t"
        "add    %[t] , r0         \n\t"
        "adc    %A[r], r1         \n\t"
        "adc    %B[r], %[z]       \n\t"
        "clr    r1                \n\t"
        : [r] "=&r" (r),
          [t] "=&r" (t)
        : [a] "a"   (a),
          [b] "a"   (b),
          [z] "r"   (z)
        : "r0", "r1", "cc"
    );
    return r;
#else
    return (int16_t)((uint32_t)((int32_t)(a) * b) >> 15);
#endif
}


/* --- div.cpp --- */

u16 inv8(u8 x)
{
    return pgm_read_word(&DIVISORS[x]);
}

// for x >= 256: approximates 2^24 / x
// i.e., given x: 8.8, find y=1/x: 0.16
u16 inv16(u16 x)
{
    myassert(x >= 256);
    // initial guess
    uint16_t const* p = &DIVISORS[x >> 8];
    uint16_t y = pgm_read_word(p);
    {
        // refine initial guess by linear interpolation
        uint16_t ty = pgm_read_word(p + 1);
        uint8_t t1 = (uint8_t)(x);
        uint8_t t0 = 255 - t1;
        y = mul_f8_u16_u8(y, t0) + mul_f8_u16_u8(ty, t1) + (y >> 8);
    }
    // one iter of newton raphson to refine further
    for(uint8_t i = 0; i < 1; ++i)
    {
        uint24_t xy = (u24)(((uint32_t)(y) * x) >> 8);
        // 2 - x * y
        uint24_t t = (uint24_t)(0x20000) - xy;
        // y' = y * (2 - x * y)
        y = (uint16_t)(((uint32_t)(t) * y) >> 16);
    }
    return y;
}


/* --- sincos.cpp --- */

s8 fsin(u8 angle)
{
    uint8_t i = angle & 0x3f;
    if(angle & 0x40) i = 64 - i;
    int8_t r = (int8_t)pgm_read_byte(&SINE_QUAD[i]);
    if(angle & 0x80) r = -r;
    return r;
}

s8 fcos(u8 angle)
{
    return fsin(angle + 0x40);
}

static s16 fsin16_helper(u8 angle)
{
    uint8_t i = angle & 0x3f;
    if(angle & 0x40) i = 64 - i;
    int16_t r = (int16_t)pgm_read_word(&SINE_QUAD_16[i]);
    if(angle & 0x80) r = -r;
    return r;
}

s16 fsin16(u16 angle)
{
    uint8_t angle_hi = (uint8_t)(angle >> 8);
    int16_t s0 = fsin16_helper(angle_hi    );
    int16_t s1 = fsin16_helper(angle_hi + 1);
    uint8_t f1 = (uint8_t)(angle);
    uint16_t f0 = 256 - f1;
    int16_t t = mul_f8_s16(s0, f0) + mul_f8_s16(s1, f1);
    return t;
}

s16 fcos16(u16 angle)
{
    return fsin16(angle + 0x4000);
}

s16 atan2_i16(s16 y, s16 x)
{
    if((x | y) == 0)
        return 0;

    uint8_t f = 0;
    if(y < 0)
    {
        f |= 1;
        y = -y;
    }
    if(x < 0)
    {
        f |= 2;
        x = -x;
    }
    if(x < y)
    {
        f |= 4;
        tswap(x, y);
    }

    uint16_t ratio;
    if(x < 256)
    {
        uint16_t invx = inv8((uint8_t)(x));
        ratio = (uint16_t)(((uint32_t)(invx) * (uint16_t)(y)) >> 3);
    }
    else
    {
        uint16_t invx = inv16((uint16_t)(x));
        ratio = (uint16_t)(((uint32_t)(invx) * (uint16_t)(y)) >> 11);
    }

    uint8_t i = (uint8_t)(ratio >> 8);
    uint8_t f1 = (uint8_t)(ratio);
    uint16_t f0 = 256 - f1;
    uint16_t t0 = pgm_read_word(&ATAN_TABLE[i]);
    uint16_t t1 = pgm_read_word(&ATAN_TABLE[i + 1]);

    uint16_t t = mul_f8_u16_u8(t0, f0) + mul_f8_u16_u8(t1, f1);

    if(f & 4) t = 16384 - t;
    if(f & 2) t = 32768 - t;
    if(f & 1) t = -t;

    return t;
}


/* --- mat.cpp --- */

/*
Rotation matrix:

A = pitch, B = yaw

     cosB      0       sinB
 sinAsinB   cosA  -sinAcosB
-cosAsinB   sinA   cosAcosB

*/

void rotation(mat3 m, u8 yaw, s8 pitch)
{
    int8_t sinA = fsin((uint8_t)pitch);
    int8_t cosA = fcos((uint8_t)pitch);
    int8_t sinB = fsin(yaw);
    int8_t cosB = fcos(yaw);

    m[0] = cosB;
    m[1] = 0;
    m[2] = sinB;

    m[3] = fmuls8(sinA, sinB);
    m[4] = cosA;
    m[5] = -fmuls8(sinA, cosB);

    m[6] = -fmuls8(cosA, sinB);
    m[7] = sinA;
    m[8] = fmuls8(cosA, cosB);
}

void rotation16(dmat3 m, u16 yaw, s16 pitch)
{
    int16_t sinA = fsin16((uint16_t)pitch);
    int16_t cosA = fcos16((uint16_t)pitch);
    int16_t sinB = fsin16(yaw);
    int16_t cosB = fcos16(yaw);

    m[0] = cosB;
    m[1] = 0;
    m[2] = sinB;

    m[3] = mul_f15_s16(sinA, sinB);
    m[4] = cosA;
    m[5] = -mul_f15_s16(sinA, cosB);

    m[6] = -mul_f15_s16(cosA, sinB);
    m[7] = sinA;
    m[8] = mul_f15_s16(cosA, cosB);
}


/*
Rotation matrix:

A = pitch, B = yaw

 cosB   sinAsinB   cosAsinB
 0      cosA      -sinA
-sinB   sinAcosB   cosAcosB

*/

void rotation_phys(mat3 m, u8 yaw, s8 pitch)
{
    int8_t sinA = fsin((uint8_t)pitch);
    int8_t cosA = fcos((uint8_t)pitch);
    int8_t sinB = fsin(yaw);
    int8_t cosB = fcos(yaw);

    m[0] = cosB;
    m[1] = fmuls8(sinA, sinB);
    m[2] = fmuls8(cosA, sinB);

    m[3] = 0;
    m[4] = cosA;
    m[5] = -sinA;

    m[6] = -sinB;
    m[7] = fmuls8(sinA, cosB);
    m[8] = fmuls8(cosA, cosB);
}

dvec3 matvec_m3_v3(const mat3 m, vec3 v)
{
    dvec3 r;
    r.x = v.x * m[0] + v.y * m[1] + v.z * m[2];
    r.y = v.x * m[3] + v.y * m[4] + v.z * m[5];
    r.z = v.x * m[6] + v.y * m[7] + v.z * m[8];
    return r;
}

dvec3 matvec_t_m3_v3(const mat3 m, vec3 v)
{
    dvec3 r;
    r.x = v.x * m[0] + v.y * m[3] + v.z * m[6];
    r.y = v.x * m[1] + v.y * m[4] + v.z * m[7];
    r.z = v.x * m[2] + v.y * m[5] + v.z * m[8];
    return r;
}

dvec3 matvec_m3_dv3(const mat3 m, dvec3 v)
{
    dvec3 r;
    r.x = mul_f7_s16(v.x, m[0]) + mul_f7_s16(v.y, m[1]) + mul_f7_s16(v.z, m[2]);
    r.y = mul_f7_s16(v.x, m[3]) + mul_f7_s16(v.y, m[4]) + mul_f7_s16(v.z, m[5]);
    r.z = mul_f7_s16(v.x, m[6]) + mul_f7_s16(v.y, m[7]) + mul_f7_s16(v.z, m[8]);
    return r;
}

dvec3 matvec_t_m3_dv3(const mat3 m, dvec3 v)
{
    dvec3 r;
    r.x = mul_f7_s16(v.x, m[0]) + mul_f7_s16(v.y, m[3]) + mul_f7_s16(v.z, m[6]);
    r.y = mul_f7_s16(v.x, m[1]) + mul_f7_s16(v.y, m[4]) + mul_f7_s16(v.z, m[7]);
    r.z = mul_f7_s16(v.x, m[2]) + mul_f7_s16(v.y, m[5]) + mul_f7_s16(v.z, m[8]);
    return r;
}

dvec3 matvec_dm3_dv3(const dmat3 m, dvec3 v)
{
    dvec3 r;
    r.x = mul_f15_s16(v.x, m[0]) + mul_f15_s16(v.y, m[1]) + mul_f15_s16(v.z, m[2]);
    r.y = mul_f15_s16(v.x, m[3]) + mul_f15_s16(v.y, m[4]) + mul_f15_s16(v.z, m[5]);
    r.z = mul_f15_s16(v.x, m[6]) + mul_f15_s16(v.y, m[7]) + mul_f15_s16(v.z, m[8]);
    return r;
}


// find x such that (a*x*x) == (1<<24)
static uint16_t inv_sqrt(uint16_t a)
{
#ifdef __AVR__
    /* normalized() scales each component below 256, so its three squared
     * terms sum to at most 3 * ((255 * 255) >> 8) == 762. The table contains
     * the exact original eight integer iterations, including a == 0. */
    myassert(a < 763u);
    return pgm_read_word(&ag_inv_sqrt[a]);
#else
    uint16_t x = 0x100; // 1

    for(uint8_t i = 0; i < 8; ++i)
    {
        uint16_t t;
        t = mul_f8_u16_u16(x, x); // x*x
        t = mul_f8_u16_u16(a, t); // a*x*x
        t >>= 1;              // 0.5 * a*x*x
        myassert(t <= 0x180);
        x = mul_f8_u16_u16((uint16_t)(0x180 - t), x);
    }

    return x;
#endif
}

dvec3 normalized(dvec3 v)
{
    /* Degenerate tangents occur on a perfectly normal collision. Returning
     * zero is the exact mathematical result and avoids eight reciprocal-square
     * root iterations that cannot change any component. */
    if((v.x | v.y | v.z) == 0)
        return v;

    // TODO: fit v.x into int8_t and propagate precision?
    //       would save a lot of ops
    while(tmax3(tabs(v.x), tabs(v.y), tabs(v.z)) >= (1 << 8))
    {
        v.x /= 2;
        v.y /= 2;
        v.z /= 2;
    }
    uint16_t d = 0;
    d += mul_f8_s16(v.x, v.x);
    d += mul_f8_s16(v.y, v.y);
    d += mul_f8_s16(v.z, v.z);
    d = inv_sqrt(d);
    v.x = mul_f8_s16(v.x, d);
    v.y = mul_f8_s16(v.y, d);
    v.z = mul_f8_s16(v.z, d);
    return v;
}

s16 dot(dvec3 a, dvec3 b)
{
    int16_t r = 0;
    r += mul_f8_s16(a.x, b.x);
    r += mul_f8_s16(a.y, b.y);
    r += mul_f8_s16(a.z, b.z);
    return r;
}


/* --- physics.cpp --- */

static uint16_t steps;

// 0.25 units per step
static const int16_t MAX_VEL = 256 * 64;

// gravity acceleration: y vel units per step
static const int16_t GRAVITY = 48;

// ball restitution as a fraction of 256
static const uint8_t RESTITUTION = 256 * 0.75;

static uint8_t stop_vel_steps;

static void physics_reset_watchdog(void)
{
    ag_physics_watchdog_reset(&steps, &stop_vel_steps);
}

static void physics_reset_motion(void)
{
    memset(&ball_vel, 0, sizeof(ball_vel));
    memset(&ball_vel_ang, 0, sizeof(ball_vel_ang));
    physics_reset_watchdog();
}

// square unsigned (x >= 0)
static FORCEINLINE u32 squ(s16 x)
{
    return (uint32_t)((int32_t)(x) * x);
}

static const u32 BALL_RADIUS_SQ = ((u32)BALL_RADIUS * (u32)BALL_RADIUS);

u32 sqdist_point_aabb(dvec3 size, dvec3 pt)
{
    uint32_t d = 0;
    {
        int16_t pv = pt.x, bv = size.x;
        if(pv < -bv) d += squ(pv + bv);
        if(pv >  bv) d += squ(pv - bv);
    }
    {
        int16_t pv = pt.y, bv = size.y;
        if(pv < -bv) d += squ(pv + bv);
        if(pv >  bv) d += squ(pv - bv);
    }
    {
        int16_t pv = pt.z, bv = size.z;
        if(pv < -bv) d += squ(pv + bv);
        if(pv >  bv) d += squ(pv - bv);
    }
    return d;
}

/*

Symbols:

en = normal elasticity = 1/2
et = frictional elasticity = 1
m  = ball mass = 1
I  = ball moment of inertia, I = about m/8 = 1/8

w1 = ball pre collision angular velocity
w2 = ball post collision angular velocity
v1 = ball pre collision velocity
v2 = ball post collision velocity
vp = ball contact point pre collision velocity
n  = collision normal
t  = frictional direction (unit)
rp = vector from ball center to collision point
Jn = normal impulse
Jt = frictional impulse
Jv = total impulse vector

Equations:

    vp = v1 + cross(w1, rp)
    Jn = -((1 + en) * dot(vp, n)) / (1/m + norm2(cross(rp, n))/I)
    Jt = -((1 + et) * dot(vp, t)) / (1/m + norm2(cross(rp, t))/I)
    Jv = Jn*n+Jt*t
    v2 = v1 + Jv/m
    w2 = w1 + cross(rp, Jv)/I

If m = 1, I = 1/8, en = 1/2, et = 1, rp = -(1/2)n, and t is orthogonal to rp:

    vp = v1 - 1/2cross(w1, n)
    Jv = -3/2*dot(vp, n)*n -1/3*dot(vp, t)*t    [note: factors are adjustable]
    v2 = v1 + Jv
    w2 = w1 + 4*cross(Jv, n)

*/

static dvec3 cross(dvec3 a, dvec3 b)
{
    dvec3 r;
    r.x = mul_f8_s16(a.y, b.z) - mul_f8_s16(a.z, b.y);
    r.y = mul_f8_s16(a.z, b.x) - mul_f8_s16(a.x, b.z);
    r.z = mul_f8_s16(a.x, b.y) - mul_f8_s16(a.y, b.x);
    return r;
}

static FORCEINLINE void physics_collision(phys_box b)
{
    mat3 m;

    dvec3 pt;
    pt.x = ball.x - b.pos.x * BOX_POS_FACTOR;
    pt.y = ball.y - b.pos.y * BOX_POS_FACTOR;
    pt.z = ball.z - b.pos.z * BOX_POS_FACTOR;

    if(b.yaw != 0 || b.pitch != 0)
    {
        rotation_phys(m, b.yaw, b.pitch);
        // rotate pt
        pt = matvec_t(m, pt);
    }

    dvec3 bsize;
    bsize.x = b.size.x * BOX_SIZE_FACTOR;
    bsize.y = b.size.y * BOX_SIZE_FACTOR;
    bsize.z = b.size.z * BOX_SIZE_FACTOR;

    /* A separating axis is sufficient to reject a distant box; preserve the
     * exact squared-distance test for rounded edges and corners nearby. */
    if(pt.x < -bsize.x - BALL_RADIUS || pt.x > bsize.x + BALL_RADIUS ||
       pt.y < -bsize.y - BALL_RADIUS || pt.y > bsize.y + BALL_RADIUS ||
       pt.z < -bsize.z - BALL_RADIUS || pt.z > bsize.z + BALL_RADIUS)
        return;

    // early exit if no collision
    if(sqdist_point_aabb(bsize, pt) > BALL_RADIUS_SQ)
        return;

    // find contact point on box
    dvec3 cpt;
    cpt.x = tclamp(pt.x, -bsize.x, bsize.x);
    cpt.y = tclamp(pt.y, -bsize.y, bsize.y);
    cpt.z = tclamp(pt.z, -bsize.z, bsize.z);

    // collision normal is difference between contact point and ball center
    dvec3 normal;
    normal.x = pt.x - cpt.x;
    normal.y = pt.y - cpt.y;
    normal.z = pt.z - cpt.z;

    /* Malformed geometry or accumulated penetration can place the center
     * exactly inside a box, where no unique contact normal exists. Ignore that
     * contact instead of entering assert/abort code on hardware. */
    if((normal.x | normal.y | normal.z) == 0)
        return;

    normal = normalized(normal);

    if(b.yaw != 0 || b.pitch != 0)
    {
        // rotate normal
        normal = matvec(m, normal);
    }

    int16_t normdot = dot(ball_vel, normal);

    // ignore collision if normal is aligned with current velocity; this
    // happens in case collision has been processed but failed to
    // resolve penetration
    if(normdot > 0)
        return;

    if(ag_predicting && normdot < 0 && normal.y > -192 && normal.y < 192)
        ag_preview_bounce = true;

    if(normdot < -256 * 4)
        ag_play_sfx(AG_SFX_IMPACT);

    // attempt to resolve penetration
#if 0
    ball.x -= mul_f16_s16(normal.x, normdot);
    ball.y -= mul_f16_s16(normal.y, normdot);
    ball.z -= mul_f16_s16(normal.z, normdot);
#endif

    // tangent vector is rejection of velocity from normal
    dvec3 tangent;
    tangent.x = ball_vel.x - mul_f8_s16(normdot, normal.x);
    tangent.y = ball_vel.y - mul_f8_s16(normdot, normal.y);
    tangent.z = ball_vel.z - mul_f8_s16(normdot, normal.z);
    tangent = normalized(tangent);

    // contact point velocity
    dvec3 vp;
    {
        dvec3 t = cross(ball_vel_ang, normal);
        vp.x = ball_vel.x - t.x / 2;
        vp.y = ball_vel.y - t.y / 2;
        vp.z = ball_vel.z - t.z / 2;
    }

    // impulse factor
    dvec3 Jv;
    {
        int16_t t0 = -dot(vp, normal);
        int16_t t1 = -dot(vp, tangent);
        t0 += mul_f8_s16(t0, RESTITUTION);
        t1  = mul_f8_s16(t1, (uint8_t)(256 / 3));
        Jv.x  = mul_f8_s16(t0,  normal.x);
        Jv.y  = mul_f8_s16(t0,  normal.y);
        Jv.z  = mul_f8_s16(t0,  normal.z);
        Jv.x += mul_f8_s16(t1, tangent.x);
        Jv.y += mul_f8_s16(t1, tangent.y);
        Jv.z += mul_f8_s16(t1, tangent.z);
    }

    // velocity update
    ball_vel.x += Jv.x;
    ball_vel.y += Jv.y;
    ball_vel.z += Jv.z;

    // angular velocity update
    {
        dvec3 t = cross(Jv, normal);
        ball_vel_ang.x += t.x * 4;
        ball_vel_ang.y += t.y * 4;
        ball_vel_ang.z += t.z * 4;
    }
}

static FORCEINLINE void main_step(const phys_box *boxes)
{
    ball_vel.y -= GRAVITY;

    ball_vel.x = tclamp(ball_vel.x, -MAX_VEL, MAX_VEL);
    ball_vel.y = tclamp(ball_vel.y, -MAX_VEL, MAX_VEL);
    ball_vel.z = tclamp(ball_vel.z, -MAX_VEL, MAX_VEL);

    ball.x += (int8_t)((uint16_t)(ball_vel.x + 0x80) >> 8);
    ball.y += (int8_t)((uint16_t)(ball_vel.y + 0x80) >> 8);
    ball.z += (int8_t)((uint16_t)(ball_vel.z + 0x80) >> 8);

    // check collision and perform restitution
    uint8_t num_boxes = levelext.num_boxes;
    for(uint8_t i = 0; i < num_boxes; ++i)
        physics_collision(boxes[i]);
}

static FORCEINLINE void physics_integrate_micro(const phys_box *boxes)
{
    main_step(boxes);
    // angular damping
    // these lines do not compile to multiplies
    ball_vel_ang.x = (s16)(((s32)ball_vel_ang.x * 255 + 0x80) >> 8);
    ball_vel_ang.y = (s16)(((s32)ball_vel_ang.y * 255 + 0x80) >> 8);
    ball_vel_ang.z = (s16)(((s32)ball_vel_ang.z * 255 + 0x80) >> 8);
}

static __attribute__((noinline)) void physics_micro_step(const phys_box *boxes)
{
    physics_integrate_micro(boxes);
}

static FORCEINLINE bool physics_finish_step(void)
{
    const uint16_t max_abs_velocity = (uint16_t)tmax3(
        tabs(ball_vel.x), tabs(ball_vel.y), tabs(ball_vel.z));
    const bool done = ag_physics_watchdog_step(
        &steps, &stop_vel_steps, max_abs_velocity);
    if(done)
        physics_reset_motion();
    return done;
}


bool physics_step()
{
    for(u8 i = 0; i < 4; ++i) {
        /* Zero-cycle observation points for actual AVR prediction checks. */
        __asm__ __volatile__(".global ag_physics_micro_begin\nag_physics_micro_begin:" ::: "memory");
        physics_integrate_micro(buf_boxes);
        __asm__ __volatile__(".global ag_physics_micro_complete\nag_physics_micro_complete:" ::: "memory");
    }
    return physics_finish_step();
}


/* --- draw.cpp --- */

void set_pixel(u8 x, u8 y)
{
    buf[y / 8 * FBW + x] |= pgm_read_byte(&SET_MASK[y & 7]);
}

void inv_pixel(u8 x, u8 y)
{
    buf[y / 8 * FBW + x] ^= pgm_read_byte(&SET_MASK[y & 7]);
}

void clear_pixel(u8 x, u8 y)
{
    buf[y / 8 * FBW + x] &= pgm_read_byte(&CLEAR_MASK[y & 7]);
}

static FORCEINLINE void draw_masked_byte(
    uint8_t* p, uint8_t pattern, uint8_t mask)
{
    // Replace only the selected bits.  The XOR form is equivalent to
    // (*p & ~mask) | (pattern & mask), but maps cleanly to byte operations.
    uint8_t v = *p;
    v ^= (uint8_t)((v ^ pattern) & mask);
    *p = v;
}

// Triangle rasterization already guarantees x is inside the framebuffer and
// y0 <= y1.  Keeping that contract in a separate core avoids repeating those
// checks for every covered screen column.
static void draw_vline_core(
    uint8_t x, int16_t y0, int16_t y1, uint16_t pat)
{
    if(y1 < 0) return;
    if(y0 >= FBH) return;

    uint8_t ty0 = (uint8_t)tmax(y0, 0);
    uint8_t ty1 = (uint8_t)tmin(y1, FBH - 1);

    uint8_t t0 = ty0 & 0xf8;
    uint8_t t1 = ty1 & 0xf8;
    uint8_t m0 = pgm_read_byte(&YMASK0[ty0 & 7]);
    uint8_t m1 = pgm_read_byte(&YMASK1[ty1 & 7]);

    uint8_t pattern = (x & 1) ? (uint8_t)(pat) : (uint8_t)(pat >> 8);

    uint8_t* p = &buf[(uint16_t)t0 * (FBW / 8) + x];

    if(t0 == t1)
    {
        draw_masked_byte(p, pattern, (uint8_t)(m0 & m1));
        return;
    }

    draw_masked_byte(p, pattern, m0);
    p += FBW;

    for(int8_t t = t1 - t0 - 8; t > 0; t -= 8)
    {
        *p = pattern;
        p += FBW;
    }

    draw_masked_byte(p, pattern, m1);
}

static FORCEINLINE void draw_vline(
    uint8_t x, int16_t y0, int16_t y1, uint16_t pat)
{
    if(y0 > y1) return;
    if(x >= FBW) return;
    draw_vline_core(x, y0, y1, pat);
}

static void draw_tri_segment(
    int16_t ax,
    int16_t ay0,
    int16_t ay1,
    int16_t bx,
    int16_t by0,
    int16_t by1,
    uint16_t pat)
{
    if(ax >= bx) return;

    if(ay0 > ay1 || by0 > by1)
    {
        tswap(ay0, ay1);
        tswap(by0, by1);
    }

    int16_t dx = bx - ax;
    int16_t dy0 = tabs(by0 - ay0);
    int16_t dy1 = tabs(by1 - ay1);

    int16_t e0, e1;
    {
        uint8_t ay0mask = (uint8_t)(ay0 & FB_FRAC_MASK);
        uint8_t ay1mask = (uint8_t)(ay1 & FB_FRAC_MASK);
        if(ay0 > by0) ay0mask = (FB_FRAC_COEF - ay0mask) & FB_FRAC_MASK;
        if(ay1 > by1) ay1mask = (FB_FRAC_COEF - ay1mask) & FB_FRAC_MASK;
        int8_t tax = ((ax & FB_FRAC_MASK) - (FB_FRAC_COEF / 2));
        e0 = div_frac_s(dx * (ay0mask - FB_FRAC_COEF) - dy0 * tax);
        e1 = div_frac_s(dx * (ay1mask - FB_FRAC_COEF) - dy1 * tax);
    }

    int8_t sy0 = (ay0 < by0 ? 1 : -1);
    int8_t sy1 = (ay1 < by1 ? 1 : -1);
    if(ay0 > by0) ay0 -= 1;
    if(ay1 > by1) ay1 -= 1;

    int16_t pxa = div_frac_s(ax);
    int16_t pxb = div_frac_s(bx + (FB_FRAC_COEF / 2 - 1));
    int16_t py0 = div_frac_s(ay0);
    int16_t py1 = div_frac_s(ay1);

#ifdef __AVR__
    const ag_raster_run run = { dx, dy0, dy1, e0, e1, py0, py1,
        (uint8_t)pxa, (uint8_t)pxb, sy0, sy1,
        (uint8_t)(pat >> 8), (uint8_t)pat };
    ag_draw_columns(&run);
#else
    while(pxa != pxb)
    {
        while(e0 > 0)
        {
            py0 += sy0;
            e0 -= dx;
        }
        while(e1 > 0)
        {
            py1 += sy1;
            e1 -= dx;
        }
        // pxa is clipped to [0, FBW), and the two triangle edges retain
        // their top/bottom ordering across the segment.
        draw_vline_core((uint8_t)pxa, py0, py1, pat);
        pxa += 1;
        e0 += dy0;
        e1 += dy1;
    }
#endif
}

static void draw_circle_bresenham_segment_filled(
    int16_t cx, int16_t cy, int16_t x, int16_t y, uint16_t pat)
{
    // All inputs are in pixels.  At x == 0 and x == y, symmetry produces
    // duplicate columns; drawing each unique column once gives identical
    // output and avoids repeated clipping/mask work.
    draw_vline((uint8_t)(cx + x), cy - y, cy + y, pat);
    if(x != 0)
        draw_vline((uint8_t)(cx - x), cy - y, cy + y, pat);
    if(y != x)
    {
        draw_vline((uint8_t)(cx + y), cy - x, cy + x, pat);
        if(y != 0)
            draw_vline((uint8_t)(cx - y), cy - x, cy + x, pat);
    }
}

static void draw_circle_set_pixel(uint8_t x, int16_t y)
{
    if(x >= FBW) return;
    if(y < 0 || y >= FBH) return;
    uint8_t* p = &buf[((uint16_t)(y & 0x38) << 4) + x];
    *p &= ~(1 << (y & 0x7));
}

static void draw_circle_bresenham_segment_outline(
    int16_t cx, int16_t cy, int16_t x, int16_t y)
{
    // As with filled circles, suppress points duplicated by symmetry at the
    // axes and 45-degree diagonal.
    draw_circle_set_pixel((uint8_t)(cx + x), cy - y);
    if(y != 0)
        draw_circle_set_pixel((uint8_t)(cx + x), cy + y);

    if(x != 0)
    {
        draw_circle_set_pixel((uint8_t)(cx - x), cy - y);
        if(y != 0)
            draw_circle_set_pixel((uint8_t)(cx - x), cy + y);
    }

    if(y != x)
    {
        draw_circle_set_pixel((uint8_t)(cx + y), cy - x);
        if(x != 0)
            draw_circle_set_pixel((uint8_t)(cx + y), cy + x);
        if(y != 0)
        {
            draw_circle_set_pixel((uint8_t)(cx - y), cy - x);
            if(x != 0)
                draw_circle_set_pixel((uint8_t)(cx - y), cy + x);
        }
    }
}

void draw_ball_outline(dvec2 c, u16 r)
{
    if(c.x < -(int16_t)r || c.y < -(int16_t)r) return;
    if(c.x > FBW * FB_FRAC_COEF + (int16_t)r ||
       c.y > FBH * FB_FRAC_COEF + (int16_t)r) return;

    c.x = div_frac_s(c.x);
    c.y = div_frac_s(c.y);
    r >>= FB_FRAC_BITS;

    int16_t dx = 12;
    int16_t dy = 8 - r * 8;
    int16_t e = 5 - r * 4;
    int16_t y = (int16_t)r;

    for(int16_t x = 0; x <= y; ++x)
    {
        draw_circle_bresenham_segment_outline(c.x, c.y, x, y);
        if(e >= 0)
        {
            e += dy;
            dy += 8;
            y -= 1;
        }
        e += dx;
        dx += 8;
    }
}

void draw_ball_filled(dvec2 c, u16 r, u16 pat)
{
    if(c.x < -(int16_t)r || c.y < -(int16_t)r) return;
    if(c.x > FBW * FB_FRAC_COEF + (int16_t)r ||
       c.y > FBH * FB_FRAC_COEF + (int16_t)r) return;

#if 0
    int16_t e = 24 - r;
    int16_t cx = div_frac_s(c.x);
    int16_t cy = div_frac_s(c.y);
    int16_t y = (int16_t)r;
    int16_t px = 0;
    int16_t py = r >> 4;
    for(int16_t x = 0; x <= y; x += 16, px += 1)
    {
        draw_circle_bresenham_segment_filled(cx, cy, px, py, pat);
        if(e > 0)
        {
            e += 80 + (x - y) * 2;
            y -= 16;
            py -= 1;
        }
        else
        {
            e += 48 + x * 2;
        }
    }
#else
    c.x = div_frac_s(c.x);
    c.y = div_frac_s(c.y);
    r >>= FB_FRAC_BITS;

    int16_t dx = 12;
    int16_t dy = 8 - r * 8;
    int16_t e = 5 - r * 4;
    int16_t y = (int16_t)r;

    for(int16_t x = 0; x <= y; ++x)
    {
        draw_circle_bresenham_segment_filled(c.x, c.y, x, y, pat);
        if(e >= 0)
        {
            e += dy;
            dy += 8;
            y -= 1;
        }
        e += dx;
        dx += 8;
    }
#endif
}

s16 interp(s16 a, s16 b, s16 c, s16 x, s16 z)
{
    // x + (z-x) * (b-a)/(c-a)

    if(a == c) return x;

    uint16_t xz = (x < z ? (uint16_t)(z - x) : (uint16_t)(x - z));
    uint32_t p = (uint32_t)(xz) * (uint16_t)(b - a);
    uint16_t ac = (uint16_t)(c - a);
    int16_t t;

    if(ac >= 256)
    {
        uint16_t i = inv16(ac);
        t = (int16_t)(((p >> 8) * i) >> 16);
    }
    else
    {
        uint16_t i = inv8(ac);
        t = (int16_t)((p * i) >> 16);
    }

    if(x > z) t = -t;
    return x + t;
}

// Interpolate two values at the same horizontal position.  Triangle clipping
// always clips both active edges with the same (b-a)/(c-a) ratio, so sharing
// its reciprocal removes one inv8()/inv16() call while retaining the exact
// arithmetic and rounding used by two independent interp() calls.
static dvec2 interp_pair(
    int16_t a, int16_t b, int16_t c,
    dvec2 x, dvec2 z)
{
    if(a == c)
        return x;

    uint16_t ba = (uint16_t)(b - a);
    uint16_t ac = (uint16_t)(c - a);
    uint16_t inv = (ac >= 256) ? inv16(ac) : inv8((uint8_t)ac);
    bool wide = ac >= 256;
    dvec2 r;

    uint16_t xz = (x.x < z.x ?
        (uint16_t)(z.x - x.x) : (uint16_t)(x.x - z.x));
    uint32_t p = (uint32_t)xz * ba;
    int16_t t = wide ?
        (int16_t)(((p >> 8) * inv) >> 16) :
        (int16_t)((p * inv) >> 16);
    if(x.x > z.x) t = -t;
    r.x = x.x + t;

    xz = (x.y < z.y ?
        (uint16_t)(z.y - x.y) : (uint16_t)(x.y - z.y));
    p = (uint32_t)xz * ba;
    t = wide ?
        (int16_t)(((p >> 8) * inv) >> 16) :
        (int16_t)((p * inv) >> 16);
    if(x.y > z.y) t = -t;
    r.y = x.y + t;

    return r;
}

void draw_tri(dvec2 v0, dvec2 v1, dvec2 v2, u8 pati)
{
    if(tmax3(v0.y, v1.y, v2.y) < 0) return;
    if(tmin3(v0.y, v1.y, v2.y) > FBH * FB_FRAC_COEF) return;

    // sort by x coord
    if(v0.x > v1.x) tswap(v0, v1);
    if(v1.x > v2.x) tswap(v1, v2);
    if(v0.x > v1.x) tswap(v0, v1);

    if(v2.x < 0 || v0.x >= FBW * FB_FRAC_COEF || v0.x == v2.x) return;

    // interpolate vt.y: between v0, v2, with vt.x = v1.x
    int16_t ty = interp(v0.x, v1.x, v2.x, v0.y, v2.y);

    uint16_t pat = pgm_read_word(&PATTERNS[pati]);

    // left segment
    {
        int16_t ax  = v0.x;
        int16_t bx  = v1.x;
        int16_t ay0 = v0.y;
        int16_t ay1 = v0.y;
        int16_t by0 = v1.y;
        int16_t by1 = ty;
        if(ax < 0)
        {
            dvec2 y = interp_pair(
                ax, 0, bx,
                (dvec2){ ay0, ay1 },
                (dvec2){ by0, by1 });
            ay0 = y.x;
            ay1 = y.y;
            ax = 0;
        }
        if(bx > FBW * FB_FRAC_COEF)
        {
            dvec2 y = interp_pair(
                ax, FBW * FB_FRAC_COEF, bx,
                (dvec2){ ay0, ay1 },
                (dvec2){ by0, by1 });
            by0 = y.x;
            by1 = y.y;
            bx = FBW * FB_FRAC_COEF;
        }
        draw_tri_segment(ax, ay0, ay1, bx, by0, by1, pat);
    }

    // right segment
    {
        int16_t ax  = v1.x;
        int16_t bx  = v2.x;
        int16_t ay0 = v1.y;
        int16_t ay1 = ty;
        int16_t by0 = v2.y;
        int16_t by1 = v2.y;
        if(ax < 0)
        {
            dvec2 y = interp_pair(
                ax, 0, bx,
                (dvec2){ ay0, ay1 },
                (dvec2){ by0, by1 });
            ay0 = y.x;
            ay1 = y.y;
            ax = 0;
        }
        if(bx > FBW * FB_FRAC_COEF)
        {
            dvec2 y = interp_pair(
                ax, FBW * FB_FRAC_COEF, bx,
                (dvec2){ ay0, ay1 },
                (dvec2){ by0, by1 });
            by0 = y.x;
            by1 = y.y;
            bx = FBW * FB_FRAC_COEF;
        }
        draw_tri_segment(ax, ay0, ay1, bx, by0, by1, pat);
    }
}


/* --- render_scene.cpp --- */
static u8 render_scene_impl(bool ortho);

#define PERFDOOM 0

#define FDIST_CAMY_MOD 1

static const int16_t ZNEAR = 256;  // near

static const uint8_t FLAG_HEIGHT = 4;
static const uint8_t FLAG_SIZE = 2;
static const uint8_t FLAG_POLE_PAT = 4; // 3? more visible against flat
static const uint8_t FLAG_PAT = 3;
static const uint8_t FACE_SKIP_PT = 254;
static const uint8_t FACE_BALL_PT = 255;

static dvec2 interpz(dvec2 a, int16_t az, dvec2 b, int16_t bz)
{
    dvec2 r;
    r.x = interp(az, ZNEAR, bz, a.x, b.x);
    r.y = interp(az, ZNEAR, bz, a.y, b.y);
    return r;
}

void clear_buf()
{
#ifdef __AVR__
    uint8_t *p = buf;
    uint8_t blocks = 128;
    asm volatile(
        "1:\n\t"
        "st %a0+, __zero_reg__\n\tst %a0+, __zero_reg__\n\t"
        "st %a0+, __zero_reg__\n\tst %a0+, __zero_reg__\n\t"
        "st %a0+, __zero_reg__\n\tst %a0+, __zero_reg__\n\t"
        "st %a0+, __zero_reg__\n\tst %a0+, __zero_reg__\n\t"
        "dec %1\n\tbrne 1b"
        : "+&x" (p), "+r" (blocks) : : "memory", "cc");
#else
    uint8_t* pa = &buf[0];
    uint8_t* pb = pa + 1024;
    while(pa < pb) *pa++ = 0;
#endif
}

// Renderer rotation matrices always have m[1] == 0.  Keep this separate from
// the general matrix helper so every rendered vertex avoids one signed 16x16
// multiply without changing the remaining fixed-point operations.
static FORCEINLINE dvec3 matvec_render_dm3_dv3(const dmat3 m, dvec3 v)
{
    dvec3 r;
    r.x = mul_f15_s16(v.x, m[0])                         + mul_f15_s16(v.z, m[2]);
    r.y = mul_f15_s16(v.x, m[3]) + mul_f15_s16(v.y, m[4]) + mul_f15_s16(v.z, m[5]);
    r.z = mul_f15_s16(v.x, m[6]) + mul_f15_s16(v.y, m[7]) + mul_f15_s16(v.z, m[8]);
    return r;
}

static u8 add_vertex(const dmat3 m, dvec3 dv, u8 nv)
{
    myassert(nv < MAX_VERTS); // TODO: runtime check?

    // translate
    dv.x -= cam.x;
    dv.y -= cam.y;
    dv.z -= cam.z;

    // vertex distance
    const int32_t y2 = (int32_t)dv.y * dv.y;
    buf_vy2[nv] = (uint16_t)((uint32_t)y2 >> 16);
    buf_vdist[nv] = (uint16_t)((uint32_t)(
        (int32_t)(dv.x) * dv.x +
        y2 +
        (int32_t)(dv.z) * dv.z) >> 16);

    // rotate
    dv = matvec_render_dm3_dv3(m, dv);
    dv.z = -dv.z;

    // save vertex
    vs[nv] = (dvec2){ dv.x, dv.y };
    buf_tvz[nv] = dv.z;

    return nv + 1;
}

static u16 calc_fdist(
    uint8_t i0, uint8_t i1, uint8_t i2,
    int16_t y0, int16_t y1, int16_t y2)
{
    uint16_t fdist = buf_vdist[i0] + buf_vdist[i1] + buf_vdist[i2];
#if FDIST_CAMY_MOD
    int16_t a0 = tabs(cam.y - y0);
    int16_t a1 = tabs(cam.y - y1);
    int16_t a2 = tabs(cam.y - y2);
    uint16_t amin = (uint16_t)tmin3(a0, a1, a2);
    uint16_t amin2 = (uint16_t)(((uint32_t)(amin) * amin) >> 16);
    fdist += amin2 * 16;
#endif
    return fdist;
}

static FORCEINLINE uint16_t calc_geometry_fdist(face f)
{
    uint16_t distance = buf_vdist[f.i0] + buf_vdist[f.i1] + buf_vdist[f.i2];
#if FDIST_CAMY_MOD
    /* min(abs(y)) squared has the same high word as min of the squared high
     * words. Vertex transformation already computed these products. Retain
     * the original signed-absolute behavior at the INT16_MIN boundary too. */
    uint16_t a = buf_vy2[f.i0], b = buf_vy2[f.i1], c = buf_vy2[f.i2];
    uint16_t nearest = ((a | b | c) & 0x4000u) ? 0x4000u : tmin3(a,b,c);
    distance += nearest * 16u;
#endif
    return distance;
}

static bool projected_face_visible(face f)
{
    if(f.pt == FACE_SKIP_PT)
        return false;
    if(f.pt == FACE_BALL_PT)
        return true;

    dvec2 v0 = vs[f.i0];
    dvec2 v1 = vs[f.i1];
    dvec2 v2 = vs[f.i2];

    if(v0.x < 0 && v1.x < 0 && v2.x < 0) return false;
    if(v0.x >= FBW * FB_FRAC_COEF && v1.x >= FBW * FB_FRAC_COEF && v2.x >= FBW * FB_FRAC_COEF) return false;
    if(v0.x == v1.x && v1.x == v2.x) return false;
    if(v0.y < 0 && v1.y < 0 && v2.y < 0) return false;
    if(v0.y >= FBH * FB_FRAC_COEF && v1.y >= FBH * FB_FRAC_COEF && v2.y >= FBH * FB_FRAC_COEF) return false;
    if(v0.y == v1.y && v1.y == v2.y) return false;

    return true;
}

static uint8_t transformed_vertex_clipcode(uint8_t i)
{
    const int16_t x = vs[i].x, y = vs[i].y, z = buf_tvz[i];
    uint8_t code = 0;
    if(x < -z) code |= 1;
    if(x > z) code |= 2;
    if(y > (z >> 1)) code |= 4;
    if(y < -(z >> 1)) code |= 8;
    return code;
}

static FORCEINLINE bool transformed_face_maybe_visible(face f)
{
    if(f.pt == FACE_SKIP_PT)
        return false;
    if(f.pt == FACE_BALL_PT)
        return true;

    /* The source face bytes are dead after assembly. Keep clip/used flags
     * there, preserving the preceding frame's sorted index permutation. */
    return (buf_clip[f.i0] & buf_clip[f.i1] & buf_clip[f.i2]) == 0;
}

static void cull_transformed_faces(uint8_t nf)
{
    for(uint8_t i = 0; i < nf; ++i)
    {
        if(!transformed_face_maybe_visible(fs[i]))
            fs[i].pt = FACE_SKIP_PT;
    }
}

static void mark_face_vertices_used(uint8_t nv, uint8_t nf)
{
    memset(buf_clip, 0, nv);
    for(uint8_t i = 0; i < nf; ++i)
    {
        face f = fs[i];
        if(f.pt == FACE_SKIP_PT)
            continue;
        buf_clip[f.i0] = 1;
        buf_clip[f.i1] = 1;
        buf_clip[f.i2] = 1;
    }
}

static uint8_t compact_projected_faces(uint8_t nf)
{
    uint8_t nout = 0;
    for(uint8_t i = 0; i < nf; ++i)
    {
        face f = fs[i];
        if(!projected_face_visible(f))
            continue;

        if(nout != i)
        {
            fs[nout] = f;
            buf_fdist[nout] = buf_fdist[i];
        }
        ++nout;
    }
    return nout;
}

static uint8_t ag_sorted_count;

static NOINLINE void sort_projected_faces(uint8_t nf)
{
    /* Reuse the last permutation: adjacent views usually need few changes.
     * A bounded insertion pass avoids quadratic work on a large camera cut.
     * Index order breaks ties explicitly, preserving the original pixels. */
    if(nf != ag_sorted_count) {
        /* Compaction renumbers faces when visibility changes. Rebuild
         * directly instead of first spending the insertion budget on a
         * permutation whose indices now refer to different triangles. */
        ag_sorted_count = nf;
        goto radix_fallback;
    }
    uint8_t moves = 0;
    for(uint8_t i = 1; i < nf; ++i) {
        uint8_t index = forder[i], j = i;
        const uint16_t distance = buf_fdist[index];
        while(j) {
            const uint8_t prev = forder[j - 1];
            const uint16_t previous_distance = buf_fdist[prev];
            if(previous_distance > distance ||
               (previous_distance == distance && prev < index)) break;
            if(++moves == 0u) goto radix_fallback; /* bounded at 256 shifts */
            forder[j] = prev;
            --j;
        }
        forder[j] = index;
    }
    return;

radix_fallback: ;
    /* After projection, distances are the only live framebuffer scratch.
     * Reuse dead vertex data for counts and transformed depths for a run. */
    uint8_t *counts = buf;
    uint8_t *src = forder;
    uint8_t *dst = (uint8_t *)buf_tvz;
    uint8_t hi_max = 0;
    for(uint8_t i = 0; i < nf; ++i) {
        forder[i] = i;
        uint8_t high = (uint8_t)(buf_fdist[i] >> 8);
        if(high > hi_max) hi_max = high;
    }
    for(uint8_t byte = 0; byte < 2; ++byte)
    {
        const uint16_t bins = byte ? (uint16_t)hi_max + 1u : 256u;
        memset(counts, 0, bins);
        const uint8_t *keys = (const uint8_t *)buf_fdist + byte;
        for(uint8_t i = 0; i < nf; ++i)
            ++counts[keys[(uint8_t)(src[i] * 2)]];
        uint8_t total = 0, key = (uint8_t)bins;
        do {
            --key;
            uint8_t count = counts[key];
            counts[key] = total;
            total += count;
        } while(key != 0);
        for(uint8_t i = 0; i < nf; ++i)
        {
            uint8_t facei = src[i];
            key = keys[(uint8_t)(facei * 2)];
            dst[counts[key]++] = facei;
        }
        uint8_t *swap = src; src = dst; dst = swap;
    }
}

#ifndef ARDUINO
static int ortho_zoom;
#endif

/*

RAM ORGANIZATION

buffer:
    vy   : 1*n
    vxz  : 2*n      vdist: 2*n   (vxz offset by +16 for ball/flag vdist)
    faces: 3*n      fdist: 2*n   (faces offset by +8 for ball/flag fdist)
    boxes: 8*nb     tvz  : 2*n

nonbuffer:
    vs   : 4*n
    fs   : 4*n

FRAME STEPS

 1. init data in buffer (from prog or FX)
 2. physics step
 3. init vdist/vs/tvz/fdist/fs for ball vertices (2) and face
 4. init vy/vxz/faces for flag
 5. transform vertices (rot/trans) to vs+vz. compute vdist on top of vxz
 6. init faces (to fs/fdist).
 7. clip faces against near plane (can further output to vs/tvz/vdist/fs/fdist)
 8. project vertices (perspective divide, center in framebuffer)
 9. order faces using fs/fdist
10. draw faces from fs/vs

*/

static u8 render_scene_impl(bool ortho)
{
    dmat3 m;
    rotation16(m, yaw, pitch);

#if PERFDOOM
    for(int i = 0; i < PERFDOOM; ++i) {
#endif

    uint8_t nv = 0;
    uint8_t nf = 0;

    bool ball_valid = false;
    // ball vertices (center and right side)
    const uint8_t balli0 = 0;
    const uint8_t balli1 = 1;
    // ball "face" is index 0
#if 1
    if(!ball_in_hole())
    {
        nv = add_vertex(m, ball, nv);
        if(buf_tvz[0] >= ZNEAR)
        {
            ball_valid = true;
            vs[balli1] = vs[balli0];
            vs[balli1].x += 128;
            buf_tvz[balli1] = buf_tvz[balli0];
            buf_vdist[balli1] = buf_vdist[balli0];
            int16_t by = ball.y;
            uint16_t fdist = calc_fdist(balli0, balli0, balli0, by, by, by);
            fdist += 400; // TODO: revisit
            buf_fdist[0] = fdist;
            fs[0] = (face){ balli0, balli1, balli0, FACE_BALL_PT };
            ++nf;
            ++nv;
        }
    }
#endif

    // flag vertices and faces
#if 1
    {
        bool flag_valid = true;
        uint8_t fi = nv;
        dvec3 dv = levelext.flag_pos;
        dv.y += 256 * 1;
        int16_t dvy0 = dv.y;
        nv = add_vertex(m, dv, nv);
        flag_valid &= buf_tvz[nv - 1] >= ZNEAR;
        {
            dvec2 tv = vs[nv - 1];
            tv.x += 48;
            vs[nv] = tv;
            buf_tvz[nv] = buf_tvz[nv - 1];
            buf_vdist[nv] = buf_vdist[nv - 1];
            ++nv;
        }
        dv.y += 256 * FLAG_HEIGHT;
        int16_t dvy1 = dv.y;
        nv = add_vertex(m, dv, nv);
        flag_valid &= buf_tvz[nv - 1] >= ZNEAR;
        {
            dvec2 tv = vs[nv - 1];
            tv.x += 48;
            vs[nv] = tv;
            buf_tvz[nv] = buf_tvz[nv - 1];
            buf_vdist[nv] = buf_vdist[nv - 1];
            ++nv;
        }
        dv.y += 256 * FLAG_SIZE;
        nv = add_vertex(m, dv, nv);
        flag_valid &= buf_tvz[nv - 1] >= ZNEAR;
        dv.y -= 256 * FLAG_SIZE / 2;
        dv.x += fsin(nframe << 3);
        dv.z -= 256 * FLAG_SIZE;
        nv = add_vertex(m, dv, nv);
        flag_valid &= buf_tvz[nv - 1] >= ZNEAR;

        if(flag_valid)
        {
            buf_fdist[nf] = calc_fdist(
                fi + 0, fi + 1, fi + 2,
                dvy0, dvy0, dvy1);
            fs[nf] = (face){ (uint8_t)(fi + 0), (uint8_t)(fi + 1), (uint8_t)(fi + 2), FLAG_POLE_PAT };
            ++nf;

            buf_fdist[nf] = calc_fdist(
                fi + 1, fi + 2, fi + 3,
                dvy0, dvy1, dvy1);
            fs[nf] = (face){ (uint8_t)(fi + 1), (uint8_t)(fi + 2), (uint8_t)(fi + 3), FLAG_POLE_PAT };
            ++nf;

            buf_fdist[nf] = calc_fdist(
                fi + 2, fi + 4, fi + 5,
                dvy1, dvy1, dvy1);
            fs[nf] = (face){ (uint8_t)(fi + 2), (uint8_t)(fi + 4), (uint8_t)(fi + 5), FLAG_PAT };
            ++nf;
        }
    }
#endif

    uint8_t voff = nv;

    // translate and rotate vertices
    for(uint8_t j = 0; j < levelext.num_verts; ++j)
    {
        dvec3 dv;
        int8_t tvx, tvy, tvz;

        static_assert(MAX_VERTS <= 128, "revisit uint8_t casts below");
        tvx = buf_vxz[(uint8_t)(j * 2 + 0)];
        tvz = buf_vxz[(uint8_t)(j * 2 + 1)];
        tvy = buf_vy[j];

        dv.x = tvx * 64;
        dv.y = tvy * 64;
        dv.z = tvz * 64;

        nv = add_vertex(m, dv, nv);
    }

    // assemble faces
    uint8_t begin_nf = nf;
    for(uint8_t pat = 0, tnf = 0, i = 0; pat < 5; ++pat)
    {
        // TODO: special handling for ball/flag here?
        tnf += levelext.pat_faces[pat];
        for(; i < tnf; ++i)
        {
            uint8_t i0 = buf_faces[i * 3 + 0] + voff;
            uint8_t i1 = buf_faces[i * 3 + 1] + voff;
            uint8_t i2 = buf_faces[i * 3 + 2] + voff;

            if( buf_tvz[i0] < ZNEAR &&
                buf_tvz[i1] < ZNEAR &&
                buf_tvz[i2] < ZNEAR )
                continue;

            fs[nf] = (face){ i0, i1, i2, pat };
            ++nf;
        }
    }

    // compute fdist and clip faces to near plane
    uint8_t end_nf = nf;
    for(uint8_t i = 0; i < nv; ++i)
        buf_clip[i] = transformed_vertex_clipcode(i);
    for(uint8_t i = begin_nf; i < end_nf; ++i)
    {
        face f = fs[i];

        int16_t z0 = buf_tvz[f.i0];
        int16_t z1 = buf_tvz[f.i1];
        int16_t z2 = buf_tvz[f.i2];

        uint8_t behind = 0;
        if(z0 < ZNEAR) behind |= 1;
        if(z1 < ZNEAR) behind |= 2;
        if(z2 < ZNEAR) behind |= 4;

        // Fully near-plane-valid faces can be rejected against the camera
        // frustum before calculating their sorting distance.  Clipped faces
        // are left for the post-clip cull because clipping may change bounds.
        if(behind == 0 && !transformed_face_maybe_visible(f))
        {
            fs[i].pt = FACE_SKIP_PT;
            continue;
        }

        // the following case should not happen because such faces
        // were clipped during face assembly above
#if 0
        // discard if fully behind near plane
        if(behind == 7)
            continue;
#endif

        // face distance
        uint16_t fdist = calc_geometry_fdist(f);
        buf_fdist[i] = fdist;

        // clip: exactly two vertices behind near plane
        if((behind & (behind - 1)) != 0)
        {
            if(nv + 2 > MAX_VERTS)
            {
                fs[i].pt = FACE_SKIP_PT;
                continue;
            }

            dvec2 newv0, newv1;
            uint8_t ibase;

            // adjust the two near vertices.
            if(!(behind & 1))
            {
                ibase = f.i0;
                newv0 = interpz(vs[f.i1], z1, vs[f.i0], z0);
                newv1 = interpz(vs[f.i2], z2, vs[f.i0], z0);
            }
            else if(!(behind & 2))
            {
                ibase = f.i1;
                newv0 = interpz(vs[f.i0], z0, vs[f.i1], z1);
                newv1 = interpz(vs[f.i2], z2, vs[f.i1], z1);
            }
            else
            {
                ibase = f.i2;
                newv0 = interpz(vs[f.i0], z0, vs[f.i2], z2);
                newv1 = interpz(vs[f.i1], z1, vs[f.i2], z2);
            }

            // add vertices
            vs[nv] = newv0;
            buf_tvz[nv] = ZNEAR;
            buf_clip[nv] = transformed_vertex_clipcode(nv);
            ++nv;
            vs[nv] = newv1;
            buf_tvz[nv] = ZNEAR;
            buf_clip[nv] = transformed_vertex_clipcode(nv);
            ++nv;

            // add clip face
            fs[i] = (face){ ibase, (uint8_t)(nv - 1), (uint8_t)(nv - 2), f.pt };

            continue;
        }

        // clip: exactly one vertex behind near plane
        else if(behind != 0)
        {
            if(nv + 2 > MAX_VERTS || nf + 1 > MAX_FACES)
            {
                fs[i].pt = FACE_SKIP_PT;
                continue;
            }

            uint8_t ib, ic; // winding order indices
            dvec2 newv0, newv1;
            if(behind & 1)
            {
                ib = f.i1, ic = f.i2;
                newv0 = interpz(vs[f.i0], z0, vs[f.i1], z1);
                newv1 = interpz(vs[f.i0], z0, vs[f.i2], z2);
            }
            else if(behind & 2)
            {
                ib = f.i2, ic = f.i0;
                newv0 = interpz(vs[f.i1], z1, vs[f.i2], z2);
                newv1 = interpz(vs[f.i1], z1, vs[f.i0], z0);
            }
            else
            {
                ib = f.i0, ic = f.i1;
                newv0 = interpz(vs[f.i2], z2, vs[f.i0], z0);
                newv1 = interpz(vs[f.i2], z2, vs[f.i1], z1);
            }

            // add new vertices
            vs[nv] = newv0;
            buf_tvz[nv] = ZNEAR;
            buf_clip[nv] = transformed_vertex_clipcode(nv);
            ++nv;
            vs[nv] = newv1;
            buf_tvz[nv] = ZNEAR;
            buf_clip[nv] = transformed_vertex_clipcode(nv);
            ++nv;

            // add first clip face
            fs[i] = (face){ (uint8_t)(nv - 2), ib, ic, f.pt };

            // add second clip face (new face)
            buf_fdist[nf] = fdist;
            fs[nf] = (face){ (uint8_t)(nv - 2), ic, (uint8_t)(nv - 1), f.pt };
            ++nf;

            continue;
        }
    }

#ifndef ARDUINO
    if(!ortho)
#endif
        cull_transformed_faces(nf);
    mark_face_vertices_used(nv, nf);

    // Project only vertices referenced by surviving faces.  A one-entry depth
    // reciprocal cache catches the deliberately duplicated ball/flag vertices
    // and the pairs emitted by near-plane clipping.
    uint16_t cached_z = 0;
    uint16_t cached_invz = 0;
    for(uint8_t i = 0; i < nv; ++i)
    {
        if(!buf_clip[i])
            continue;

        dvec3 dv = (dvec3){ vs[i].x, vs[i].y, buf_tvz[i] };

#ifndef ARDUINO
        if(ortho)
        {
            // divide x and y by ortho_zoom
            dv.x = (int32_t)(dv.x) * ortho_zoom / 256 / FB_FRAC_COEF;
            dv.y = (int32_t)(dv.y) * ortho_zoom / 256 / FB_FRAC_COEF;
        }
        else
#endif
        // multiply x and y by FB_FRAC_COEF/4 / z
        if(dv.z >= ZNEAR)
        {
            uint16_t z = (uint16_t)dv.z;
            if(z != cached_z)
            {
                cached_z = z;
                cached_invz = inv16(z);
            }
            uint16_t invz = cached_invz;
            int32_t nx = (int32_t)(invz) * dv.x;
            int32_t ny = (int32_t)(invz) * dv.y;
#if FB_FRAC_BITS > 2
            static const int32_t CLAMP_VAL =
                (int32_t)INT16_MAX * 240 / FB_FRAC_COEF * 1024;
            nx = tclamp(nx, -CLAMP_VAL, CLAMP_VAL);
            ny = tclamp(ny, -CLAMP_VAL, CLAMP_VAL);
#endif
            dv.x = (int16_t)((uint32_t)(nx) >> (18 - FB_FRAC_BITS));
            dv.y = (int16_t)((uint32_t)(ny) >> (18 - FB_FRAC_BITS));
        }

        // center in framebuffer
        dv.x += (FBW / 2 * FB_FRAC_COEF);
        dv.y = (FBH / 2 * FB_FRAC_COEF) - dv.y;

        // save vertex
        vs[i] = (dvec2){ dv.x, dv.y };
    }

    nf = compact_projected_faces(nf);

    sort_projected_faces(nf);

    // finally, render
    clear_buf(); // buf mem was used during setup
    uint16_t ballr = 0;
    for(uint8_t i = 0; i < nf; ++i)
    {
        face f = fs[forder[i]];
        //face f = fs[i];
        if(f.pt == FACE_BALL_PT)
        {
            // ball
            if(ball_valid)
            {
                // extract ball radius from vertices
                dvec2 c = vs[balli0];
                ballr = (uint16_t)(vs[balli1].x - c.x);
                draw_ball_filled(vs[balli0], ballr, 0xffff);
#if !BALL_XRAY
                draw_ball_outline(vs[balli0], ballr + (FB_FRAC_COEF / 2));
#endif
            }
            continue;
        }
        else
        {
            draw_tri(vs[f.i0], vs[f.i1], vs[f.i2], f.pt);
        }
    }
#if BALL_XRAY
    if(ball_valid)
        draw_ball_outline(vs[balli0], ballr + (FB_FRAC_COEF / 2));
#endif

#if PERFDOOM
    }
#endif

    return nf;
}

u8 render_scene()
{
    return render_scene_impl(false);
}

#ifndef ARDUINO
u8 render_scene_persp()
{
    return render_scene_impl(false);
}
u8 render_scene_ortho(int zoom)
{
    ortho_zoom = zoom;
    return render_scene_impl(true);
}
dvec3 transform_point(dvec3 dv, bool ortho, int ortho_zoom)
{
    dmat3 m;
    rotation16(m, yaw, pitch);

    dv.x -= cam.x;
    dv.y -= cam.y;
    dv.z -= cam.z;

    dv = matvec_dm3_dv3(m, dv);
    dv.z = -dv.z;

    if(ortho)
    {
        dv.x = (int32_t)(dv.x) * ortho_zoom / 256 / FB_FRAC_COEF;
        dv.y = (int32_t)(dv.y) * ortho_zoom / 256 / FB_FRAC_COEF;
    }
    else if(dv.z >= ZNEAR)
    {
        uint16_t invz = inv16(dv.z);
        int32_t nx = (int32_t)(invz) * dv.x;
        int32_t ny = (int32_t)(invz) * dv.y;
#if FB_FRAC_BITS > 2
        static const int32_t CLAMP_VAL =
            (int32_t)INT16_MAX * 240 / FB_FRAC_COEF * 1024;
        nx = tclamp(nx, -CLAMP_VAL, CLAMP_VAL);
        ny = tclamp(ny, -CLAMP_VAL, CLAMP_VAL);
#endif
        dv.x = (int16_t)((uint32_t)(nx) >> (18 - FB_FRAC_BITS));
        dv.y = (int16_t)((uint32_t)(ny) >> (18 - FB_FRAC_BITS));

    }

    dv.x += (FBW / 2 * FB_FRAC_COEF);
    dv.y = (FBH / 2 * FB_FRAC_COEF) - dv.y;

    return dv;
}
#endif



/* --- camera.cpp --- */

typedef struct
{
	s16 dydt;
} cam_ctrl;

static cam_ctrl ctrl_cam[5];

static s16 ctrl_step(cam_ctrl *c, s16 y, s16 x, u8 speed)
{
	s16 diff = x - y;
	s16 d2ydt = (s16)(diff / 4) - c->dydt;
	y += mul_f8_s16_u8(c->dydt, speed);
	c->dydt += mul_f8_s16_u8(d2ydt, speed);
	return y;
}

void update_camera(dvec3 tcam, u16 tyaw, s16 tpitch, u8 move_speed, u8 look_speed)
{
	cam.x = ctrl_step(&ctrl_cam[0], cam.x, tcam.x, move_speed);
	cam.y = ctrl_step(&ctrl_cam[1], cam.y, tcam.y, move_speed);
	cam.z = ctrl_step(&ctrl_cam[2], cam.z, tcam.z, move_speed);
	yaw = (u16)ctrl_step(&ctrl_cam[3], (s16)yaw, (s16)tyaw, look_speed);
	pitch = ctrl_step(&ctrl_cam[4], pitch, tpitch, look_speed);
}

void update_camera_look_at(dvec3 tlookat, u16 tyaw, s16 tpitch, u16 dist, u8 move_speed, u8 look_speed)
{
	dvec3 tcam = tlookat;
	mat3 m;
	dvec3 dv;
	rotation_phys(m, (u8)(-(tyaw >> 8)), (s8)(-(u16)(tpitch >> 8)));
	dv.x = 0;
	dv.y = 0;
	dv.z = (s16)dist;
	dv = matvec(m, dv);
	tcam.x += dv.x;
	tcam.y += dv.y;
	tcam.z += dv.z;
	update_camera(tcam, tyaw, tpitch, move_speed, look_speed);
}

void update_camera_look_at_fastangle(dvec3 tlookat, u16 tyaw, s16 tpitch, u16 dist, u8 move_speed, u8 look_speed)
{
	dvec3 tcam = tlookat;
	mat3 m;
	dvec3 dv;
	rotation_phys(m, (u8)(-(tyaw >> 8)), (s8)(-(u16)(tpitch >> 8)));
	dv.x = 0;
	dv.y = 0;
	dv.z = (s16)dist;
	dv = matvec(m, dv);
	tcam.x += dv.x;
	tcam.y += dv.y;
	tcam.z += dv.z;
	update_camera(tcam, tyaw, tpitch, move_speed, look_speed);
}

u16 yaw_to_flag(void)
{
	dvec3 flag = levelext.flag_pos;
	return (u16)(atan2_i16(flag.z - ball.z, flag.x - ball.x) + 16384);
}

void update_camera_follow_ball(u16 dist, u8 move_speed, u8 look_speed)
{
	u16 tyaw = yaw_to_flag();
	s16 tpitch = 6500;
	dvec3 tlookat = ball;
	update_camera_look_at(tlookat, tyaw, tpitch, dist, move_speed, look_speed);
}

void update_camera_reset_velocities(void)
{
	u8 i;
	for(i = 0; i < 5; ++i)
		ctrl_cam[i].dydt = 0;
}

/* --- graphics.cpp --- */

void draw_graphic(const u8 *p, u8 r, u8 c, u8 h, u8 w, u8 op)
{
	u8 *br = &buf[0] + (u16)r * FBW;
	u8 y;
	for(y = 0; y < h; ++y, br += FBW)
	{
		u8 x;
		for(x = 0; x < w; ++x)
		{
			u8 t = pgm_read_byte(p++);
			u8 bi = x + c;
			u8 *bc;
			if(bi >= FBW) continue;
			bc = br + bi;
			if(op == GRAPHIC_OVERWRITE)
				*bc = t;
			else if(op == GRAPHIC_SET)
				*bc |= t;
			else
				*bc &= (u8)~t;
		}
	}
}

void set_number(u8 n, u8 r, u8 c)
{
	draw_graphic(&NUMBERS[n * 3], r, c, 1, 3, GRAPHIC_SET);
}

void set_number2(u8 n, u8 r, u8 c)
{
	u8 t = 0;
	if(n > 99) n = 99;
	while(n >= 10)
	{
		n -= 10;
		++t;
	}
	if(t != 0)
	{
		set_number(t, r, c);
		set_number(n, r, c + 4);
	}
	else
	{
		set_number(n, r, c + 2);
	}
}

void set_number3(u16 n, u8 r, u8 c)
{
	u8 t0 = 0;
	u8 t1 = 0;
	if(n > 999) n = 999;
	while(n >= 100)
	{
		n -= 100;
		++t0;
	}
	while(n >= 10)
	{
		n -= 10;
		++t1;
	}
	if(t0 != 0)
	{
		set_number(t0, r, c);
		set_number(t1, r, c + 4);
		set_number((u8)n, r, c + 8);
	}
	else if(t1 != 0)
	{
		set_number(t1, r, c + 2);
		set_number((u8)n, r, c + 6);
	}
	else
	{
		set_number((u8)n, r, c + 4);
	}
}

static u16 font_columns(char c)
{
    u8 uc = (u8)c;
    if(uc < (u8)'!' || uc > (u8)'}')
        uc = (u8)'?';
    return pgm_read_word(&FONT_DATA[uc - (u8)'!']);
}

u8 char_width(char c)
{
    if(c == ' ')
        return SPACE_WIDTH;

    const u16 columns = font_columns(c);
    if(columns & 0x7c00u)
        return 3u;
    if(columns & 0x03e0u)
        return 2u;
    if(columns & 0x001fu)
        return 1u;
    return SPACE_WIDTH;
}

u8 draw_char(u8 x, u8 y, char c)
{
    const u8 width = char_width(c);
    if(c == ' ')
        return width;
    if(x >= FBW || y >= FBH)
        return width;

    u16 columns = font_columns(c);
    const u8 visible = tmin(width, (u8)(FBW - x));
    const u8 scale = pgm_read_byte(&SET_MASK[y & 7u]);
    u8 *dst = &buf[(u16)(y & 0x38u) * 16u + x];
    const bool next_page = y < 56u && (y & 7u) > 3u;
    for(u8 cx = 0u; cx < visible; ++cx, columns >>= 5)
    {
        /* Font columns are already five vertical bits. Place the whole
         * column at once instead of calling set_pixel for each lit bit. */
        const u16 placed = (u8)(columns & 0x1fu) * (u16)scale;
        dst[cx] |= (u8)placed;
        if(next_page) dst[(u16)cx + FBW] |= (u8)(placed >> 8);
    }
    return width;
}

void draw_text(u8 x, u8 y, const char *p)
{
    for(;;)
    {
        const char c = (char)pgm_read_byte(p++);
        if(c == '\0')
            break;
        x = (u8)(x + draw_char(x, y, c) + 1u);
        if(x >= FBW)
            break;
    }
}

void draw_text_nonprog(u8 x, u8 y, const char *p)
{
    while(*p != '\0')
    {
        x = (u8)(x + draw_char(x, y, *p++) + 1u);
        if(x >= FBW)
            break;
    }
}

u8 text_width(const char *p)
{
    u16 width = 0u;
    bool any = false;
    for(;;)
    {
        const char c = (char)pgm_read_byte(p++);
        if(c == '\0')
            break;
        width += char_width(c) + 1u;
        any = true;
    }
    if(any)
        --width;
    return (u8)tmin(width, (u16)255u);
}

u8 text_width_nonprog(const char *p)
{
    u16 width = 0u;
    bool any = false;
    while(*p != '\0')
    {
        width += char_width(*p++) + 1u;
        any = true;
    }
    if(any)
        --width;
    return (u8)tmin(width, (u16)255u);
}



/* --- save.cpp --- */

#if defined(__AVR__)
static uint8_t eeprom_read(uint16_t i)
{
    return eeprom_read_byte((const uint8_t*)(uintptr_t)i);
}
static void eeprom_update(uint16_t i, uint8_t d)
{
    eeprom_update_byte((uint8_t*)(uintptr_t)i, d);
}
#else
static u8 eeprom_data[2048];
static uint8_t eeprom_read(uint16_t i) { return eeprom_data[i]; }
static void eeprom_update(uint16_t i, uint8_t d) { eeprom_data[i] = d; }
#endif

static char const SAVE_IDENT[8] PROGMEM =
{
    'A', 'R', 'D', 'U', 'G', 'O', 'L', 'F'
};

static uint16_t ag_crc16(const uint8_t *p, uint16_t n)
{
    uint16_t crc = 0xffffu;
    while(n--)
    {
        uint8_t x = (uint8_t)((crc >> 8) ^ *p++);
        x ^= x >> 4;
        crc = (uint16_t)((crc << 8) ^
            ((uint16_t)x << 12) ^
            ((uint16_t)x << 5) ^
            (uint16_t)x);
    }
    return crc;
}

static uint16_t ag_course_checksum(const course_save_data *data)
{
    return ag_crc16((const uint8_t*)data,
                    (uint16_t)(sizeof(course_save_data) - sizeof(data->checksum)));
}

u16 checksum(void)
{
    return ag_course_checksum(&savedata);
}

static bool ag_save_ident_valid(const course_save_data *data)
{
    for(uint8_t i = 0; i < sizeof(data->ident); ++i)
    {
        if(data->ident[i] != (char)pgm_read_byte(&SAVE_IDENT[i]))
            return false;
    }
    return true;
}

static bool ag_course_save_valid(const course_save_data *data)
{
    return ag_save_ident_valid(data) && data->checksum == ag_course_checksum(data);
}

static uint16_t ag_record_crc(const ag_save_record *record)
{
    return ag_crc16((const uint8_t*)record,
                    (uint16_t)offsetof(ag_save_record, record_crc));
}

static bool ag_record_valid(const ag_save_record *record)
{
    course_save_data data;
    memcpy(&data, (const uint8_t*)record + offsetof(ag_save_record, data),
           sizeof(data));
    return record->magic == AG_SAVE_RECORD_MAGIC &&
           record->version == AG_SAVE_RECORD_VERSION &&
           record->reserved == ag_course_id &&
           record->record_crc == ag_record_crc(record) &&
           ag_course_save_valid(&data);
}

static bool ag_sequence_newer(uint16_t a, uint16_t b)
{
    return (int16_t)(a - b) > 0;
}

static void ag_eeprom_read_bytes(uint16_t address, void *dst, uint16_t n)
{
    uint8_t *p = (uint8_t*)dst;
    while(n--)
        *p++ = eeprom_read(address++);
}

static void ag_eeprom_update_bytes(uint16_t address, const void *src, uint16_t n)
{
    const uint8_t *p = (const uint8_t*)src;
    while(n--)
        eeprom_update(address++, *p++);
}

static void ag_default_save(void)
{
    for(uint8_t i = 0; i < sizeof(savedata.ident); ++i)
        savedata.ident[i] = (char)pgm_read_byte(&SAVE_IDENT[i]);
    memset(savedata.best_game, 0xff, sizeof(savedata.best_game));
    memset(savedata.best_holes, 0xff, sizeof(savedata.best_holes));
    savedata.num_played = 0u;
    savedata.checksum = checksum();
    ag_save_sequence = 0u;
    ag_save_active_slot = 0xffu;
}

static bool ag_load_record_slot(uint8_t slot, ag_save_record *record)
{
    const uint16_t address = (uint16_t)(ag_score_address(ag_course_id) +
        (uint16_t)slot * AG_SAVE_RECORD_SIZE);
    ag_eeprom_read_bytes(address, record, AG_SAVE_RECORD_SIZE);
    return ag_record_valid(record);
}

static bool ag_load_journal(void)
{
    static_assert(sizeof(ag_save_record) <= sizeof(fs),
                  "save journal scratch must fit face buffer");
    ag_save_record *record = (ag_save_record*)&fs[0];

    /* Once a slot is known, normal score-screen loads read only that slot. */
    if(ag_save_active_slot < AG_SAVE_JOURNAL_SLOTS &&
       ag_load_record_slot(ag_save_active_slot, record))
    {
        memcpy(&savedata, (const uint8_t*)record + offsetof(ag_save_record, data),
               sizeof(savedata));
        ag_save_sequence = record->sequence;
        return true;
    }

    bool found = false;
    uint16_t best_sequence = 0u;
    uint8_t best_slot = 0xffu;
    for(uint8_t slot = 0u; slot < AG_SAVE_JOURNAL_SLOTS; ++slot)
    {
        if(!ag_load_record_slot(slot, record))
            continue;
        if(!found || ag_sequence_newer(record->sequence, best_sequence))
        {
            memcpy(&savedata, (const uint8_t*)record + offsetof(ag_save_record, data),
               sizeof(savedata));
            best_sequence = record->sequence;
            best_slot = slot;
            found = true;
        }
    }

    if(found)
    {
        ag_save_sequence = best_sequence;
        ag_save_active_slot = best_slot;
    }
    return found;
}

void load(void)
{
    if(ag_load_journal())
        return;

    /* Import the Patch 15-and-earlier record when no journal entry exists. */
    if(ag_course_id == 0u)
        ag_eeprom_read_bytes(AG_SCORE_EEPROM_ADDRESS, &savedata, sizeof(savedata));
    else
        ag_default_save();
    if(ag_course_id == 0u && ag_course_save_valid(&savedata))
    {
        ag_save_sequence = 0u;
        ag_save_active_slot = 0xffu;
        return;
    }

    ag_default_save();
}

void save(void)
{
    if(!ag_course_save_valid(&savedata))
        return;

    static_assert(sizeof(ag_save_record) <= sizeof(fs),
                  "save journal scratch must fit face buffer");
    ag_save_record *record = (ag_save_record*)&fs[0];
    const uint16_t next_sequence = (uint16_t)(ag_save_sequence + 1u);
    const uint8_t target_slot = (ag_save_active_slot < AG_SAVE_JOURNAL_SLOTS) ?
        (uint8_t)(ag_save_active_slot ^ 1u) : 0u;
    const uint16_t address = (uint16_t)(ag_score_address(ag_course_id) +
        (uint16_t)target_slot * AG_SAVE_RECORD_SIZE);

    record->magic = AG_SAVE_RECORD_MAGIC;
    record->version = AG_SAVE_RECORD_VERSION;
    record->reserved = ag_course_id;
    record->sequence = next_sequence;
    memcpy((uint8_t*)record + offsetof(ag_save_record, data),
           &savedata, sizeof(savedata));
    record->record_crc = ag_record_crc(record);

    /* Invalidate first and commit the two-byte magic last.  A reset at any
     * intermediate byte leaves the previous journal slot valid. */
    eeprom_update(address + 0u, 0u);
    eeprom_update(address + 1u, 0u);
    ag_eeprom_update_bytes((uint16_t)(address + 2u),
        (const uint8_t*)record + 2u, (uint16_t)(AG_SAVE_RECORD_SIZE - 2u));
    eeprom_update(address + 0u, (uint8_t)(AG_SAVE_RECORD_MAGIC & 0xffu));
    eeprom_update(address + 1u, (uint8_t)(AG_SAVE_RECORD_MAGIC >> 8));

    ag_save_sequence = next_sequence;
    ag_save_active_slot = target_slot;

    /* Keep the old location current for backward compatibility.  The journal
     * has already committed, so interruption here cannot lose the new score. */
    if(ag_course_id == 0u)
        ag_eeprom_update_bytes(AG_SCORE_EEPROM_ADDRESS, &savedata, sizeof(savedata));
}

static uint16_t ag_round_record_crc(const ag_round_record *record)
{
    return ag_crc16((const uint8_t*)record,
                    (uint16_t)offsetof(ag_round_record, record_crc));
}

static bool ag_round_record_valid(const ag_round_record *record)
{
    if(record->magic != AG_ROUND_RECORD_MAGIC ||
       record->version != AG_ROUND_RECORD_VERSION ||
       record->reserved != ag_course_id ||
       (record->flags & (uint8_t)~AG_ROUND_FLAG_ACTIVE) != 0u ||
       record->record_crc != ag_round_record_crc(record))
        return false;

    if((record->flags & AG_ROUND_FLAG_ACTIVE) != 0u &&
       record->current_hole >= ag_num_levels)
        return false;

    for(uint8_t i = 0u; i < AG_ROUND_HOLES; ++i)
    {
        if(record->shots[i] > 99u)
            return false;
    }
    return true;
}

static bool ag_round_load_slot(uint8_t slot, ag_round_record *record)
{
    const uint16_t address = (uint16_t)(ag_round_address(ag_course_id) +
        (uint16_t)slot * AG_ROUND_RECORD_SIZE);
    ag_eeprom_read_bytes(address, record, AG_ROUND_RECORD_SIZE);
    return ag_round_record_valid(record);
}

/* Load the newest valid record, including an inactive tombstone. */
static bool ag_round_load_newest(ag_round_record *record)
{
    if(ag_round_active_slot < AG_ROUND_JOURNAL_SLOTS &&
       ag_round_load_slot(ag_round_active_slot, record))
    {
        ag_round_sequence = record->sequence;
        return true;
    }

    static_assert(sizeof(ag_round_record) * 2u <= sizeof(fs),
                  "round journal scan scratch must fit face buffer");
    ag_round_record *candidate = record + 1;
    bool found = false;
    uint16_t best_sequence = 0u;
    uint8_t best_slot = 0xffu;

    for(uint8_t slot = 0u; slot < AG_ROUND_JOURNAL_SLOTS; ++slot)
    {
        if(!ag_round_load_slot(slot, candidate))
            continue;
        if(!found || ag_sequence_newer(candidate->sequence, best_sequence))
        {
            *record = *candidate;
            best_sequence = candidate->sequence;
            best_slot = slot;
            found = true;
        }
    }

    if(found)
    {
        ag_round_sequence = best_sequence;
        ag_round_active_slot = best_slot;
    }
    return found;
}

static void ag_round_refresh(void)
{
    static_assert(sizeof(ag_round_record) * 2u <= sizeof(fs),
                  "round journal scratch must fit face buffer");
    ag_round_record *record = (ag_round_record*)&fs[0];
    if(!ag_round_load_newest(record))
    {
        ag_round_sequence = 0u;
        ag_round_active_slot = 0xffu;
        ag_round_available = false;
        return;
    }
    ag_round_available = (record->flags & AG_ROUND_FLAG_ACTIVE) != 0u;
}

static bool ag_round_resume(uint8_t *current_hole)
{
    ag_round_record *record = (ag_round_record*)&fs[0];
    if(!ag_round_load_newest(record) ||
       (record->flags & AG_ROUND_FLAG_ACTIVE) == 0u)
    {
        ag_round_available = false;
        return false;
    }

    memcpy(shots, record->shots, sizeof(shots));
    *current_hole = record->current_hole;
    ag_round_available = true;
    return true;
}

static void ag_round_commit(bool active, uint8_t current_hole)
{
    static_assert(sizeof(ag_round_record) <= sizeof(fs),
                  "round journal scratch must fit face buffer");
    ag_round_record *record = (ag_round_record*)&fs[0];
    const uint16_t next_sequence = (uint16_t)(ag_round_sequence + 1u);
    const uint8_t target_slot =
        (ag_round_active_slot < AG_ROUND_JOURNAL_SLOTS) ?
        (uint8_t)(ag_round_active_slot ^ 1u) : 0u;
    const uint16_t address = (uint16_t)(ag_round_address(ag_course_id) +
        (uint16_t)target_slot * AG_ROUND_RECORD_SIZE);

    record->magic = AG_ROUND_RECORD_MAGIC;
    record->version = AG_ROUND_RECORD_VERSION;
    record->flags = active ? AG_ROUND_FLAG_ACTIVE : 0u;
    record->sequence = next_sequence;
    record->current_hole = active ? current_hole : 0u;
    record->reserved = ag_course_id;
    if(active)
        memcpy(record->shots, shots, sizeof(shots));
    else
        memset(record->shots, 0, sizeof(record->shots));
    record->record_crc = ag_round_record_crc(record);

    eeprom_update(address + 0u, 0u);
    eeprom_update(address + 1u, 0u);
    ag_eeprom_update_bytes((uint16_t)(address + 2u),
        (const uint8_t*)record + 2u, (uint16_t)(AG_ROUND_RECORD_SIZE - 2u));
    eeprom_update(address + 0u, (uint8_t)(AG_ROUND_RECORD_MAGIC & 0xffu));
    eeprom_update(address + 1u, (uint8_t)(AG_ROUND_RECORD_MAGIC >> 8));

    ag_round_sequence = next_sequence;
    ag_round_active_slot = target_slot;
    ag_round_available = active;
}

static void ag_round_start(void)
{
    memset(shots, 0, sizeof(shots));
    ag_round_commit(true, 0u);
}

static void ag_round_complete(void)
{
    ag_round_commit(false, 0u);
}


/* --- game.cpp --- */

// warning messy code below

#if defined(ARDUINO) && defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("no-move-loop-invariants")
#pragma GCC optimize("no-inline-small-functions")
#endif

#if ARDUGOLF_FX


#ifndef ARDUINO
#endif

void fx_read_data_bytes(uint24_t addr, uint8_t* dst, size_t n)
{
#ifdef ARDUINO
    FX::readDataBytes(addr, dst, n);
#else
    memcpy(dst, FX_DATA + addr, n);
#endif
}

static array<uint8_t, 19> fx_header;
uint8_t fx_course;

static const uint8_t NUM_COURSES =
    (uint8_t)(sizeof(ALL_COURSE_ADDRS) / sizeof(uint24_t));
#define NUM_LEVELS fx_header[0]

#else

#define NUM_LEVELS ag_num_levels

#endif

#define DEBUG_TITLE_CAM 0
#define TITLE_GRAPHICS 1
// alternative yaw for non camera uses
// (like aiming, tracking ball velocity)
static const uint8_t MIN_POWER = 2;
static const uint8_t MAX_POWER = 128;

static const int16_t DEFAULT_PITCH_AIM = 4096;
static const uint16_t DIST_AIM = 256 * 6;
static const uint16_t DIST_ROLL = 256 * 14;

static dvec3 prev_ball;

static uint8_t practice;
static uint8_t ab_btn_wait;

static int16_t pitch_aim;

static uint8_t yaw_speed;

static uint8_t title_menu_index = 0;

static uint16_t yaw_level;

static uint8_t info_offset;
static const uint8_t INFO_OFFSET_MAX = 32;
static uint8_t power_offset;
static const uint8_t POWER_OFFSET_MAX = 32;

static uint8_t menui;
static uint8_t menu_offset;
static const uint8_t MENU_OFFSET_MAX = 42;

static uint16_t prev_btns;

#if ARDUGOLF_SPIRAM_COURSES
#define AG_UZE_DEPENDENCY_SECTOR_OFFSET 121UL
#define AG_PACK_HEADER_SIZE 32u
#define AG_PACK_VERSION 2u
#define AG_COURSE_HEADER_SIZE 256u
#define AG_HOLE_SLOT_SIZE 1024u
#define AG_COURSE_BANK 0u
#define AG_ACTIVE_LEVEL_BANK 1u
#define AG_ACTIVE_LEVEL_ADDR 0u

static const char ag_uze_filename[] PROGMEM = "ARDUGOLFUZE";
static u16 ag_course_addr;
static u8 ag_cached_level = 0xffu;

typedef enum
{
    AG_STORAGE_OK = 0,
    AG_STORAGE_NO_SD,
    AG_STORAGE_NO_SPIRAM,
    AG_STORAGE_NO_UZE,
    AG_STORAGE_BAD_PACK,
} ag_storage_status;

static u16 ag_read_le16(const u8 *p)
{
    return (u16)p[0] | ((u16)p[1] << 8);
}

static u16 ag_crc16_update(u16 crc, const u8 *p, u16 n)
{
    while(n--)
    {
        crc ^= (u16)(*p++) << 8;
        for(u8 i = 0; i < 8u; ++i)
        {
            if(crc & 0x8000u)
                crc = (u16)((u16)(crc << 1) ^ (u16)0x1021u);
            else
                crc = (u16)(crc << 1);
        }
    }
    return crc;
}

static bool ag_sd_read_sector_bytes(u32 sector, u8 *dst, u16 len)
{
    if(sdCardCueSectorAddress(sector) != 0u)
        return false;
    sdCardDirectReadSimple(dst, len);
    sdCardStopTransmission();
    return true;
}

static ag_storage_status ag_load_course_pack(void)
{
    /* The official SPI RAM interface requires SD initialization first so
     * the SD chip select cannot interfere with SPI RAM transactions. */
    if(sdCardInitNoBuffer() != 0u)
        return AG_STORAGE_NO_SD;
    if(SpiRamInitGetSize() < 2u)
        return AG_STORAGE_NO_SPIRAM;

    const u32 uze_sector = (u32)sdCardFindFileFirstSectorFlash(ag_uze_filename);
    if(uze_sector == 0u || uze_sector == 0xffffffffUL)
        return AG_STORAGE_NO_UZE;

    u32 sector = uze_sector + AG_UZE_DEPENDENCY_SECTOR_OFFSET;
    if(!ag_sd_read_sector_bytes(sector, buf, 512u))
        return AG_STORAGE_BAD_PACK;

    if(memcmp(buf, "AGPK", 4u) != 0 ||
       buf[4] != AG_PACK_VERSION ||
       buf[5] == 0u || buf[5] > AG_MAX_COURSES ||
       ag_read_le16(buf + 6) != AG_PACK_HEADER_SIZE)
        return AG_STORAGE_BAD_PACK;

    const u16 total_size = ag_read_le16(buf + 8);
    const u16 expected_crc = ag_read_le16(buf + 10);
    ag_course_count = buf[5];
    ag_pack_crc = expected_crc;
    ag_course_addr = ag_read_le16(buf + 12);
    if(total_size < AG_PACK_HEADER_SIZE + AG_COURSE_HEADER_SIZE + AG_HOLE_SLOT_SIZE ||
       ag_course_addr < AG_PACK_HEADER_SIZE ||
       ag_course_addr >= total_size)
        return AG_STORAGE_BAD_PACK;

    u16 crc = 0xffffu;
    u16 copied = 0u;
    while(copied < total_size)
    {
        const u16 chunk = (u16)tmin((u16)512u, (u16)(total_size - copied));
        if(copied != 0u && !ag_sd_read_sector_bytes(sector, buf, chunk))
            return AG_STORAGE_BAD_PACK;

        if(copied == 0u) { buf[10] = 0u; buf[11] = 0u; }
        crc = ag_crc16_update(crc, buf, chunk);

        SpiRamWriteFrom(AG_COURSE_BANK, copied, buf, chunk);
        copied = (u16)(copied + chunk);
        ++sector;
    }

    if(crc != expected_crc)
        return AG_STORAGE_BAD_PACK;

    /* Validate every directory/header/geometry before exposing a course. */
    u16 end = AG_PACK_HEADER_SIZE;
    u8 ids = 0u;
    for(u8 c = 0u; c < ag_course_count; ++c)
    {
        u8 entry[2];
        SpiRamReadInto(0u, 12u + c * 2u, entry, 2u);
        const u16 address = ag_read_le16(entry);
        if(address != end || (u32)address + AG_COURSE_HEADER_SIZE > total_size)
            return AG_STORAGE_BAD_PACK;
        SpiRamReadInto(0u, address, buf, AG_COURSE_HEADER_SIZE);
        const u8 holes = buf[0], id = buf[19];
        if(holes == 0u || holes > 18u || id >= AG_MAX_COURSES ||
           (ids & (1u << id)) || !memchr(buf + 20u, 0, 32u))
            return AG_STORAGE_BAD_PACK;
        ids |= 1u << id;
        const u32 next = (u32)address + AG_COURSE_HEADER_SIZE + (u32)holes * AG_HOLE_SLOT_SIZE;
        if(next > total_size) return AG_STORAGE_BAD_PACK;
        for(u8 h = 0u; h < holes; ++h) {
            level_info_ext ext;
            SpiRamReadInto(0u, address + AG_COURSE_HEADER_SIZE + (u16)h * AG_HOLE_SLOT_SIZE + offsetof(fx_level_info, ext), &ext, sizeof(ext));
            if(!ext.num_verts || ext.num_verts > LEVEL_MAX_VERTS ||
               ext.num_faces > LEVEL_MAX_FACES || ext.num_boxes > MAX_BOXES ||
               ext.par != buf[1u + h] || !ext.par)
                return AG_STORAGE_BAD_PACK;
        }
        end = (u16)next;
    }
    if(end != total_size) return AG_STORAGE_BAD_PACK;

    return AG_STORAGE_OK;
}

static void ag_select_course(u8 index)
{
    u8 entry[2];
    ag_course_index = index;
    SpiRamReadInto(0u, 12u + index * 2u, entry, 2u);
    ag_course_addr = ag_read_le16(entry);
    ag_num_levels = SpiRamReadU8(0u, ag_course_addr);
    ag_course_id = SpiRamReadU8(0u, ag_course_addr + 19u);
    SpiRamReadInto(0u, ag_course_addr + 20u, ag_course_name, sizeof(ag_course_name));
    ag_cached_level = 0xffu;
    ag_save_sequence = ag_round_sequence = 0u;
    ag_save_active_slot = ag_round_active_slot = 0xffu;
    ag_round_refresh();
}

static void ag_storage_fatal(ag_storage_status status)
{
    clear_buf();
    draw_text(25u, 16u, PSTR("ARDUGOLF"));
    if(status == AG_STORAGE_NO_SD)
    {
        draw_text(19u, 29u, PSTR("SD CARD ERROR"));
        draw_text(10u, 39u, PSTR("CHECK CARD/FORMAT"));
    }
    else if(status == AG_STORAGE_NO_SPIRAM)
    {
        draw_text(10u, 29u, PSTR("SPI RAM REQUIRED"));
        draw_text(16u, 39u, PSTR("128K MINIMUM"));
    }
    else if(status == AG_STORAGE_NO_UZE)
    {
        draw_text(7u, 29u, PSTR("ARDUGOLF.UZE"));
        draw_text(13u, 39u, PSTR("NOT FOUND ON SD"));
    }
    else
    {
        draw_text(13u, 29u, PSTR("COURSE DATA BAD"));
        draw_text(4u, 39u, PSTR("RECOPY UZE TO SD"));
    }
    ArduboyDisplay();
    while(1)
        WaitVsync(1);
}
#endif

#if ARDUGOLF_FX
static uint24_t get_course_fx_addr()
{
    uint8_t const* pcourse = (uint8_t*)&ALL_COURSE_ADDRS[fx_course];
    uint24_t course_addr =
        ((uint24_t)pgm_read_byte(pcourse + 0) <<  0) |
        ((uint24_t)pgm_read_byte(pcourse + 1) <<  8) |
        ((uint24_t)pgm_read_byte(pcourse + 2) << 16);
    return course_addr;
}

uint24_t get_hole_fx_addr(uint8_t i)
{
    return get_course_fx_addr() + i * 1024 + 256; // +256 to skip header
}

static void set_course(uint8_t course)
{
    fx_course = course;
    fx_read_data_bytes(get_course_fx_addr(), (uint8_t*)&fx_header[0], 19);
    leveli = 0;
}
#endif

static uint8_t get_par(uint8_t i)
{
#if ARDUGOLF_FX
    return fx_header[i + 1];
#else
    return SpiRamReadU8(AG_COURSE_BANK, (u16)(ag_course_addr + 1u + i));
#endif
}

static void draw_nframe_progress(uint8_t oy, uint8_t n)
{
    const uint8_t R = 9 * FB_FRAC_COEF;
    dvec2 vc;
    vc.x = 117 * FB_FRAC_COEF;
    vc.y = oy * FB_FRAC_COEF;
    dvec2 v0;
    v0.x = vc.x + R;
    v0.y = vc.y;
    draw_ball_filled(vc, R + FB_FRAC_COEF, 0xffff);
    draw_ball_filled(vc, R - FB_FRAC_COEF, 0x0000);
    for(uint8_t j = 1; j <= n; ++j)
    {
        dvec2 v1;
        v1.x = vc.x + (int8_t)((uint16_t)fmuls(fcos(j * 8), R) >> 8);
        v1.y = vc.y + (int8_t)((uint16_t)fmuls(fsin(j * 8), R) >> 8);
        draw_tri(vc, v0, v1, 4);
        v0 = v1;
    }
}

static void reset_ball()
{
    ball = levelext.ball_pos;
    physics_reset_motion();
}

static void ag_prepare_level_cache(void)
{
    const u16 hole_addr = (u16)(ag_course_addr + AG_COURSE_HEADER_SIZE +
                                (u16)leveli * AG_HOLE_SLOT_SIZE);

    /* Read the level once from the immutable course pack in bank 0. */
    SpiRamReadInto(AG_COURSE_BANK,
                   (u16)(hole_addr + offsetof(fx_level_info, ext)),
                   &levelext, sizeof(levelext));
    SpiRamReadInto(AG_COURSE_BANK,
                   (u16)(hole_addr + offsetof(fx_level_info, vy)),
                   buf_vy, levelext.num_verts);
    SpiRamReadInto(AG_COURSE_BANK,
                   (u16)(hole_addr + offsetof(fx_level_info, vxz)),
                   buf_vxz, (u16)levelext.num_verts * 2u);
    SpiRamReadInto(AG_COURSE_BANK,
                   (u16)(hole_addr + offsetof(fx_level_info, faces)),
                   buf_faces, (u16)levelext.num_faces * 3u);
    if(levelext.num_boxes != 0u)
    {
        SpiRamReadInto(AG_COURSE_BANK,
                       (u16)(hole_addr + offsetof(fx_level_info, boxes)),
                       buf_boxes, (u16)levelext.num_boxes * sizeof(phys_box));
    }

    /* Bank 1 holds only the active geometry, tightly packed in the order in
     * which the renderer consumes it. This converts the per-frame reload from
     * five separately addressed transactions into one sequential transaction. */
    SpiRamSeqWriteStart(AG_ACTIVE_LEVEL_BANK, AG_ACTIVE_LEVEL_ADDR);
    if(levelext.num_verts != 0u)
    {
        SpiRamSeqWriteFrom(buf_vy, levelext.num_verts);
        SpiRamSeqWriteFrom(buf_vxz, (u16)levelext.num_verts * 2u);
    }
    if(levelext.num_faces != 0u)
        SpiRamSeqWriteFrom(buf_faces, (u16)levelext.num_faces * 3u);
    if(levelext.num_boxes != 0u)
        SpiRamSeqWriteFrom(buf_boxes, (u16)levelext.num_boxes * sizeof(phys_box));
    SpiRamSeqWriteEnd();

    ag_cached_level = leveli;
}

void load_level_from_spiram(void)
{
    if(ag_cached_level != leveli)
        ag_prepare_level_cache();

    /* Reload the active geometry after sBuffer was used as renderer scratch.
     * levelext is stable for the selected hole and remains in internal SRAM. */
    SpiRamSeqReadStart(AG_ACTIVE_LEVEL_BANK, AG_ACTIVE_LEVEL_ADDR);
    if(levelext.num_verts != 0u)
    {
        SpiRamSeqReadInto(buf_vy, levelext.num_verts);
        SpiRamSeqReadInto(buf_vxz, (u16)levelext.num_verts * 2u);
    }
    if(levelext.num_faces != 0u)
        SpiRamSeqReadInto(buf_faces, (u16)levelext.num_faces * 3u);
    if(levelext.num_boxes != 0u)
        SpiRamSeqReadInto(buf_boxes, (u16)levelext.num_boxes * sizeof(phys_box));
    SpiRamSeqReadEnd();
}

void set_level(uint8_t index)
{
#if !ARDUGOLF_FX
    const bool level_changed = (leveli != index) || (ag_cached_level == 0xffu);
#endif
    leveli = index;
#if ARDUGOLF_FX

#else
    if(level_changed)
        ag_cached_level = 0xffu;
    load_level_from_spiram();
#endif
    reset_ball();
    nframe = 0;
    yaw_level = 0;
    yaw_aim = 0;
    power_aim = 32;
    pitch_aim = DEFAULT_PITCH_AIM;
    yaw_speed = AG_YAW_SPEED_MIN;
    state = ST_LEVEL;
}

static void reset_to_title()
{
    if(ag_online_active) { ag_net_close(); ag_online_active = false; }
#if ARDUGOLF_FX
    set_course(0);
#endif
    set_level(0);
    memset(shots, 0, sizeof(shots));
    ag_round_refresh();
    {
        const uint8_t title_items =
            ag_title_item_count_for(ag_round_available);
        if(title_menu_index >= title_items)
            title_menu_index = (uint8_t)(title_items - 1u);
    }
    state = ST_TITLE;
    cam = (dvec3){ 3331, 1664, -3451 };
    yaw = 57344;
    pitch = 3840;
    practice &= 1;
    info_offset = INFO_OFFSET_MAX;
    power_offset = POWER_OFFSET_MAX;
    menu_offset = MENU_OFFSET_MAX;
    ab_btn_wait = 0;
    update_camera_reset_velocities();
}

void game_setup(void)
{
    ag_select_course(0u);
#if ARDUGOLF_FX
    set_course(LEVELS_DEFAULT);
#endif
    reset_to_title();

#if DEBUG_SERIAL && defined(ARDUINO)
    Serial.begin(9600);
#endif
}

void move_forward(int16_t amount)
{
    int16_t sinA = mul_f15_s16(amount, fsin16(yaw));
    int16_t cosA = mul_f15_s16(amount, fcos16(yaw));
    cam.x += sinA;
    cam.z -= cosA;
}

void move_right(int16_t amount)
{
    int16_t sinA = mul_f15_s16(amount, fsin16(yaw));
    int16_t cosA = mul_f15_s16(amount, fcos16(yaw));
    cam.x += cosA;
    cam.z += sinA;
}
void move_up(int16_t amount)
{
    cam.y += amount;
}

void look_up(int16_t amount)
{
    pitch -= amount;
    pitch = tclamp(pitch, -64 * 256, 64 * 256);
}
void look_right(int16_t amount)
{
    yaw += amount;
}

bool ball_in_hole(void)
{
    dvec3 flag = levelext.flag_pos;
    flag.x = tabs(flag.x - ball.x);
    flag.y = tabs(flag.y - ball.y);
    flag.z = tabs(flag.z - ball.z);
    return flag.x < 256 && flag.y < 256 && flag.z < 256;
}

static void draw_scorecard_ex(u8 r, u8 i, u8 OX)
{
    if(i >= NUM_LEVELS) return;
    uint8_t ni = tmin(9, NUM_LEVELS - i);
    uint8_t y = r * 8;
    uint8_t bx = ni * 10 + 14;
    for(uint8_t x = 0; x <= bx; x += 2)
    {
        set_pixel(x + OX, y + 9);
        set_pixel(x + OX, y + 17);
        set_pixel(x + OX, y + 25);
    }
    uint8_t* b = &buf[0] + (r + 1) * FBW + OX;
    bx -= 14;
    for(uint8_t x = 0; x <= bx; x += 10)
        b[x] = b[x + FBW] = 0xaa;
    b[bx + 14] = b[bx + 14 + FBW] = 0xaa;
    uint8_t tpar = 0;
    uint16_t tshot = 0;
    for(uint8_t n = 1, x = OX + 2; n <= ni; ++n, x += 10)
    {
        set_number2(n + i, r, x);
        uint8_t t = shots[n + i - 1];
        tshot += t;
        if(t != 0)
        {
            set_number2(t, r + 2, x);
            t = get_par(n + i - 1);
            tpar += t;
            set_number2(t, r + 1, x);
        }
    }
    if(tpar != 0)
    {
        set_number3(tpar, r + 1, OX + bx + 2);
        set_number3(tshot, r + 2, OX + bx + 2);
    }
}

static void draw_hole_in_one_overlay()
{
    const uint8_t r = 5;
    const uint8_t c = 14;

    static uint16_t const PATS[8] PROGMEM =
    {
        0xaaff, 0xaa55, 0x0011, 0x0000, 0x0011, 0xaa55, 0xaaff, 0xffff,
    };
    uint16_t pat = pgm_read_word(&PATS[tmin(nframe & 15, 7)]);

    uint8_t* b = &buf[0] + (r * FBW + c);
    uint8_t const* p = GFX_HIO;
    uint16_t t[3];
    t[0] = 0;
    t[1] = pgm_read_byte(p);
    t[1] |= ((uint16_t)pgm_read_byte(p + 101) << 8);
    ++p;
    for(uint8_t i = 0; i < 100; ++i)
    {
        t[2] = pgm_read_byte(p);
        t[2] |= ((uint16_t)pgm_read_byte(p + 101) << 8);
        ++p;
        uint16_t clear = t[0] | t[1] | t[2];
        clear |= (clear << 1);
        clear |= (clear >> 1);
        b[0] &= ~(uint8_t)(clear);
        b[0] |= (uint8_t)(t[1]) & (uint8_t)(pat);
        b[FBW] &= ~(uint8_t)(clear >> 8);
        b[FBW] |= (uint8_t)(t[1] >> 8) & (uint8_t)(pat);
        ++b;
        t[0] = t[1];
        t[1] = t[2];
        pat = (pat << 8) | (pat >> 8);
    }
}

static void ag_preview_draw(void);

static void render_in_game_scene_and_graphics()
{
    render_scene();
    if(state == ST_AIM) ag_preview_draw();

    if(state != ST_MENU && menu_offset < MENU_OFFSET_MAX)
        menu_offset += 3;
    if(state != ST_AIM && state != ST_LEVEL)
    {
        if(info_offset < INFO_OFFSET_MAX)
            ++info_offset;
        if(power_offset < POWER_OFFSET_MAX)
            ++power_offset;
    }

    if(practice)
        draw_graphic(GFX_MENU, 0, -menu_offset, 4, 42, GRAPHIC_OVERWRITE);
    else
        draw_graphic(GFX_MENU + 42, 0, -menu_offset, 3, 42, GRAPHIC_OVERWRITE);
    draw_graphic(GFX_ARROW, menui, 36 - menu_offset, 1, 3, GRAPHIC_SET);

    draw_graphic(GFX_INFO_BAR, FBR - 3, -info_offset, 3, 28, GRAPHIC_OVERWRITE);
    {
        uint8_t nx = 18 - info_offset;
        set_number2(leveli + 1, FBR - 3, nx);
        set_number2(get_par(leveli), FBR - 2, nx);
        if(state == ST_LEVEL)
        {
            draw_graphic(GFX_BES, FBR - 1, -info_offset, 1, 11, GRAPHIC_OVERWRITE);
            load();
            uint8_t best = savedata.best_holes[leveli];
            if(best < 100)
                set_number2(best, FBR - 1, nx);
        }
        else
            set_number2(shots[leveli] + 1, FBR - 1, nx);
    }

    if(power_offset < 5)
    {
        uint8_t* b = &buf[0] + (FBW - 6) + power_offset;
        uint8_t t = 6 - power_offset;
        for(uint16_t y = 0; y < FBW * 8; y += FBW)
        {
            for(uint8_t x = 0; x < t; ++x)
                b[y + x] = 0;
            b[y + 1] = 0xff;
        }
        t = 125 + power_offset;
        for(uint8_t y = 64 - (power_aim >> 1); y < 64; ++y)
            for(uint8_t x = t; x < 128; ++x)
                set_pixel(x, y);
    }
    draw_graphic(GFX_POWER, FBR - 1, 100 + power_offset, 1, 24, GRAPHIC_OVERWRITE);
}

static void update_camera_behind_ball()
{
    dvec3 above_ball = ball;
    above_ball.y += (256 * 2);
    update_camera_look_at_fastangle(
        above_ball, yaw_aim, pitch_aim, DIST_AIM, 64, 64);
}

static void enter_aim(void)
{
    state = ST_AIM;
    ab_btn_wait = 0u;
    yaw_speed = AG_YAW_SPEED_MIN;
}

static void ag_launch_shot(u16 angle,u8 power)
{
    yaw_aim=angle;power_aim=power;
    prev_ball=ball;physics_reset_motion();
    ball_vel.x=mul_f8_s16(fsin16(angle),power);
    ball_vel.z=mul_f8_s16(-fcos16(angle),power);
    state=ST_ROLLING;ag_play_sfx(AG_SFX_SHOT);
}

/* Prediction lives in unused active-bank space, never in the course payload.
 * fs is dead between renders and holds a read-only box copy for idle work. */
#define AG_PREVIEW_STATE 1024u
#define AG_PREVIEW_PATH  1088u
#define AG_PREVIEW_POINTS 32u
#define AG_PREVIEW_SUBSTEPS 256u
#define AG_PREVIEW_BOUNCE 0x8000u
#define AG_PREVIEW_MARKERS 8u
typedef struct __attribute__((packed)) {
    dvec3 position, velocity, spin;
    u16 frames;
    u8 slow;
} ag_preview_motion;
typedef struct __attribute__((packed)) { dvec3 position; u16 tick; } ag_preview_point;
static_assert(MAX_VERTS * 3u + MAX_FACES * 3u + MAX_BOXES * sizeof(phys_box) <= AG_PREVIEW_STATE, "preview overlaps active geometry");

static ag_preview_key ag_preview_current_key(void)
{
    return (ag_preview_key){ball, yaw_aim, power_aim, ag_course_id, leveli};
}

static bool ag_preview_matches(void)
{
    const ag_preview_key key = ag_preview_current_key();
    return ag_preview_valid && !memcmp(&key, &ag_preview_key_saved, sizeof(key));
}

static void ag_preview_work(void)
{
    if(state != ST_AIM || !ag_preview_enabled) { ag_preview_valid = false; return; }
    if(!ag_preview_matches()) {
        ag_preview_key_saved = ag_preview_current_key();
        ag_preview_motion initial = {ball, {0,0,0}, {0,0,0}, 0, 0};
        initial.velocity.x = mul_f8_s16(fsin16(yaw_aim), power_aim);
        initial.velocity.z = mul_f8_s16(-fcos16(yaw_aim), power_aim);
        SpiRamWriteFrom(1, AG_PREVIEW_STATE, &initial, sizeof(initial));
        ag_preview_point first = {ball, 0};
        SpiRamWriteFrom(1, AG_PREVIEW_PATH, &first, sizeof(first));
        ag_preview_count = 1; ag_preview_ticks = 0;
        ag_preview_done = false; ag_preview_valid = true;
    }
    if(ag_preview_done) return;
    if(!ag_preview_boxes) {
        const u16 offset = (u16)levelext.num_verts * 3u + (u16)levelext.num_faces * 3u;
        SpiRamReadInto(1, offset, fs, (u16)levelext.num_boxes * sizeof(phys_box));
        ag_preview_boxes = true;
    }
    const ag_preview_motion live = {ball, ball_vel, ball_vel_ang, steps, stop_vel_steps};
    ag_preview_motion predicted;
    SpiRamReadInto(1, AG_PREVIEW_STATE, &predicted, sizeof(predicted));
    ball = predicted.position; ball_vel = predicted.velocity; ball_vel_ang = predicted.spin;
    steps = predicted.frames; stop_vel_steps = predicted.slow;
    ag_preview_bounce = false; ag_predicting = true;
    physics_micro_step((const phys_box *)fs);
    ++ag_preview_ticks;
    if((ag_preview_ticks & 3u) == 0u) {
        const bool stopped = physics_finish_step();
        ag_preview_done = stopped || ball_in_hole() || ball.y < -256 * 20;
    }
    ag_predicting = false;
    if(ag_preview_bounce || (ag_preview_ticks & 31u) == 0u || ag_preview_done) {
        if(ag_preview_count < AG_PREVIEW_POINTS) {
            ag_preview_point point = {ball, ag_preview_ticks | (ag_preview_bounce ? AG_PREVIEW_BOUNCE : 0u)};
            SpiRamWriteFrom(1, AG_PREVIEW_PATH + (u16)ag_preview_count * sizeof(point), &point, sizeof(point));
            ++ag_preview_count;
        }
    }
    if(ag_preview_ticks >= AG_PREVIEW_SUBSTEPS || ag_preview_count == AG_PREVIEW_POINTS)
        ag_preview_done = true;
    predicted = (ag_preview_motion){ball, ball_vel, ball_vel_ang, steps, stop_vel_steps};
    SpiRamWriteFrom(1, AG_PREVIEW_STATE, &predicted, sizeof(predicted));
    ball = live.position; ball_vel = live.velocity; ball_vel_ang = live.spin;
    steps = live.frames; stop_vel_steps = live.slow;
}

static bool ag_preview_project(const dmat3 matrix, dvec3 p, dvec2 *screen)
{
    p.x -= cam.x; p.y -= cam.y; p.z -= cam.z;
    p = matvec_render_dm3_dv3(matrix, p); p.z = -p.z;
    if(p.z < ZNEAR) return false;
    const u16 reciprocal = inv16((u16)p.z);
    screen->x = 64 + (((s32)reciprocal * p.x) >> 18);
    screen->y = 32 - (((s32)reciprocal * p.y) >> 18);
    return true;
}

static void ag_preview_draw(void)
{
    if(!ag_preview_enabled || !ag_preview_matches() || ag_preview_count < 2) return;
    /* The scene is complete, so face storage can now hold sampled positions.
     * The next idle slice reloads boxes before running more physics. */
    SpiRamReadInto(1, AG_PREVIEW_PATH, fs, (u16)ag_preview_count * sizeof(ag_preview_point));
    ag_preview_boxes = false;
    dmat3 matrix; rotation16(matrix, yaw, pitch);
    dvec2 previous = {0,0}; bool previous_valid = false;
    u16 budget = 128; u8 phase = 4;
    /* Unused tail of face scratch holds marker coordinates until the dotted
     * line is finished, keeping later segments from erasing their outlines. */
    u8 *markers = (u8 *)fs + AG_PREVIEW_POINTS * sizeof(ag_preview_point);
    u8 marker_count = 0;
    static_assert(AG_PREVIEW_POINTS * sizeof(ag_preview_point) + AG_PREVIEW_MARKERS * 2u <= sizeof(fs), "preview marker scratch overflow");
    for(u8 i = 0; i < ag_preview_count && budget; ++i) {
        dvec2 current = {0,0};
        const bool valid = ag_preview_project(matrix, ((ag_preview_point *)fs)[i].position, &current);
        if(valid && previous_valid) {
            s16 x = previous.x, y = previous.y;
            const s16 dx = tabs(current.x - x), dy = -tabs(current.y - y);
            const s8 sx = x < current.x ? 1 : -1, sy = y < current.y ? 1 : -1;
            s16 error = dx + dy;
            while(budget) {
                --budget;
                if((++phase & 3u) == 0u && x >= 0 && x < FBW && y >= 0 && y < FBH)
                    inv_pixel((u8)x, (u8)y);
                if(x == current.x && y == current.y) break;
                const s32 twice = (s32)error * 2;
                if(twice >= dy) { error += dy; x += sx; }
                if(twice <= dx) { error += dx; y += sy; }
            }
        }
        if(valid && budget && (((ag_preview_point *)fs)[i].tick & AG_PREVIEW_BOUNCE) &&
           current.x >= 2 && current.x < FBW - 2 && current.y >= 2 && current.y < FBH - 2 &&
           marker_count < AG_PREVIEW_MARKERS) {
            /* Repeated contacts at one wall should show one clear diamond. */
            bool distinct = true;
            for(u8 j = 0; j < marker_count; ++j)
                if(tabs(current.x - markers[j * 2u]) <= 4 &&
                   tabs(current.y - markers[j * 2u + 1u]) <= 4) distinct = false;
            if(distinct) {
                markers[marker_count * 2u] = (u8)current.x;
                markers[marker_count * 2u + 1u] = (u8)current.y;
                ++marker_count;
            }
        }
        previous = current; previous_valid = valid;
    }
    for(u8 i = 0; i < marker_count; ++i) {
        const u8 x = markers[i * 2u], top = markers[i * 2u + 1u] - 2u;
        const u8 shift = top & 7u;
        u16 offset = (u16)(top >> 3u) * FBW + x - 2u;
        /* Five vertical columns outline an eight-pixel diamond. Page-byte
         * XORs avoid eight separate pixel calls and leave its center intact. */
        for(u8 column = 0; column < 5u; ++column, ++offset) {
            const u8 pattern = column == 2u ? 17u : (column & 1u) ? 10u : 4u;
            const u16 bits = (u16)pattern << shift;
            buf[offset] ^= (u8)bits;
            if(bits >> 8u) buf[offset + FBW] ^= (u8)(bits >> 8u);
        }
    }
}

static void ag_online_begin_hole(void)
{
    set_level(ag_online.hole);
    for(u8 i=0;i<2;++i)memcpy(ag_online.positions[i],&levelext.ball_pos,sizeof(ball));
    enter_aim();
}

static void ag_online_turn_view(void)
{
    if(ag_online.finished==3u) {
        shots[leveli]=ag_online.strokes[ag_net_seat()];
        ag_online.remote_total+=ag_online.strokes[ag_net_seat()^1u];
        state=ST_SCORE;ab_btn_wait=0u;
    } else {
        memcpy(&ball,ag_online.positions[ag_online.owner],sizeof(ball));
        physics_reset_motion();shots[leveli]=ag_online.strokes[ag_online.owner];
        yaw_aim=yaw_to_flag();enter_aim();
    }
}

/**************************************************************************
STATE LOGIC
**************************************************************************/

static const char AG_TITLE_TEXT_PLAY[] PROGMEM = "PLAY";
static const char AG_TITLE_TEXT_CONTINUE[] PROGMEM = "CONTINUE";
static const char AG_TITLE_TEXT_PRACTICE[] PROGMEM = "PRACTICE";
static const char AG_TITLE_TEXT_SCORES[] PROGMEM = "SCORES";
static const char AG_TITLE_TEXT_ONLINE[] PROGMEM = "UZENET";
static const char AG_TITLE_TEXT_HELP[] PROGMEM = "HELP";

static uint8_t ag_title_item_count(void)
{
    return ag_title_item_count_for(ag_round_available);
}

static ag_title_action ag_title_action_at(uint8_t index)
{
    return ag_title_action_at_for(ag_round_available, index);
}

static const char *ag_title_text_at(uint8_t index)
{
    switch(ag_title_action_at(index))
    {
        case AG_TITLE_PLAY:     return AG_TITLE_TEXT_PLAY;
        case AG_TITLE_CONTINUE: return AG_TITLE_TEXT_CONTINUE;
        case AG_TITLE_PRACTICE: return AG_TITLE_TEXT_PRACTICE;
        case AG_TITLE_SCORES:   return AG_TITLE_TEXT_SCORES;
        case AG_TITLE_ONLINE:   return AG_TITLE_TEXT_ONLINE;
        default:                return AG_TITLE_TEXT_HELP;
    }
}

static void ag_draw_title_menu_item(uint8_t index)
{
    const char *text = ag_title_text_at(index);
    const uint8_t width = text_width(text);
    const uint8_t x = (uint8_t)(89u - width / 2u);
    const uint8_t y = (uint8_t)(25u + index * 6u);
    draw_text(x, y, text);

    if(index == title_menu_index)
    {
        for(uint8_t px = (uint8_t)(x - 3u); px <= (uint8_t)(x + width + 2u); ++px)
        {
            for(uint8_t py = (uint8_t)(y - 1u); py <= (uint8_t)(y + 5u); ++py)
                inv_pixel(px, py);
        }
    }
}

static void state_title(uint16_t btns, uint16_t pressed)
{
#if DEBUG_TITLE_CAM
    // enable this block to adjust camera view at title screen

    reset_ball();

    if(btns & BTN_A)
    {
        // look
        if(btns & BTN_UP) look_up(256);
        if(btns & BTN_DOWN) look_up(-256);
        if(btns & BTN_LEFT) look_right(-256);
        if(btns & BTN_RIGHT) look_right(256);

        pitch = tclamp(pitch, -64 * 256, 64 * 256);
    }
    else if(btns & BTN_B)
    {
        // rise and fall
        if(btns & BTN_UP) move_up(64);
        if(btns & BTN_DOWN) move_up(-64);
    }
    else
    {
        // move and strafe
        int8_t sinA = fsin(yaw) / 4;
        int8_t cosA = fcos(yaw) / 4;
        if(btns & BTN_UP) move_forward(64);
        if(btns & BTN_DOWN) move_forward(-64);
        if(btns & BTN_LEFT) move_right(-64);
        if(btns & BTN_RIGHT) move_right(64);
    }
#else
    if(pressed & (BTN_LEFT | BTN_RIGHT)) {
        u8 c = ag_course_index;
        if(pressed & BTN_LEFT) c = c ? c - 1u : ag_course_count - 1u;
        else c = (c + 1u) % ag_course_count;
        ag_select_course(c);
        reset_to_title();
        title_menu_index = 0u;
    }
    const uint8_t title_items = ag_title_item_count();
    if(ab_btn_wait < 8)
        ++ab_btn_wait;
    else if(pressed & BTN_A)
    {
        const ag_title_action action = ag_title_action_at(title_menu_index);
        if(action == AG_TITLE_ONLINE)
        {
            ag_match_init(&ag_online, ag_course_id, NUM_LEVELS);
            ag_online_active = true;
            ag_net_begin(AG_NET_COMPAT ^ ((u32)ag_pack_crc << 8) ^ ag_course_id);
            practice = 0u;
            state = ST_NETWORK;
        }
        else if(action == AG_TITLE_SCORES)
        {
            state = ST_HISCORES;
        }
        else if(action == AG_TITLE_HELP)
        {
            state = ST_HELP;
            ab_btn_wait = 0u;
        }
        else if(action == AG_TITLE_CONTINUE)
        {
            uint8_t resume_hole;
            if(ag_round_resume(&resume_hole))
            {
                practice = 0u;
                ab_btn_wait = 0u;
                set_level(resume_hole);
            }
            else
            {
                ag_round_refresh();
                title_menu_index = 0u;
            }
        }
        else if(action == AG_TITLE_PRACTICE)
        {
            practice = 1u;
#if ARDUGOLF_FX
            nframe = 0;
            state = ST_FX_COURSE;
#else
            ab_btn_wait = 0u;
            set_level(0u);
#endif
        }
        else
        {
            practice = 0u;
            ag_round_start();
#if ARDUGOLF_FX
            nframe = 0;
            state = ST_FX_COURSE;
#else
            ab_btn_wait = 0u;
            set_level(0u);
#endif
        }
    }
    else if(pressed & BTN_B)
        toggle_audio();
    else if(pressed & BTN_UP)
        title_menu_index = (title_menu_index == 0u) ?
            (uint8_t)(title_items - 1u) : (uint8_t)(title_menu_index - 1u);
    else if(pressed & BTN_DOWN)
        title_menu_index = (uint8_t)((title_menu_index + 1u == title_items) ?
            0u : title_menu_index + 1u);
#endif
    render_scene();
    draw_text_nonprog(1u, 1u, ag_course_name);
    draw_text(112u,1u,PSTR("L/R"));

#if TITLE_GRAPHICS
    draw_graphic(GFX_TITLE, 1, 50, 2, 77, GRAPHIC_OVERWRITE);
    for(uint8_t i = 0u; i < ag_title_item_count(); ++i)
        ag_draw_title_menu_item(i);

    const uint8_t SHORTEN = SHORTENED_AUDIO_GRAPHIC ? 20 : 0;
    draw_graphic(
        GFX_AUDIO, FBR - 1, FBW - 29 + SHORTEN, 1,
        (audio_enabled() ? 29 : 24) - SHORTEN,
        GRAPHIC_OVERWRITE);
#endif
}


static void ag_draw_centered_text(uint8_t y, const char *text)
{
    const uint8_t width = text_width(text);
    draw_text((uint8_t)((FBW - width) / 2u), y, text);
}

static void state_help(uint16_t btns, uint16_t pressed)
{
    (void)btns;
    clear_buf();

    draw_text(5u, 1u, PSTR("Y: SHOT GUIDE ON/OFF"));
    draw_text(5u, 10u, PSTR("A: SHOOT B: MENU"));
    draw_text(5u, 17u, PSTR("D-PAD: AIM / POWER"));
    draw_text(5u, 24u, PSTR("HOLD L/R: FINE AIM"));
    draw_text(5u, 31u, PSTR("TITLE L/R: COURSE"));
    draw_text(5u, 38u, PSTR("PRACTICE L/R: HOLE"));

    ag_draw_centered_text(49u, PSTR("ORIGINAL: TIBERIUSBROWN"));
    ag_draw_centered_text(56u, PSTR("UZEBOX PORT: LEE WEBER"));

    if(ab_btn_wait < 8u)
        ++ab_btn_wait;
    else if(pressed & (BTN_A | BTN_B | BTN_START))
        reset_to_title();
}

static void state_overview(uint16_t btns, uint16_t pressed)
{
    update_camera_look_at_fastangle(
        (dvec3){ 0, 0, 0 }, yaw_level, 6000, 256 * 28, 64, 64);
    yaw_level += 256;

    if(nframe == 255 || (pressed & BTN_B))
        enter_aim();

    render_in_game_scene_and_graphics();
}

static void state_level(uint16_t btns, uint16_t pressed)
{
    reset_ball();
    update_camera_look_at_fastangle(
        (dvec3){ 0, 0, 0 }, yaw_level, 6000, 256 * 28, 64, 64);
    yaw_level += 256;
    if(info_offset > 0)
        --info_offset;
#if !ARDUGOLF_FX
    if(practice & 1)
    {
        if(pressed & BTN_LEFT)
            leveli = (leveli == 0 ? NUM_LEVELS - 1 : leveli - 1);
        if(pressed & BTN_RIGHT)
            leveli = (leveli == NUM_LEVELS - 1 ? 0 : leveli + 1);
        if(ab_btn_wait < 8)
            ++ab_btn_wait;
        else if(pressed & BTN_A)
        {
            practice = 2;
            enter_aim();
        }
        if(pressed & BTN_B)
            reset_to_title();
        load_level_from_spiram();
        reset_ball();
        render_in_game_scene_and_graphics();
        return;
    }
    else
#endif
    if(nframe == 255 || (pressed & BTN_B))
        enter_aim();

    render_in_game_scene_and_graphics();
}

static void state_aim(uint16_t btns, uint16_t pressed)
{
    update_camera_behind_ball();
    /* An A press remains queued while a reliable preview finishes sending. */
    if(ag_online_active && ag_online.shot_done)btns=0u;

    const bool precision = (btns & (BTN_SL | BTN_SR)) != 0u;
    yaw_speed = precision ? AG_YAW_SPEED_MIN : ag_step_yaw_speed(
        yaw_speed, (btns & (BTN_LEFT | BTN_RIGHT)) != 0u);
    const u8 angle_step = precision ? AG_YAW_SPEED_FINE : yaw_speed;
    const u8 power_step = precision ? 1u : 2u;

    if(btns & BTN_LEFT) yaw_aim -= angle_step;
    if(btns & BTN_RIGHT) yaw_aim += angle_step;

    if(btns & BTN_UP) power_aim += power_step;
    if(btns & BTN_DOWN) power_aim -= power_step;
    power_aim = tclamp(power_aim, MIN_POWER, MAX_POWER);

    if(info_offset > 0)
        --info_offset;
    if(power_offset > 0)
        --power_offset;

    if(ab_btn_wait < 8 && !ag_online_active)
        ++ab_btn_wait;
    else if((pressed & BTN_A) || (ag_online_active && ag_online.shot_done))
    {
        if(ag_online_active) {
            u8 p[AG_MATCH_SIZE];
            ag_match_message(&ag_online,p,AG_MATCH_SHOT,ag_net_seat());
            ag_match_put16(p+7,yaw_aim);p[9]=power_aim;
            if(!ag_net_send(p)) { ag_online.shot_done=1u;render_in_game_scene_and_graphics(); return; }
            ag_online.phase=AG_TURN_ROLL;ag_online.shot_done=0u;
        }
        ag_launch_shot(yaw_aim,power_aim);
    }

    if(ag_online_active && ag_online.owner==ag_net_seat() &&
       ag_online.phase==AG_TURN_AIM && !ag_online.shot_done &&
       (nframe&7u)==0u && !ag_net_busy()) {
        u8 p[AG_MATCH_SIZE];ag_match_message(&ag_online,p,AG_MATCH_PREVIEW,ag_net_seat());
        ag_match_put16(p+7,yaw_aim);p[9]=power_aim;ag_net_send(p);
    }
    if((pressed & BTN_B) && !ag_online_active)
        state = ST_MENU, menui = 0;

    render_in_game_scene_and_graphics();
    if(precision && state == ST_AIM) draw_text(105u, 1u, PSTR("FINE"));
}

static void state_rolling(uint16_t btns, uint16_t pressed)
{
    const bool stopped = physics_step();
    const ag_roll_result result = ag_classify_roll_result(
        stopped, ball.y < (256 * -20), ball_in_hole());

    if(result == AG_ROLL_OUT_OF_BOUNDS)
    {
        ball = prev_ball;
        physics_reset_motion();
        shots[leveli] += 2; // stroke plus one-stroke penalty
        enter_aim();
        ag_play_sfx(AG_SFX_OUT_OF_BOUNDS);
    }
    else if(result == AG_ROLL_IN_HOLE)
    {
        shots[leveli] += 1;
        state = ST_HOLE;
        yaw_aim = yaw;
        nframe = 0;
        ag_play_sfx(AG_SFX_HOLE);
    }
    else if(result == AG_ROLL_STOPPED)
    {
        yaw_aim = yaw_to_flag();
        shots[leveli] += 1;
        enter_aim();
    }

    shots[leveli] = tmin(shots[leveli], 99);
    if(ag_online_active && result != AG_ROLL_CONTINUE) {
        shots[leveli]=tmin(shots[leveli],AG_MATCH_STROKE_LIMIT);
        ag_online.shot_done=1u;
    }

    update_camera_follow_ball(DIST_ROLL, 64, 16);

    render_in_game_scene_and_graphics();
}

static void state_hole(uint16_t btns, uint16_t pressed)
{
    dvec3 flag = levelext.flag_pos;
    update_camera_look_at_fastangle(flag, yaw_aim, 6000, 256 * 20, 64, 64);
    yaw_aim += 256;
    if(nframe == 255 || (pressed & BTN_B))
        state = ST_SCORE, ab_btn_wait = 0;

    render_in_game_scene_and_graphics();

    if(shots[leveli] == 1)
        draw_hole_in_one_overlay();
}

static void state_score(uint16_t btns, uint16_t pressed)
{
#if 1
    // update save file
    // save after first rendered frame so any delay isn't noticeable
    if(!practice && ab_btn_wait == 1)
    {
        bool need_save = false;
        load();
        if(shots[leveli] < savedata.best_holes[leveli])
            need_save = true, savedata.best_holes[leveli] = shots[leveli];
        if(leveli == NUM_LEVELS - 1)
        {
            need_save = true;
            savedata.num_played += 1;
            uint16_t ta = 0, tb = 0;
            for(uint8_t i = 0; i < NUM_LEVELS; ++i)
                ta += shots[i], tb += savedata.best_game[i];
            if(ta < tb)
                memcpy(savedata.best_game, shots, sizeof(shots));
        }
        if(need_save)
        {
            savedata.checksum = checksum();
            save();
        }
    }
#endif

    if(!practice && !ag_online_active && ab_btn_wait == 1u)
    {
        if(leveli == NUM_LEVELS - 1u)
            ag_round_complete();
        else
            ag_round_commit(true, (uint8_t)(leveli + 1u));
    }

    // need to clear here because buffer gets filled by displayPrefetch
    clear_buf();
    draw_scorecard_ex(0, 0, 0);
    draw_scorecard_ex(4, 9, 0);
    if(ag_online_active)
    {
        if(!ag_online.local_ready && (pressed & BTN_A)) {
            u8 p[AG_MATCH_SIZE];
            ag_match_message(&ag_online,p,AG_MATCH_READY,ag_net_seat());
            if(ag_net_send(p))ag_online.local_ready=1u;
        }
        draw_text(1u,56u,ag_online.local_ready ? PSTR("WAITING") : PSTR("A: NEXT"));
        draw_text(75u,56u,PSTR("PEER"));
        set_number2(ag_online.strokes[ag_net_seat()^1u],7u,108u);
        if(ag_match_can_advance(&ag_online)) {
            ag_match_next(&ag_online);
            if(ag_online.hole==NUM_LEVELS)state=ST_NET_RESULTS;
            else ag_online_begin_hole();
        }
        if(ab_btn_wait<16u)++ab_btn_wait;
        return;
    }
    if(ab_btn_wait < 16)
        ++ab_btn_wait, nframe = 0;
    else if(btns & (BTN_A | BTN_B))
    {
        if(nframe == 32)
        {
            if(practice || (btns & BTN_B) || leveli == NUM_LEVELS - 1)
                practice >>= 1, reset_to_title();
            else
                set_level(leveli + 1);
        }
    }
    else
        nframe = 0;
    uint8_t proga = 0, progb = 0;
    if(btns & BTN_A) proga = nframe;
    else if(btns & BTN_B) progb = nframe;
    if(!practice)
    {
        draw_nframe_progress(21, proga);
        draw_graphic(GFX_NEXT, 2, 110, 1, 15, GRAPHIC_SET);
    }
    draw_nframe_progress(21 + 24, progb);
    draw_graphic(GFX_QUIT, FBR - 3, 110, 1, 15, GRAPHIC_SET);
}

static void state_menu(uint16_t btns, uint16_t pressed)
{
    update_camera_behind_ball();

    uint8_t n = practice ? 3 : 2;
    if(menu_offset > 0)
        menu_offset -= 3;
    if(pressed & BTN_B)
        enter_aim();
    if(pressed & BTN_UP)
        menui = (menui == 0 ? n : menui - 1);
    if(pressed & BTN_DOWN)
        menui = (menui == n ? 0 : menui + 1);
    if(pressed & BTN_A)
    {
        uint8_t m = menui;
        if(practice)
        {
            if(m == 0)
            {
                set_level(leveli);
                enter_aim();
            }
            --m;
        }
        if(m == 0)
            yaw_level = yaw_aim, nframe = 0, state = ST_OVERVIEW;
        if(m == 1)
            state = ST_PITCH;
        if(m == 2)
            reset_to_title();
    }

    render_in_game_scene_and_graphics();
}

static void state_pitch(uint16_t btns, uint16_t pressed)
{
    update_camera_behind_ball();

    if(btns & BTN_UP) pitch_aim -= 64;
    if(btns & BTN_DOWN) pitch_aim += 64;
    pitch_aim = tclamp(pitch_aim, 0, 256 * 32);
    if(pressed & BTN_B)
        enter_aim();

    render_in_game_scene_and_graphics();
}

static void state_hiscores(uint16_t btns, uint16_t pressed)
{
#if ARDUGOLF_FX
    if(pressed & (BTN_UP | BTN_LEFT))
        set_course(fx_course == 0 ? NUM_COURSES - 1 : fx_course - 1);
    if(pressed & (BTN_DOWN | BTN_RIGHT))
        set_course(fx_course == NUM_COURSES - 1 ? 0 : fx_course + 1);
#endif

    load();
    for(uint8_t i = 0; i < 18; ++i)
    {
        uint8_t n = savedata.best_game[i];
        if(n >= 100) n = 0;
        shots[i] = n;
    }

    clear_buf();
#if !ARDUGOLF_FX
    draw_scorecard_ex(0, 0, 12);
    draw_scorecard_ex(4, 9, 12);
#endif

#if ARDUGOLF_FX
    // shift stuff down to make room for other UI elements
    draw_scorecard_ex(4, 9, 12);
    for(uint8_t i = 7; i >= 4; --i)
    {
        for(uint8_t j = 0; j < FBW; ++j)
        {
            uint8_t* d = &buf[i * FBW + j];
            *d = (*d << 6) | (d[-FBW] >> 2);
        }
    }
    for(uint8_t j = 0; j < FBW; ++j)
    {
        buf[FBW * 0 + j] |= 0x40;
        buf[FBW * 4 + j] &= 0x80;
    }
    draw_scorecard_ex(1, 0, 12);

    fx_read_data_bytes(
            get_course_fx_addr(),
            (uint8_t*)&fxcourseinfo,
            sizeof(fx_level_header));
    uint8_t w = text_width_nonprog(fxcourseinfo.name.data()) >> 1;
    draw_text_nonprog(64 - w, 0, fxcourseinfo.name.data());

    draw_char(64 - w - 8, 0, '{');
    draw_char(64 + w + 6, 0, '}');
#endif

    if(pressed & BTN_B)
        reset_to_title();
}

#if ARDUGOLF_FX
static void state_fx_course(uint16_t btns, uint16_t pressed)
{
    reset_ball();
    update_camera_look_at_fastangle(
        (dvec3){ 0, -12 * 256, 0 }, yaw_level, 6000, 256 * 40, 64, 64);
    yaw_level += 256;

    render_scene();

    draw_graphic(GFX_INFO_BAR, 1, 0, 3, 28, GRAPHIC_OVERWRITE);
    draw_graphic(GFX_BES, 3, 0, 1, 11, GRAPHIC_OVERWRITE);
    set_number2(leveli + 1, 1, 18);
    set_number2(get_par(leveli), 2, 18);
    {
        load();
        uint8_t best = savedata.best_holes[leveli];
        if(best < 100)
            set_number2(best, 3, 18);
    }
    if(practice)
        draw_graphic(GFX_ARROWS_H, 3, 26, 1, 17, GRAPHIC_OVERWRITE);

#if 1
    {
        load();
        uint8_t best = savedata.best_holes[leveli];
        if(best < 100)
        {
            const uint8_t X = 100;
            buf[FBW * 3 + X + 0] = 0x00;
            buf[FBW * 3 + X + 1] = 0xfe;
            for(uint8_t i = X + 2; i < 128; ++i)
                buf[FBW * 3 + i] = 0x02;
            draw_text(X + 3, 8 * 3 + 3, PSTR("Best:"));
            set_number2(best, 3, X + 21);
        }
    }
#endif

    // clear bottom half of buffer
    for(uint16_t i = 0; i < FBW; ++i)
        buf[FBW * (FBR - 4) + i] = 0x02;
    for(uint16_t i = 0; i < FBW * 3; ++i)
        buf[FBW * (FBR - 3) + i] = 0;

    fx_read_data_bytes(
        get_course_fx_addr(),
        (uint8_t*)&fxcourseinfo,
        sizeof(fx_level_header));
    draw_text_nonprog(0, 36, fxcourseinfo.name.data());
    uint8_t w = text_width_nonprog(fxcourseinfo.author.data());
    draw_text_nonprog(128 - w, 36, fxcourseinfo.author.data());

    uint8_t y = 47;
    uint8_t x = 8;
    uint8_t i = 0;
    for(;;)
    {
        char c;
        uint8_t j = i;
        w = 0;
        while((c = fxcourseinfo.desc[j]) > ' ')
            w += char_width(c) + 1, ++j;
        if(x + w > FBW)
        {
            y += 6, x = 8;
            if(y > 59) break;
        }
        while(i < j)
            x += draw_char(x, y, fxcourseinfo.desc[i++]) + 1;
        ++i;
        x += 2;
        if(c == '\0') break;
    }

    draw_graphic(GFX_ARROWS_V, 6, 0, 2, 5, GRAPHIC_OVERWRITE);

    if(pressed & BTN_UP)
        set_course(fx_course == 0 ? NUM_COURSES - 1 : fx_course - 1);
    if(pressed & BTN_DOWN)
        set_course(fx_course == NUM_COURSES - 1 ? 0 : fx_course + 1);
    if(practice && (pressed & BTN_LEFT))
        leveli = (leveli == 0 ? NUM_LEVELS - 1 : leveli - 1);
    if(practice && (pressed & BTN_RIGHT) || !practice && (nframe & 0x3f) == 0x3f)
        leveli = (leveli == NUM_LEVELS - 1 ? 0 : leveli + 1);

    if(ab_btn_wait < 8)
        ++ab_btn_wait;
    else if(pressed & BTN_A)
    {
        if(practice)
        {
            practice = 2;
            enter_aim();
        }
        else
            set_level(0);
    }
    else if(pressed & BTN_B)
        reset_to_title();
}
#endif

static void draw_status_lines(u8 y, const char *s)
{
    for(u8 row = 0u; row < 2u && *s != '\0'; ++row, y = (u8)(y + 8u)) {
        const char *p = s;
        u16 width = 0u;
        while(*p != '\0' && *p != '\n') {
            width += (u16)(char_width(*p++) + 1u);
        }
        if(width > 0u) --width;
        u8 x = width < FBW ? (u8)((FBW - width) >> 1) : 1u;
        while(s < p) {
            x = (u8)(x + draw_char(x, y, *s++) + 1u);
            if(x >= FBW) break;
        }
        if(*s == '\n') ++s;
    }
}

static void state_network(uint16_t pressed)
{
    clear_buf();
    draw_text(30u,5u,PSTR("UZENET GOLF"));
    draw_text_nonprog(1u,16u,ag_course_name);
    if(ag_net_phase()!=AG_NET_PLAY) {
        const char *st = ag_net_status_text();
        if(st && st[0]) draw_status_lines(28u, st);
        else draw_text(12u,30u,PSTR("FINDING OPPONENT"));
    } else {
        draw_text(12u,28u,ag_net_seat() ? PSTR("YOU ARE PLAYER 2") : PSTR("YOU ARE PLAYER 1"));
        draw_text(12u,38u,ag_online.local_ready ? PSTR("WAITING FOR READY") : PSTR("A: READY TO PLAY"));
        if(!ag_online.local_ready && (pressed & BTN_A)) {
            uint8_t p[AG_MATCH_SIZE]; ag_match_message(&ag_online,p,AG_MATCH_READY,ag_net_seat());
            if(ag_net_send(p)) ag_online.local_ready=1u;
        }
        if(ag_match_can_advance(&ag_online)) {
            ag_match_next(&ag_online); memset(shots,0,sizeof(shots)); ag_online_begin_hole();
        }
    }
    draw_text(12u,52u,PSTR("B: CANCEL"));
    if(pressed & BTN_B) reset_to_title();
}

static void state_net_results(uint16_t pressed)
{
    clear_buf();
    u16 own=0u,peer=ag_online.remote_total;
    for(u8 i=0u;i<NUM_LEVELS;++i)own+=shots[i];
    draw_text(35u,4u,PSTR("RESULTS"));
    draw_text(20u,17u,own<peer ? PSTR("YOU WIN") : own>peer ? PSTR("PEER WINS") : PSTR("DRAW"));
    /* Up to 18*99 strokes requires four decimal digits. */
    char number[5];
    utoa(own,number,10); draw_text(8u,30u,PSTR("YOU")); draw_text_nonprog(72u,30u,number);
    utoa(peer,number,10); draw_text(8u,40u,PSTR("PEER")); draw_text_nonprog(72u,40u,number);
    draw_text(8u,55u,PSTR("B: RETURN TO TITLE"));
    if((pressed & BTN_B) && !ag_net_busy()) reset_to_title();
}

static void ag_online_tick(void)
{
    u8 p[AG_MATCH_SIZE];
    if(ag_net_receive(p)) {
        if(!ag_match_accept(&ag_online,p,ag_net_seat())) { ag_net_fail();return; }
        if(p[2]==AG_MATCH_SHOT) {
            memcpy(&ball,ag_online.positions[ag_online.owner],sizeof(ball));
            shots[leveli]=ag_online.strokes[ag_online.owner];
            ag_launch_shot(ag_match_u16(p+7),p[9]);
        } else if(p[2]==AG_MATCH_PREVIEW) { yaw_aim=ag_match_u16(p+7);power_aim=p[9]; }
        else if(p[2]==AG_MATCH_ACK) ag_online_turn_view();
    }
    if(!ag_online.shot_done)return;
    if(ag_online.owner==ag_net_seat() && ag_online.phase==AG_TURN_ROLL) {
        ag_match_message(&ag_online,p,AG_MATCH_SETTLE,ag_net_seat());
        const u8 *position=(const u8*)&ball;
        memcpy(p+7,position,6u);p[13]=shots[leveli];
        p[14]=(state==ST_HOLE || shots[leveli]>=AG_MATCH_STROKE_LIMIT);
        if(ag_net_send(p)) {
            memcpy(ag_online.positions[ag_online.owner],&ball,sizeof(ball));
            ag_online.strokes[ag_online.owner]=p[13];
            if(p[14])ag_online.finished|=1u<<ag_online.owner;
            ag_online.phase=AG_TURN_WAIT_ACK;
        }
    } else if(ag_online.owner!=ag_net_seat() && ag_online.phase==AG_TURN_APPLY) {
        ag_match_message(&ag_online,p,AG_MATCH_ACK,ag_net_seat());
        if(ag_net_send(p)) { ag_match_advance_turn(&ag_online);ag_online_turn_view(); }
    }
}

void game_loop(void)
{
    uint16_t btns = poll_btns();
    uint16_t pressed = btns & (uint16_t)~prev_btns;
    prev_btns = btns;
    if(state == ST_AIM && (pressed & BTN_Y)) {
        ag_preview_enabled = !ag_preview_enabled;
        ag_preview_valid = false;
    }

    if(ag_online_active) {
        ag_online_tick();
        if(ag_net_phase()==AG_NET_ERROR && state!=ST_NET_RESULTS) {
            clear_buf();
            const char *st = ag_net_status_text();
            if(st && st[0]) {
                draw_status_lines(16u, st);
            } else {
                draw_text(12u,16u,PSTR("CONNECTION ENDED"));
                u8 err = ag_net_error();
                if(err) {
                    char num[4];
                    utoa(err, num, 10);
                    draw_text(44u,26u,PSTR("ERR"));
                    draw_text_nonprog(64u,26u,num);
                }
            }
            draw_text(12u,42u,PSTR("B: RETURN TO TITLE"));
            if(pressed & BTN_B) reset_to_title();
            return;
        }
        if((btns & (BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)) {
            reset_to_title(); return;
        }
    }
    if(ag_online_active && state!=ST_NETWORK && state!=ST_NET_RESULTS && state!=ST_SCORE) {
        if(ag_online.shot_done && ag_online.phase!=AG_TURN_AIM) {
            load_level_from_spiram();render_in_game_scene_and_graphics();
            draw_text(1u,1u,PSTR("CONFIRMING SHOT"));return;
        }
    }
    ++nframe;

#if !ARDUGOLF_FX
    /* Text-only screens do not consume level geometry. */
    if(state != ST_SCORE && state != ST_HISCORES && state != ST_HELP && state != ST_NETWORK && state != ST_NET_RESULTS)
        load_level_from_spiram();
#endif

    if(ag_online_active && state!=ST_SCORE && state!=ST_NETWORK && state!=ST_NET_RESULTS &&
       (ag_online.owner!=ag_net_seat() || ag_online.phase!=AG_TURN_AIM))btns=pressed=0u;

    switch(state)
    {
        case ST_TITLE:    state_title(btns, pressed); break;
        case ST_LEVEL:    state_level(btns, pressed); break;
        case ST_AIM:      state_aim(btns, pressed); break;
        case ST_ROLLING:  state_rolling(btns, pressed); break;
        case ST_HOLE:     state_hole(btns, pressed); break;
        case ST_SCORE:    state_score(btns, pressed); break;
        case ST_MENU:     state_menu(btns, pressed); break;
        case ST_OVERVIEW: state_overview(btns, pressed); break;
        case ST_PITCH:    state_pitch(btns, pressed); break;
        case ST_HISCORES: state_hiscores(btns, pressed); break;
        case ST_HELP:      state_help(btns, pressed); break;
        case ST_NETWORK:   state_network(pressed); break;
        case ST_NET_RESULTS: state_net_results(pressed); break;
#if ARDUGOLF_FX
        case ST_FX_COURSE: state_fx_course(btns, pressed); break;
#endif
        default:
            state = ST_TITLE;
            state_title(btns, pressed);
            break;
    }
    if(ag_online_active && (state==ST_AIM || state==ST_ROLLING))
        draw_text(1u,1u,ag_online.owner==ag_net_seat() ? PSTR("YOUR TURN") : PSTR("WATCHING PEER"));
}

void reset_forder(uint8_t nf)
{
    for(uint8_t i = 0; i < nf; ++i)
        forder[i] = i;
}

static u8 ag_frame_vsync;
extern volatile u8 sync_phase, sync_pulse, first_render_line;

static bool ag_frame_ready(void)
{
    if((u8)((u8)GetVsyncCounter() - ag_frame_vsync) < 2u)
        return false;
    /* Mode 23 owns the CPU throughout active scanout. Conversion may start
     * in vertical blank or early horizontal blank, with at least 6 lines
     * left before scanout. A render finishing just after VSync can therefore
     * meet this field's deadline without idling an entire additional field. */
    if(sync_phase == 0u)
        return true;
    return sync_pulse >= SYNC_HSYNC_PULSES - first_render_line + 6u;
}

void AGInit(void)
{
	memset(&savedata, 0xff, sizeof(savedata));
	ClearVram();
	ClearDisplayBuffer();
	ag_time_ms = 0;
	ag_btns = 0;
	ag_audio_enabled = true;
	ag_impact_sfx_cooldown = 0;
	ag_save_sequence = 0u;
	ag_save_active_slot = 0xffu;
	ag_round_sequence = 0u;
	ag_round_active_slot = 0xffu;
	ag_round_available = false;
	ag_frame_vsync = GetVsyncCounter();
	InitMusicPlayer(ag_sound_patches);
	ag_load_audio_on_off();
#if ARDUGOLF_SPIRAM_COURSES
	{
		const ag_storage_status storage = ag_load_course_pack();
		if(storage != AG_STORAGE_OK)
			ag_storage_fatal(storage);
	}
#endif
	game_setup();

	/* Prepare the first frame in sBuffer. It is published at the first VSync. */
	game_loop();
}

void AGFrame(void)
{
	/* Only a two-frame interval is needed. Use the counter's low byte so an
	 * interrupt between its two byte loads cannot produce a torn timestamp. */
	const u8 now = (u8)GetVsyncCounter();
	if((u8)(now - ag_frame_vsync) < 2u)
		return;
	const u8 elapsed = (u8)(now - ag_frame_vsync);
	ag_impact_sfx_cooldown = ag_impact_sfx_cooldown > elapsed ?
		(u8)(ag_impact_sfx_cooldown - elapsed) : 0u;
	ag_frame_vsync = now;

	/*
	 * Mode 23 converts sBuffer into the scanout front buffer. Publish the
	 * already-prepared image during the safe blank window, before the renderer
	 * reuses sBuffer as geometry scratch for the next 30 Hz frame.
	 * Pace by elapsed video frames: slow renders already consume their slot.
	 */
	ArduboyDisplay();
	game_loop();
	ag_time_ms += 33;
}

int main(void)
{
	AGInit();
	while(1)
	{
		ag_net_poll();
		while(!ag_frame_ready()) {
            ag_net_poll();
            const u8 elapsed = (u8)((u8)GetVsyncCounter() - ag_frame_vsync);
            /* A microstep can hit several boxes. Leave the end of the second
             * field free so it cannot overrun the next publication window. */
            if(elapsed == 0u || (elapsed == 1u && sync_phase != 0u))
                ag_preview_work();
        }
		AGSetButtons(ReadJoypad(0));
		AGFrame();
        ag_preview_boxes = false;
	}
	return 0;
}

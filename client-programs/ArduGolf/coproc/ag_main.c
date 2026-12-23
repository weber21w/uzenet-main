/*
 * ag_main.c - ArduGolf Coprocessor Edition (256-Color 3D + IMA ADPCM Music + UzeNet v4).
 *
 * ATmega644 owns:
 *   - Cycle-exact 192x112 256-color RGB332 4x4 CCC display (video_ccc.S)
 *   - Zero-tear double-buffered 128 KiB SPI RAM scanout (FB0 @ 0x00000, FB1 @ 0x02000)
 *   - 15,734 Hz 8-bit PWM IMA ADPCM music (SPI RAM) + 2-voice PROGMEM golf SFX mixer
 *   - Exact deterministic ArduGolf integer physics, shot-guide preview, course pack,
 *     per-course EEPROM high-score & round-resume journals
 *   - UzeNet v4 PA7 2P online multiplayer with idle-boundary 0x7E/0xA5 coprocessor muxing
 *
 * ESP8266 / WASM Coprocessor owns:
 *   - 192x84 256-color Z-buffered 3D viewport (TRI_TEX, TRI_Z, GRAD_RECT, ALPHA50)
 *   - On-ESP 4x4 CCC encoding + sparse delta compression (COPROC_FB_PACK_CCC)
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/eeprom.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

#include "ag_config.h"
#include "spiram.h"
#include "snes_pad.h"
#include "ag_audio.h"
#include "ag_sd_pack.h"
#include "ag_coproc.h"
#include "ag_hud.h"
#include "ag_render3d.h"

#include "../data/ArduGolfSaveFormat.h"
#include "../data/ArduGolfResumeFormat.h"
#include "../data/ArduGolfControl.h"
#include "../data/ArduGolfPhysics.h"
#include "../data/ArduGolfTitleMenu.h"
#include "../data/ArduGolfMatch.h"
#include "../network/ArduGolfNet.h"
#include "../network/compat.h"
typedef uint16_t u16;
#include "../data/ArduGolf.inc"

/* ==================== Shared Globals with video_ccc.S (16-Color 4bpp) ==================== */
volatile uint16_t g_scanline = 0u;
volatile uint8_t  g_video_spi_enable = 0u;
volatile uint8_t  g_in_stream_mode = 1u;
volatile uint8_t  g_pal_serene = 0u;

static void ag_video_set_palette(uint8_t serene) {
    g_pal_serene = serene ? 1u : 0u;
}

static volatile uint32_t g_fb_display_base = SPIRAM_FB0_BASE;
static volatile uint32_t g_fb_pending_base = SPIRAM_FB0_BASE;
static volatile uint16_t g_vblank_counter  = 0u;
static volatile uint8_t  g_vblank_flag     = 0u;

static uint32_t g_back_fb = SPIRAM_FB1_BASE;
static uint8_t  g_fb_dirty_both = 2u;

/* ==================== Timing & Video ISR ==================== */
static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__ (
        "1: dec %0\n\t"
        "brne 1b\n\t"
        : "+r" (loops)
    );
}

static inline void delay_loops16(uint16_t loops) {
    __asm__ __volatile__ (
        "1: sbiw %0, 1\n\t"
        "brne 1b\n\t"
        : "+w" (loops)
    );
}

static void __attribute__((noinline)) isr_vsync_line(uint16_t line) {
    if (line < 3u || (line >= 6u && line < 9u)) {
        delay_loops8(7u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops16(209u);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops8(22u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else {
        delay_loops16(180u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops8(45u);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops16(193u);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    }
}

static inline void feed_audio_pwm(void) {
    uint16_t rp = g_audio_rpos;
    AUDIO_PWM_REG = g_audio_ring[rp];
    g_audio_rpos = (uint16_t)((rp + 1u) & AUDIO_RING_MASK);
}

void isr_blank_line_c(void) {
    uint16_t line = g_scanline;

    if (line < 9u) {
        isr_vsync_line(line);
        feed_audio_pwm();
    } else {
        feed_audio_pwm();
        if (line == 44u) {
            /* Hardware safety net: release PA7 HIGH 17 lines before line 61
             * so in-flight UzeNet v4 bytes finish before active video scanout. */
            ag_net_isr_pause_if_active();
        }
        if (g_video_spi_enable && line == PREFETCH_LINE) {
            g_fb_display_base = g_fb_pending_base;
            spiram_seq_read_begin(g_fb_display_base);
        }
    }

    if (line == VBLANK_LINE) {
        g_vblank_flag = 1u;
        g_vblank_counter++;
    }

    line++;
    if (line >= TOTAL_LINES) line = 0u;
    g_scanline = line;
}

uint16_t ag_vblank_counter(void) {
    uint16_t a, b;
    do { a = g_vblank_counter; b = g_vblank_counter; } while (a != b);
    return a;
}

void ag_wait_vblank(void) {
    while (!g_vblank_flag) {
        ag_coproc_uart_pump();
        ag_audio_pump();
    }
    g_vblank_flag = 0u;
    ag_audio_music_refill();
    ag_audio_pump();
}

static void set_display_base_atomic(uint32_t base) {
    uint8_t sreg = SREG;
    cli();
    g_fb_pending_base = base;
    SREG = sreg;
}

static void present_back_buffer(void) {
    /* True zero-tear double-buffering across SPIRAM_FB0_BASE / SPIRAM_FB1_BASE! */
    set_display_base_atomic(g_back_fb);
    g_back_fb = (g_back_fb == SPIRAM_FB0_BASE) ? SPIRAM_FB1_BASE : SPIRAM_FB0_BASE;
}

/* ==================== Exact ArduGolf Types & Fixed-Point Math ==================== */
typedef struct { int8_t  x, y, z; } vec3;
typedef struct { uint8_t x, y, z; } uvec3;
typedef struct { int16_t x, y, z; } dvec3;
typedef int8_t  mat3[9];
typedef int16_t dmat3[9];

typedef struct __attribute__((packed)) {
    uvec3 size;
    vec3  pos;
    uint8_t yaw;
    int8_t  pitch;
} phys_box;

typedef struct __attribute__((packed)) {
    uint8_t num_verts;
    uint8_t pat_faces[5];
    uint8_t num_faces;
    uint8_t num_boxes;
    dvec3   ball_pos;
    dvec3   flag_pos;
    uint8_t par;
} level_info_ext;

#define MAX_BOXES       32u
#define MAX_VERTS       100u
#define MAX_FACES       100u
#define LEVEL_MAX_VERTS 92u
#define LEVEL_MAX_FACES 96u
#define BALL_RADIUS     128
#define BOX_SIZE_FACTOR 16
#define BOX_POS_FACTOR  64

/* Layout offsets inside the 1024-byte ArduGolfCourses.dat hole slot (exact match!) */
#define HOLE_OFS_VY     0u
#define HOLE_OFS_VXZ    (100u + 16u)
#define HOLE_OFS_FACES  (100u + 16u + 200u + 8u)
#define HOLE_OFS_BOXES  (100u + 16u + 200u + 8u + 300u)
#define HOLE_OFS_EXT    (100u + 16u + 200u + 8u + 300u + 256u)

#define tmin(a,b)    ((a) < (b) ? (a) : (b))
#define tmax(a,b)    ((a) < (b) ? (b) : (a))
#define tmin3(a,b,c) tmin(tmin((a),(b)),(c))
#define tmax3(a,b,c) tmax(tmax((a),(b)),(c))
#define tclamp(x,a,b) tmin(tmax((x),(a)),(b))
#define tabs(x)      ((x) < 0 ? -(x) : (x))

static inline int8_t fmuls8(int8_t x, int8_t y) {
    return (int8_t)(((uint16_t)__builtin_avr_fmuls(x, y)) >> 8);
}

static inline int16_t mul_f8_s16_u8(int16_t a, uint8_t b) {
    int16_t r;
    asm volatile(
        "mulsu %B[a], %[b] \n\t"
        "movw  %A[r], r0   \n\t"
        "mul   %A[a], %[b] \n\t"
        "add   %A[r], r1   \n\t"
        "clr   r1          \n\t"
        "adc   %B[r], r1   \n\t"
        : [r] "=&r" (r) : [a] "a" (a), [b] "a" (b) : "r0", "r1", "cc");
    return r;
}

static inline int16_t mul_f8_s16_u16(int16_t a, uint16_t b) {
    int16_t r;
    asm volatile(
        "mulsu %B[a], %A[b] \n\t"
        "movw  %A[r], r0    \n\t"
        "mul   %B[b], %A[a] \n\t"
        "add   %A[r], r0    \n\t"
        "adc   %B[r], r1    \n\t"
        "mul   %B[a], %B[b] \n\t"
        "add   %B[r], r0    \n\t"
        "mul   %A[a], %A[b] \n\t"
        "add   %A[r], r1    \n\t"
        "clr   r1           \n\t"
        "adc   %B[r], r1    \n\t"
        : [r] "=&r" (r) : [a] "a" (a), [b] "a" (b) : "r0", "r1", "cc");
    return r;
}

static inline int16_t mul_f8_s16_s16(int16_t a, int16_t b) {
    int16_t r;
    asm volatile(
        "mulsu %B[a], %A[b] \n\t"
        "movw  %A[r], r0    \n\t"
        "mulsu %B[b], %A[a] \n\t"
        "add   %A[r], r0    \n\t"
        "adc   %B[r], r1    \n\t"
        "mul   %B[a], %B[b] \n\t"
        "add   %B[r], r0    \n\t"
        "mul   %A[a], %A[b] \n\t"
        "add   %A[r], r1    \n\t"
        "clr   r1           \n\t"
        "adc   %B[r], r1    \n\t"
        : [r] "=&r" (r) : [a] "a" (a), [b] "a" (b) : "r0", "r1", "cc");
    return r;
}

static inline uint16_t mul_f8_u16_u8(uint16_t a, uint8_t b) {
    uint16_t r;
    asm volatile(
        "mul  %B[a], %A[b] \n\t"
        "movw %A[r], r0    \n\t"
        "mul  %A[a], %A[b] \n\t"
        "add  %A[r], r1    \n\t"
        "clr  r1           \n\t"
        "adc  %B[r], r1    \n\t"
        : [r] "=&r" (r) : [a] "r" (a), [b] "r" (b) : "r0", "r1", "cc");
    return r;
}

static inline int16_t mul_f7_s16(int16_t a, int8_t b) {
    int16_t r;
    asm volatile(
        "fmuls  %B[a], %[b]  \n\t"
        "movw   %A[r], r0    \n\t"
        "mulsu  %[b] , %A[a] \n\t"
        "add    r0   , r0    \n\t"
        "adc    r1   , r1    \n\t"
        "clr    r0           \n\t"
        "sbc    %B[r], r0    \n\t"
        "add    %A[r], r1    \n\t"
        "clr    r1           \n\t"
        "adc    %B[r], r1    \n\t"
        : [r] "=&r" (r) : [a] "a" (a), [b] "a" (b) : "r0", "r1", "cc");
    return r;
}

int16_t mul_f15_s16(int16_t a, int16_t b) {
    int16_t r;
    int8_t t;
    int8_t z = 0;
    asm volatile(
        "fmuls  %B[a], %B[b] \n\t"
        "movw   %A[r], r0    \n\t"
        "fmul   %A[a], %A[b] \n\t"
        "adc    %A[r], %[z]  \n\t"
        "mov    %[t] , r1    \n\t"
        "mulsu  %B[a], %A[b] \n\t"
        "add    r0   , r0    \n\t"
        "adc    r1   , r1    \n\t"
        "sbc    %B[r], %[z]  \n\t"
        "add    %[t] , r0    \n\t"
        "adc    %A[r], r1    \n\t"
        "adc    %B[r], %[z]  \n\t"
        "mulsu  %B[b], %A[a] \n\t"
        "add    r0   , r0    \n\t"
        "adc    r1   , r1    \n\t"
        "sbc    %B[r], %[z]  \n\t"
        "add    %[t] , r0    \n\t"
        "adc    %A[r], r1    \n\t"
        "adc    %B[r], %[z]  \n\t"
        "clr    r1           \n\t"
        : [r] "=&r" (r), [t] "=&r" (t)
        : [a] "a" (a), [b] "a" (b), [z] "r" (z) : "r0", "r1", "cc");
    return r;
}

static uint16_t inv8(uint8_t x) { return pgm_read_word(&DIVISORS[x]); }

uint16_t inv16(uint16_t x) {
    if (x < 256u) x = 256u;
    const uint16_t *p = &DIVISORS[x >> 8];
    uint16_t y = pgm_read_word(p);
    uint16_t ty = pgm_read_word(p + 1);
    uint8_t t1 = (uint8_t)x;
    uint8_t t0 = (uint8_t)(255u - t1);
    y = (uint16_t)(mul_f8_u16_u8(y, t0) + mul_f8_u16_u8(ty, t1) + (y >> 8));
    uint32_t xy = ((uint32_t)y * x) >> 8;
    uint32_t t = 0x20000UL - xy;
    y = (uint16_t)((t * y) >> 16);
    return y;
}

int8_t fsin(uint8_t angle) {
    uint8_t i = angle & 0x3fu;
    if (angle & 0x40u) i = (uint8_t)(64u - i);
    int8_t r = (int8_t)pgm_read_byte(&SINE_QUAD[i]);
    if (angle & 0x80u) r = (int8_t)(-r);
    return r;
}

int8_t fcos(uint8_t angle) { return fsin((uint8_t)(angle + 0x40u)); }

static int16_t fsin16_helper(uint8_t angle) {
    uint8_t i = angle & 0x3fu;
    if (angle & 0x40u) i = (uint8_t)(64u - i);
    int16_t r = (int16_t)pgm_read_word(&SINE_QUAD_16[i]);
    if (angle & 0x80u) r = (int16_t)(-r);
    return r;
}

int16_t fsin16(uint16_t angle) {
    uint8_t hi = (uint8_t)(angle >> 8);
    int16_t s0 = fsin16_helper(hi);
    int16_t s1 = fsin16_helper((uint8_t)(hi + 1u));
    uint8_t f1 = (uint8_t)angle;
    uint16_t f0 = (uint16_t)(256u - f1);
    return (int16_t)(mul_f8_s16_u16(s0, f0) + mul_f8_s16_u8(s1, f1));
}

int16_t fcos16(uint16_t angle) { return fsin16((uint16_t)(angle + 0x4000u)); }

static int16_t atan2_i16(int16_t y, int16_t x) {
    if ((x | y) == 0) return 0;
    uint8_t f = 0u;
    if (y < 0) { f |= 1u; y = (int16_t)(-y); }
    if (x < 0) { f |= 2u; x = (int16_t)(-x); }
    if (x < y) { f |= 4u; int16_t tmp = x; x = y; y = tmp; }
    uint16_t ratio;
    if (x < 256) {
        uint16_t invx = inv8((uint8_t)x);
        ratio = (uint16_t)(((uint32_t)invx * (uint16_t)y) >> 3);
    } else {
        uint16_t invx = inv16((uint16_t)x);
        ratio = (uint16_t)(((uint32_t)invx * (uint16_t)y) >> 11);
    }
    uint8_t i = (uint8_t)(ratio >> 8);
    uint8_t f1 = (uint8_t)ratio;
    uint8_t f0 = (uint8_t)(255u - f1);
    uint16_t t0 = pgm_read_word(&ATAN_TABLE[i]);
    uint16_t t1 = pgm_read_word(&ATAN_TABLE[i + 1u]);
    int16_t t = (int16_t)(mul_f8_u16_u8(t0, f0) + mul_f8_u16_u8(t1, f1) + (t0 >> 8));
    if (f & 4u) t = (int16_t)(16384 - t);
    if (f & 2u) t = (int16_t)(32768 - t);
    if (f & 1u) t = (int16_t)(-t);
    return t;
}

void rotation16(int16_t m[9], uint16_t yaw, int16_t pitch) {
    int16_t sinA = fsin16((uint16_t)pitch);
    int16_t cosA = fcos16((uint16_t)pitch);
    int16_t sinB = fsin16(yaw);
    int16_t cosB = fcos16(yaw);
    m[0] = cosB;                         m[1] = 0;    m[2] = sinB;
    m[3] = mul_f15_s16(sinA, sinB);      m[4] = cosA; m[5] = (int16_t)(-mul_f15_s16(sinA, cosB));
    m[6] = (int16_t)(-mul_f15_s16(cosA, sinB)); m[7] = sinA; m[8] = mul_f15_s16(cosA, cosB);
}

static void rotation_phys(mat3 m, uint8_t yaw, int8_t pitch) {
    int8_t sinA = fsin((uint8_t)pitch);
    int8_t cosA = fcos((uint8_t)pitch);
    int8_t sinB = fsin(yaw);
    int8_t cosB = fcos(yaw);
    m[0] = cosB;  m[1] = fmuls8(sinA, sinB); m[2] = fmuls8(cosA, sinB);
    m[3] = 0;     m[4] = cosA;               m[5] = (int8_t)(-sinA);
    m[6] = (int8_t)(-sinB); m[7] = fmuls8(sinA, cosB); m[8] = fmuls8(cosA, cosB);
}

static dvec3 matvec(const mat3 m, dvec3 v) {
    dvec3 r;
    r.x = (int16_t)(mul_f7_s16(v.x, m[0]) + mul_f7_s16(v.y, m[1]) + mul_f7_s16(v.z, m[2]));
    r.y = (int16_t)(mul_f7_s16(v.x, m[3]) + mul_f7_s16(v.y, m[4]) + mul_f7_s16(v.z, m[5]));
    r.z = (int16_t)(mul_f7_s16(v.x, m[6]) + mul_f7_s16(v.y, m[7]) + mul_f7_s16(v.z, m[8]));
    return r;
}

static dvec3 matvec_t(const mat3 m, dvec3 v) {
    dvec3 r;
    r.x = (int16_t)(mul_f7_s16(v.x, m[0]) + mul_f7_s16(v.y, m[3]) + mul_f7_s16(v.z, m[6]));
    r.y = (int16_t)(mul_f7_s16(v.x, m[1]) + mul_f7_s16(v.y, m[4]) + mul_f7_s16(v.z, m[7]));
    r.z = (int16_t)(mul_f7_s16(v.x, m[2]) + mul_f7_s16(v.y, m[5]) + mul_f7_s16(v.z, m[8]));
    return r;
}

static uint16_t mul_f8_u16_u16(uint16_t a, uint16_t b) {
    return (uint16_t)(((uint32_t)a * (uint32_t)b) >> 8);
}

static uint16_t inv_sqrt_exact(uint16_t a) {
    uint16_t x = 0x100u;
    for (uint8_t i = 0u; i < 8u; i++) {
        uint16_t t = mul_f8_u16_u16(x, x);
        t = mul_f8_u16_u16(a, t);
        t >>= 1;
        x = mul_f8_u16_u16((uint16_t)(0x180u - t), x);
    }
    return x;
}

static dvec3 normalized(dvec3 v) {
    if ((v.x | v.y | v.z) == 0) return v;
    while (tmax3(tabs(v.x), tabs(v.y), tabs(v.z)) >= 256) {
        v.x /= 2; v.y /= 2; v.z /= 2;
    }
    uint16_t d = (uint16_t)(mul_f8_s16_s16(v.x, v.x) +
                            mul_f8_s16_s16(v.y, v.y) +
                            mul_f8_s16_s16(v.z, v.z));
    d = inv_sqrt_exact(d);
    v.x = mul_f8_s16_u16(v.x, d);
    v.y = mul_f8_s16_u16(v.y, d);
    v.z = mul_f8_s16_u16(v.z, d);
    return v;
}

static int16_t dot3(dvec3 a, dvec3 b) {
    return (int16_t)(mul_f8_s16_s16(a.x, b.x) +
                     mul_f8_s16_s16(a.y, b.y) +
                     mul_f8_s16_s16(a.z, b.z));
}

static dvec3 cross3(dvec3 a, dvec3 b) {
    dvec3 r;
    r.x = (int16_t)(mul_f8_s16_s16(a.y, b.z) - mul_f8_s16_s16(a.z, b.y));
    r.y = (int16_t)(mul_f8_s16_s16(a.z, b.x) - mul_f8_s16_s16(a.x, b.z));
    r.z = (int16_t)(mul_f8_s16_s16(a.x, b.y) - mul_f8_s16_s16(a.y, b.x));
    return r;
}

/* ==================== Game State ==================== */
typedef enum {
    ST_TITLE,
    ST_LEVEL,
    ST_AIM,
    ST_ROLLING,
    ST_HOLE,
    ST_SCORE,
    ST_MENU,
    ST_OVERVIEW,
    ST_PITCH,
    ST_HISCORES,
    ST_HELP,
    ST_NETWORK,
    ST_NET_RESULTS,
} AgState;

static AgState        state = ST_TITLE;
static uint8_t        nframe = 0u;
static uint8_t        leveli = 0u;
static uint8_t        shots[18];
static level_info_ext levelext;

/* Compact active hole vertices + precomputed face colors in SRAM; faces & boxes live in SPIRAM_HOLE_BASE! */
static int8_t         g_hole_vy[LEVEL_MAX_VERTS];
static int8_t         g_hole_vxz[LEVEL_MAX_VERTS * 2u];
static uint8_t        g_hole_face_col[LEVEL_MAX_FACES];
static uint16_t       g_hole_faces_spi_off = 0u;
static uint16_t       g_hole_boxes_spi_off = 0u;
static uint8_t        g_cached_level = 0xFFu;

static dvec3          ball, ball_vel, ball_vel_ang, prev_ball;
static dvec3          cam;
static uint16_t       yaw = 0u, yaw_aim = 0u, yaw_level = 0u;
static int16_t        pitch = 0, pitch_aim = 4096;
static uint8_t        power_aim = 32u, yaw_speed = AG_YAW_SPEED_MIN;
static uint8_t        practice = 0u, ab_btn_wait = 0u, menui = 0u, title_menu_index = 0u;
static uint8_t        g_impact_cooldown = 0u;
static uint8_t        g_cur_music_track = 0xFFu;
static uint8_t        g_hole_celebrate = 0u;

/* Course pack metadata (loaded in SPIRAM_COURSES_BASE) */
static uint8_t        ag_course_index = 0u, ag_course_id = 0u, ag_course_count = 0u;
static uint8_t        ag_num_levels = 18u;
static uint16_t       ag_course_addr = 0u, ag_pack_crc = 0u;
static char           ag_course_name[24];

/* Save & Resume state */
static course_save_data savedata;
static uint16_t       ag_save_sequence = 0u, ag_round_sequence = 0u;
static uint8_t        ag_save_active_slot = 0xFFu, ag_round_active_slot = 0xFFu;
static bool           ag_round_available = false;

/* Shot Guide prediction (18 points in SRAM = 126 B!) */
#define AG_GUIDE_MAX  18u
static AgGuidePoint   g_guide_pts[AG_GUIDE_MAX];
static uint8_t        g_guide_count = 0u;
static bool           ag_preview_enabled = true;
static bool           ag_preview_valid = false;
static bool           ag_predicting = false;
static bool           ag_preview_bounce = false;
typedef struct __attribute__((packed)) {
    dvec3 origin;
    uint16_t angle;
    uint8_t power, course, hole, fast;
} ag_preview_key;
static ag_preview_key ag_preview_key_saved;

/* Online 2P UzeNet v4 state */
static ag_match       ag_online;
static bool           ag_online_active = false;
static bool           ag_online_coproc_up = false;

static SnesPadState   g_pad;

#define AG_AUDIO_PREF_ENABLED  0xA5u
#define AG_AUDIO_PREF_DISABLED 0x5Au
#define MIN_POWER              2u
#define MAX_POWER              128u
#define DEFAULT_PITCH_AIM      4096
#define DIST_AIM               (256u * 9u)
#define DIST_ROLL              (256u * 14u)

/* ==================== Audio & Music Helpers ==================== */
static void ag_load_audio_pref(void) {
    uint8_t v = eeprom_read_byte((const uint8_t *)(uintptr_t)AG_AUDIO_EEPROM_ADDRESS);
    ag_audio_set_enabled(v != AG_AUDIO_PREF_DISABLED);
}

static void ag_toggle_master_audio(void) {
    uint8_t next = ag_audio_enabled() ? 0u : 1u;
    ag_audio_set_enabled(next);
    eeprom_update_byte((uint8_t *)(uintptr_t)AG_AUDIO_EEPROM_ADDRESS,
                       next ? AG_AUDIO_PREF_ENABLED : AG_AUDIO_PREF_DISABLED);
}

static void ag_play_sfx_id(uint8_t sfx_id) {
    if (ag_predicting) return;
    if (sfx_id == AG_AUDIO_SFX_IMPACT) {
        if (g_impact_cooldown != 0u) return;
        g_impact_cooldown = 4u;
    }
    ag_audio_trigger(sfx_id);
}

static void ag_ensure_music(uint8_t track_idx) {
    if (track_idx == g_cur_music_track) return;
    uint8_t n = ag_sd_pack_music_count();
    if (n == 0u) return;
    if (track_idx >= n) track_idx = 0u;
    ag_audio_music_stop();
    uint32_t tlen = 0UL;
    uint8_t  tdiv = 2u;
    if (ag_sd_pack_load_music(track_idx, &tlen, &tdiv)) {
        ag_audio_music_start(tlen, tdiv);
        g_cur_music_track = track_idx;
    }
}

/* ==================== EEPROM Save & Resume Journals (100% Patch-25 Compatible) ==================== */
static const char SAVE_IDENT[8] PROGMEM = { 'A','R','D','U','G','O','L','F' };

static uint16_t ag_crc16(const uint8_t *p, uint16_t n) {
    uint16_t crc = 0xFFFFu;
    while (n--) {
        uint8_t x = (uint8_t)((crc >> 8) ^ *p++);
        x ^= (uint8_t)(x >> 4);
        crc = (uint16_t)((crc << 8) ^ ((uint16_t)x << 12) ^ ((uint16_t)x << 5) ^ (uint16_t)x);
    }
    return crc;
}

static uint16_t ag_course_checksum(const course_save_data *d) {
    return ag_crc16((const uint8_t *)d, (uint16_t)(sizeof(course_save_data) - sizeof(d->checksum)));
}

static bool ag_course_save_valid(const course_save_data *d) {
    for (uint8_t i = 0u; i < 8u; i++) {
        if (d->ident[i] != (char)pgm_read_byte(&SAVE_IDENT[i])) return false;
    }
    return d->checksum == ag_course_checksum(d);
}

static bool ag_seq_newer(uint16_t a, uint16_t b) { return (int16_t)(a - b) > 0; }

static void eeprom_read_blk(uint16_t addr, void *dst, uint16_t n) {
    uint8_t *p = (uint8_t *)dst;
    while (n--) *p++ = eeprom_read_byte((const uint8_t *)(uintptr_t)addr++);
}

static void eeprom_write_blk(uint16_t addr, const void *src, uint16_t n) {
    const uint8_t *p = (const uint8_t *)src;
    while (n--) eeprom_update_byte((uint8_t *)(uintptr_t)addr++, *p++);
}

static void ag_default_save(void) {
    for (uint8_t i = 0u; i < 8u; i++) savedata.ident[i] = (char)pgm_read_byte(&SAVE_IDENT[i]);
    memset(savedata.best_game, 0xFF, sizeof(savedata.best_game));
    memset(savedata.best_holes, 0xFF, sizeof(savedata.best_holes));
    savedata.num_played = 0u;
    savedata.checksum = ag_course_checksum(&savedata);
    ag_save_sequence = 0u;
    ag_save_active_slot = 0xFFu;
}

static bool ag_load_save_slot(uint8_t slot, ag_save_record *rec) {
    uint16_t addr = (uint16_t)(ag_score_address(ag_course_id) + (uint16_t)slot * AG_SAVE_RECORD_SIZE);
    eeprom_read_blk(addr, rec, AG_SAVE_RECORD_SIZE);
    uint16_t crc = ag_crc16((const uint8_t *)rec, (uint16_t)offsetof(ag_save_record, record_crc));
    course_save_data tmp;
    memcpy(&tmp, (const uint8_t *)rec + offsetof(ag_save_record, data), sizeof(tmp));
    return rec->magic == AG_SAVE_RECORD_MAGIC &&
           rec->version == AG_SAVE_RECORD_VERSION &&
           rec->reserved == ag_course_id &&
           rec->record_crc == crc &&
           ag_course_save_valid(&tmp);
}

static void ag_load_scores(void) {
    ag_save_record *rec = (ag_save_record *)g_shared_scratch;
    if (ag_save_active_slot < AG_SAVE_JOURNAL_SLOTS && ag_load_save_slot(ag_save_active_slot, rec)) {
        memcpy(&savedata, (const uint8_t *)rec + offsetof(ag_save_record, data), sizeof(savedata));
        ag_save_sequence = rec->sequence;
        return;
    }
    bool found = false;
    uint16_t best_seq = 0u;
    uint8_t best_slot = 0xFFu;
    for (uint8_t s = 0u; s < AG_SAVE_JOURNAL_SLOTS; s++) {
        if (!ag_load_save_slot(s, rec)) continue;
        if (!found || ag_seq_newer(rec->sequence, best_seq)) {
            memcpy(&savedata, (const uint8_t *)rec + offsetof(ag_save_record, data), sizeof(savedata));
            best_seq = rec->sequence;
            best_slot = s;
            found = true;
        }
    }
    if (found) {
        ag_save_sequence = best_seq;
        ag_save_active_slot = best_slot;
        return;
    }
    if (ag_course_id == 0u) {
        eeprom_read_blk(AG_SCORE_EEPROM_ADDRESS, &savedata, sizeof(savedata));
        if (ag_course_save_valid(&savedata)) {
            ag_save_sequence = 0u;
            ag_save_active_slot = 0xFFu;
            return;
        }
    }
    ag_default_save();
}

static void ag_save_scores(void) {
    savedata.checksum = ag_course_checksum(&savedata);
    if (!ag_course_save_valid(&savedata)) return;
    ag_save_record *rec = (ag_save_record *)g_shared_scratch;
    uint16_t next_seq = (uint16_t)(ag_save_sequence + 1u);
    uint8_t slot = (ag_save_active_slot < AG_SAVE_JOURNAL_SLOTS) ? (uint8_t)(ag_save_active_slot ^ 1u) : 0u;
    uint16_t addr = (uint16_t)(ag_score_address(ag_course_id) + (uint16_t)slot * AG_SAVE_RECORD_SIZE);
    rec->magic = AG_SAVE_RECORD_MAGIC;
    rec->version = AG_SAVE_RECORD_VERSION;
    rec->reserved = ag_course_id;
    rec->sequence = next_seq;
    memcpy((uint8_t *)rec + offsetof(ag_save_record, data), &savedata, sizeof(savedata));
    rec->record_crc = ag_crc16((const uint8_t *)rec, (uint16_t)offsetof(ag_save_record, record_crc));

    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 0u), 0u);
    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 1u), 0u);
    eeprom_write_blk((uint16_t)(addr + 2u), (const uint8_t *)rec + 2u, (uint16_t)(AG_SAVE_RECORD_SIZE - 2u));
    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 0u), (uint8_t)(AG_SAVE_RECORD_MAGIC & 0xFFu));
    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 1u), (uint8_t)(AG_SAVE_RECORD_MAGIC >> 8));
    ag_save_sequence = next_seq;
    ag_save_active_slot = slot;
    if (ag_course_id == 0u) eeprom_write_blk(AG_SCORE_EEPROM_ADDRESS, &savedata, sizeof(savedata));
}

static bool ag_round_load_slot(uint8_t slot, ag_round_record *rec) {
    uint16_t addr = (uint16_t)(ag_round_address(ag_course_id) + (uint16_t)slot * AG_ROUND_RECORD_SIZE);
    eeprom_read_blk(addr, rec, AG_ROUND_RECORD_SIZE);
    uint16_t crc = ag_crc16((const uint8_t *)rec, (uint16_t)offsetof(ag_round_record, record_crc));
    if (rec->magic != AG_ROUND_RECORD_MAGIC || rec->version != AG_ROUND_RECORD_VERSION ||
        rec->reserved != ag_course_id || (rec->flags & (uint8_t)~AG_ROUND_FLAG_ACTIVE) != 0u ||
        rec->record_crc != crc) return false;
    if ((rec->flags & AG_ROUND_FLAG_ACTIVE) && rec->current_hole >= ag_num_levels) return false;
    for (uint8_t i = 0u; i < AG_ROUND_HOLES; i++) if (rec->shots[i] > 99u) return false;
    return true;
}

static bool ag_round_load_newest(ag_round_record *rec) {
    if (ag_round_active_slot < AG_ROUND_JOURNAL_SLOTS && ag_round_load_slot(ag_round_active_slot, rec)) {
        ag_round_sequence = rec->sequence;
        return true;
    }
    ag_round_record cand;
    bool found = false;
    uint16_t best_seq = 0u;
    uint8_t best_slot = 0xFFu;
    for (uint8_t s = 0u; s < AG_ROUND_JOURNAL_SLOTS; s++) {
        if (!ag_round_load_slot(s, &cand)) continue;
        if (!found || ag_seq_newer(cand.sequence, best_seq)) {
            *rec = cand;
            best_seq = cand.sequence;
            best_slot = s;
            found = true;
        }
    }
    if (found) { ag_round_sequence = best_seq; ag_round_active_slot = best_slot; }
    return found;
}

static void ag_round_refresh(void) {
    ag_round_record rec;
    if (!ag_round_load_newest(&rec)) {
        ag_round_sequence = 0u; ag_round_active_slot = 0xFFu; ag_round_available = false;
        return;
    }
    ag_round_available = (rec.flags & AG_ROUND_FLAG_ACTIVE) != 0u;
}

static bool ag_round_resume(uint8_t *hole_out) {
    ag_round_record rec;
    if (!ag_round_load_newest(&rec) || !(rec.flags & AG_ROUND_FLAG_ACTIVE)) {
        ag_round_available = false;
        return false;
    }
    memcpy(shots, rec.shots, sizeof(shots));
    *hole_out = rec.current_hole;
    ag_round_available = true;
    return true;
}

static void ag_round_commit(bool active, uint8_t current_hole) {
    ag_round_record rec;
    uint16_t next_seq = (uint16_t)(ag_round_sequence + 1u);
    uint8_t slot = (ag_round_active_slot < AG_ROUND_JOURNAL_SLOTS) ? (uint8_t)(ag_round_active_slot ^ 1u) : 0u;
    uint16_t addr = (uint16_t)(ag_round_address(ag_course_id) + (uint16_t)slot * AG_ROUND_RECORD_SIZE);
    rec.magic = AG_ROUND_RECORD_MAGIC;
    rec.version = AG_ROUND_RECORD_VERSION;
    rec.flags = active ? AG_ROUND_FLAG_ACTIVE : 0u;
    rec.sequence = next_seq;
    rec.current_hole = active ? current_hole : 0u;
    rec.reserved = ag_course_id;
    if (active) memcpy(rec.shots, shots, sizeof(shots));
    else memset(rec.shots, 0, sizeof(rec.shots));
    rec.record_crc = ag_crc16((const uint8_t *)&rec, (uint16_t)offsetof(ag_round_record, record_crc));

    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 0u), 0u);
    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 1u), 0u);
    eeprom_write_blk((uint16_t)(addr + 2u), (const uint8_t *)&rec + 2u, (uint16_t)(AG_ROUND_RECORD_SIZE - 2u));
    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 0u), (uint8_t)(AG_ROUND_RECORD_MAGIC & 0xFFu));
    eeprom_update_byte((uint8_t *)(uintptr_t)(addr + 1u), (uint8_t)(AG_ROUND_RECORD_MAGIC >> 8));
    ag_round_sequence = next_seq;
    ag_round_active_slot = slot;
    ag_round_available = active;
}

/* ==================== Course Pack Validation & Hole Loading ==================== */
static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }

static uint16_t crc16_ccitt_update(uint16_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint16_t)(*p++) << 8;
        for (uint8_t i = 0u; i < 8u; i++) {
            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ 0x1021u) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static uint8_t ag_validate_courses_in_spiram(void) {
    uint8_t hdr[32];
    spiram_read_block(SPIRAM_COURSES_BASE, hdr, 32u);
    if (memcmp(hdr, "AGPK", 4u) != 0 || hdr[4] != 2u || hdr[5] == 0u || hdr[5] > AG_MAX_COURSES ||
        rd_le16(hdr + 6) != 32u) return 0u;
    uint16_t total = rd_le16(hdr + 8);
    uint16_t expect_crc = rd_le16(hdr + 10);
    ag_course_count = hdr[5];
    ag_pack_crc = expect_crc;

    uint16_t crc = 0xFFFFu;
    uint16_t pos = 0u;
    while (pos < total) {
        uint16_t chunk = (uint16_t)tmin((uint16_t)512u, (uint16_t)(total - pos));
        spiram_read_block(SPIRAM_COURSES_BASE + pos, g_shared_scratch, chunk);
        if (pos == 0u) { g_shared_scratch[10] = 0u; g_shared_scratch[11] = 0u; }
        crc = crc16_ccitt_update(crc, g_shared_scratch, chunk);
        pos = (uint16_t)(pos + chunk);
    }
    if (crc != expect_crc) return 0u;
    return 1u;
}

static uint8_t get_par(uint8_t hole_idx) {
    uint8_t p = 3u;
    spiram_read_block(SPIRAM_COURSES_BASE + (uint32_t)ag_course_addr + 1u + hole_idx, &p, 1u);
    return p;
}

static void ag_select_course(uint8_t idx) {
    uint8_t ent[2];
    ag_course_index = idx;
    spiram_read_block(SPIRAM_COURSES_BASE + 12u + (uint32_t)idx * 2u, ent, 2u);
    ag_course_addr = rd_le16(ent);
    uint8_t chdr[52];
    spiram_read_block(SPIRAM_COURSES_BASE + ag_course_addr, chdr, 52u);
    ag_num_levels = chdr[0];
    ag_course_id  = chdr[19];
    memcpy(ag_course_name, chdr + 20u, sizeof(ag_course_name) - 1u);
    ag_course_name[sizeof(ag_course_name) - 1u] = '\0';
    ag_video_set_palette(ag_course_id != 0u);
    g_cached_level = 0xFFu;
    ag_save_sequence = ag_round_sequence = 0u;
    ag_save_active_slot = ag_round_active_slot = 0xFFu;
    ag_round_refresh();
}

static void ag_load_active_hole(void) {
    if (g_cached_level == leveli) return;
    uint32_t hole_base = SPIRAM_COURSES_BASE + (uint32_t)ag_course_addr + 256u + (uint32_t)leveli * 1024u;
    spiram_read_block(hole_base + HOLE_OFS_EXT, (uint8_t *)&levelext, sizeof(levelext));
    if (levelext.num_verts > LEVEL_MAX_VERTS) levelext.num_verts = LEVEL_MAX_VERTS;
    if (levelext.num_faces > LEVEL_MAX_FACES) levelext.num_faces = LEVEL_MAX_FACES;
    if (levelext.num_boxes > MAX_BOXES)       levelext.num_boxes = MAX_BOXES;

    spiram_read_block(hole_base + HOLE_OFS_VY,  (uint8_t *)g_hole_vy,  levelext.num_verts);
    spiram_read_block(hole_base + HOLE_OFS_VXZ, (uint8_t *)g_hole_vxz, (uint16_t)levelext.num_verts * 2u);

    /* Copy faces + boxes tightly into SPIRAM_HOLE_BASE and precompute static face colors once! */
    g_hole_faces_spi_off = 0u;
    uint16_t face_bytes = (uint16_t)levelext.num_faces * 3u;
    if (face_bytes > 0u) {
        spiram_read_block(hole_base + HOLE_OFS_FACES, g_shared_scratch, face_bytes);
        spiram_write_block(SPIRAM_HOLE_BASE + g_hole_faces_spi_off, g_shared_scratch, face_bytes);
        ag_render3d_precompute_colors(levelext.num_verts, levelext.num_faces,
                                      levelext.pat_faces, g_hole_vy, g_hole_vxz,
                                      g_shared_scratch, g_hole_face_col);
    }
    g_hole_boxes_spi_off = face_bytes;
    uint16_t box_bytes = (uint16_t)levelext.num_boxes * sizeof(phys_box);
    if (box_bytes > 0u) {
        spiram_read_block(hole_base + HOLE_OFS_BOXES, g_shared_scratch, box_bytes);
        spiram_write_block(SPIRAM_HOLE_BASE + g_hole_boxes_spi_off, g_shared_scratch, box_bytes);
    }
    g_cached_level = leveli;
    ag_preview_valid = false;
}

/* ==================== Exact Deterministic Physics Engine ==================== */
static uint16_t phys_steps = 0u;
static uint8_t  phys_stop_steps = 0u;
static const int16_t  MAX_VEL = 256 * 64;
static const int16_t  GRAVITY = 48;
static const uint8_t  RESTITUTION = 192u;
static const uint32_t BALL_RADIUS_SQ = (uint32_t)BALL_RADIUS * (uint32_t)BALL_RADIUS;

static void physics_reset_motion(void) {
    memset(&ball_vel, 0, sizeof(ball_vel));
    memset(&ball_vel_ang, 0, sizeof(ball_vel_ang));
    ag_physics_watchdog_reset(&phys_steps, &phys_stop_steps);
}

static inline uint32_t squ(int16_t x) { return (uint32_t)((int32_t)x * (int32_t)x); }

static uint32_t sqdist_point_aabb(dvec3 size, dvec3 pt) {
    uint32_t d = 0UL;
    if (pt.x < -size.x) d += squ((int16_t)(pt.x + size.x));
    if (pt.x >  size.x) d += squ((int16_t)(pt.x - size.x));
    if (pt.y < -size.y) d += squ((int16_t)(pt.y + size.y));
    if (pt.y >  size.y) d += squ((int16_t)(pt.y - size.y));
    if (pt.z < -size.z) d += squ((int16_t)(pt.z + size.z));
    if (pt.z >  size.z) d += squ((int16_t)(pt.z - size.z));
    return d;
}

static void physics_collision(phys_box b) {
    mat3 m;
    dvec3 pt = {
        (int16_t)(ball.x - b.pos.x * BOX_POS_FACTOR),
        (int16_t)(ball.y - b.pos.y * BOX_POS_FACTOR),
        (int16_t)(ball.z - b.pos.z * BOX_POS_FACTOR)
    };
    if (b.yaw != 0u || b.pitch != 0) {
        rotation_phys(m, b.yaw, b.pitch);
        pt = matvec_t(m, pt);
    }
    dvec3 bsize = {
        (int16_t)(b.size.x * BOX_SIZE_FACTOR),
        (int16_t)(b.size.y * BOX_SIZE_FACTOR),
        (int16_t)(b.size.z * BOX_SIZE_FACTOR)
    };
    if (pt.x < -bsize.x - BALL_RADIUS || pt.x > bsize.x + BALL_RADIUS ||
        pt.y < -bsize.y - BALL_RADIUS || pt.y > bsize.y + BALL_RADIUS ||
        pt.z < -bsize.z - BALL_RADIUS || pt.z > bsize.z + BALL_RADIUS) return;
    if (sqdist_point_aabb(bsize, pt) > BALL_RADIUS_SQ) return;

    dvec3 cpt = {
        tclamp(pt.x, -bsize.x, bsize.x),
        tclamp(pt.y, -bsize.y, bsize.y),
        tclamp(pt.z, -bsize.z, bsize.z)
    };
    dvec3 normal = {
        (int16_t)(pt.x - cpt.x),
        (int16_t)(pt.y - cpt.y),
        (int16_t)(pt.z - cpt.z)
    };
    if ((normal.x | normal.y | normal.z) == 0) return;
    normal = normalized(normal);
    if (b.yaw != 0u || b.pitch != 0) normal = matvec(m, normal);

    int16_t normdot = dot3(ball_vel, normal);
    if (normdot > 0) return;

    if (ag_predicting && normdot < 0 && normal.y > -192 && normal.y < 192) ag_preview_bounce = true;
    if (normdot < -256 * 4) ag_play_sfx_id(AG_AUDIO_SFX_IMPACT);

    dvec3 tangent = {
        (int16_t)(ball_vel.x - mul_f8_s16_s16(normdot, normal.x)),
        (int16_t)(ball_vel.y - mul_f8_s16_s16(normdot, normal.y)),
        (int16_t)(ball_vel.z - mul_f8_s16_s16(normdot, normal.z))
    };
    tangent = normalized(tangent);

    dvec3 cr = cross3(ball_vel_ang, normal);
    dvec3 vp = {
        (int16_t)(ball_vel.x - cr.x / 2),
        (int16_t)(ball_vel.y - cr.y / 2),
        (int16_t)(ball_vel.z - cr.z / 2)
    };

    int16_t t0 = (int16_t)(-dot3(vp, normal));
    int16_t t1 = (int16_t)(-dot3(vp, tangent));
    t0 = (int16_t)(t0 + mul_f8_s16_u8(t0, RESTITUTION));
    t1 = mul_f8_s16_u8(t1, (uint8_t)(256u / 3u));
    dvec3 Jv = {
        (int16_t)(mul_f8_s16_s16(t0, normal.x) + mul_f8_s16_s16(t1, tangent.x)),
        (int16_t)(mul_f8_s16_s16(t0, normal.y) + mul_f8_s16_s16(t1, tangent.y)),
        (int16_t)(mul_f8_s16_s16(t0, normal.z) + mul_f8_s16_s16(t1, tangent.z))
    };

    ball_vel.x = (int16_t)(ball_vel.x + Jv.x);
    ball_vel.y = (int16_t)(ball_vel.y + Jv.y);
    ball_vel.z = (int16_t)(ball_vel.z + Jv.z);

    dvec3 ang = cross3(Jv, normal);
    ball_vel_ang.x = (int16_t)(ball_vel_ang.x + ang.x * 4);
    ball_vel_ang.y = (int16_t)(ball_vel_ang.y + ang.y * 4);
    ball_vel_ang.z = (int16_t)(ball_vel_ang.z + ang.z * 4);
}

static void physics_micro_step(const phys_box *boxes) {
    ball_vel.y = (int16_t)(ball_vel.y - GRAVITY);
    ball_vel.x = tclamp(ball_vel.x, -MAX_VEL, MAX_VEL);
    ball_vel.y = tclamp(ball_vel.y, -MAX_VEL, MAX_VEL);
    ball_vel.z = tclamp(ball_vel.z, -MAX_VEL, MAX_VEL);

    ball.x = (int16_t)(ball.x + (int8_t)((uint16_t)(ball_vel.x + 0x80) >> 8));
    ball.y = (int16_t)(ball.y + (int8_t)((uint16_t)(ball_vel.y + 0x80) >> 8));
    ball.z = (int16_t)(ball.z + (int8_t)((uint16_t)(ball_vel.z + 0x80) >> 8));

    for (uint8_t i = 0u; i < levelext.num_boxes; i++) physics_collision(boxes[i]);

    ball_vel_ang.x = (int16_t)(((int32_t)ball_vel_ang.x * 255L + 0x80L) >> 8);
    ball_vel_ang.y = (int16_t)(((int32_t)ball_vel_ang.y * 255L + 0x80L) >> 8);
    ball_vel_ang.z = (int16_t)(((int32_t)ball_vel_ang.z * 255L + 0x80L) >> 8);
}

static bool physics_finish_step(void) {
    uint16_t mv = (uint16_t)tmax3(tabs(ball_vel.x), tabs(ball_vel.y), tabs(ball_vel.z));
    bool done = ag_physics_watchdog_step(&phys_steps, &phys_stop_steps, mv);
    if (done) physics_reset_motion();
    return done;
}

static bool ball_in_hole(void) {
    dvec3 f = levelext.flag_pos;
    return tabs((int16_t)(f.x - ball.x)) < 256 &&
           tabs((int16_t)(f.y - ball.y)) < 256 &&
           tabs((int16_t)(f.z - ball.z)) < 256;
}

static bool physics_step(void) {
    phys_box *boxes = (phys_box *)g_shared_scratch;
    if (levelext.num_boxes > 0u) {
        spiram_read_block(SPIRAM_HOLE_BASE + g_hole_boxes_spi_off,
                          (uint8_t *)boxes, (uint16_t)levelext.num_boxes * sizeof(phys_box));
    }
    for (uint8_t i = 0u; i < 4u; i++) physics_micro_step(boxes);
    return physics_finish_step();
}

/* ==================== Shot Guide Predictor (Glowing Dots + Bounce Diamonds) ==================== */
static void ag_compute_shot_guide(uint8_t fast_mode) {
    if (state != ST_AIM || !ag_preview_enabled) { g_guide_count = 0u; return; }
    ag_preview_key key = { ball, yaw_aim, power_aim, ag_course_id, leveli, fast_mode };
    if (ag_preview_valid && memcmp(&key, &ag_preview_key_saved, sizeof(key)) == 0) return;

    ag_preview_key_saved = key;
    ag_preview_valid = true;

    /* While actively rotating/adjusting aim, render a zero-cost instant straight
     * trajectory ray so aiming stays locked at full 30 fps; full 160-tick bounce
     * physics automatically fills in the instant the player releases L/R/U/D! */
    if (fast_mode) {
        int16_t vx = mul_f8_s16_u8(fsin16(yaw_aim), power_aim);
        int16_t vz = mul_f8_s16_u8((int16_t)(-fcos16(yaw_aim)), power_aim);
        g_guide_pts[0] = (AgGuidePoint){ ball.x, ball.y, ball.z, 0u };
        g_guide_count = 1u;
        for (uint8_t s = 1u; s <= 7u; s++) {
            int16_t px = (int16_t)(ball.x + (int16_t)(((int32_t)vx * (int32_t)s) >> 4));
            int16_t pz = (int16_t)(ball.z + (int16_t)(((int32_t)vz * (int32_t)s) >> 4));
            g_guide_pts[g_guide_count++] = (AgGuidePoint){ px, ball.y, pz, 0u };
        }
        return;
    }

    phys_box *boxes = (phys_box *)g_shared_scratch;
    if (levelext.num_boxes > 0u) {
        spiram_read_block(SPIRAM_HOLE_BASE + g_hole_boxes_spi_off,
                          (uint8_t *)boxes, (uint16_t)levelext.num_boxes * sizeof(phys_box));
    }

    dvec3 sv_b = ball, sv_v = ball_vel, sv_w = ball_vel_ang;
    uint16_t sv_s = phys_steps; uint8_t sv_sw = phys_stop_steps;

    physics_reset_motion();
    ball_vel.x = mul_f8_s16_u8(fsin16(yaw_aim), power_aim);
    ball_vel.z = mul_f8_s16_u8((int16_t)(-fcos16(yaw_aim)), power_aim);

    g_guide_pts[0] = (AgGuidePoint){ ball.x, ball.y, ball.z, 0u };
    g_guide_count = 1u;
    ag_predicting = true;

    uint16_t max_ticks = fast_mode ? 56u : 160u;
    for (uint16_t tick = 1u; tick <= max_ticks && g_guide_count < AG_GUIDE_MAX; tick++) {
        ag_preview_bounce = false;
        physics_micro_step(boxes);
        bool done = false;
        if ((tick & 3u) == 0u) {
            done = physics_finish_step() || ball_in_hole() || ball.y < -256 * 20;
        }
        if (ag_preview_bounce || (tick & 15u) == 0u || done) {
            g_guide_pts[g_guide_count++] = (AgGuidePoint){
                ball.x, ball.y, ball.z, ag_preview_bounce ? 1u : 0u
            };
        }
        if (done) break;
        if ((tick & 31u) == 0u) ag_audio_pump();
    }

    ag_predicting = false;
    ball = sv_b; ball_vel = sv_v; ball_vel_ang = sv_w;
    phys_steps = sv_s; phys_stop_steps = sv_sw;
}

/* ==================== Camera Controller ==================== */
static int16_t ctrl_cam_dydt[5];

static int16_t ctrl_step(int16_t *dydt, int16_t y, int16_t x, uint8_t speed) {
    int16_t diff = (int16_t)(x - y);
    int16_t d2 = (int16_t)((diff / 4) - *dydt);
    y = (int16_t)(y + mul_f8_s16_u8(*dydt, speed));
    *dydt = (int16_t)(*dydt + mul_f8_s16_u8(d2, speed));
    return y;
}

static void update_camera(dvec3 tcam, uint16_t tyaw, int16_t tpitch, uint8_t move_spd, uint8_t look_spd) {
    cam.x = ctrl_step(&ctrl_cam_dydt[0], cam.x, tcam.x, move_spd);
    cam.y = ctrl_step(&ctrl_cam_dydt[1], cam.y, tcam.y, move_spd);
    cam.z = ctrl_step(&ctrl_cam_dydt[2], cam.z, tcam.z, move_spd);
    yaw   = (uint16_t)ctrl_step(&ctrl_cam_dydt[3], (int16_t)yaw, (int16_t)tyaw, look_spd);
    pitch = ctrl_step(&ctrl_cam_dydt[4], pitch, tpitch, look_spd);
}

static void update_camera_look_at(dvec3 lookat, uint16_t tyaw, int16_t tpitch,
                                  uint16_t dist, uint8_t move_spd, uint8_t look_spd) {
    mat3 m;
    rotation_phys(m, (uint8_t)(-(tyaw >> 8)), (int8_t)(-(uint16_t)(tpitch >> 8)));
    dvec3 dv = matvec(m, (dvec3){ 0, 0, (int16_t)dist });
    dvec3 tcam = {
        (int16_t)(lookat.x + dv.x),
        (int16_t)(lookat.y + dv.y),
        (int16_t)(lookat.z + dv.z)
    };
    update_camera(tcam, tyaw, tpitch, move_spd, look_spd);
}

static uint16_t yaw_to_flag(void) {
    dvec3 f = levelext.flag_pos;
    return (uint16_t)(atan2_i16((int16_t)(f.z - ball.z), (int16_t)(f.x - ball.x)) + 16384);
}

static void update_camera_behind_ball(void) {
    dvec3 ab = { ball.x, (int16_t)(ball.y + 64), ball.z };
    update_camera_look_at(ab, yaw_aim, pitch_aim, DIST_AIM, 64u, 64u);
}

static void update_camera_follow_ball(void) {
    update_camera_look_at(ball, yaw_to_flag(), 6500, DIST_ROLL, 64u, 16u);
}

/* ==================== 3D Viewport + HUD Rendering ==================== */
static void render_3d_viewport(uint32_t fb_base, uint8_t show_guide) {
    if (ag_online_active) {
        if (!ag_online_coproc_up) return;
        if (!ag_net_coproc_idle()) return;
        ag_net_pause_for_coproc();
    }

    AgRenderScene sc;
    sc.cam_x = cam.x; sc.cam_y = cam.y; sc.cam_z = cam.z;
    sc.yaw = yaw; sc.pitch = pitch;
    sc.ball_x = ball.x; sc.ball_y = ball.y; sc.ball_z = ball.z;
    sc.flag_x = levelext.flag_pos.x; sc.flag_y = levelext.flag_pos.y; sc.flag_z = levelext.flag_pos.z;
    sc.ball_in_hole = ball_in_hole() ? 1u : 0u;
    sc.course_id = ag_course_id;
    sc.frame_num = nframe;
    sc.hole_celebrate = g_hole_celebrate;
    sc.num_verts = levelext.num_verts;
    sc.num_faces = levelext.num_faces;
    memcpy(sc.pat_faces, levelext.pat_faces, 5u);
    sc.vy = g_hole_vy;
    sc.vxz = g_hole_vxz;
    sc.faces = 0;
    sc.face_cols = g_hole_face_col;
    sc.faces_spi_off = g_hole_faces_spi_off;
    sc.guide_pts = (show_guide && ag_preview_enabled) ? g_guide_pts : 0;
    sc.guide_count = (show_guide && ag_preview_enabled) ? g_guide_count : 0u;

    if (ag_render3d_frame(&sc, fb_base)) {
        if (g_fb_dirty_both > 0u) g_fb_dirty_both--;
    } else {
        g_fb_dirty_both = 2u;
    }
}

static const char *title_action_pstr(ag_title_action a) {
    switch (a) {
        case AG_TITLE_PLAY:     return PSTR("PLAY COURSE");
        case AG_TITLE_CONTINUE: return PSTR("CONTINUE ROUND");
        case AG_TITLE_PRACTICE: return PSTR("PRACTICE HOLE");
        case AG_TITLE_SCORES:   return PSTR("HIGH SCORES");
        case AG_TITLE_ONLINE:   return PSTR("UZENET 2P ONLINE");
        default:                return PSTR("CONTROLS / HELP");
    }
}

static uint32_t g_hud_sig[2];

static void draw_title_chrome(uint32_t fb) {
    uint8_t slot = (fb == SPIRAM_FB1_BASE) ? 1u : 0u;
    uint32_t sig = 0x10000000UL | ((uint32_t)ag_course_index << 16) |
                   ((uint32_t)title_menu_index << 8) |
                   ((uint32_t)ag_round_available << 4) |
                   ((uint32_t)ag_audio_enabled() << 1) |
                   (uint32_t)ag_audio_music_enabled();
    if (g_fb_dirty_both == 0u && g_hud_sig[slot] == sig) return;
    g_hud_sig[slot] = sig;

    ag_hud_set_target_fb(fb);

    /* Top Bar (y = 0..7): ARDUGOLF  < COURSE > 18H (40 cols) */
    ag_hud_begin_band(COL_WATER_DEEP);
    ag_hud_band_pstr(1u, PSTR("ARDUGOLF"), COL_GOLD, COL_WATER_DEEP);
    ag_hud_band_pstr(11u, PSTR("<"), COL_CYAN, COL_WATER_DEEP);
    uint8_t col = 13u;
    for (uint8_t i = 0u; i < 18u && ag_course_name[i]; i++) {
        ag_hud_band_char(col++, ag_course_name[i], COL_WHITE, COL_WATER_DEEP);
    }
    ag_hud_band_pstr(33u, PSTR(">"), COL_CYAN, COL_WATER_DEEP);
    ag_hud_band_u16(36u, ag_num_levels, 2u, COL_GOLD, COL_WATER_DEEP);
    ag_hud_band_char(38u, 'H', COL_GOLD, COL_WATER_DEEP);
    ag_hud_flush_band(0u);

    /* Bottom Bar 1 (y = 96..103): Active menu selector pill (40 cols) */
    ag_hud_begin_band(COL_GRASS_DARK);
    ag_title_action act = ag_title_action_at_for(ag_round_available, title_menu_index);
    ag_hud_band_pstr(1u, PSTR("U/D:"), COL_GRASS_LIT, COL_GRASS_DARK);
    for (uint8_t bx = 6u; bx <= 31u; bx++) ag_hud_band_char(bx, ' ', COL_WHITE, COL_WATER_DEEP);
    ag_hud_band_pstr(7u, PSTR(">> "), COL_GOLD, COL_WATER_DEEP);
    ag_hud_band_pstr(10u, title_action_pstr(act), COL_WHITE, COL_WATER_DEEP);
    ag_hud_band_pstr(28u, PSTR(" <<"), COL_GOLD, COL_WATER_DEEP);
    ag_hud_band_pstr(34u, PSTR("A:GO"), COL_GRASS_LIT, COL_GRASS_DARK);
    ag_hud_flush_band(HUD_Y_START);

    /* Bottom Bar 2 (y = 104..111): Course / Music / Audio legend (40 cols) */
    ag_hud_begin_band(COL_BLACK);
    ag_hud_band_pstr(1u, PSTR("L/R:CRS"), COL_CYAN, COL_BLACK);
    ag_hud_band_pstr(10u, ag_audio_enabled() ? PSTR("B:SFX+") : PSTR("B:MUTE"),
                     ag_audio_enabled() ? COL_GRASS_LIT : COL_RED, COL_BLACK);
    ag_hud_band_pstr(18u, (ag_audio_enabled() && ag_audio_music_enabled()) ? PSTR("X:MUS+") : PSTR("X:MUS-"),
                     (ag_audio_enabled() && ag_audio_music_enabled()) ? COL_GOLD : COL_HILL, COL_BLACK);
    ag_hud_band_pstr(27u, PSTR("16C 4BPP+MUS"), COL_SKY_HORIZ, COL_BLACK);
    ag_hud_flush_band((uint8_t)(HUD_Y_START + 8u));
}

static uint8_t par_score_color(uint8_t stk, uint8_t par) {
    if (stk == 0u || stk >= 100u) return COL_HILL;
    if (stk == 1u || stk + 2u <= par) return COL_GOLD;      /* HIO / Eagle */
    if (stk + 1u == par)              return COL_CYAN;      /* Birdie */
    if (stk == par)                   return COL_GRASS_LIT; /* Par */
    if (stk == par + 1u)              return COL_WALL_LIT;  /* Bogey */
    return COL_RED;                                         /* Double+ */
}

static void draw_full_scorecard(uint32_t fb, uint8_t is_hiscores) {
    g_hud_sig[(fb == SPIRAM_FB1_BASE) ? 1u : 0u] = 0UL;
    ag_hud_set_target_fb(fb);
    const uint8_t bg    = COL_WATER_DEEP;
    const uint8_t hdrbg = COL_GRASS_DARK;
    const uint8_t rowbg = COL_BLACK;

    if (g_fb_dirty_both > 0u) { ag_hud_fill_lines(0u, VIDEO_H, bg); g_fb_dirty_both--; }

    /* Title Header (y = 4) */
    ag_hud_begin_band(hdrbg);
    ag_hud_band_pstr(1u, is_hiscores ? PSTR("HIGH SCORES") : PSTR("SCORECARD"), COL_GOLD, hdrbg);
    ag_hud_band_str(15u, ag_course_name, COL_WHITE, hdrbg);
    ag_hud_flush_band(4u);

    uint16_t tot_par = 0u, tot_stk = 0u;
    for (uint8_t half = 0u; half < 2u; half++) {
        uint8_t start = (uint8_t)(half * 9u);
        if (start >= ag_num_levels) break;
        uint8_t cnt = (uint8_t)tmin(9u, (uint8_t)(ag_num_levels - start));
        uint8_t y0 = (uint8_t)(16u + half * 32u);

        /* Hole numbers row (cols: label 0..3, 9 holes x 3 cols = 5..31, sum 34..38) */
        ag_hud_begin_band(rowbg);
        ag_hud_band_pstr(1u, PSTR("H#"), COL_CYAN, rowbg);
        for (uint8_t i = 0u; i < cnt; i++) {
            ag_hud_band_u16((uint8_t)(5u + i * 3u), (uint16_t)(start + i + 1u), 2u, COL_WHITE, rowbg);
        }
        ag_hud_band_pstr(34u, half ? PSTR("IN ") : PSTR("OUT"), COL_GOLD, rowbg);
        ag_hud_flush_band(y0);

        /* Par row */
        uint16_t h_par = 0u, h_stk = 0u;
        ag_hud_begin_band(bg);
        ag_hud_band_pstr(1u, PSTR("PAR"), COL_GRASS_LIT, bg);
        for (uint8_t i = 0u; i < cnt; i++) {
            uint8_t p = get_par((uint8_t)(start + i));
            h_par += p;
            ag_hud_band_u16((uint8_t)(6u + i * 3u), p, 1u, COL_GRASS_LIT, bg);
        }
        ag_hud_band_u16(35u, h_par, 2u, COL_GRASS_LIT, bg);
        ag_hud_flush_band((uint8_t)(y0 + 8u));

        /* Strokes row */
        ag_hud_begin_band(rowbg);
        ag_hud_band_pstr(1u, is_hiscores ? PSTR("BST") : PSTR("YOU"), COL_GOLD, rowbg);
        for (uint8_t i = 0u; i < cnt; i++) {
            uint8_t s = shots[start + i];
            uint8_t p = get_par((uint8_t)(start + i));
            if (s > 0u && s < 100u) {
                h_stk += s;
                ag_hud_band_u16((uint8_t)(5u + i * 3u), s, 2u, par_score_color(s, p), rowbg);
            } else {
                ag_hud_band_pstr((uint8_t)(5u + i * 3u), PSTR("--"), COL_HILL, rowbg);
            }
        }
        if (h_stk > 0u) ag_hud_band_u16(35u, h_stk, 2u, COL_WHITE, rowbg);
        else            ag_hud_band_pstr(35u, PSTR("--"), COL_HILL, rowbg);
        ag_hud_flush_band((uint8_t)(y0 + 16u));

        tot_par += h_par;
        tot_stk += h_stk;
    }

    /* Totals (y = 84) */
    ag_hud_begin_band(hdrbg);
    ag_hud_band_pstr(1u, PSTR("TOTAL:"), COL_CYAN, hdrbg);
    if (tot_stk > 0u) ag_hud_band_u16(8u, tot_stk, 2u, COL_WHITE, hdrbg);
    else              ag_hud_band_pstr(8u, PSTR("--"), COL_HILL, hdrbg);
    ag_hud_band_pstr(12u, PSTR("PAR:"), COL_GRASS_LIT, hdrbg);
    ag_hud_band_u16(17u, tot_par, 2u, COL_WHITE, hdrbg);
    if (is_hiscores) {
        ag_hud_band_pstr(23u, PSTR("PLAYED:"), COL_GOLD, hdrbg);
        ag_hud_band_u16(31u, savedata.num_played, 1u, COL_WHITE, hdrbg);
    } else if (ag_online_active) {
        ag_hud_band_pstr(23u, PSTR("PEER:"), COL_GOLD, hdrbg);
        ag_hud_band_u16(29u, ag_online.strokes[ag_net_seat() ^ 1u], 2u, COL_WHITE, hdrbg);
    }
    ag_hud_flush_band(84u);

    /* Footer Prompt (y = 98) */
    ag_hud_begin_band(bg);
    if (is_hiscores) {
        ag_hud_band_pstr(2u, PSTR("L/R: COURSE   B: BACK TO TITLE"), COL_CYAN, bg);
    } else if (ag_online_active) {
        ag_hud_band_pstr(2u, ag_online.local_ready ? PSTR("WAITING FOR PEER READY...") : PSTR("A: NEXT HOLE   ST+SEL: QUIT"),
                         COL_GOLD, bg);
    } else {
        ag_hud_band_pstr(2u, (practice || leveli == ag_num_levels - 1u)
                             ? PSTR("A / B: RETURN TO TITLE")
                             : PSTR("A: NEXT HOLE     B: QUIT TO TITLE"),
                         COL_GOLD, bg);
    }
    ag_hud_flush_band(98u);
}

static void draw_help_screen(uint32_t fb) {
    g_hud_sig[(fb == SPIRAM_FB1_BASE) ? 1u : 0u] = 0UL;
    ag_hud_set_target_fb(fb);
    const uint8_t bg  = COL_WATER_DEEP;
    const uint8_t hdr = COL_GRASS_DARK;
    if (g_fb_dirty_both > 0u) { ag_hud_fill_lines(0u, VIDEO_H, bg); g_fb_dirty_both--; }

    ag_hud_begin_band(hdr);
    ag_hud_band_pstr(2u, PSTR("ARDUGOLF 16-COLOR COPROC - CONTROLS"), COL_GOLD, hdr);
    ag_hud_flush_band(4u);

    static const char H0[] PROGMEM = "D-PAD L/R : AIM SHOT DIRECTION";
    static const char H1[] PROGMEM = "D-PAD U/D : ADJUST SHOT POWER";
    static const char H2[] PROGMEM = "HOLD L / R: FINE PRECISION AIM";
    static const char H3[] PROGMEM = "A BUTTON  : SHOOT / SELECT";
    static const char H4[] PROGMEM = "B / START : PAUSE / OVERVIEW / PITCH";
    static const char H5[] PROGMEM = "Y BUTTON  : SHOT GUIDE ON / OFF";
    static const char H6[] PROGMEM = "X BUTTON  : MUSIC TRACK ON / OFF";
    static const char H7[] PROGMEM = "TITLE L/R : SWITCH CLASSIC / SERENE";
    static const char * const LINES[8] PROGMEM = { H0, H1, H2, H3, H4, H5, H6, H7 };
    for (uint8_t i = 0u; i < 8u; i++) {
        ag_hud_begin_band(bg);
        ag_hud_band_pstr(2u, (const char *)pgm_read_ptr(&LINES[i]), (i & 1u) ? COL_CYAN : COL_WHITE, bg);
        ag_hud_flush_band((uint8_t)(16u + i * 8u));
    }

    ag_hud_begin_band(hdr);
    ag_hud_band_pstr(2u, PSTR("ORIG: TIBERIUSBROWN  PORT: LEE WEBER"), COL_GOLD, hdr);
    ag_hud_flush_band(86u);

    ag_hud_begin_band(bg);
    ag_hud_band_pstr(8u, PSTR("PRESS A / B TO RETURN"), COL_GRASS_LIT, bg);
    ag_hud_flush_band(98u);
}

/* ==================== State Transitions ==================== */
static void reset_ball(void) {
    ball = levelext.ball_pos;
    physics_reset_motion();
    ag_preview_valid = false;
}

static void enter_aim(void) {
    state = ST_AIM;
    ab_btn_wait = 0u;
    yaw_speed = AG_YAW_SPEED_MIN;
    ag_preview_valid = false;
}

static void set_level(uint8_t idx) {
    if (leveli != idx || g_cached_level == 0xFFu) g_cached_level = 0xFFu;
    leveli = idx;
    ag_load_active_hole();
    reset_ball();
    nframe = 0u;
    yaw_level = 0u;
    yaw_aim = yaw_to_flag();
    power_aim = 32u;
    pitch_aim = DEFAULT_PITCH_AIM;
    yaw_speed = AG_YAW_SPEED_MIN;
    g_hole_celebrate = 0u;
    state = ST_LEVEL;
    g_fb_dirty_both = 2u;
}

static void reset_to_title(void) {
    if (ag_online_active) {
        ag_net_close();
        ag_online_active = false;
        if (ag_net_reusable()) {
            /* Warm UM_CANCEL kept PA7 + coproc arena + 5 textures alive! */
            if (!ag_online_coproc_up) {
                ag_coproc_init_online_mux(ag_net_active_ubrr());
            }
        } else {
            /* ESP reset back to AT mode -> re-enter standalone 1.79 Mbaud coproc! */
            ag_online_coproc_up = false;
            ag_coproc_init_standalone();
            ag_coproc_setup_3d_scene();
        }
    }
    set_level(0u);
    memset(shots, 0, sizeof(shots));
    ag_round_refresh();
    uint8_t n = ag_title_item_count_for(ag_round_available);
    if (title_menu_index >= n) title_menu_index = 0u;
    state = ST_TITLE;
    ab_btn_wait = 0u;
    g_fb_dirty_both = 2u;
    ag_ensure_music(AG_TRACK_TITLE);
}

static void ag_launch_shot(uint16_t angle, uint8_t power) {
    yaw_aim = angle;
    power_aim = power;
    prev_ball = ball;
    physics_reset_motion();
    ball_vel.x = mul_f8_s16_u8(fsin16(angle), power);
    ball_vel.z = mul_f8_s16_u8((int16_t)(-fcos16(angle)), power);
    state = ST_ROLLING;
    ag_play_sfx_id(AG_AUDIO_SFX_SHOT);
}

static void ag_online_begin_hole(void) {
    set_level(ag_online.hole);
    for (uint8_t i = 0u; i < 2u; i++) memcpy(ag_online.positions[i], &levelext.ball_pos, sizeof(ball));
    ag_ensure_music(ag_course_id == 0u ? AG_TRACK_CLASSIC : AG_TRACK_SERENE);
    enter_aim();
}

static void ag_online_turn_view(void) {
    if (ag_online.finished == 3u) {
        shots[leveli] = ag_online.strokes[ag_net_seat()];
        ag_online.remote_total += ag_online.strokes[ag_net_seat() ^ 1u];
        state = ST_SCORE;
        ab_btn_wait = 0u;
        g_fb_dirty_both = 2u;
    } else {
        memcpy(&ball, ag_online.positions[ag_online.owner], sizeof(ball));
        physics_reset_motion();
        shots[leveli] = ag_online.strokes[ag_online.owner];
        yaw_aim = yaw_to_flag();
        enter_aim();
    }
}

static void ag_online_tick(void) {
    /* Bring up idle-boundary 0xA5 coprocessor mux once PA7 baud switch settles! */
    if (!ag_online_coproc_up && ag_net_coproc_idle()) {
        ag_net_pause_for_coproc();
        if (ag_coproc_init_online_mux(ag_net_active_ubrr()) && ag_coproc_setup_3d_scene()) {
            ag_online_coproc_up = true;
            g_fb_dirty_both = 2u;
        }
    }

    uint8_t p[AG_MATCH_SIZE];
    if (ag_net_receive(p)) {
        if (!ag_match_accept(&ag_online, p, ag_net_seat())) { ag_net_fail(); return; }
        if (p[2] == AG_MATCH_SHOT) {
            memcpy(&ball, ag_online.positions[ag_online.owner], sizeof(ball));
            shots[leveli] = ag_online.strokes[ag_online.owner];
            ag_launch_shot(ag_match_u16(p + 7), p[9]);
        } else if (p[2] == AG_MATCH_PREVIEW) {
            yaw_aim = ag_match_u16(p + 7);
            power_aim = p[9];
        } else if (p[2] == AG_MATCH_ACK) {
            ag_online_turn_view();
        }
    }
    if (!ag_online.shot_done) return;
    if (ag_online.owner == ag_net_seat() && ag_online.phase == AG_TURN_ROLL) {
        ag_match_message(&ag_online, p, AG_MATCH_SETTLE, ag_net_seat());
        memcpy(p + 7, &ball, 6u);
        p[13] = shots[leveli];
        p[14] = (state == ST_HOLE || shots[leveli] >= AG_MATCH_STROKE_LIMIT) ? 1u : 0u;
        if (ag_net_send(p)) {
            memcpy(ag_online.positions[ag_online.owner], &ball, sizeof(ball));
            ag_online.strokes[ag_online.owner] = p[13];
            if (p[14]) ag_online.finished |= (uint8_t)(1u << ag_online.owner);
            ag_online.phase = AG_TURN_WAIT_ACK;
        }
    } else if (ag_online.owner != ag_net_seat() && ag_online.phase == AG_TURN_APPLY) {
        ag_match_message(&ag_online, p, AG_MATCH_ACK, ag_net_seat());
        if (ag_net_send(p)) {
            ag_match_advance_turn(&ag_online);
            ag_online_turn_view();
        }
    }
}

/* ==================== Frame Update & Render ==================== */
static void draw_ingame_hud(uint32_t fb, uint8_t fine_aim, const char *toast) {
    uint8_t slot = (fb == SPIRAM_FB1_BASE) ? 1u : 0u;
    uint8_t is_my_turn = (!ag_online_active || ag_online.owner == ag_net_seat()) ? 1u : 0u;
    uint8_t stk_disp = (state == ST_HOLE) ? shots[leveli] : (uint8_t)(shots[leveli] + 1u);
    uint8_t peer_stk = ag_online_active ? ag_online.strokes[ag_net_seat() ^ 1u] : 0u;
    uint32_t sig = 0x20000000UL ^ ((uint32_t)ag_course_index << 24) ^
                   ((uint32_t)leveli << 19) ^ ((uint32_t)stk_disp << 12) ^
                   ((uint32_t)power_aim << 4) ^ ((uint32_t)fine_aim << 3) ^
                   ((uint32_t)(ag_preview_enabled ? 1u : 0u) << 2) ^
                   ((uint32_t)ag_audio_music_enabled() << 1) ^
                   (uint32_t)ag_audio_enabled() ^
                   ((uint32_t)is_my_turn << 11) ^ ((uint32_t)peer_stk << 20) ^
                   ((uint32_t)(uintptr_t)toast << 13);
    if (g_fb_dirty_both == 0u && g_hud_sig[slot] == sig) return;
    g_hud_sig[slot] = sig;

    ag_hud_set_target_fb(fb);
    ag_hud_draw_topbar(ag_course_name, (uint8_t)(leveli + 1u), ag_num_levels,
                       get_par(leveli), stk_disp, ag_online_active ? 1u : 0u, is_my_turn, fine_aim);
    ag_hud_draw_bottom(power_aim, fine_aim, ag_preview_enabled ? 1u : 0u,
                       ag_audio_music_enabled(), ag_audio_enabled(),
                       ag_online_active ? 1u : 0u, peer_stk, toast);
}

static void draw_network_lobby(uint32_t fb, uint8_t is_err) {
    uint8_t slot = (fb == SPIRAM_FB1_BASE) ? 1u : 0u;
    const char *st = ag_net_status_text();
    uint16_t sth = 0u;
    if (st) { for (uint8_t i = 0u; st[i] && i < 32u; i++) sth = (uint16_t)(sth * 33u + (uint8_t)st[i]); }
    uint32_t sig = 0x30000000UL ^ ((uint32_t)is_err << 24) ^ ((uint32_t)ag_net_phase() << 20) ^
                   ((uint32_t)ag_online_coproc_up << 19) ^ ((uint32_t)ag_online.local_ready << 18) ^
                   ((uint32_t)ag_net_seat() << 17) ^ ((uint32_t)ag_net_error() << 12) ^
                   ((uint32_t)ag_course_index << 16) ^ sth;
    if (g_fb_dirty_both == 0u && g_hud_sig[slot] == sig) return;
    g_hud_sig[slot] = sig;

    ag_hud_set_target_fb(fb);
    const uint8_t bg  = COL_WATER_DEEP;
    const uint8_t hdr = is_err ? COL_RED : COL_GRASS_DARK;

    if (g_fb_dirty_both > 0u) { ag_hud_fill_lines(0u, VIDEO_H, bg); g_fb_dirty_both--; }
    ag_hud_begin_band(hdr);
    ag_hud_band_pstr(2u, is_err ? PSTR("UZENET CONNECTION ENDED") : PSTR("UZENET 2P ONLINE GOLF"), COL_GOLD, hdr);
    ag_hud_flush_band(8u);

    ag_hud_begin_band(bg);
    ag_hud_band_pstr(2u, PSTR("COURSE:"), COL_CYAN, bg);
    ag_hud_band_str(10u, ag_course_name, COL_WHITE, bg);
    ag_hud_flush_band(24u);

    if (is_err) {
        if (st && st[0]) {
            char line1[24], line2[24];
            uint8_t i = 0u, j = 0u;
            while (st[i] && st[i] != '\n' && i < 23u) { line1[i] = st[i]; i++; }
            line1[i] = '\0';
            if (st[i] == '\n') i++;
            while (st[i] && j < 23u) { line2[j++] = st[i++]; }
            line2[j] = '\0';
            ag_hud_begin_band(bg); ag_hud_band_str(2u, line1, COL_GOLD, bg); ag_hud_flush_band(44u);
            ag_hud_begin_band(bg); ag_hud_band_str(2u, line2, COL_WHITE, bg); ag_hud_flush_band(56u);
        } else {
            ag_hud_begin_band(bg);
            ag_hud_band_pstr(2u, PSTR("ERROR CODE:"), COL_GOLD, bg);
            ag_hud_band_u16(14u, ag_net_error(), 2u, COL_WHITE, bg);
            ag_hud_flush_band(48u);
        }
    } else if (ag_net_phase() != AG_NET_PLAY) {
        ag_hud_begin_band(bg);
        if (st && st[0]) ag_hud_band_str(2u, st, COL_GOLD, bg);
        else             ag_hud_band_pstr(2u, PSTR("CONNECTING / FINDING OPPONENT..."), COL_GOLD, bg);
        ag_hud_flush_band(44u);
        ag_hud_begin_band(bg);
        ag_hud_band_pstr(2u, ag_online_coproc_up ? PSTR("3D COPROC MUX: READY") : PSTR("NEGOTIATING PA7 HIGH-SPEED LINK"),
                         COL_CYAN, bg);
        ag_hud_flush_band(58u);
    } else {
        ag_hud_begin_band(bg);
        ag_hud_band_pstr(2u, ag_net_seat() ? PSTR("MATCH FOUND! YOU ARE PLAYER 2") : PSTR("MATCH FOUND! YOU ARE PLAYER 1"),
                         COL_GRASS_LIT, bg);
        ag_hud_flush_band(44u);
        ag_hud_begin_band(bg);
        ag_hud_band_pstr(2u, ag_online.local_ready ? PSTR("WAITING FOR PEER TO PRESS A...") : PSTR("PRESS A: READY TO PLAY!"),
                         COL_GOLD, bg);
        ag_hud_flush_band(58u);
    }

    ag_hud_begin_band(COL_BLACK);
    ag_hud_band_pstr(2u, PSTR("B: CANCEL / RETURN TO TITLE"), COL_CYAN, COL_BLACK);
    ag_hud_flush_band(92u);
}

static void draw_net_results(uint32_t fb) {
    g_hud_sig[(fb == SPIRAM_FB1_BASE) ? 1u : 0u] = 0UL;
    ag_hud_set_target_fb(fb);
    const uint8_t bg  = COL_WATER_DEEP;
    const uint8_t hdr = COL_GRASS_DARK;
    uint16_t own = 0u, peer = ag_online.remote_total;
    for (uint8_t i = 0u; i < ag_num_levels; i++) own += shots[i];

    if (g_fb_dirty_both > 0u) { ag_hud_fill_lines(0u, VIDEO_H, bg); g_fb_dirty_both--; }
    ag_hud_begin_band(hdr);
    ag_hud_band_pstr(8u, PSTR("UZENET MATCH RESULTS"), COL_GOLD, hdr);
    ag_hud_flush_band(8u);

    ag_hud_begin_band(bg);
    if (own < peer)      ag_hud_band_pstr(10u, PSTR("VICTORY! YOU WIN!"), COL_GOLD, bg);
    else if (own > peer) ag_hud_band_pstr(13u, PSTR("PEER WINS!"), COL_RED, bg);
    else                 ag_hud_band_pstr(14u, PSTR("DRAW GAME!"), COL_CYAN, bg);
    ag_hud_flush_band(28u);

    ag_hud_begin_band(bg);
    ag_hud_band_pstr(8u, PSTR("YOUR STROKES :"), COL_CYAN, bg);
    ag_hud_band_u16(24u, own, 2u, COL_WHITE, bg);
    ag_hud_flush_band(48u);

    ag_hud_begin_band(bg);
    ag_hud_band_pstr(8u, PSTR("PEER STROKES :"), COL_GOLD, bg);
    ag_hud_band_u16(24u, peer, 2u, COL_WHITE, bg);
    ag_hud_flush_band(60u);

    ag_hud_begin_band(hdr);
    ag_hud_band_pstr(9u, PSTR("B: RETURN TO TITLE"), COL_WHITE, hdr);
    ag_hud_flush_band(92u);
}

static void game_tick_and_render(void) {
    uint16_t btns = g_pad.held;
    uint16_t pressed = g_pad.pressed;
    /* Keyboard convenience mapping (arrows, Enter/Space=A, Esc=B, M=X, G=Y) */
    if (g_pad.key == KEY_UP)    { btns |= BTN_UP;    pressed |= BTN_UP; }
    if (g_pad.key == KEY_DOWN)  { btns |= BTN_DOWN;  pressed |= BTN_DOWN; }
    if (g_pad.key == KEY_LEFT)  { btns |= BTN_LEFT;  pressed |= BTN_LEFT; }
    if (g_pad.key == KEY_RIGHT) { btns |= BTN_RIGHT; pressed |= BTN_RIGHT; }
    if (g_pad.key == KEY_ENTER || g_pad.key == ' ') { btns |= BTN_A; pressed |= BTN_A; }
    if (g_pad.key == KEY_ESC)   { btns |= BTN_B; pressed |= BTN_B; }
    if (g_pad.key == 'm' || g_pad.key == 'M') pressed |= BTN_X;
    if (g_pad.key == 'g' || g_pad.key == 'G') pressed |= BTN_Y;

    if (g_impact_cooldown > 0u) g_impact_cooldown--;

    /* Global music toggle on X button */
    if (pressed & BTN_X) {
        ag_audio_music_toggle();
        ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
    }
    if (state == ST_AIM && (pressed & BTN_Y)) {
        ag_preview_enabled = !ag_preview_enabled;
        ag_preview_valid = false;
        ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
    }

    if (ag_online_active) {
        ag_online_tick();
        static uint8_t err_cleared = 0u;
        if (ag_net_phase() == AG_NET_ERROR && state != ST_NET_RESULTS) {
            if (!err_cleared) { g_fb_dirty_both = 2u; err_cleared = 1u; }
            draw_network_lobby(g_back_fb, 1u);
            present_back_buffer();
            if (pressed & BTN_B) { err_cleared = 0u; reset_to_title(); }
            return;
        }
        err_cleared = 0u;
        if ((btns & (BTN_START | BTN_SELECT)) == (BTN_START | BTN_SELECT)) {
            reset_to_title();
            return;
        }
        if (state != ST_NETWORK && state != ST_NET_RESULTS && state != ST_SCORE &&
            ag_online.shot_done && ag_online.phase != AG_TURN_AIM) {
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, PSTR("CONFIRMING SHOT WITH PEER..."));
            present_back_buffer();
            return;
        }
    }

    nframe++;

    if (ag_online_active && state != ST_SCORE && state != ST_NETWORK && state != ST_NET_RESULTS &&
        (ag_online.owner != ag_net_seat() || ag_online.phase != AG_TURN_AIM)) {
        btns = 0u; pressed = 0u;
    }

    switch (state) {
        case ST_TITLE: {
            if (pressed & (BTN_LEFT | BTN_RIGHT)) {
                uint8_t c = ag_course_index;
                if (pressed & BTN_LEFT) c = c ? (uint8_t)(c - 1u) : (uint8_t)(ag_course_count - 1u);
                else c = (uint8_t)((c + 1u) % ag_course_count);
                ag_select_course(c);
                set_level(0u);
                state = ST_TITLE;
                title_menu_index = 0u;
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }
            uint8_t items = ag_title_item_count_for(ag_round_available);
            if (pressed & BTN_UP) {
                title_menu_index = title_menu_index ? (uint8_t)(title_menu_index - 1u) : (uint8_t)(items - 1u);
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }
            if (pressed & BTN_DOWN) {
                title_menu_index = (uint8_t)((title_menu_index + 1u >= items) ? 0u : title_menu_index + 1u);
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }
            if (pressed & BTN_B) {
                ag_toggle_master_audio();
            }
            if (ab_btn_wait < 6u) {
                ab_btn_wait++;
            } else if (pressed & (BTN_A | BTN_START)) {
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_OK);
                ag_title_action act = ag_title_action_at_for(ag_round_available, title_menu_index);
                if (act == AG_TITLE_ONLINE) {
                    /* Exit standalone 1.79M coproc cleanly before entering PA7 UzeNet v4 */
                    if (!g_coproc_info.online_mux) {
                        ag_coproc_exit_standalone();
                        ag_online_coproc_up = false;
                    }
                    ag_match_init(&ag_online, ag_course_id, ag_num_levels);
                    ag_online_active = true;
                    ag_net_begin(AG_NET_COMPAT ^ ((uint32_t)ag_pack_crc << 8) ^ ag_course_id);
                    practice = 0u;
                    state = ST_NETWORK;
                    g_fb_dirty_both = 2u;
                    break;
                } else if (act == AG_TITLE_SCORES) {
                    state = ST_HISCORES;
                    g_fb_dirty_both = 2u;
                    break;
                } else if (act == AG_TITLE_HELP) {
                    state = ST_HELP;
                    ab_btn_wait = 0u;
                    g_fb_dirty_both = 2u;
                    break;
                } else if (act == AG_TITLE_CONTINUE) {
                    uint8_t rh = 0u;
                    if (ag_round_resume(&rh)) {
                        practice = 0u;
                        ag_ensure_music(ag_course_id == 0u ? AG_TRACK_CLASSIC : AG_TRACK_SERENE);
                        set_level(rh);
                    } else {
                        ag_round_refresh();
                        title_menu_index = 0u;
                    }
                } else if (act == AG_TITLE_PRACTICE) {
                    practice = 1u;
                    ag_ensure_music(ag_course_id == 0u ? AG_TRACK_CLASSIC : AG_TRACK_SERENE);
                    set_level(0u);
                } else {
                    practice = 0u;
                    memset(shots, 0, sizeof(shots));
                    ag_round_commit(true, 0u);
                    ag_ensure_music(ag_course_id == 0u ? AG_TRACK_CLASSIC : AG_TRACK_SERENE);
                    set_level(0u);
                }
            }
            /* Orbiting 3D showcase flyover of Hole 1 behind Title Chrome */
            update_camera_look_at((dvec3){ 0, 0, 0 }, yaw_level, 5600, 256u * 26u, 64u, 64u);
            yaw_level += 192u;
            render_3d_viewport(g_back_fb, 0u);
            draw_title_chrome(g_back_fb);
            present_back_buffer();
            break;
        }

        case ST_LEVEL: {
            reset_ball();
            update_camera_look_at((dvec3){ 0, 0, 0 }, yaw_level, 6000, 256u * 28u, 64u, 64u);
            yaw_level += 256u;
            const char *toast = PSTR("FLYOVER - PRESS A OR B TO PLAY");
            if (practice & 1u) {
                if (pressed & BTN_LEFT) {
                    leveli = leveli ? (uint8_t)(leveli - 1u) : (uint8_t)(ag_num_levels - 1u);
                    g_cached_level = 0xFFu; ag_load_active_hole(); reset_ball();
                    ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
                }
                if (pressed & BTN_RIGHT) {
                    leveli = (uint8_t)((leveli + 1u >= ag_num_levels) ? 0u : leveli + 1u);
                    g_cached_level = 0xFFu; ag_load_active_hole(); reset_ball();
                    ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
                }
                if (ab_btn_wait < 6u) ab_btn_wait++;
                else if (pressed & (BTN_A | BTN_START)) { practice = 2u; enter_aim(); }
                if (pressed & BTN_B) reset_to_title();
                toast = PSTR("PRACTICE: L/R HOLE  A:START  B:BACK");
            } else if (nframe >= 180u || (pressed & (BTN_A | BTN_B | BTN_START))) {
                enter_aim();
            }
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, toast);
            present_back_buffer();
            break;
        }

        case ST_AIM: {
            update_camera_behind_ball();
            if (ag_online_active && ag_online.shot_done) btns = 0u;

            bool precision = (btns & (BTN_L | BTN_R)) != 0u;
            yaw_speed = precision ? AG_YAW_SPEED_MIN : ag_step_yaw_speed(yaw_speed, (btns & (BTN_LEFT | BTN_RIGHT)) != 0u);
            uint8_t astep = precision ? AG_YAW_SPEED_FINE : yaw_speed;
            uint8_t pstep = precision ? 1u : 2u;

            if (btns & BTN_LEFT)  yaw_aim -= astep;
            if (btns & BTN_RIGHT) yaw_aim += astep;
            if (btns & BTN_UP)    power_aim = (uint8_t)tmin((uint16_t)power_aim + pstep, MAX_POWER);
            if (btns & BTN_DOWN)  power_aim = (power_aim > (uint8_t)(MIN_POWER + pstep)) ? (uint8_t)(power_aim - pstep) : MIN_POWER;

            uint8_t aiming_now = ((btns & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN)) != 0u) ? 1u : 0u;
            ag_compute_shot_guide(aiming_now);

            if (ab_btn_wait < 6u && !ag_online_active) ab_btn_wait++;
            else if ((pressed & BTN_A) || (ag_online_active && ag_online.shot_done)) {
                if (ag_online_active) {
                    uint8_t p[AG_MATCH_SIZE];
                    ag_match_message(&ag_online, p, AG_MATCH_SHOT, ag_net_seat());
                    ag_match_put16(p + 7, yaw_aim);
                    p[9] = power_aim;
                    if (!ag_net_send(p)) {
                        ag_online.shot_done = 1u;
                        render_3d_viewport(g_back_fb, 1u);
                        draw_ingame_hud(g_back_fb, precision ? 1u : 0u, PSTR("SENDING SHOT..."));
                        present_back_buffer();
                        break;
                    }
                    ag_online.phase = AG_TURN_ROLL;
                    ag_online.shot_done = 0u;
                }
                ag_launch_shot(yaw_aim, power_aim);
            }
            if (ag_online_active && ag_online.owner == ag_net_seat() &&
                ag_online.phase == AG_TURN_AIM && !ag_online.shot_done &&
                (nframe & 7u) == 4u && !ag_net_busy()) {
                uint8_t p[AG_MATCH_SIZE];
                ag_match_message(&ag_online, p, AG_MATCH_PREVIEW, ag_net_seat());
                ag_match_put16(p + 7, yaw_aim); p[9] = power_aim;
                ag_net_send(p);
            }
            if ((pressed & (BTN_B | BTN_START)) && !ag_online_active) {
                state = ST_MENU; menui = 0u;
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }

            render_3d_viewport(g_back_fb, 1u);
            draw_ingame_hud(g_back_fb, precision ? 1u : 0u, 0);
            present_back_buffer();
            break;
        }

        case ST_ROLLING: {
            bool stopped = physics_step();
            ag_roll_result res = ag_classify_roll_result(stopped, ball.y < -256 * 20, ball_in_hole());
            const char *toast = PSTR("BALL IN MOTION...");
            if (res == AG_ROLL_OUT_OF_BOUNDS) {
                ball = prev_ball;
                physics_reset_motion();
                shots[leveli] = (uint8_t)tmin((uint16_t)shots[leveli] + 2u, 99u);
                enter_aim();
                ag_play_sfx_id(AG_AUDIO_SFX_OOB);
                toast = PSTR("OUT OF BOUNDS! (+1 PENALTY)");
            } else if (res == AG_ROLL_IN_HOLE) {
                shots[leveli] = (uint8_t)tmin((uint16_t)shots[leveli] + 1u, 99u);
                state = ST_HOLE;
                yaw_aim = yaw;
                nframe = 0u;
                g_hole_celebrate = 1u;
                ag_play_sfx_id(AG_AUDIO_SFX_HOLE);
            } else if (res == AG_ROLL_STOPPED) {
                yaw_aim = yaw_to_flag();
                shots[leveli] = (uint8_t)tmin((uint16_t)shots[leveli] + 1u, 99u);
                enter_aim();
            }
            if (ag_online_active && res != AG_ROLL_CONTINUE) {
                shots[leveli] = tmin(shots[leveli], AG_MATCH_STROKE_LIMIT);
                ag_online.shot_done = 1u;
            }
            update_camera_follow_ball();
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, toast);
            present_back_buffer();
            break;
        }

        case ST_HOLE: {
            update_camera_look_at(levelext.flag_pos, yaw_aim, 6000, 256u * 20u, 64u, 64u);
            yaw_aim += 256u;
            if (g_hole_celebrate < 45u) g_hole_celebrate++;
            uint8_t s = shots[leveli], par = get_par(leveli);
            const char *msg = PSTR("NICE PUTT! (A/B: SCORECARD)");
            if (s == 1u)           msg = PSTR("*** HOLE IN ONE!! ***");
            else if (s + 2u <= par) msg = PSTR("** EAGLE! AMAZING SHOT! **");
            else if (s + 1u == par) msg = PSTR("* BIRDIE! GREAT HOLE! *");
            else if (s == par)      msg = PSTR("PAR! SOLID PLAY!");
            else if (s == par + 1u) msg = PSTR("BOGEY - PRESS A/B FOR CARD");

            if (nframe >= 150u || (pressed & (BTN_A | BTN_B | BTN_START))) {
                state = ST_SCORE;
                ab_btn_wait = 0u;
                g_hole_celebrate = 0u;
                g_fb_dirty_both = 2u;
            }
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, msg);
            present_back_buffer();
            break;
        }

        case ST_SCORE: {
            if (!practice && ab_btn_wait == 1u) {
                bool need = false;
                ag_load_scores();
                if (shots[leveli] < savedata.best_holes[leveli]) {
                    savedata.best_holes[leveli] = shots[leveli];
                    need = true;
                }
                if (leveli == ag_num_levels - 1u) {
                    need = true;
                    savedata.num_played++;
                    uint16_t ta = 0u, tb = 0u;
                    for (uint8_t i = 0u; i < ag_num_levels; i++) {
                        ta += shots[i]; tb += savedata.best_game[i];
                    }
                    if (ta < tb) memcpy(savedata.best_game, shots, sizeof(shots));
                }
                if (need) ag_save_scores();
            }
            if (!practice && !ag_online_active && ab_btn_wait == 1u) {
                if (leveli == ag_num_levels - 1u) ag_round_commit(false, 0u);
                else ag_round_commit(true, (uint8_t)(leveli + 1u));
            }
            if (ab_btn_wait < 12u) ab_btn_wait++;

            if (ag_online_active) {
                if (!ag_online.local_ready && (pressed & BTN_A)) {
                    uint8_t p[AG_MATCH_SIZE];
                    ag_match_message(&ag_online, p, AG_MATCH_READY, ag_net_seat());
                    if (ag_net_send(p)) ag_online.local_ready = 1u;
                }
                if (ag_match_can_advance(&ag_online)) {
                    ag_match_next(&ag_online);
                    if (ag_online.hole == ag_num_levels) { state = ST_NET_RESULTS; g_fb_dirty_both = 2u; }
                    else ag_online_begin_hole();
                    break;
                }
            } else if (ab_btn_wait >= 10u) {
                if (pressed & (BTN_A | BTN_START)) {
                    ag_play_sfx_id(AG_AUDIO_SFX_MENU_OK);
                    if (practice || leveli == ag_num_levels - 1u) {
                        practice >>= 1;
                        reset_to_title();
                    } else {
                        set_level((uint8_t)(leveli + 1u));
                    }
                    break;
                } else if (pressed & BTN_B) {
                    practice >>= 1;
                    reset_to_title();
                    break;
                }
            }
            draw_full_scorecard(g_back_fb, 0u);
            present_back_buffer();
            break;
        }

        case ST_MENU: {
            update_camera_behind_ball();
            uint8_t n = practice ? 3u : 2u;
            if (pressed & BTN_B) enter_aim();
            if (pressed & (BTN_UP | BTN_LEFT)) {
                menui = menui ? (uint8_t)(menui - 1u) : n;
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }
            if (pressed & (BTN_DOWN | BTN_RIGHT)) {
                menui = (menui >= n) ? 0u : (uint8_t)(menui + 1u);
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }
            if (pressed & (BTN_A | BTN_START)) {
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_OK);
                uint8_t m = menui;
                if (practice) {
                    if (m == 0u) { set_level(leveli); enter_aim(); break; }
                    m--;
                }
                if (m == 0u) { yaw_level = yaw_aim; nframe = 0u; state = ST_OVERVIEW; }
                else if (m == 1u) { state = ST_PITCH; }
                else { reset_to_title(); }
            }
            const char *mtxt = PSTR("MENU: OVERVIEW  [A:OK B:RESUME]");
            uint8_t m = menui;
            if (practice) {
                if (m == 0u) mtxt = PSTR("MENU: >> RESTART HOLE <<  [A/B]");
                else m--;
            }
            if (!practice || menui > 0u) {
                if (m == 0u)      mtxt = PSTR("MENU: >> HOLE OVERVIEW << [A/B]");
                else if (m == 1u) mtxt = PSTR("MENU: >> CAMERA PITCH <<  [A/B]");
                else              mtxt = PSTR("MENU: >> QUIT TO TITLE << [A/B]");
            }
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, mtxt);
            present_back_buffer();
            break;
        }

        case ST_OVERVIEW: {
            update_camera_look_at((dvec3){ 0, 0, 0 }, yaw_level, 6000, 256u * 28u, 64u, 64u);
            yaw_level += 256u;
            if (nframe >= 200u || (pressed & (BTN_A | BTN_B))) enter_aim();
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, PSTR("HOLE OVERVIEW - PRESS A/B TO AIM"));
            present_back_buffer();
            break;
        }

        case ST_PITCH: {
            update_camera_behind_ball();
            if (btns & BTN_UP)   pitch_aim -= 64;
            if (btns & BTN_DOWN) pitch_aim += 64;
            pitch_aim = tclamp(pitch_aim, 0, 256 * 32);
            if (pressed & (BTN_A | BTN_B)) enter_aim();
            render_3d_viewport(g_back_fb, 0u);
            draw_ingame_hud(g_back_fb, 0u, PSTR("CAMERA PITCH: UP/DN  A/B: DONE"));
            present_back_buffer();
            break;
        }

        case ST_HISCORES: {
            if (pressed & (BTN_LEFT | BTN_RIGHT)) {
                uint8_t c = ag_course_index;
                if (pressed & BTN_LEFT) c = c ? (uint8_t)(c - 1u) : (uint8_t)(ag_course_count - 1u);
                else c = (uint8_t)((c + 1u) % ag_course_count);
                ag_select_course(c);
                g_fb_dirty_both = 2u;
                ag_play_sfx_id(AG_AUDIO_SFX_MENU_MOVE);
            }
            ag_load_scores();
            for (uint8_t i = 0u; i < 18u; i++) {
                uint8_t v = savedata.best_game[i];
                shots[i] = (v < 100u) ? v : 0u;
            }
            draw_full_scorecard(g_back_fb, 1u);
            present_back_buffer();
            if (pressed & (BTN_B | BTN_A | BTN_START)) { g_fb_dirty_both = 2u; reset_to_title(); }
            break;
        }

        case ST_HELP: {
            draw_help_screen(g_back_fb);
            present_back_buffer();
            if (ab_btn_wait < 6u) ab_btn_wait++;
            else if (pressed & (BTN_A | BTN_B | BTN_START)) reset_to_title();
            break;
        }

        case ST_NETWORK: {
            static uint8_t prev_nphase = 0xFFu;
            if (ag_net_phase() != prev_nphase) { prev_nphase = ag_net_phase(); g_fb_dirty_both = 2u; }
            if (ag_net_phase() == AG_NET_PLAY) {
                if (!ag_online.local_ready && (pressed & BTN_A)) {
                    uint8_t p[AG_MATCH_SIZE];
                    ag_match_message(&ag_online, p, AG_MATCH_READY, ag_net_seat());
                    if (ag_net_send(p)) ag_online.local_ready = 1u;
                }
                if (ag_match_can_advance(&ag_online)) {
                    ag_match_next(&ag_online);
                    memset(shots, 0, sizeof(shots));
                    ag_online_begin_hole();
                    break;
                }
            }
            draw_network_lobby(g_back_fb, 0u);
            present_back_buffer();
            if (pressed & BTN_B) reset_to_title();
            break;
        }

        case ST_NET_RESULTS: {
            draw_net_results(g_back_fb);
            present_back_buffer();
            if ((pressed & BTN_B) && !ag_net_busy()) reset_to_title();
            break;
        }
    }
}

/* ==================== Hardware Init & Main Loop ==================== */
static void hardware_init(void) {
    VIDEO_DDR  = 0xFFu;
    VIDEO_PORT = 0x00u;

    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128u;

    spiram_init();
    snes_pad_init();
    ag_audio_init();
    ag_video_set_palette(0u);

    spiram_fill_4bpp(SPIRAM_FB0_BASE, 0u, VIDEO_H, COL_WATER_DEEP);
    spiram_fill_4bpp(SPIRAM_FB1_BASE, 0u, VIDEO_H, COL_WATER_DEEP);

    g_video_spi_enable = 1u;
    TCCR1A = 0u;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_PER_LINE - 1u;
    TCNT1  = 0u;
    TIMSK1 = (1 << OCIE1A);
    sei();
}

int main(void) {
    hardware_init();
    ag_load_audio_pref();

    ag_hud_set_target_fb(0xFFFFFFFFUL);
    ag_hud_draw_banner_screen(PSTR("ARDUGOLF 16-COLOR COPROC EDITION"),
                              PSTR("LOADING ARDUGOLF.DAT FROM SD..."),
                              PSTR("COURSES + 3 IMA ADPCM TRACKS"),
                              COL_GRASS_DARK);

    uint8_t sd_ok  = ag_sd_pack_init();
    uint8_t crs_ok = sd_ok ? ag_validate_courses_in_spiram() : 0u;

    ag_hud_draw_banner_screen(PSTR("ARDUGOLF 16-COLOR COPROC EDITION"),
                              crs_ok ? PSTR("INITIALIZING ESP8266 3D COPROC...")
                                     : PSTR("SD CARD / ARDUGOLF.DAT ERROR!"),
                              crs_ok ? PSTR("160X88 4BPP RLE + IMA ADPCM")
                                     : PSTR("COPY ARDUGOLF.UZE TO SD ROOT"),
                              crs_ok ? COL_GRASS_DARK : COL_RED);

    uint8_t coproc_ok = crs_ok ? ag_coproc_init_standalone() : 0u;
    uint8_t scene_ok  = coproc_ok ? ag_coproc_setup_3d_scene() : 0u;

    if (!sd_ok || !crs_ok || !scene_ok) {
        ag_hud_draw_banner_screen(PSTR("ARDUGOLF STARTUP ERROR"),
                                  !sd_ok ? PSTR("ARDUGOLF.DAT / SD NOT FOUND")
                                         : !crs_ok ? PSTR("COURSE PACK CRC INVALID")
                                                   : PSTR("ESP8266 COPROC NOT DETECTED"),
                                  PSTR("CHECK SD CARD & COPROC FIRMWARE"),
                                  COL_RED);
        for (;;) ag_wait_vblank();
    }

    ag_select_course(0u);
    reset_to_title();

    /* Pace deterministic ArduGolf gameplay at up to 30 Hz (every 2 VBLANKs) while
     * pumping audio & UzeNet v4 PA7 continuously during idle VBLANKs! */
    uint16_t last_frame_vb = ag_vblank_counter();
    for (;;) {
        if (ag_online_active) ag_net_poll();
        ag_audio_music_refill();
        ag_audio_pump();

        uint16_t now_vb = ag_vblank_counter();
        if ((uint16_t)(now_vb - last_frame_vb) < 2u) {
            ag_wait_vblank();
            continue;
        }
        last_frame_vb = now_vb;

        snes_pad_poll(&g_pad);
        game_tick_and_render();
    }
    return 0;
}

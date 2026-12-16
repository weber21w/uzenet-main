#ifndef ARDUGOLF_H
#define ARDUGOLF_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include "data/ArduGolfSaveFormat.h"
#include "data/ArduGolfResumeFormat.h"

#include <uzebox.h>
#include <sdBase.h>
#include <spiram.h>
#include <avr/pgmspace.h>

#ifndef PSTR
#define PSTR(str_) (str_)
#endif

#ifndef memcpy_P
#define memcpy_P memcpy
#endif

#ifndef BTN_UP
/* Standard Uzebox SNES joypad bit layout. */
#define BTN_SR     0x0800u
#define BTN_SL     0x0400u
#define BTN_X      0x0200u
#define BTN_A      0x0100u
#define BTN_RIGHT  0x0080u
#define BTN_LEFT   0x0040u
#define BTN_DOWN   0x0020u
#define BTN_UP     0x0010u
#define BTN_START  0x0008u
#define BTN_SELECT 0x0004u
#define BTN_Y      0x0002u
#define BTN_B      0x0001u
#endif

#ifndef pgm_read_word
#define pgm_read_word(addr) (*(const u16 *)(addr))
#endif

#ifndef pgm_read_ptr
#define pgm_read_ptr(addr) (*(const void * const *)(addr))
#endif

#ifndef static_assert
#define static_assert _Static_assert
#endif

#ifdef __GNUC__
#define FORCEINLINE __attribute__((always_inline)) inline
#define NOINLINE __attribute__((noinline))
#define CONST_FUNC __attribute__((const))
#else
#define FORCEINLINE inline
#define NOINLINE
#define CONST_FUNC
#endif

#define ARDUGOLF_FX 0
#define ARDUGOLF_SPIRAM_COURSES 1
#ifndef USE_AVR_INLINE_ASM
#define USE_AVR_INLINE_ASM 0
#endif
#define AVOID_FMULSU 1
#define BALL_XRAY 1
#define SHORTENED_AUDIO_GRAPHIC 1
#define OPT_SPEED_DIV_FRAC_S 0

#define FBW 128
#define FBH 64
#define FBR (FBH / 8)
#define FB_FRAC_BITS 3
#define FB_FRAC_COEF (1 << FB_FRAC_BITS)
#define FB_FRAC_MASK (FB_FRAC_COEF - 1)
#define BUF_BYTES (FBW * FBH / 8)

#define myassert assert
#define pgmptr(p) ((__typeof__(*(p)))pgm_read_ptr((const void *)(p)))

#define tswap(a,b) do { __typeof__(a) _tmp = (a); (a) = (b); (b) = _tmp; } while(0)
#define tmin(a,b) ((a) < (b) ? (a) : (b))
#define tmax(a,b) ((a) < (b) ? (b) : (a))
#define tmin3(a,b,c) tmin(tmin((a),(b)),(c))
#define tmax3(a,b,c) tmax(tmax((a),(b)),(c))
#define tclamp(x,a,b) tmin(tmax((x),(a)),(b))
#define tabs(x) ((x) < 0 ? -(x) : (x))

#define BALL_RADIUS ((s16)(256 * 0.5))
#define FLAG_RADIUS ((s16)(256 * 1.0))

#define BOX_SIZE_FACTOR 16
#define BOX_POS_FACTOR 64
#define MAX_BOXES 32
#define MAX_VERTS 100
#define MAX_FACES 100
#define LEVEL_MAX_VERTS (MAX_VERTS - 8)
#define LEVEL_MAX_FACES (MAX_FACES - 4)

#define GRAPHIC_OVERWRITE 0
#define GRAPHIC_SET 1
#define GRAPHIC_CLEAR 2

static FORCEINLINE s16 fmuls(s8 x, s8 y)
{
#if defined(__AVR__) && !defined(__clang__)
	return __builtin_avr_fmuls(x, y);
#else
	return (s16)((s16)x * (s16)y) << 1;
#endif
}

static FORCEINLINE s8 fmuls8(s8 x, s8 y)
{
#if defined(__AVR__) && !defined(__clang__)
	return (s8)(((u16)__builtin_avr_fmuls(x, y)) >> 8);
#else
	return (s8)(((s16)x * (s16)y) >> 7);
#endif
}

typedef s32 int24_t;
typedef u32 uint24_t;
typedef s32 s24;
typedef u32 u24;

typedef struct { s8 x, y; } vec2;
typedef struct { s16 x, y; } dvec2;
typedef struct { s8 x, y, z; } vec3;
typedef struct { u8 x, y, z; } uvec3;
typedef struct { s16 x, y, z; } dvec3;
typedef s8 mat3[9];
typedef s16 dmat3[9];

typedef struct __attribute__((packed))
{
	uvec3 size;
	vec3 pos;
	u8 yaw;
	s8 pitch;
} phys_box;

typedef struct __attribute__((packed))
{
	u8 num_verts;
	u8 pat_faces[5];
	u8 num_faces;
	u8 num_boxes;
	dvec3 ball_pos;
	dvec3 flag_pos;
	u8 par;
} level_info_ext;

typedef struct
{
	const s8 *verts;
	const u8 *faces;
	const phys_box *boxes;
	level_info_ext ext;
} level_info;

typedef struct { u8 i0, i1, i2, pt; } face;

typedef enum
{
    AG_SFX_SHOT,
    AG_SFX_IMPACT,
    AG_SFX_OUT_OF_BOUNDS,
    AG_SFX_HOLE,
} ag_sfx_id;

typedef enum
{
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
	ST_FX_COURSE,
} st;

extern u8 * const buf;

extern st state;
extern u8 nframe;
extern u16 yaw_aim;
extern u8 power_aim;
extern u8 shots[18];
extern u8 leveli;
extern level_info_ext levelext;

extern dvec3 ball;
extern dvec3 ball_vel;
extern dvec3 ball_vel_ang;

extern dvec3 cam;
extern u16 yaw;
extern s16 pitch;

extern face fs[MAX_FACES];
extern u8 forder[MAX_FACES];
extern dvec2 vs[MAX_VERTS];
static_assert(sizeof(course_save_data) <= sizeof(vs), "savedata overlay must fit in vs");
#define savedata (*(course_save_data*)&vs[0])

typedef struct __attribute__((packed))
{
	s8   vy[MAX_VERTS * 1];
	u8   vdist_start[8 * 2];
	s8   vxz[MAX_VERTS * 2];
	u8   fdist_start[4 * 2];
	u8   faces[MAX_FACES * 3];
	phys_box boxes[MAX_BOXES];
	level_info_ext ext;
} fx_level_info;

#define SIZEOF_FX_LEVEL_INFO ((size_t)sizeof(fx_level_info))
static_assert(sizeof(phys_box) == 8, "SPI course phys_box layout changed");
static_assert(sizeof(level_info_ext) == 21, "SPI course level_info_ext layout changed");
static_assert(SIZEOF_FX_LEVEL_INFO == 901, "SPI course hole layout changed");
static_assert(SIZEOF_FX_LEVEL_INFO <= BUF_BYTES, "fx_level_info must fit in framebuffer");
#define fxlevel (*(fx_level_info*)&buf[0])

#define buf_vy    ((s8  *)(&buf[offsetof(fx_level_info, vy)]))
#define buf_vxz   ((s8  *)(&buf[offsetof(fx_level_info, vxz)]))
#define buf_vdist ((u16 *)(&buf[offsetof(fx_level_info, vdist_start)]))
#define buf_faces ((u8  *)(&buf[offsetof(fx_level_info, faces)]))
#define buf_fdist ((u16 *)(&buf[offsetof(fx_level_info, fdist_start)]))
#define buf_clip  ((u8 *)(&buf[offsetof(fx_level_info, faces) + 2 * MAX_FACES]))
#define buf_boxes ((phys_box*)(&buf[offsetof(fx_level_info, boxes)]))
#define buf_tvz   ((s16 *)(buf_boxes))
#define buf_vy2   ((u16 *)(&buf[BUF_BYTES - sizeof(u16) * MAX_VERTS]))

static_assert(offsetof(fx_level_info, boxes) + sizeof(s16) * MAX_VERTS <= BUF_BYTES,
	"buf_tvz must fit in framebuffer");
static_assert(offsetof(fx_level_info, boxes) + sizeof(s16) * MAX_VERTS <=
    BUF_BYTES - sizeof(u16) * MAX_VERTS, "renderer depth/vertical-distance scratch overlaps");

static FORCEINLINE s16 div_frac_s(s16 x)
{
#if defined(__AVR__) && USE_AVR_INLINE_ASM && FB_FRAC_BITS == 3
    asm volatile(
        "asr %B0\n\tror %A0\n\t"
        "asr %B0\n\tror %A0\n\t"
        "asr %B0\n\tror %A0"
        : "+r" (x) : : "cc");
    return x;
#else
	return x >> FB_FRAC_BITS;
#endif
}

static FORCEINLINE s8 hibyte(s16 x)
{
	return (s8)(((u16)x) >> 8);
}

void ClearVram(void);
void ClearDisplayBuffer(void);
void ArduboyDisplay(void);

u16 time_ms(void);
u16 poll_btns(void);
void ag_play_sfx(ag_sfx_id effect);
void save_audio_on_off(void);
void toggle_audio(void);
bool audio_enabled(void);

void AGInit(void);
void AGFrame(void);
void AGSetButtons(u16 btns);

void game_setup(void);
void game_loop(void);

bool ball_in_hole(void);
void set_level(u8 index);
void move_forward(s16 amount);
void move_right(s16 amount);
void move_up(s16 amount);
void look_up(s16 amount);
void look_right(s16 amount);
void load_level_from_spiram(void);
void reset_forder(uint8_t nf);

bool physics_step(void);

u16 yaw_to_flag(void);
void update_camera(dvec3 tcam, u16 tyaw, s16 tpitch, u8 move_speed, u8 look_speed);
void update_camera_look_at(dvec3 tlookat, u16 tyaw, s16 tpitch, u16 dist, u8 move_speed, u8 look_speed);
void update_camera_look_at_fastangle(dvec3 tlookat, u16 tyaw, s16 tpitch, u16 dist, u8 move_speed, u8 look_speed);
void update_camera_follow_ball(u16 dist, u8 move_speed, u8 look_speed);
void update_camera_reset_velocities(void);

s16 interp(s16 a, s16 b, s16 c, s16 x, s16 z);
void set_pixel(u8 x, u8 y);
void inv_pixel(u8 x, u8 y);
void clear_pixel(u8 x, u8 y);
void draw_tri(dvec2 v0, dvec2 v1, dvec2 v2, u8 pati);
void draw_ball_filled(dvec2 c, u16 r, u16 pat);
void draw_ball_outline(dvec2 c, u16 r);

void clear_buf(void);
u8 render_scene(void);
u8 render_scene_persp(void);
u8 render_scene_ortho(int zoom);
dvec3 transform_point(dvec3 dv, bool ortho, int ortho_zoom);

s8 fsin(u8 angle) CONST_FUNC;
s8 fcos(u8 angle) CONST_FUNC;
s16 fsin16(u16 angle);
s16 fcos16(u16 angle);
s16 atan2_i16(s16 y, s16 x);

void rotation(mat3 m, u8 yaw, s8 pitch);
void rotation16(dmat3 m, u16 yaw, s16 pitch);
void rotation_phys(mat3 m, u8 yaw, s8 pitch);
dvec3 matvec_m3_v3(const mat3 m, vec3 v);
dvec3 matvec_t_m3_v3(const mat3 m, vec3 v);
dvec3 matvec_m3_dv3(const mat3 m, dvec3 v);
dvec3 matvec_t_m3_dv3(const mat3 m, dvec3 v);
dvec3 matvec_dm3_dv3(const dmat3 m, dvec3 v);
dvec3 normalized(dvec3 v);
s16 dot(dvec3 a, dvec3 b);

u16 inv8(u8 x) CONST_FUNC;
u16 inv16(u16 x) CONST_FUNC;

s16 mul_f7_s16(s16 a, s8 b);
s16 mul_f8_s16_u8(s16 a, u8 b);
s16 mul_f8_s16_u16(s16 a, u16 b);
s16 mul_f8_s16_s16(s16 a, s16 b);
u16 mul_f8_u16_u8(u16 a, u8 b);
u16 mul_f8_u16_u16(u16 a, u16 b);
s16 mul_f15_s16(s16 a, s16 b);
s16 mul_f16_s16(s16 a, s16 b);

#define mul_f8_s16(a,b) _Generic((b), \
	u8: mul_f8_s16_u8, \
	u16: mul_f8_s16_u16, \
	s16: mul_f8_s16_s16, \
	default: mul_f8_s16_s16)((a),(b))

#define matvec(m,v) _Generic((v), \
	vec3: matvec_m3_v3, \
	dvec3: _Generic(&(m), \
		dmat3 *: matvec_dm3_dv3, \
		const dmat3 *: matvec_dm3_dv3, \
		default: matvec_m3_dv3) \
)((m),(v))

#define matvec_t(m,v) _Generic((v), \
	vec3: matvec_t_m3_v3, \
	dvec3: matvec_t_m3_dv3 \
)((m),(v))

void draw_graphic(const u8 *p, u8 r, u8 c, u8 h, u8 w, u8 op);
void set_number(u8 n, u8 r, u8 c);
void set_number2(u8 n, u8 r, u8 c);
void set_number3(u16 n, u8 r, u8 c);

extern const u8 GFX_INFO_BAR[];
extern const u8 GFX_BES[];
extern const u8 GFX_POWER[];
extern const u8 GFX_TITLE[];
extern const u8 GFX_TITLE_MENU[];
extern const u8 GFX_NEXT[];
extern const u8 GFX_QUIT[];
extern const u8 GFX_MENU[];
extern const u8 GFX_ARROW[];
extern const u8 GFX_HIO[];
extern const u8 GFX_AUDIO[];
extern const u8 GFX_ARROWS_H[];
extern const u8 GFX_ARROWS_V[];

void load(void);
void save(void);
u16 checksum(void);

u8 draw_char(u8 x, u8 y, char c);
void draw_text(u8 x, u8 y, const char *p);
void draw_text_nonprog(u8 x, u8 y, const char *p);
u8 char_width(char c);
u8 text_width(const char *p);
u8 text_width_nonprog(const char *p);


#include "ArduGolf.inc"

#endif

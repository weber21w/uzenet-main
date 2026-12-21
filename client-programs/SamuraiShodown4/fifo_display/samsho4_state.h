#ifndef SAMSHO4_STATE_H
#define SAMSHO4_STATE_H

typedef struct {uint8_t type;int8_t left,right,bottom,top;} Ss4Box;
typedef struct __attribute__((packed)) {
    uint8_t duration;
    uint16_t pose;
    uint8_t height;
    int8_t dx;
    uint8_t count;
    Ss4Box box[7];
} Ss4Frame;
typedef char Ss4FrameSize[sizeof(Ss4Frame)==41?1:-1];

typedef struct {
    Ss4Frame frame;
    uint32_t next;
    uint8_t clip,left,remaining,freeze,fraction,sound_delay,tap,motion;
} Ss4Playback;
#if defined(__AVR__) && SS4_ASM
/* Shared with the assembly routines in ss4_asm.S. */
Ss4Playback ss4[2];
#else
static Ss4Playback ss4[2];
#endif
/* A fighter's own cue request awaiting its sound_delay (kept out of Ss4Playback, whose layout tests read). */
static uint8_t ss4_cue[2];
#if defined(__AVR__) && SS4_ASM
uint16_t ss4_rage[2],ss4_rage_left[2];
#else
static uint16_t ss4_rage[2],ss4_rage_left[2];
#endif
/* game.dizzy_threshold flags; EXPLODED lasts the match. */
enum {SS4_UNARMED=1,SS4_DROPPED=2,SS4_DISCARD_PATH=4,SS4_WEAPON_LEFT=8,SS4_WEAPON_FRACTION=16,SS4_CATCH_PATH=64,SS4_EXPLODED=128};
#if defined(__AVR__) && SS4_ASM
uint8_t ss4_issen; /* Damage of the Issen in progress. */
#else
static uint8_t ss4_issen; /* Damage of the Issen in progress. */
#endif
#if defined(__AVR__) && SS4_ASM
uint8_t ss4_counter_index;
#else
static uint8_t ss4_counter_index;
#endif

#endif

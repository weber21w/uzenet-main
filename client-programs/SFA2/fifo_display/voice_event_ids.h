/* Shared numeric voice/contact IDs for C or assembly.
 * Each fighter resolves these slots through its own SPI lookup row. The
 * alternate super startup also replaces the charge tail; the finishing
 * syllable remains a separate animation/contact cue. */
#ifndef SFA2_VOICE_EVENT_IDS_H
#define SFA2_VOICE_EVENT_IDS_H
#define VOICE_FIREBALL 0
#define VOICE_UPPERCUT 1
#define VOICE_TATSU 2
#define VOICE_DEFEAT 3
#define VOICE_HIT1 4
#define VOICE_HIT2 5
#define VOICE_HIT3 6
#define VOICE_THROW_ESCAPE 7
#define VOICE_SUPER 8
#define VOICE_SELECTION 9
#define VOICE_INTRO 10
#define VOICE_VICTORY 11
#define VOICE_VICTORY2 12
#define VOICE_TAUNT 13
#define VOICE_THROW 14
#define VOICE_CRUSHER 15
#define VOICE_RAGING 16
#define VOICE_TELEPORT 17
#define VOICE_ATOMIC 18
#define VOICE_BUSTER 19
#define VOICE_ATOMIC_FINISH 20
/* Sakura's Haru/Midare startup and later finishing call use distinct clips. */
#define VOICE_SUPER_ALT 21
#define VOICE_SUPER_FINISH 22
#define VOICE_COUNT 23
#define VOICE_NONE 255
#define SFX_NONE 0
#define SFX_HIT_LIGHT 1
#define SFX_HIT_MED 2
#define SFX_HIT_HARD 3
#define SFX_HIT_HARD2 4
#define SFX_BLOCK_LIGHT 5
#define SFX_BLOCK_MED 6
#define SFX_BLOCK_HARD 7
#define SFX_DIZZY 8
#define SFX_SUPER_CHARGE 9
#define SFX_SUPER_KO 10
#define SFX_LAND 11
#define SFX_SPARK 128
#endif

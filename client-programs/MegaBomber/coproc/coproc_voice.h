/* Live UzeNet Voice Chat + Port 2 UzeMic driver for MegaBomber Coprocessor. */
#ifndef MEGABOMBER_COPROC_VOICE_H
#define MEGABOMBER_COPROC_VOICE_H

#include <stdint.h>
#include "coproc_link.h"

/* Extra P1 buttons captured in input.h without changing 8-bit gameplay pad:
 *   bit 0: L or R held (Push-to-Talk)
 *   bit 1: SELECT held (release cycles voice mode; SELECT+DPAD sends quick-chat)
 *   bit 2: Y held (Extras / Replay shortcut)
 *   bits 4..7: P1 D-Pad (BTN_UP/DOWN/LEFT/RIGHT)
 */
#define MB_P1_EXTRA_PTT    (1u << 0)
#define MB_P1_EXTRA_SELECT (1u << 1)
#define MB_P1_EXTRA_Y      (1u << 2)
extern uint8_t mb_p1_extra;
extern uint8_t mb_select_emote_used;

/* Probe Port 2 for UzeMic (0x4D) and configure 3,933 Hz IMA-ADPCM4. */
void MbCoprocMicProbe(void);
extern uint8_t mb_cp_voice_open;
extern uint8_t mb_cp_voice_talkers;
static inline uint8_t MbCoprocMicPresent(void)   { return (uint8_t)((mb_cp_flags & MB_CP_FLAG_MIC_PRESENT) != 0u); }
static inline uint8_t MbCoprocVoiceActive(void)  { return mb_cp_voice_open; }
static inline uint8_t MbCoprocVoiceMode(void)    { return (uint8_t)((mb_cp_flags >> MB_CP_VOICE_MODE_SHIFT) & 3u); }
static inline uint8_t MbCoprocVoiceTalkers(void) { return mb_cp_voice_talkers; }
static inline uint8_t MbCoprocVoiceVu(void)      { return 0u; }

/* Open/close/restore UzeNet multiplayer voice session on ESP coprocessor. */
void MbCoprocVoiceOpen(uint8_t local_seat);
void MbCoprocVoiceRestore(void);
void MbCoprocVoiceClose(void);

/* Per-frame VBlank pump: reads UzeMic, exchanges COPROC_CMD_VOICE_TICK (when
 * apu_samples==0) or combined COPROC_CMD_VOICE_APU_TICK (when apu_samples>0),
 * fills uvc_ring[64], updates uvc_duck & talkers, and writes apu_samples/2
 * ADPCM4 bytes into apu_dst.
 * Returns: 0 = skipped/inactive, 1 = voice-only ran, 2 = combined voice+APU ran. */
uint8_t MbCoprocVoiceService(uint8_t need_apu, uint8_t *apu_dst);

/* Live status accessors are inline above. */
#ifndef MEGABOMBER_INTRO
/* Top-layer 8x8 grid-aligned voice speaker icons (reuses existing RAM tiles
 * or claims free RAM tiles strictly AFTER ProcessSprites()). */
extern uint8_t mb_spk_mask;
void MbCoprocBeginSpeakers(uint8_t local_mask);
void MbCoprocQueueSpeaker(uint8_t tx, uint8_t ty);
void MbCoprocQueuePlayerSpeaker(uint8_t px, uint8_t py, uint8_t occ);
void MbCoprocDrawSpeakers(uint8_t alt);
#endif

#endif

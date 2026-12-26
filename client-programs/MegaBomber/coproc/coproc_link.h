/* Unified PA7 0x7E / 0xA5 / 0xA6 Coprocessor UART link for MegaBomber. */
#ifndef MEGABOMBER_COPROC_LINK_H
#define MEGABOMBER_COPROC_LINK_H

#include <stdint.h>
#include "uzenet_coproc.h"

/* SPI RAM Bank 1 persistent coprocessor state across 29 map overlays:
 *   0xD020 : mb_net.tag (owned by pipeline_client.h)
 *   0xD021 : UBRR0L (shared with pipeline_client.h)
 *   0xD022 : mb_cp_flags
 *   0xD023 : mb_cp_voice_state (bit 0 = open, bits 1..3 = local_seat)
 *   0xD024..0xD027 : mb_cp_flash_base (32-bit ESP Flash cache slot base offset)
 */
#define MB_CP_SPI_BANK       1U
#define MB_CP_SPI_UBRR_ADDR  0xD021U
#define MB_CP_SPI_FLAGS_ADDR 0xD022U
#define MB_CP_SPI_VOICE_ADDR 0xD023U
#define MB_CP_SPI_FBASE_ADDR 0xD024U
#define MB_CP_SPI_RULES_ADDR 0xD028U /* 2 B: rules, (~rules ^ 0xA5) */
#define MB_CP_SPI_STATS_ADDR 0xD0A0U /* 16 B Career Stats fallback mirror */

/* Custom Match Rules persisted across all 29 map flashes */
#define MB_RULE_GOLDEN       (1u << 0) /* +1 fire/bomb/speed + Boot */
#define MB_RULE_SUDDEN       (1u << 1) /* 45s Instant Sudden Death */
#define MB_RULE_MAXPOWER     (1u << 2) /* Decked Out loadout on any arena */
#define MB_RULE_RANDOM_MAP   (1u << 3) /* Random Arena Rotation */

/* Bank 0 Instant Match Replay storage (0x0100..0xFB0F, up to 16,000 frames) */
#define MB_REPLAY_SPI_BANK   0U
#define MB_REPLAY_HDR_ADDR   0x0100U
#define MB_REPLAY_DATA_ADDR  0x0110U
#define MB_REPLAY_MAX_FRAMES 16000U

#define MB_CP_FLAG_READY       (1u << 0)
#define MB_CP_FLAG_PA7_MUX     (1u << 1)
#define MB_CP_FLAG_FLASH_OK    (1u << 2)
#define MB_CP_FLAG_VOICE_CAP   (1u << 3)
#define MB_CP_FLAG_APU_OK      (1u << 4)
#define MB_CP_FLAG_MIC_PRESENT (1u << 5)
#define MB_CP_VOICE_MODE_SHIFT 6u
#define MB_CP_VOICE_MODE_MASK  0xC0u
#define MB_CP_VMODE_PTT        0u
#define MB_CP_VMODE_OPEN       1u
#define MB_CP_VMODE_MUTE       2u

/* U2X0=1 UBRR values at F_CPU = 28,636,360 Hz */
#define MB_CP_UBRR_1790K  1u
#define MB_CP_UBRR_895K   3u
#define MB_CP_UBRR_149148 23u
#define MB_CP_UBRR_115200 30u
#define MB_CP_UBRR_9600   372u

extern uint8_t  mb_cp_flags;
extern uint32_t mb_cp_flash_base;

/* Cold boot link bringup (PA7 1.79M mux -> fallback ladder -> AT+COPROC). */
uint8_t MbCoprocColdInit(void);
/* Warm attach after overlay self-flash (restores UBRR & verifies PING). */
uint8_t MbCoprocWarmAttach(void);
/* Persist current flags + UBRR0L to SPI RAM before overlay handoff. */
void MbCoprocSaveState(void);

static inline uint8_t MbCoprocReady(void)     { return (uint8_t)((mb_cp_flags & MB_CP_FLAG_READY) != 0u); }
static inline uint8_t MbCoprocPa7Active(void) { return (uint8_t)((mb_cp_flags & MB_CP_FLAG_PA7_MUX) != 0u); }
static inline uint8_t MbCoprocFlashReady(void){ return (uint8_t)((mb_cp_flags & MB_CP_FLAG_FLASH_OK) != 0u); }
static inline uint8_t MbCoprocVoiceCap(void)  { return (uint8_t)((mb_cp_flags & MB_CP_FLAG_VOICE_CAP) != 0u); }

void MbCoprocSetPa7Low(uint8_t low);
void MbCoprocUartConfig(uint16_t ubrr);
void MbCoprocWaitVblankLines(uint8_t guard_lines);
uint8_t MbCoprocInBottomVblank(void);
#define MbCoprocWaitVblankSafe() MbCoprocWaitVblankLines(6u)

/* Send a short 0xA6 (NO_CRC, len<=255) or full 0xA5 (NO_CRC) command. */
void MbCoprocTxShortBegin(uint8_t opcode, uint8_t len);
void MbCoprocTxRawU8(uint8_t b);
void MbCoprocTxRawU16(uint16_t v);
void MbCoprocTxRawBuf(const void *p, uint8_t n);
void MbCoprocTxShort(uint8_t opcode, const void *payload, uint8_t len);
void MbCoprocTxVmStepHdr(uint16_t in_bytes, uint16_t out_bytes);
void MbCoprocTxVmStepNoAckHdr(uint16_t in_bytes);
uint8_t MbCoprocLoadVm(void);
void MbCoprocTxFrame(uint8_t opcode, const void *payload, uint16_t len);
#define MbCoprocTxNoAck(op, p, n) MbCoprocTxFrame((uint8_t)((op) | 0x80u), (p), (uint16_t)(n))

/* Receive one 0xA5/0xA6 reply (routes stray 0x7E bytes to uart_rx_buf). */
uint8_t MbCoprocRxFrame(uint8_t *out_op, uint8_t *buf, uint16_t cap,
                        uint16_t *out_len, uint16_t timeout_ms);
/* Fast SPI2X burst write into the 256-byte Bank-0 audio ring (0x0000..0x00FF). */
void MbCoprocSpiWriteRing(uint8_t wr, const uint8_t *src, uint8_t n);
/* Receive COPROC_RSP_VOICE_TICK or COPROC_RSP_VOICE_APU (streams voice PCM8 to uvc_ring[]). */
uint8_t MbCoprocRxVoiceApu(uint8_t st_talk[2], uint8_t mute, uint8_t *apu_dst);

/* Convenience synchronous request + ACK/reply helpers. */
uint8_t MbCoprocCmdAck(uint8_t opcode, const void *payload, uint16_t len);
uint8_t MbCoprocCmdShortAck(uint8_t opcode, const void *payload, uint8_t len);

/* ESP Flash multi-game slot & store helpers (offsets relative to mb_cp_flash_base). */
uint8_t MbCoprocFlashSlotOpen(uint32_t byte_len, uint32_t crc32); /* 2=HIT, 1=MISS, 0=ERR */
uint8_t MbCoprocFlashSlotCommit(uint32_t crc32);
uint8_t MbCoprocFlashWrite(uint32_t offset, const uint8_t *src, uint16_t len);
uint8_t MbCoprocFlashLoad(uint32_t offset, uint8_t *dst, uint16_t len);

/* Zero-wait PA7 async Bot VM pipeline. */
extern uint8_t  mb_cp_bot_pending;
extern uint8_t  mb_cp_bot_have_pads;
extern uint8_t  mb_cp_bot_need_load;
extern uint8_t  mb_cp_bot_tx_next;
extern uint16_t mb_cp_bot_pads[4];
void MbCoprocBotCollect(void);

#ifndef MEGABOMBER_INTRO
/* flags: bit 0 = write (1) / read (0), bit 1 = Bank 1 (2) / Bank 0 (0) */
void MbCoprocSpiXfer(uint16_t addr, void *buf, uint8_t len, uint8_t flags);

/* Custom Match Rules (persisted in SPI RAM Bank 1 0xD028) */
extern uint8_t mb_cp_rules;
static inline uint8_t MbCoprocGetRules(void) { return mb_cp_rules; }
void MbCoprocSetRules(uint8_t rules);

/* Bank 0 Instant Match Replay Recorder & Deterministic Player (0x0100..0xFB0F) */
extern uint8_t  mb_replay_mode; /* 0=idle, 1=recording, 2=playing */
extern uint16_t mb_replay_seed;
extern uint16_t mb_replay_idx;
extern uint16_t mb_replay_total;
static inline uint8_t MbReplayPlaying(void) { return (uint8_t)(mb_replay_mode == 2u); }
static inline uint8_t MbReplayHasData(void) { return (uint8_t)(mb_replay_total >= 16u); }
static inline void MbReplayStartRec(uint16_t seed) {
    mb_replay_seed = seed; mb_replay_idx = 0u; mb_replay_total = 0u; mb_replay_mode = 1u;
}
static inline uint16_t MbReplayBeginPlay(void) {
    mb_replay_idx = 0u; mb_replay_mode = 2u; return mb_replay_seed;
}
static inline void MbReplayStop(void) { mb_replay_mode = 0u; }
uint8_t MbReplayStep(uint8_t pads[4]);

/* Persistent Career Stats via COPROC_CMD_FLASH_KV (SPI RAM Bank 1 fallback) */
typedef struct {
    uint16_t matches;
    uint16_t rounds_won;
    uint16_t matches_won;
    uint16_t bombs;
    uint16_t kills;
    uint16_t self_kills;
    uint8_t  streak;
    uint8_t  best_streak;
    uint8_t  magic; /* 0xC7 */
    uint8_t  ver;   /* 1 */
} MbCareerStats_t;

extern uint8_t mb_stat_local_p;
extern uint8_t mb_stat_rd[3]; /* 0=bombs, 1=kills, 2=self_kills */
void MbCoprocStatsXfer(uint8_t is_put, MbCareerStats_t *st);
void MbCoprocStatsPrime(void);
#define MbCoprocStatsLoad(p) MbCoprocStatsXfer(0u, (p))
#define MbCoprocStatsSave(p) MbCoprocStatsXfer(1u, (p))
void MbCoprocStatsCommitRound(uint8_t flags); /* b0=won_rd, b1=match_done, b2=won_match */
#endif

#endif

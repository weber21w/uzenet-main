#ifndef QBERT_COPROC_H
#define QBERT_COPROC_H
#include "Qbert.h"
#define FB_W 128u
#define FB_H 128u
#define FB_ROW_BYTES 64u
#define FB_DIRTY_BYTES ((FB_H+7u)/8u)
/* Conservative rate verified with the current strict UART/SPI model. */
#define QBERT_COPROC_BAUD 1789772UL
#define QBERT_COPROC_UBRR 0u
#define QBERT_COPROC_U2X 0u
extern volatile u16 g_scanline,g_frame_counter;
extern volatile u8 g_video_enable,g_audio_enable,g_fb_front_idx;
extern volatile u8 g_vblank_flag,g_vb_start_cnt;
extern u8 qbert_cp_ready,qbert_cp_error;
void spiram_hw_init(void);
void cp_set_palette_P(const u8 *p);
u8 QbertCoprocBegin(u8 online);
void QbertCoprocExit(void);
void QbertCoprocCommand(const void *p,u8 n);
void QbertCoprocFrameStart(u8 full);
void QbertCoprocDirty(s16 y,u16 h);
void QbertCoprocPlanRows(void);
u8 QbertCoprocRowChanged(s16 y,u16 h);
void QbertCoprocClearRows(u8 colour);
void QbertCoprocBoardBegin(void);
u8 QbertCoprocBoardEnd(void);
void QbertCoprocBoardReplay(void);
#define QBERT_BOARD_CACHE_BYTES 1280u
u8 QbertCoprocPresent(void);
void QbertCoprocFlush(void);
void QbertCoprocIdleWork(void);
void QbertBackgroundWork(void);
extern u8 qbert_verify_request,qbert_verify_error;
extern u16 qbert_verify_bytes;
void QbertCoprocVerifyFront(void);
#endif

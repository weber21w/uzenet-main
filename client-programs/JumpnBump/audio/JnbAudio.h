#pragma once
#include <stdint.h>
/* Exact Mode-18 135/68 sync timing. The ISR reads only its SRAM PCM ring. */
#define JNB_SFX_BASE 0x7000UL
#define JNB_MENU_MAP 0x10000UL
#define JNB_MUSIC_BASE 0x16000UL
#define JNB_AUDIO_STATE 0xd100UL
#define JNB_MAP_BACKUP 0x6000UL
extern uint8_t jnb_ram_banks,jnb_music_available,jnb_audio_loaded;
extern uint8_t jnb_asset_error;
/* Foreground mask occupies the last 12 KiB of the detected device. */
uint16_t JnbForegroundVisible(uint16_t x,uint16_t y,uint8_t flip);
extern volatile uint8_t jnb_audio_write,jnb_audio_decode_state,jnb_audio_underruns;
extern volatile uint8_t jnb_audio_ring[256];
uint8_t JnbLoadAssets(uint16_t row_base,uint16_t row_bytes);
void JnbAudioInit(void);
void JnbAudioService(void);
/* Foreground only, while the SPI-free loading raster owns the field. */
void JnbAudioFill(void);
void JnbAudioFillBorrow(void *workspace);
void JnbAudioSfx(uint8_t id);
void JnbAudioMusic(uint8_t song);
enum {
    JNB_AUD_CP_ONLINE_TX  = 0,
    JNB_AUD_CP_ONLINE_RX  = 1,
    JNB_AUD_CP_ENTER_COLD = 2,
    JNB_AUD_CP_ONLINE_RDY = 3,
    JNB_AUD_CP_LEAVE_WARM = 4,
    JNB_AUD_CP_LEAVE_COLD = 5,
    JNB_AUD_CP_BURST_RX   = 6
};
void JnbAudioCoproc(uint8_t ev,uint8_t arg);

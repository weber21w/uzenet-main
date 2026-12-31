#pragma once
#include <stdint.h>
/* Exact Mode-18 135/68 sync timing. The ISR plays its SRAM PCM ring and
 * receives the live music into it (jnb_stream.h). */
#define JNB_SFX_BASE 0x7000UL
#define JNB_MENU_MAP 0x10000UL
#define JNB_MUSIC_BASE 0x16000UL
#define JNB_AUDIO_STATE 0xd100UL
#define JNB_MAP_BACKUP 0x6000UL
extern uint8_t jnb_ram_banks,jnb_music_available,jnb_audio_loaded;
extern uint8_t jnb_asset_error;
/* Foreground mask occupies the last 12 KiB of the detected device. */
uint16_t JnbForegroundVisible(uint16_t x,uint16_t y,uint8_t flip);
extern volatile uint8_t jnb_audio_write; /* underruns are counted in OCR0B */
extern volatile uint8_t jnb_audio_ring[256];
uint8_t JnbLoadAssets(uint16_t row_base,uint16_t row_bytes);
void JnbAudioInit(void);
void JnbAudioService(void);
/* Foreground only, while the SPI-free loading raster owns the field. */
void JnbAudioFill(void);
void JnbAudioFillBorrow(void *workspace);
/* GPIOR2, the receive state: raw bytes, or this and above for live music. */
#define JNB_RX_RAW 0u
#define JNB_RX_NET 5u
#define JNB_STREAMING() (GPIOR2>=JNB_RX_NET)
void JnbAudioSfx(uint8_t id);
void JnbAudioMusic(uint8_t song);
enum {
    JNB_AUD_CP_ENTER_COLD = 2,
    JNB_AUD_CP_ONLINE_RDY = 3,
    JNB_AUD_CP_LEAVE_WARM = 4,
    JNB_AUD_CP_LEAVE_COLD = 5
};
void JnbAudioCoproc(uint8_t ev,uint8_t arg);

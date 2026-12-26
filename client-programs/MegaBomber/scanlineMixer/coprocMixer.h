/* Shared C/assembly symbols for the MegaBomber Coprocessor HSync audio mixer.
 *
 * Audio path (176 cycles/HSync, 15,734 Hz):
 *   - APU stream: 256-byte circular ring in SPI RAM Bank 0 (0x0000..0x00FF)
 *     holding 4-bit ADPCM4_FAST16 bytes rendered by the ESP Coprocessor APU.
 *     HSync reads 2 bytes (4 samples) every 4 scanlines at even ring addresses.
 *   - Voice chat: 64-byte circular ring in AVR SRAM holding signed PCM8 samples
 *     at 3,933 Hz (popped every 4th scanline on phase 3), mixed with -6 dB
 *     automatic game ducking when uvc_duck != 0.
 */
#ifndef MEGABOMBER_COPROC_MIXER_H
#define MEGABOMBER_COPROC_MIXER_H

#include <stdint.h>

#define CP_MIX_RING_BANK  0U
#define CP_MIX_RING_BASE  0x0000U
#define CP_MIX_RING_SIZE  256U

#define UVC_RING_SIZE     64U
#define UVC_RING_MASK     (UVC_RING_SIZE - 1U)

extern volatile uint8_t sound_enabled;
extern volatile uint8_t cp_mix_rd;
extern volatile uint8_t cp_mix_wr;
extern volatile uint8_t cp_mix_spi_enabled;
extern volatile uint8_t cp_mix_tx_open;
extern volatile uint8_t cp_mix_state;
extern volatile uint8_t cp_mix_accum;
extern volatile uint8_t cp_mix_active;
extern volatile uint8_t cp_mix_fifo0;
extern volatile uint8_t cp_mix_fifo1;

extern volatile uint8_t uvc_wr;
extern volatile uint8_t uvc_rd;
extern volatile int8_t  uvc_cur;
extern volatile uint8_t uvc_duck;
extern volatile int8_t  uvc_ring[UVC_RING_SIZE];

/* Called once per frame from VSync wrapper (MixSound). */
void MbCoprocVsyncService(void);

#endif

/* Shared C/assembly layout of the ADPCM4 scanline-mixer state block.
 *
 * All HSync-mixer variables live in ONE contiguous struct (MbMix mb_mix in
 * adpcm4_audio.c).  The assembly mixer keeps using its historical names; each
 * one is defined as  mb_mix + offset  below, so LDS/STS encodings and cycle
 * counts are byte-for-byte unchanged.
 *
 * Keeping the block contiguous lets the C side snapshot / restore / clear the
 * whole mixer with memcpy()/memset() instead of ~40 separate volatile byte
 * copies (saves ~780 bytes of flash per ROM).
 *
 * adpcm4_audio.c static-asserts every offset against offsetof(MbMix,...), so
 * the struct and this table cannot drift apart silently.
 */
#ifndef SPIRAM_ADPCM_LAYOUT_H
#define SPIRAM_ADPCM_LAYOUT_H

/* --- music stream (4-bit, quads) --- */
#define MBMIX_MUSIC_FIFO                0   /* u8[4] */
#define MBMIX_MUSIC_FIFO_VALID          4
#define MBMIX_MUSIC_PAIR_TERMINAL       5
#define MBMIX_MUSIC_CURRENT_END         6
#define MBMIX_MUSIC_ACTIVE              7
#define MBMIX_MUSIC_LOOP                8
#define MBMIX_MUSIC_VOLUME              9
#define MBMIX_MUSIC_ACCUMULATOR        10
#define MBMIX_MUSIC_ADPCM_STATE        11
#define MBMIX_MUSIC_REFILL_POS         12   /* u8[3] */
#define MBMIX_MUSIC_REFILL_PAIRS       15   /* u16 */
#define MBMIX_MUSIC_STREAM_START       17   /* u8[3] */
#define MBMIX_MUSIC_TOTAL_PAIRS        20   /* u16 */
#define MBMIX_MUSIC_BOUNDARY_PENDING   22
#define MBMIX_MUSIC_HALF_VALID         23
#define MBMIX_MUSIC_TRANSITION_PENDING 24
/* --- SFX / voice stream (2-bit, pairs) --- */
#define MBMIX_SFX_FIFO                 25   /* u8[2] */
#define MBMIX_SFX_FIFO_VALID           27
#define MBMIX_SFX_PAIR_TERMINAL        28
#define MBMIX_SFX_CURRENT_END          29
#define MBMIX_SFX_ACTIVE               30
#define MBMIX_SFX_PENDING              31
#define MBMIX_SFX_VOLUME               32
#define MBMIX_SFX_PENDING_VOLUME       33
#define MBMIX_SFX_ACCUMULATOR          34
#define MBMIX_SFX_ADPCM_STATE          35
#define MBMIX_SFX_REFILL_POS           36   /* u8[3] */
#define MBMIX_SFX_REFILL_PAIRS         39   /* u16 */
/* --- SPI bus ownership --- */
#define MBMIX_SPI_ENABLED              41
#define MBMIX_SPI_TRANSACTION_OPEN     42
#define MBMIX_SPI_FETCH_VALID          43
#define MBMIX_SIZE                     44

/* memset() range for clear_mixer_state(): music+SFX streams only. */
#define MBMIX_STREAM_BYTES             MBMIX_SPI_ENABLED
/* memcpy() range for suspend/resume: streams + spi_enabled. */
#define MBMIX_SNAPSHOT_BYTES           MBMIX_SPI_TRANSACTION_OPEN

#endif

#ifndef UZENET_RADIO_JITTER_LAYOUT_H
#define UZENET_RADIO_JITTER_LAYOUT_H

#include <stdint.h>

/* Runtime layout for compatible 24-bit-addressed SPI RAM, 128 KiB to 4 MiB.
 * CRC-checked encoded audio comes first, followed by a spectrum queue and
 * 3200 bytes of UI/cache data. Spectrum records are 20 bytes: decoded sample
 * position (u32), then thirty-two packed four-bit band levels. At 128 KiB,
 * 256 records cover the retained audio at the native47 spectrum rates:
 * 0/15/30/30 Hz at 1/2/3/4-bit. Startup reserve is four decoded seconds.
 */
#define UR_RADIO_BASE_RAM_BYTES      131072UL
#define UR_RADIO_PREBUFFER_BYTES     117760UL
#define UR_RADIO_PREBUFFER_SAMPLES  (47203UL * 4UL)
#define UR_RADIO_MAX_RAM_BYTES       4194304UL
#ifdef UR_RADIO_DYNAMIC_LAYOUT
extern uint32_t ur_radio_ram_bytes;
#define UR_RADIO_SPI_RAM_BYTES ur_radio_ram_bytes
#else
#define UR_RADIO_SPI_RAM_BYTES UR_RADIO_BASE_RAM_BYTES
#endif
#define UR_RADIO_SPI_BANK_BYTES       65536UL
#define UR_RADIO_PAGE_BYTES             512UL
#define UR_RADIO_DISPLAY_BYTES          640UL
#define UR_RADIO_CACHE_BYTES           2560UL
#define UR_RADIO_AUX_BYTES            (UR_RADIO_DISPLAY_BYTES + UR_RADIO_CACHE_BYTES)
#define UR_RADIO_SPECTRUM_BYTES     (UR_RADIO_SPI_RAM_BYTES / 128UL * 5UL)
#define UR_RADIO_JITTER_BYTES       (UR_RADIO_SPI_RAM_BYTES - UR_RADIO_AUX_BYTES - UR_RADIO_SPECTRUM_BYTES)
#define UR_RADIO_SPECTRUM_BASE      UR_RADIO_JITTER_BYTES
#define UR_RADIO_SPECTRUM_RECORD_BYTES 20UL
#define UR_RADIO_SPECTRUM_SLOTS     (UR_RADIO_SPECTRUM_BYTES / UR_RADIO_SPECTRUM_RECORD_BYTES)

#define UR_RADIO_STATUS_BYTES            80UL
#define UR_RADIO_METADATA_BYTES          80UL
#define UR_RADIO_BUTTON_BYTES           384UL
#define UR_RADIO_SEARCH_BYTES          1024UL
#define UR_RADIO_FAVORITE_BYTES         512UL
#define UR_RADIO_HISTORY_BYTES          512UL
#define UR_RADIO_HISTORY_HALF           256UL
#define UR_RADIO_HANDOFF_BYTES          512UL

#define UR_RADIO_DISPLAY_BASE         (UR_RADIO_SPI_RAM_BYTES - UR_RADIO_AUX_BYTES)
#define UR_RADIO_STATUS_BASE          UR_RADIO_DISPLAY_BASE
#define UR_RADIO_METADATA_BASE       (UR_RADIO_STATUS_BASE + UR_RADIO_STATUS_BYTES)
#define UR_RADIO_BUTTON_BASE         (UR_RADIO_METADATA_BASE + UR_RADIO_METADATA_BYTES)
#define UR_RADIO_SEARCH_BASE         (UR_RADIO_DISPLAY_BASE + UR_RADIO_DISPLAY_BYTES)
#define UR_RADIO_FAVORITE_BASE      (UR_RADIO_SEARCH_BASE + UR_RADIO_SEARCH_BYTES)
#define UR_RADIO_RECENT_BASE        (UR_RADIO_FAVORITE_BASE + UR_RADIO_FAVORITE_BYTES)
#define UR_RADIO_TRACK_BASE         (UR_RADIO_RECENT_BASE + UR_RADIO_HISTORY_HALF)
#define UR_RADIO_HANDOFF_BASE       (UR_RADIO_RECENT_BASE + UR_RADIO_HISTORY_BYTES)

/* Backward-compatible names used by older host-side layout tests. */
#define UR_RADIO_STATION_BYTES       UR_RADIO_SEARCH_BYTES
#define UR_RADIO_STATION_BASE        UR_RADIO_SEARCH_BASE

static inline uint8_t ur_radio_spi_bank(uint32_t logical_address)
{
    return (uint8_t)(logical_address >> 16);
}

static inline uint16_t ur_radio_spi_offset(uint32_t logical_address)
{
    return (uint16_t)logical_address;
}

static inline uint32_t ur_radio_jitter_advance(uint32_t position, uint16_t count)
{
    position += count;
    if(position >= UR_RADIO_JITTER_BYTES) position -= UR_RADIO_JITTER_BYTES;
    return position;
}

/* Return a read/write chunk which does not cross either the 64 KiB API bank
 * boundary or the logical end of the audio ring. */
static inline uint16_t ur_radio_jitter_chunk(uint32_t position, uint16_t wanted)
{
    uint32_t boundary = (position & 0xffff0000UL) + UR_RADIO_SPI_BANK_BYTES;
    if(boundary > UR_RADIO_JITTER_BYTES) boundary = UR_RADIO_JITTER_BYTES;
    const uint32_t available = boundary - position;
    return available < wanted ? (uint16_t)available : wanted;
}

#endif

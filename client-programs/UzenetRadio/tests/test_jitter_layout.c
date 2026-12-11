#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#define UR_RADIO_DYNAMIC_LAYOUT
#include "../radio_jitter_layout.h"
uint32_t ur_radio_ram_bytes=131072UL;

int main(void)
{
    assert(UR_RADIO_SPI_RAM_BYTES == 131072UL);
    assert(UR_RADIO_AUX_BYTES == 3200UL);
    assert(UR_RADIO_SPECTRUM_RECORD_BYTES==20UL);
    assert(UR_RADIO_JITTER_BYTES == 122752UL);
    assert(UR_RADIO_PREBUFFER_BYTES == 117760UL);
    assert(UR_RADIO_PREBUFFER_BYTES < UR_RADIO_JITTER_BYTES * 31UL / 32UL);
    assert(UR_RADIO_DISPLAY_BASE == 127872UL);
    assert(UR_RADIO_STATUS_BASE == 127872UL);
    assert(UR_RADIO_METADATA_BASE == 127952UL);
    assert(UR_RADIO_BUTTON_BASE == 128032UL);
    assert(UR_RADIO_BUTTON_BYTES == 384UL);
    assert(UR_RADIO_BUTTON_BASE + UR_RADIO_BUTTON_BYTES <= UR_RADIO_SEARCH_BASE);
    assert(UR_RADIO_SEARCH_BASE == 128512UL);
    assert(UR_RADIO_FAVORITE_BASE == 129536UL);
    assert(UR_RADIO_RECENT_BASE == 130048UL);
    assert(UR_RADIO_TRACK_BASE == 130304UL);
    assert(UR_RADIO_HANDOFF_BASE == 130560UL);
    assert(UR_RADIO_HANDOFF_BASE + UR_RADIO_HANDOFF_BYTES == UR_RADIO_SPI_RAM_BYTES);
    assert(UR_RADIO_SEARCH_BYTES == 1024UL);
    assert(UR_RADIO_FAVORITE_BYTES == 512UL);
    assert(UR_RADIO_HISTORY_HALF == 256UL);

    assert(ur_radio_spi_bank(0UL) == 0u);
    assert(ur_radio_spi_offset(0UL) == 0u);
    assert(ur_radio_spi_bank(65535UL) == 0u);
    assert(ur_radio_spi_offset(65535UL) == 65535u);
    assert(ur_radio_spi_bank(65536UL) == 1u);
    assert(ur_radio_spi_offset(65536UL) == 0u);
    assert(ur_radio_spi_bank(UR_RADIO_JITTER_BYTES - 1UL) == 1u);
    assert(ur_radio_spi_offset(UR_RADIO_JITTER_BYTES - 1UL) == 57215u);

    assert(ur_radio_jitter_chunk(65530UL, 20u) == 6u);
    assert(ur_radio_jitter_chunk(65536UL, 20u) == 20u);
    assert(ur_radio_jitter_chunk(UR_RADIO_JITTER_BYTES - 10UL, 20u) == 10u);

    assert(ur_radio_jitter_advance(100UL, 262u) == 362UL);
    assert(ur_radio_jitter_advance(UR_RADIO_JITTER_BYTES - 100UL, 262u) == 162UL);

    for(uint32_t size=131072UL;size<=4194304UL;size*=2){
        ur_radio_ram_bytes=size;
        assert(UR_RADIO_PREBUFFER_BYTES < UR_RADIO_JITTER_BYTES * 31UL / 32UL);
        assert(UR_RADIO_HANDOFF_BASE+512==size);
        assert(UR_RADIO_SPECTRUM_BASE+UR_RADIO_SPECTRUM_BYTES==UR_RADIO_DISPLAY_BASE);
        assert(UR_RADIO_SPECTRUM_SLOTS > UR_RADIO_JITTER_BYTES*60UL/31440UL);
        for(uint32_t bank=65536;bank<UR_RADIO_JITTER_BYTES;bank+=65536){
            assert(ur_radio_jitter_chunk(bank-3,262)==3);
            assert(ur_radio_jitter_chunk(bank,262)==262 || bank+262>UR_RADIO_JITTER_BYTES);
        }
        assert(ur_radio_jitter_advance(UR_RADIO_JITTER_BYTES-100,262)==162);
        assert(ur_radio_jitter_chunk(UR_RADIO_JITTER_BYTES-10,262)==10);
    }
    puts("PASS: 128 KiB through 4 MiB SPI-RAM jitter layout and bank-boundary helpers");
    return 0;
}

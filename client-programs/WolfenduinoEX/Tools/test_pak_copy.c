#include <assert.h>
#include <stdio.h>
#include "WolfPak.h"
#include "WolfSpi.h"
#include "Map.h"
#include "Engine.h"
Engine engine;
uint8_t sBuffer[1024];

int main(void)
{
    WolfPakEntry entry;
    uint32_t copied = 0;
    uint8_t expected[97], actual[97];
    WolfSpi_init();
    WolfPak_beginLoading(120);
    assert(WolfPak_find(WRES_MUSIC_BASE, &entry));
    assert(entry.packedLen > 65536UL);
    /* Deliberately start 19 bytes before a bank boundary. */
    assert(WolfPak_copyToSpi(entry.id, 4, 65517, entry.packedLen, &copied));
    assert(copied == entry.packedLen);
    FILE *f = fopen(WOLFPAK_FILENAME, "rb");
    assert(f && fseek(f, entry.offset, SEEK_SET) == 0);
    for(uint32_t p = 0; p < copied; )
    {
        uint32_t address = 0x4ffedUL + p;
        uint16_t n = sizeof(actual);
        if(n > copied-p) n = copied-p;
        if(n > 65536UL-(uint16_t)address) n = 65536UL-(uint16_t)address;
        assert(fread(expected, 1, n, f) == n);
        WolfSpi_read(address >> 16, address, actual, n);
        assert(memcmp(actual, expected, n) == 0);
        p += n;
    }
    fclose(f);
    copied = 0x12345678UL;
    assert(!WolfPak_copyToSpi(entry.id, 63, 65517, entry.packedLen, &copied));
    assert(copied == 0x12345678UL);
    assert(!WolfPak_copyToSpi(entry.id, 4, 0, entry.packedLen-1, &copied));
    WolfPak_endLoading();
    /* Unscoped loads can happen during menu drawing: preserve its scratch. */
    memset(sBuffer, 0x3c, sizeof(sBuffer));
    assert(WolfPak_copyToSpi(WRES_LEVEL_BASE, 40, 0, WOLFPAK_LEVEL_SIZE, &copied));
    for(unsigned i=0; i<sizeof(sBuffer); ++i) assert(sBuffer[i] == 0x3c);
    assert(copied == WOLFPAK_LEVEL_SIZE);
    for(unsigned i=0; i<256; i++)
    {
        uint8_t value = i ^ 0x5a;
        WolfSpi_write(0, WOLF_SPI_MAP_WINDOW_ADDR+i, &value, 1);
    }
    for(int z=-64; z<64; z++) for(int x=-64; x<64; x++)
        assert(Map_getTileFast(NULL,x,z) == (uint8_t)(((z&15)*16+(x&15))^0x5a));
    /* Render snapshots retain toroidal indexing but never survive rasterization.
     * A fresh frame must see map-window writes, including wrapped coordinates. */
    Map_beginRenderSnapshot();
    for(int z=-64; z<64; z++) for(int x=-64; x<64; x++)
        assert(Map_getTileFast(NULL,x,z) == (uint8_t)(((z&15)*16+(x&15))^0x5a));
    uint8_t replacement = 0x37;
    WolfSpi_write(0, WOLF_SPI_MAP_WINDOW_ADDR+255, &replacement, 1);
    assert(Map_getTileFast(NULL,-1,-1) == (uint8_t)(255^0x5a));
    Map_endRenderSnapshot();
    memset(sBuffer, 0xcc, sizeof(sBuffer)); /* the pixel pass reuses all scratch */
    assert(Map_getTileFast(NULL,-1,-1) == replacement);
    Map_beginRenderSnapshot();
    assert(Map_getTileFast(NULL,31,47) == replacement);
    Map_endRenderSnapshot();
    assert(WolfSpi_faultCode == 0);
    /* Source-region selection crosses the PVS bank boundary at region 128. */
    const uint16_t regions[] = {0,127,128,255,896,1023};
    for(unsigned r=0;r<sizeof(regions)/sizeof(regions[0]);++r)
    {
        uint16_t region=regions[r];
        uint8_t bank=WOLF_SPI_PVS_BANK+(region>>7);
        uint16_t base=(uint16_t)(region&127)*512;
        for(uint16_t i=0;i<512;++i)
        {
            uint8_t value=(uint8_t)(i^region);
            WolfSpi_write(bank,base+i,&value,1);
        }
        engine.player.x=(region&31)*64;
        engine.player.z=(region>>5)*64;
        Map_beginRenderSnapshot();
        for(uint16_t i=0;i<512;++i) assert(sBuffer[512+i]==(uint8_t)(i^region));
        Map_endRenderSnapshot();
    }
    puts("PAK copy: all bytes, unaligned bank crossings, capacity rejection; map window: 16384 coordinates passed");
    return 0;
}
/* Network transport is exercised separately with two real emulators. */
void WolfNetwork_pump(void) {}

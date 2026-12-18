/* Kernel STREAM/RAM consumer, SPI RAM producer. SD is used only at boot. */
#include <avr/pgmspace.h>
#include <string.h>
#include <avr/interrupt.h>
#include <util/crc16.h>
#include <spiram.h>
#include <pff.h>
#include "columns_music.h"
#include "data/columns_music_layout.h"
extern u8 songBufIn, songBufOut;
extern u8 ram_tiles[];
static u16 music_pos;
static volatile u8 music_flags; /* bit 0: cache verified, bit 1: active, bit 2: song */

void ColumnsMusicService(void) {
    if(!(music_flags&2u)) return;
    while(!SongBufFull()) {
        SongBufWrite(SpiRamReadU8(0,music_pos++));
        u8 song=music_flags>>2;
        if(music_pos==pgm_read_word(&columns_music_layout[song][1]))
            music_pos=pgm_read_word(&columns_music_layout[song][2]);
    }
}
void ColumnsMusicStart(u8 song) {
    music_flags&=1u;
    StopSong();
    if(!music_flags || song>1u) return;
    music_pos=pgm_read_word(&columns_music_layout[song][0]);
    songBufIn=songBufOut=0;
    music_flags=3u|(song<<2);
    /* The callback is not installed until boot load completes. Only the
     * producer touches SPI during play. Keep this initial fill atomic so
     * the post-VSync producer cannot interrupt its own SPI transaction. */
    u8 irq=SREG;cli();
    ColumnsMusicService();StartSong();SREG=irq;
}
void ColumnsMusicInit(void) {
    /* Blank, not-yet-used RAM tiles supply boot-only FAT and sector workspace.
     * No FAT object or sector buffer remains allocated during gameplay. */
    FATFS *fs=(FATFS*)ram_tiles;
    u8 *buf=ram_tiles+64u;
    u16 crc=65535u;
    music_flags=0;StopSong();
    if(!SpiRamInit()) return;
    if(pf_mount(fs)!=FR_OK) return;
    EmulatorHint(EMU_HINT_SPEED,1);
    strcpy_P((char*)buf,PSTR("COLUNET.UZE"));
    if(pf_open((char*)buf)!=FR_OK || pf_lseek(61952UL)!=FR_OK) goto done;
    for(u16 at=0;at<COLUMNS_MUSIC_BYTES;at+=512u) {
        WORD got;
        if(pf_read(buf,512u,&got)!=FR_OK || got!=512u) goto done;
        for(u16 i=0;i<512u;i++) crc=_crc16_update(crc,buf[i]);
        SpiRamWriteFrom(0,at,buf,512u);
    }
    if(crc!=COLUMNS_MUSIC_CRC) goto done;
    /* Verify storage too, before advertising a usable music cache. */
    crc=65535u;
    for(u16 at=0;at<COLUMNS_MUSIC_BYTES;at++) crc=_crc16_update(crc,SpiRamReadU8(0,at));
    if(crc==COLUMNS_MUSIC_CRC) music_flags=1u;
done:
    EmulatorHint(EMU_HINT_SPEED,0);
    pf_mount(0);
    SetUserPostVsyncCallback(ColumnsMusicService);
}


from pathlib import Path
r=Path('/mnt/c/uzenet-master/client-programs/ColumnsUzenet')
(r/'tools/music_layout.py').write_text('''"""Validate mconvert streams, prove the 24-byte ring bound, emit SPI layout."""
from pathlib import Path
import struct,binascii
r=Path(__file__).resolve().parents[1]
d=(r/'data/columns_music.bin').read_bytes()
offs=struct.unpack_from('<3I',d)
assert offs[0]==512 and offs[2]==len(d) and len(d)<65536
rows=[]
for i in range(2):
 p=offs[i];start=p;loop=p;groups=[];n=0
 while p<offs[i+1]:
  c=d[p];p+=1;n+=1
  if c<0xa0 or c&0xe0 in (0xa0,0xe0):p+=1;n+=1
  elif c&3==1:loop=p
  elif c&3==0:groups.append((n,0));break
  elif c&3==2:raise ValueError('Expected looping music')
  else:
   delay=((c&28)>>2)+1
   if delay==8:delay=d[p];p+=1;n+=1
   groups.append((n,delay));n=0
 else:raise ValueError('Missing loop end')
 assert start<loop<p<=offs[i+1]
 # At most 22 consumed bytes plus the kernel two-byte event guard fits
 # in the 23 usable bytes. Account for zero delays at every song speed.
 peak=0
 for speed in range(256):
  burst=0
  for count,delay in groups*3:
   burst+=count
   if delay*256//(256+speed*2):peak=max(peak,burst);burst=0
 assert peak<=22,(i,peak)
 rows.append((start,p,loop))
 print(f'Song {i}: {p-start} bytes, maximum-tempo burst {peak}, ring 24')
# AVR crc16_update is CRC-16/IBM, initial FFFF.
crc=65535
for b in d:
 crc^=b
 for _ in range(8):crc=(crc>>1)^ (0xa001 if crc&1 else 0)
text='#ifndef COLUMNS_MUSIC_LAYOUT_H\\n#define COLUMNS_MUSIC_LAYOUT_H\\n'
text+=f'#define COLUMNS_MUSIC_BYTES {len(d)}u\\n#define COLUMNS_MUSIC_CRC 0x{crc:04x}u\\n'
text+='static const uint16_t columns_music_layout[2][3] PROGMEM = {'+','.join('{'+','.join(map(str,v))+'}' for v in rows)+'};\\n#endif\\n'
p=r/'data/columns_music_layout.h'
if not p.exists() or p.read_text()!=text:p.write_text(text)
''')
(r/'columns_music.h').write_text('''#ifndef COLUMNS_MUSIC_H
#define COLUMNS_MUSIC_H
#include <uzebox.h>
void ColumnsMusicInit(void);
void ColumnsMusicStart(u8 song);
void ColumnsMusicService(void);
#endif
''')
(r/'columns_music.c').write_text('''/* Kernel STREAM/RAM consumer, SPI RAM producer. SD is used only at boot. */
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <util/crc16.h>
#include <spiram.h>
#include <pff.h>
#include "columns_music.h"
#include "data/columns_music_layout.h"
extern u8 songBufIn, songBufOut;
static u16 music_pos, music_end, music_loop;
static volatile u8 music_flags; /* 1: verified SPI cache, 2: producer active */

void ColumnsMusicService(void) {
    if(!(music_flags&2u)) return;
    while(!SongBufFull()) {
        SongBufWrite(SpiRamReadU8(0,music_pos++));
        if(music_pos==music_end) music_pos=music_loop;
    }
}
void ColumnsMusicStart(u8 song) {
    music_flags&=1u;
    StopSong();
    if(!music_flags || song>1u) return;
    music_pos=pgm_read_word(&columns_music_layout[song][0]);
    music_end=pgm_read_word(&columns_music_layout[song][1]);
    music_loop=pgm_read_word(&columns_music_layout[song][2]);
    songBufIn=songBufOut=0;
    music_flags=3u;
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
    if(pf_open("COLUNET.UZE")!=FR_OK || pf_lseek(61952UL)!=FR_OK) goto done;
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
    pf_mount(0);
    SetUserPostVsyncCallback(ColumnsMusicService);
}
''')
p=r/'main.c';s=p.read_text().replace('#include "data/sound/music.inc"','''#if COLUMNS_NET
#include "columns_music.h"
#define Song0 0u
#define Song1 1u
#define StartSong(song) ColumnsMusicStart(song)
#else
#include "data/sound/music.inc"
#endif''');s=s.replace('\tInitMusicPlayer(patches);','\tInitMusicPlayer(patches);\n#if COLUMNS_NET\n\tColumnsMusicInit();\n#endif');p.write_text(s)
p=r/'default/network.mk';s=p.read_text().replace('-DMIXER_WAVES=', '-DMUSIC_ENGINE=STREAM -DSTREAM_MUSIC_RAM=1 -DSONG_BUFFER_SIZE=24 -DSONG_SPEED=1 -DSTREAM_MUSIC_DEBUG=1 \\\n -DMIXER_WAVES=');s=s.replace('columns_uart uzeboxCore','columns_uart columns_music pff diskio spiram uzeboxCore').replace('INCLUDES = -I$(KERNEL_DIR)', 'INCLUDES = -I$(KERNEL_DIR)/petitfatfs -I$(KERNEL_DIR)');s=s.replace('$(GAME).uze: $(GAME).hex ../gameinfo.properties','$(GAME).uze: $(GAME).hex ../gameinfo.properties ../data/columns_music.bin');s=s.replace('all: $(GAME).uze size','all: $(GAME).uze COLUNET.UZE size');s+='''
net/pff.o: $(KERNEL_DIR)/petitfatfs/pff.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
net/diskio.o: $(KERNEL_DIR)/petitfatfs/diskio.c | net
	$(CC) $(INCLUDES) $(CFLAGS) -MMD -MP -c $< -o $@
mconvert: ../tools/mconvert.c
	cc -O2 $< -o $@
../data/columns_music.bin: mconvert ../data/sound/columns_mconvert.cfg ../data/sound/song0.inc ../data/sound/song1.inc
	./mconvert ../data/sound/columns_mconvert.cfg
../data/columns_music_layout.h: ../data/columns_music.bin ../tools/music_layout.py
	python3 ../tools/music_layout.py
net/columns_music.o: ../data/columns_music_layout.h
COLUNET.UZE: $(GAME).uze
	cp $< $@
''';p.write_text(s)
p=r/'gameinfo.properties';s=p.read_text()+'dependency=../data/columns_music.bin\n';p.write_text(s)

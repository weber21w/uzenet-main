#ifndef MUSICSTREAM_H
#define MUSICSTREAM_H

#include <uzebox.h>

#include "data/music_stream.inc"
#define MUSIC_STREAM_CACHE_SIZE 16U

u8 MusicStreamInit(void);
u8 MusicStreamReady(void);
u8 MusicStreamReadByte(u16 pos);

#endif

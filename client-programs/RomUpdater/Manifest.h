#ifndef MANIFEST_H
#define MANIFEST_H
#include <uzebox.h>
#define MANIFEST_BASE 0u
#define MANIFEST_MAX 32778u
#define URL_BASE 0x6000u
#define META_BASE 0xa000u
/* Strict, bounded JSON profile. Input and per-entry paths live in SPI RAM. */
u8 Manifest_Parse(u16 length);
u16 Manifest_Find(const u8 *id,u32 build);
u8 Manifest_DownloadInfo(const u8 *id,u32 build,char *url,u32 *size);
#endif

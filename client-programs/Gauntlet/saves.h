#pragma once
#define SAVE_BYTES 22
#define SAVE_STAGING 130560UL
#if GAUNTLET_BL5 && !GAUNTLET_TAS_COMPAT
#define SAVE_WAITING (save_pending==2)
#define SAVE_JOINED() (save_pending=0)
/* 0 none, 1 staged load, 2 restored online party awaiting its peer. */
extern unsigned char save_pending;
void SaveWait(void);
unsigned char SaveMenu(unsigned char writing);
void SaveApply(void);
void SavePlayers(unsigned char load,unsigned char *data);
#else
#define SAVE_WAITING 0
#define SAVE_JOINED() ((void)0)
#endif

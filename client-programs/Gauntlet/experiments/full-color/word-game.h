#ifndef FC_WORD_GAME_H
#define FC_WORD_GAME_H
#include <stdint.h>
uint8_t FullColorWordGameLoad(uint8_t,uint16_t);
void FullColorWordWorldRestore(void);
void FullColorWordSceneRestore(void);
void FullColorWordSceneRefresh(void);
void FullColorWordRebuildGrid(void);
void FullColorWordText(uint8_t);
void FullColorWordStamp(uint8_t,uint8_t,const uint8_t *,const uint8_t *,uint8_t);
void FullColorWordNativeStamp(uint8_t,uint8_t,const uint8_t *,const uint8_t *,uint8_t);
#endif

#ifndef ZAUTHORITY_H
#define ZAUTHORITY_H
/* Remote visuals live in SPI RAM; only this console's eight zombies run AI. */
typedef struct {uint16_t x,y,tx,ty;uint8_t generation,state,left,stamp,fraction;} RemoteZombie;
void ZAuthorityBegin(void);
uint8_t ZPeerIndex(uint8_t seat);
uint8_t ZPlayerPosition(uint8_t seat,int *x,int *y);
void ZRemoteRead(uint8_t index,RemoteZombie *z);
void ZRemoteWrite(uint8_t index,const RemoteZombie *z);
void ZAuthorityTick(void);
uint32_t ZAuthorityPacket(void);
uint8_t ZAuthorityKey(uint32_t packet);
void ZAuthoritySent(void);
uint8_t ZAuthorityReceive(uint8_t seat,uint32_t packet);
void ZAuthoritySpawn(uint8_t index);
uint8_t ZRemoteHits(ItemStruct *shot,uint8_t limit);
void ZAuthorityShot(PlayerStruct *player);
void ZAuthorityPickup(PowerStruct *power);
void ZRemoteShotRead(uint8_t i,uint16_t *x,uint16_t *y,uint8_t *tile);
void ZOnlineStep(uint16_t input);
void ZRespawnLocal(void);
#endif

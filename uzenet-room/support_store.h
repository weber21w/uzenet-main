#ifndef ROOM_SUPPORT_STORE_H
#define ROOM_SUPPORT_STORE_H
#include <sqlite3.h>
#include <stdint.h>
#include "../uzenet-common/remote_help.h"
typedef struct { sqlite3 *db; char code[9]; uint32_t generation,expires; int resumable; } support_store;
int support_begin(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t builds[8]);
int support_begin_v2(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t builds[8]);
int support_resume(support_store *s,const char *path,uint16_t uid,const uint8_t certificate[32],const uint8_t code[8]);
unsigned support_remaining(support_store *s);
int support_step(support_store *s,unsigned op,const uint8_t *payload,unsigned length);
void support_finish(support_store *s);
#endif

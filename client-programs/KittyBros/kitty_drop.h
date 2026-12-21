#ifndef KITTY_DROP_H
#define KITTY_DROP_H
#include "un_minimal.h"
/* Shares the existing transport union. Frozen transfers reuse preview/TX
 * storage, never an additional world image or a second permanent UART buffer. */
typedef struct {
    UnMinimal serial;
    uint16_t last_reply;
    uint8_t phase,seat,active,locals;
    union {
        struct { uint8_t request[8],preview[5],prefix,count,grants,check,delay; } run;
        struct { uint8_t request[22]; uint16_t offset; } join;
    } work;
} KittyDrop;
enum { KD_ENTER=1,KD_CONNECT,KD_META,KD_ROOM,KD_WAIT,KD_RUN,KD_CHECK,
       KD_SYNC_START,KD_DECLARE,KD_UPLOAD,KD_UPLOAD_WAIT,KD_DOWNLOAD,
       KD_DOWNLOAD_WAIT,KD_APPLY,KD_COMMIT,KD_RESTORE,KD_PROBE,KD_FAILED,KD_PROBE_WAIT,KD_CAP,KD_START,KD_META_HOLD,KD_PROFILE_GET,KD_PROFILE_WAIT,KD_PROFILE_HELD };
void kd_enter(uint8_t setup[25],uint8_t locals,uint16_t time);
void kd_poll(void);
void kd_close(void);
uint8_t kd_profile_copy(uint8_t out[10]);
void kd_roster_join(uint8_t n);
uint8_t kd_phase(void);
uint8_t kd_advance(uint8_t input,uint32_t hash);
void kd_stepped(void);
void kd_sync_begin(uint16_t size);
void kd_sync_next(uint8_t valid);
#endif

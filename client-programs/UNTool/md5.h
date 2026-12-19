#ifndef MD5_H
#define MD5_H
#include <stdint.h>
typedef struct { uint32_t h[4],bytes; uint8_t block[64],used; } Md5;
void md5_init(Md5 *m);
void md5_add(Md5 *m,const uint8_t *p,uint16_t n);
void md5_end(Md5 *m,uint8_t out[16]);
#endif

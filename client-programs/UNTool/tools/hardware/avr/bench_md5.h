#ifndef BENCH_MD5_H
#define BENCH_MD5_H
#include <stdint.h>
typedef struct { uint32_t h[4],bytes; uint8_t block[64],used; } BenchMd5;
void bench_md5_init(BenchMd5 *m);
void bench_md5_add(BenchMd5 *m,const uint8_t *p,uint16_t n);
void bench_md5_end(BenchMd5 *m,uint8_t out[16]);
#endif

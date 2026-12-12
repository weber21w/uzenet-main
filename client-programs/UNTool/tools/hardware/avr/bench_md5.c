/* RFC 1321 MD5 for matching esptool readback digests, not authentication. */
#include "bench_md5.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_dword(p) (*(p))
#define pgm_read_byte(p) (*(p))
#endif
static const uint32_t k[64] PROGMEM={
0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,
0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,
0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,
0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,
0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
static const uint8_t shifts[16] PROGMEM={7,12,17,22,5,9,14,20,4,11,16,23,6,10,15,21};
static uint32_t word(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void transform(BenchMd5 *m){
 uint32_t a=m->h[0],b=m->h[1],c=m->h[2],d=m->h[3];
 for(uint8_t i=0;i<64;i++){
  uint32_t f;uint8_t g,s;
  if(i<16){f=(b&c)|(~b&d);g=i;}
  else if(i<32){f=(d&b)|(~d&c);g=(5*i+1)&15;}
  else if(i<48){f=b^c^d;g=(3*i+5)&15;}
  else{f=c^(b|~d);g=(7*i)&15;}
  f+=a+pgm_read_dword(k+i)+word(m->block+4*g);
  s=pgm_read_byte(shifts+(i>>4)*4+(i&3));
  a=d;d=c;c=b;b+=(f<<s)|(f>>(32-s));
 }
 m->h[0]+=a;m->h[1]+=b;m->h[2]+=c;m->h[3]+=d;
}
void bench_md5_init(BenchMd5 *m){
 m->h[0]=0x67452301;m->h[1]=0xefcdab89;m->h[2]=0x98badcfe;m->h[3]=0x10325476;m->bytes=0;m->used=0;
}
void bench_md5_add(BenchMd5 *m,const uint8_t *p,uint16_t n){
 m->bytes+=n;
 while(n--){m->block[m->used++]=*p++;if(m->used==64){transform(m);m->used=0;}}
}
void bench_md5_end(BenchMd5 *m,uint8_t out[16]){
 uint32_t bits=m->bytes<<3;uint8_t pad=0x80;bench_md5_add(m,&pad,1);pad=0;
 while(m->used!=56)bench_md5_add(m,&pad,1);
 uint8_t length[8]={0};for(uint8_t i=0;i<4;i++)length[i]=(uint8_t)(bits>>(8*i));
 bench_md5_add(m,length,8);
 for(uint8_t i=0;i<16;i++)out[i]=(uint8_t)(m->h[i/4]>>(8*(i%4)));
}

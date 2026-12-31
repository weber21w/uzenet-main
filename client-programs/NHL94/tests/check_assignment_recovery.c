/* Reproduce the corrupt assignment index captured by the held-input soak. */
#include <stdio.h>
#include <stdlib.h>
#include "game.h"
int __flash_read(unsigned off,void*p,unsigned n){(void)off;(void)p;(void)n;return -1;}
static unsigned word(const uint8_t*p){return p[0]|(unsigned)p[1]<<8;}
int main(int argc,char**argv){
 if(argc!=2)return 2;FILE*f=fopen(argv[1],"rb");uint8_t h[14];if(!f||fread(h,1,14,f)!=14||memcmp(h,"NH94AR44",8)||word(h+8)!=sizeof(g)||fread(&g,1,sizeof(g),f)!=sizeof(g))return 2;fclose(f);
 unsigned o=word(h+10),assignment=word(h+12);if(o>=16||g.assnum[o]<8)return 2;assreplace(o,assignment);
 unsigned passed=g.assnum[o]<8&&g.asscur[o]==assignment&&g.asslist[o*8+g.assnum[o]]==assignment;
 printf("{\"passed\":%s,\"ring_recovered\":%s,\"original_glitch_equivalence_claimed\":false}\n",passed?"true":"false",passed?"true":"false");return passed?0:1;
}

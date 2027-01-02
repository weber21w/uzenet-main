#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef uint8_t u8;
#include "../QbertSpans.h"
static uint64_t mask(u8 x,u8 len) {
    return len==64?UINT64_MAX:((UINT64_C(1)<<len)-1)<<x;
}
int main(void) {
    unsigned cases=0;
    for(unsigned a=0;a<64;a++)for(unsigned alen=1;alen<=64-a;alen++){
        QbertSpan old={a,alen};
        for(unsigned b=0;b<64;b++)for(unsigned blen=1;blen<=64-b;blen++){
            QbertSpan out[2];u8 n=QbertSpanRepairs(old,b,blen,out);assert(n<=2);
            uint64_t coverage=0;
            for(unsigned i=0;i<n;i++){
                assert(out[i].len && out[i].x+out[i].len<=64);
                uint64_t part=mask(out[i].x,out[i].len);assert(!(coverage&part));coverage|=part;
            }
            assert(coverage==(mask(old.x,old.len)&~mask(b,blen)));cases++;
        }
    }
    printf("Span repair coverage passed %u overlapping, disjoint and complete-replacement pairs.\n",cases);
}

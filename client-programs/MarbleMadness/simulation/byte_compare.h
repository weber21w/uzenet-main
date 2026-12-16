#ifndef MM_BYTE_COMPARE_H
#define MM_BYTE_COMPARE_H
#include <stdint.h>
#ifdef __AVR__
uint8_t MmBytesDiffer(const void *,const void *,uint8_t);
#else
static inline uint8_t MmBytesDiffer(const void *first,const void *second,uint8_t count){
    const uint8_t *a=first,*b=second;
    while(count--){uint8_t difference=*a++^*b++;if(difference)return difference;}
    return 0;
}
#endif
#define MM_BYTES_DIFFER(a,b,n) \
    __extension__ ({ \
        enum { mm_fixed_count = __builtin_choose_expr(__builtin_constant_p(n),(n),-1) }; \
        (void)sizeof(char[(unsigned long)mm_fixed_count<=255UL?1:-1]); \
        MmBytesDiffer((a),(b),(uint8_t)mm_fixed_count); \
    })
#endif

#pragma once
#include <stdint.h>

/* Native bank2 EFD3..F038 projection, before visibility and F04B sorting.
   Inputs retain all U/V fractions and the native biased depth/camera. Screen
   X/Y deliberately wrap to bytes; Y high==128 is the native visible page.
   ground is the unsigned ordering key, including fractional addition carry.
   Converting a campaign viewport or choosing sprite offsets is separate. */
typedef struct __attribute__((packed)) {
    uint16_t ground;
    uint8_t x,y,y_high;
} MmActorProjection;
typedef char MmActorProjectionSize[sizeof(MmActorProjection)==5?1:-1];

static inline MmActorProjection MmActorProject(uint16_t u,uint16_t v,
        uint8_t u_fraction,uint8_t v_fraction,uint16_t depth,uint16_t camera){
    MmActorProjection out;
#ifdef __AVR__
    /* Native low-byte fractional subtraction supplies X's borrow; addition
       supplies the full U/V sum's carry. Drop the16-bit sum overflow before
       its unsigned half, exactly as EFD3 does. Early-clobber constraints keep
       all still-live input bytes disjoint from the three mutable outputs. */
    uint16_t ground=u;
    uint8_t x=u,frac=u_fraction;
    __asm__("cp %[frac],%[vf]\n\t"
            "sbc %[x],%A[v]\n\t"
            "subi %[x],128\n\t"
            "add %[frac],%[vf]\n\t"
            "adc %A[ground],%A[v]\n\t"
            "adc %B[ground],%B[v]\n\t"
            "lsr %B[ground]\n\t"
            "ror %A[ground]"
            : [ground] "+&r"(ground),[x] "+&d"(x),[frac] "+&r"(frac)
            : [v] "r"(v),[vf] "r"(v_fraction) : "cc");
    out.ground=ground;out.x=x;
#else
    uint8_t carry=((uint16_t)u_fraction+v_fraction)>255;
    out.ground=(uint16_t)(u+v+carry)>>1;
    out.x=(uint8_t)(128+(uint8_t)u-(uint8_t)v-(u_fraction<v_fraction));
#endif
    uint16_t y=out.ground+depth-(uint16_t)(camera-192u);
    out.y=y;out.y_high=y>>8;
    return out;
}

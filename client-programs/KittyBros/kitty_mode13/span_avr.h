/* The conversion tables are page aligned in paletteTable.h and link-checked.
 * Source and
 * destination pointers stay live while Z performs the palette lookups. */
#define KITTY_BLEND_ASM \
    "cpi %[pair],255\n\tbreq 74f\n\t" \
    "mov r30,%[pair]\n\tandi r30,15\n\tcpi r30,15\n\tbreq 71f\n\t" \
    "mov r30,%[pair]\n\tandi r30,240\n\tcpi r30,240\n\tbrne 73f\n\t" \
    "ld r30,%a[out]\n\tldi r31,hi8(PaletteExtendedToStandardTable)\n\tlpm r30,Z\n\t" \
    "andi r30,240\n\tandi %[pair],15\n\tor %[pair],r30\n\trjmp 73f\n\t" \
    "71: ld r30,%a[out]\n\tldi r31,hi8(PaletteExtendedToStandardTable)\n\tlpm r30,Z\n\t" \
    "andi r30,15\n\tandi %[pair],240\n\tor %[pair],r30\n\t" \
    "73: mov r30,%[pair]\n\tldi r31,hi8(PaletteStandardToExtendedTable)\n\tlpm %[pair],Z\n\t" \
    "st %a[out],%[pair]\n\t74: adiw %A[out],1\n\t"

#define KITTY_ALIGNED_SPAN(STEP, SWAP) do { \
    u8 pair; \
    __asm__ volatile( \
        "1: movw r30,%A[src]\n\tlpm %[pair],Z\n\t" STEP SWAP \
        KITTY_BLEND_ASM \
        "dec %[count]\n\tbrne 1b\n\t" \
        : [src] "+&w"(in),[out] "+&x"(out),[count] "+&d"(count),[pair] "=&d"(pair) \
        : : "r30","r31","cc","memory"); \
} while(0)

#define KITTY_SHIFTED_SPAN(STEP, SWAP_PREV, SWAP_NEXT) do { \
    u8 pair,previous,next; \
    __asm__ volatile( \
        "ldi %[previous],255\n\ttst %[left]\n\tbrne 1f\n\t" \
        "movw r30,%A[src]\n\tlpm %[previous],Z\n\t" STEP SWAP_PREV \
        "1: tst %[right]\n\tbreq 2f\n\tdec %[count]\n\t" \
        "2: tst %[count]\n\tbreq 4f\n\t" \
        "3: movw r30,%A[src]\n\tlpm %[next],Z\n\t" STEP SWAP_NEXT \
        "mov %[pair],%[previous]\n\tswap %[pair]\n\tandi %[pair],15\n\t" \
        "mov r30,%[next]\n\tswap r30\n\tandi r30,240\n\tor %[pair],r30\n\t" \
        "mov %[previous],%[next]\n\t" KITTY_BLEND_ASM \
        "dec %[count]\n\tbrne 3b\n\t" \
        "4: tst %[right]\n\tbreq 9f\n\tmov %[pair],%[previous]\n\t" \
        "swap %[pair]\n\tandi %[pair],15\n\tori %[pair],240\n\t" \
        KITTY_BLEND_ASM "9:\n\t" \
        : [src] "+&w"(in),[out] "+&x"(out),[count] "+&d"(count), \
          [pair] "=&d"(pair),[previous] "=&d"(previous),[next] "=&d"(next) \
        : [left] "r"(leftcut),[right] "r"(rightcut) \
        : "r30","r31","cc","memory"); \
} while(0)

static inline __attribute__((always_inline)) void KittyBlitSpanAvr(
    const u8 *in,u8 *out,u8 count,u8 leftcut,u8 rightcut,u8 flip,u8 shifted)
{
    if(!count)return;
    if(shifted){
        if(flip){KITTY_SHIFTED_SPAN("sbiw %A[src],1\n\t","swap %[previous]\n\t","swap %[next]\n\t");}
        else {KITTY_SHIFTED_SPAN("adiw %A[src],1\n\t","","");}
    }else{
        if(flip){KITTY_ALIGNED_SPAN("sbiw %A[src],1\n\t","swap %[pair]\n\t");}
        else {KITTY_ALIGNED_SPAN("adiw %A[src],1\n\t","");}
    }
}
#undef KITTY_SHIFTED_SPAN
#undef KITTY_ALIGNED_SPAN
#undef KITTY_BLEND_ASM

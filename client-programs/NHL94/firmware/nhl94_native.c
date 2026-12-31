/* Native ESP8266 profile for the same verified C gameplay model.
 * No bytecode interpreter or console CPU/PPU is used by this profile. */
#include "uzenet_coproc.h"
#include "nhl94_native_config.h"
#include "game.h"
static struct G *nhl94_state;
static coproc_ctx_t *nhl94_context;
static uint32_t nhl94_last_cycles,nhl94_max_cycles;
int __flash_read(unsigned off,void *out,unsigned n);
#define NHL_NATIVE_ARENA_STATE 1
#define g (*nhl94_state)
#define main nhl94_native_main
#include "../src/native/game.c"
#undef main
int __flash_read(unsigned off,void *out,unsigned n){
    if(!nhl94_context||!nhl94_context->plat.flash_read_fn||n>65535)return -1;
    return nhl94_context->plat.flash_read_fn(nhl94_context->plat.user,off,out,(uint16_t)n);
}
static uint32_t native_cycles(void){
#ifdef __XTENSA__
    uint32_t value;__asm__ volatile("rsr %0, ccount":"=a"(value));return value;
#else
    return 0; /* Host execution proves behavior, not ESP8266 speed. */
#endif
}
int nhl94_native_step(void *user,void *context,uint32_t model,uint32_t compatibility,
    const uint8_t *input,uint16_t input_len,uint8_t *output,uint16_t output_cap,uint16_t *output_len){
    (void)user;coproc_ctx_t *ctx=(coproc_ctx_t*)context;
    if(model!=NHL94_NATIVE_MODEL_ID||compatibility!=NHL94_NATIVE_COMPAT)return COPROC_ERR_UNSUPPORTED;
    *output_len=0;
    if(!input_len){
        if(!output_cap)return 0;
        if(output_cap<12)return COPROC_ERR_BAD_LENGTH;
        uint32_t info[3]={NHL94_NATIVE_COMPAT,nhl94_last_cycles,nhl94_max_cycles};
        memcpy(output,info,12);*output_len=12;return 0;
    }
    if(input_len!=28||(output_cap!=120&&output_cap<280)||!input||!output)return COPROC_ERR_BAD_LENGTH;
    uintptr_t start=((uintptr_t)ctx->arena+3u)&~(uintptr_t)3u;
    if(!ctx->arena||ctx->arena_cap<(start-(uintptr_t)ctx->arena)+sizeof(struct G))return COPROC_ERR_ARENA_OOM;
    nhl94_state=(struct G*)start;nhl94_context=ctx;
    uint32_t began=native_cycles();
    memcpy(host_input,input,28);nhl94_native_main();
    if(output_cap==120){memcpy(output,snapshot,96);memcpy(output+96,snapshot+256,24);*output_len=120;}
    else{memcpy(output,snapshot,280);*output_len=280;}
    nhl94_last_cycles=native_cycles()-began;
    if(nhl94_last_cycles>nhl94_max_cycles)nhl94_max_cycles=nhl94_last_cycles;
    nhl94_context=0;return 0;
}
#ifdef NHL94_NATIVE_TEST
/* Tests inspect arena placement; this function is absent from firmware. */
struct G *nhl94_native_test_state(void){return nhl94_state;}
#endif

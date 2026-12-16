#include "campaign_rules.h"
#include "terrain.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define memcpy_P memcpy
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
/* Generated native startup captures and checkpoint sampler proofs. */
#include "campaign_rules.inc"
#if defined(__AVR__) && defined(MM_WORLD_FRONT_CODE)
/* All consumers explicitly use pgm_read_*. Reuse the final12 bytes before
   the fixed palette pages instead of another ordinary PROGMEM interval. */
#define MM_CHECKPOINT_RAW_STORAGE __attribute__((section(".progmem.gcc.mm_checkpoint_raw")))
#endif
#include "campaign_checkpoints.inc"
uint8_t MmCourseRulesRead(uint8_t course,MmCourseRules *rules){
    if(course>=MM_COURSE_COUNT || !rules)return 0;
    memcpy_P(rules,mm_course_rules+course,sizeof *rules);return 1;
}
int16_t MmCheckpointRawDepth(uint8_t course,uint8_t checkpoint){
    for(uint8_t i=0;i<sizeof mm_checkpoint_raw/sizeof mm_checkpoint_raw[0];++i)
        if(pgm_read_byte(&mm_checkpoint_raw[i].course)==course && pgm_read_byte(&mm_checkpoint_raw[i].checkpoint)==checkpoint)
            return (int16_t)pgm_read_word(&mm_checkpoint_raw[i].depth);
    return SURFACE_VOID;
}

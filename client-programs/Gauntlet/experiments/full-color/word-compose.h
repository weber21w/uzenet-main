#ifndef FC_WORD_COMPOSE_H
#define FC_WORD_COMPOSE_H
#include <stdint.h>
#include <stddef.h>
/* Caller-owned state, not another hidden renderer buffer. Reset requires
 * restoring the preceding dynamic footprints before their LUTs are reused.
 * Tag0 is static; tags1..15 are reclaimed by the bounded rotating sweep.
 */
typedef struct {
    uint16_t camera_x,camera_y;
    uint16_t used,last_key,next_code;
    /* last_valid: bit0 word suffix valid; bit4 forces fresh full dictionaries
     * for independent reference fixtures; bit5 visible foreground copy only;
     * bit7 region draw; bit6 cached
     * aligned-actor region mask at FC_WORD_ACTOR_BITS. Encoder preserves flags. */
    uint8_t first_page,page,last_valid;
    uint8_t generation;
    uint16_t sweep;
} FullColorWordContext;
_Static_assert(sizeof(FullColorWordContext)==16 &&
    offsetof(FullColorWordContext,used)==4 &&
    offsetof(FullColorWordContext,last_key)==6 &&
    offsetof(FullColorWordContext,next_code)==8 &&
    offsetof(FullColorWordContext,first_page)==10 &&
    offsetof(FullColorWordContext,page)==11 &&
    offsetof(FullColorWordContext,last_valid)==12 &&
    offsetof(FullColorWordContext,generation)==13 &&
    offsetof(FullColorWordContext,sweep)==14,"Word encoder assembly context");
void FullColorWordComposeReset(FullColorWordContext *);
uint8_t FullColorWordOverlay(uint16_t,uint16_t,uint16_t,FullColorWordContext *);
/* World pixel Y in0..479; callers handle wrapped negative sprite Y first. */
uint8_t FullColorWordPhysicalRow(uint16_t);
void FullColorWordViewMove(uint16_t,uint16_t,FullColorWordContext *);
uint8_t FullColorWordActorFloor(uint8_t,uint8_t,uint8_t,uint8_t,FullColorWordContext *);
/* Internal batch entry: caller has loaded FC_WORD_ACTOR_INFO for this room. */
uint8_t FullColorWordActorFloorKnown(uint8_t,uint8_t,uint8_t,uint8_t,FullColorWordContext *);
void FullColorWordFrameInit(void);
void FullColorWordFrameRestore(FullColorWordContext *);
void FullColorWordPatchRestore(FullColorWordContext *);
/* Comparison scratch: Clear/Mark accumulate at FC_WORD_RESTORE_BITS;
 * Commit persists the mask before restoration reuses that scratch. */
void FullColorWordPatchClear(void);
uint8_t FullColorWordPatchCamera(uint16_t,uint16_t,FullColorWordContext *);
void FullColorWordPatchCommit(void);
void FullColorWordPatchMark(uint8_t,uint8_t,FullColorWordContext *);
void FullColorWordPatchSprite(uint16_t,uint16_t,FullColorWordContext *);
uint16_t FullColorWordPatchFootprint(uint16_t,uint16_t);
void FullColorWordRememberFootprint(uint16_t,uint16_t,uint16_t);
uint8_t FullColorWordOccupied(uint8_t,uint8_t);
uint8_t FullColorWordOccupiedPair(uint8_t,uint8_t);
uint8_t FullColorWordOccupiedTriple(uint8_t,uint8_t);
uint8_t FullColorWordMonsters(FullColorWordContext *);
uint8_t FullColorWordPatchMonsters(FullColorWordContext *,uint16_t);
#endif

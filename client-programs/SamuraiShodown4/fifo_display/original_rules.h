/* Recovered SNES interpreter primitives. See build/recovered-combat provenance.
 * Coordinates and durations remain in ORIGINAL units. The first standing
 * normal uses these data/overlap rules; other combat states remain provisional.
 */
#ifndef SFA2_ORIGINAL_RULES_H
#define SFA2_ORIGINAL_RULES_H
#include <stdint.h>

typedef struct {uint8_t phase,pending;} OriginalSpeed;
/* Consume the previous iteration's request BEFORE running this iteration.
 * One call means one logical outer iteration, not necessarily one video field. */
static inline uint8_t OriginalSpeedBegin(OriginalSpeed *s){
    uint8_t count=1+s->pending;s->pending=0;return count;
}
/* C0:6362. Returns the original skip-counter increment path. */
static inline uint8_t OriginalSpeedFinish(OriginalSpeed *s,uint16_t mask){
    if(s->pending){s->pending=0;return 1;}
    s->pending=!!(mask&((uint16_t)1<<s->phase));
    if(++s->phase==11)s->phase=0;
    return 0;
}

typedef struct {uint8_t duration,flags,pose,descriptor;} OriginalNormalEntry;
typedef struct {uint8_t entry,remaining;} OriginalNormal;
/* The caller reads four-byte entries from its chosen flash/SPI storage. No
 * implicit action exit: terminal flags are handled by the fighter state code. */
static inline uint8_t OriginalNormalAdvance(OriginalNormal *s){
    if(--s->remaining)return 0;
    s->entry++;
    return 1; /* Caller loads the next entry's duration. */
}
typedef struct {int8_t dx,dy,half_width;uint8_t half_height;} OriginalBox;
typedef struct {int16_t x,y;uint8_t flip;} OriginalOrigin;
static inline uint8_t OriginalOverlap(OriginalOrigin a,OriginalBox ab,
                                      OriginalOrigin b,OriginalBox bb){
    int16_t dx=(a.x+(a.flip?-ab.dx:ab.dx))-(b.x+(b.flip?-bb.dx:bb.dx));
    int16_t dy=(a.y-ab.dy)-(b.y-bb.dy);
    if(dx<0)dx=-dx;
    if(dy<0)dy=-dy;
    return dx<(int16_t)ab.half_width+bb.half_width &&
           dy<(int16_t)ab.half_height+bb.half_height;
}
#endif

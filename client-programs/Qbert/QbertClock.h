#ifndef QBERT_CLOCK_H
#define QBERT_CLOCK_H
#include <stdint.h>
/* One simulation tick per NTSC field, matching the cartridge's _update60.
 * Bound recovery after a long stall. Tile damage is recorded at mutation,
 * so completed transitions remain correct even between sparse displays. */
#define QBERT_MAX_BATCH 16
typedef struct { uint16_t field; uint8_t due; } QbertClock;
static inline void QbertClockReset(QbertClock *c,uint16_t field) {
    c->field=field;c->due=0;
}
static inline void QbertClockPoll(QbertClock *c,uint16_t field) {
    uint16_t elapsed=field-c->field;
    c->field=field;
    c->due=elapsed>=QBERT_MAX_BATCH || c->due+elapsed>=QBERT_MAX_BATCH ?
        QBERT_MAX_BATCH : c->due+elapsed;
}
static inline void QbertClockConsume(QbertClock *c) { if(c->due)c->due--; }
#endif

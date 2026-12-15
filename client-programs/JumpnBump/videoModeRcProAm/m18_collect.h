#ifndef M18_COLLECT_H
#define M18_COLLECT_H
#include <stdint.h>
/* At most four 16-byte descriptors, 240-pixel view; line+run<=168, fine_x<=7.
 * Active output holds four indices; columns output holds 12 sorted columns.
 * Return touched-count | active-count<<8. Overflow flag is only ever set. */
/* Experimental opaque allocation adds the final 31-byte map argument.
 * Bounding columns of active sprites are cleared to 255 before allocation;
 * supported standard masks can omit cells with no visible source pixels. */
uint16_t M18CollectSpriteColumns(const void *,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t *,uint8_t *
#if M18_OPAQUE_CELLS
    ,uint8_t *
#endif
    );
#endif

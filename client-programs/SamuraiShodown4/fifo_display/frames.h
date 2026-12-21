#include <stddef.h>
/* Fourteen-byte SPI graphics record, including its row-bounds index.
 * Recovered timing and combat tables remain separate. frames.json also
 * retains the earlier 32-byte interchange representation for analysis. */
typedef struct __attribute__((packed)) {
    u8 graphics[3],width,height;
    s8 draw_x,draw_y;
#if SAMSHO4_BUILD
    /* SS4 graphics flags occupy byte seven; clip timing is separate. */
    u8 flags;
    u16 next;
    u8 duration;
#else
    u8 duration;
    u16 next;
    u8 flags;
#endif
    s8 move_x;
    u16 bounds_index;
} FrameDescriptor;
typedef char FrameDescriptorMustBe14Bytes[sizeof(FrameDescriptor)==14?1:-1];
#if SAMSHO4_BUILD
typedef char Ss4GraphicsFlagsAtByteSeven[offsetof(FrameDescriptor,flags)==7?1:-1];
#endif
#include "frames.inc"
static void LoadFrameDescriptor(u16 id,FrameDescriptor *dst){
    AudioRead(FRAME_TABLE_OFFSET+(u32)id*sizeof(*dst),dst,sizeof(*dst));
}

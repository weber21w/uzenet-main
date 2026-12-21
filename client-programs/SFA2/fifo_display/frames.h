/* Fourteen-byte SPI graphics record, including its row-bounds index.
 * Recovered timing and combat tables remain separate. frames.json also
 * retains the earlier 32-byte interchange representation for analysis. */
typedef struct __attribute__((packed)) {
    u8 graphics[3],width,height;
    s8 draw_x,draw_y;
    u8 duration;
    u16 next;
    u8 flags;
    s8 move_x;
    u16 bounds_index;
} FrameDescriptor;
typedef char FrameDescriptorMustBe14Bytes[sizeof(FrameDescriptor)==14?1:-1];
#include "frames.inc"
static void LoadFrameDescriptor(u16 id,FrameDescriptor *dst){
    AudioRead(FRAME_TABLE_OFFSET+(u32)id*sizeof(*dst),dst,sizeof(*dst));
}

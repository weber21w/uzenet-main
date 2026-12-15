#ifndef JNB_NET_MEMORY_H
#define JNB_NET_MEMORY_H
/* Bank-zero regions. The compositor borrows the transport image only while
 * its loading guard owns the tiles. Idle-pump backup must precede edge cache. */
#define JNB_NET_STORE 0xd000u
#define JNB_NET_TILE_BACKUP 0xd140u
#define JNB_NET_STATE_BYTES 135u
/* AVR layout used by native online deadline fixtures; production asserts it. */
#define JNB_NET_WORLD_OFFSET 68u
#define JNB_NET_PADS_OFFSET 104u
#define JNB_NET_EPOCH_OFFSET 114u
#define JNB_NET_STREAM_OFFSET 118u
#define JNB_NET_CAPTURE_OFFSET 119u
#define JNB_NET_PHASE_OFFSET 122u
#define JNB_NET_STARTED_OFFSET 124u
#define JNB_NET_LOADED_OFFSET 126u
#define JNB_NET_CONFIGURED_OFFSET 133u
#endif

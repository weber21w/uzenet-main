/* Shared by C and assembly. Each scratch slot costs 32 pixel + 2 cell bytes. */
#define CAPACITY 53
#if CHAIN_IMAGE == 3 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5
/* No network/chat queues in the local bundled fight; spend the RAM on
 * four more scratch tiles to avoid composited SPI rereads mid-frame. */
#undef CAPACITY
#define CAPACITY 57
#endif

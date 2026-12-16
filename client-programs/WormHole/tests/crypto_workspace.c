#include <stdint.h>
/* The same optional 640-byte PAKE scratch layout used by the ROM. */
static union { uint16_t align; uint8_t bytes[768]; } scratch;
uint8_t *const uw_crypto_workspace=scratch.bytes;

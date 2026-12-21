#pragma once
#include <stdint.h>
/* Reader addresses WORLD.DAT (SD file, host file, or a paged SPI cache).
 * Return 1 only if every requested byte was read. No decompression needed.
 */
typedef uint8_t (*WorldRead)(uint32_t offset,void *dst,uint16_t bytes);
uint8_t WorldRoom(WorldRead read,uint8_t group,uint8_t room,uint8_t state,
                  uint8_t *objects80,uint8_t *tiles320);

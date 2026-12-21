#include "world.h"
uint8_t WorldRoom(WorldRead read,uint8_t group,uint8_t room,uint8_t state,
                  uint8_t *objects80,uint8_t *tiles320) {
    if(group>3 || (group==3 && room>=32) || state>1) return 0;
    uint8_t b[4];
    uint32_t directory=32UL+((uint16_t)group*256+room)*8UL+state*4;
    if(!read(directory,b,4)) return 0;
    uint32_t address=(uint32_t)b[0]|(uint32_t)b[1]<<8|(uint32_t)b[2]<<16|(uint32_t)b[3]<<24;
    if(address==0xFFFFFFFFUL) return 0;
    /* The caller validates/mounts the versioned header once. */
    if(objects80 && !read(address,objects80,80)) return 0;
    return !tiles320 || read(address+80,tiles320,320);
}

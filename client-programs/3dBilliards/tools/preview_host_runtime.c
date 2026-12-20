#include <uzebox.h>

struct SpriteStruct sprites[MAX_SPRITES];
u8 vram[32*32];
struct ScreenType Screen;
u8 free_tile_index;
u16 host_joypad;

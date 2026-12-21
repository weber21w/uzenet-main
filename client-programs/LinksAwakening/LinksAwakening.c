/* Native movement milestone. Static collision comes from original physical
 * room objects. Subpixel physics, interactions, entities and audio remain. */
#include <uzebox.h>
#include <string.h>
#include "storage.h"

volatile u8 ladx_room;
volatile u8 ladx_ready;
volatile u16 ladx_frames;
volatile u8 ladx_blocked;
u16 ladx_bg_room_checksum;
static u8 room_index;
static u8 link_tile;
static u8 physics[80];
static u8 spawn_x, spawn_y;

static u8 Walkable(u8 flag)
{
    /* Ground, shallow water, grass and lowered blocks. Doors, ledges and
     * removable obstacles stay blocked until their interactions exist. */
    return flag==0 || flag==5 || flag==6 || flag==9;
}

static u8 CanStand(u8 x, u8 y)
{
    u8 left=(x+3)>>4, right=(x+12)>>4;
    u8 top=((y+8-16)>>4)*10, bottom=((y+15-16)>>4)*10;
    return Walkable(physics[top+left]) && Walkable(physics[top+right]) &&
           Walkable(physics[bottom+left]) && Walkable(physics[bottom+right]);
}

static u8 LoadRoom(u8 index)
{
    u8 header[12], buffer[64], palette[16];
    u32 base = (u32)index * LADX_RECORD_SIZE;
    u16 length, checksum=0;
    SetSpriteVisibility(false);
    WaitVsync(2);
    memset(vram, 0, VRAM_SIZE);
    if (!LadxBgCheckRoom(index,&ladx_bg_room_checksum)) return 0;
    if (!LadxCacheRead(base, header, sizeof(header))) return 0;
    if (memcmp(header, "LAR1", 4) || header[4] != 2 || header[6] < 5 || header[6] > RAM_TILES_COUNT-9 ||
        header[7] != header[6]-4) return 0;
    length = header[8] | ((u16)header[9]<<8);
    if (length != 16+360+(u16)header[6]*32+320+80+162) return 0;
    for (u16 offset=0; offset<length;){
        u16 n=length-offset;
        if (n>sizeof(buffer)) n=sizeof(buffer);
        if (!LadxCacheRead(base+12+offset, buffer, n)) return 0;
        for (u8 i=0; i<n; ++i) checksum+=buffer[i];
        offset+=n;
    }
    if (checksum != (header[10] | ((u16)header[11]<<8))) return 0;
    if (!LadxCacheRead(base+LADX_PHYSICS_OFFSET(header[6]), physics, sizeof(physics))) return 0;
    if (!LadxCacheRead(base+LADX_PHYSICS_OFFSET(header[6])+80, buffer, 2)) return 0;
    spawn_x=buffer[0]; spawn_y=buffer[1];
    if (spawn_x>144 || spawn_y<16 || spawn_y>128 || !CanStand(spawn_x,spawn_y)) return 0;
    LadxCacheRead(base+12, palette, sizeof(palette));
    LadxCacheRead(base+12+16+360, ram_tiles, (u16)header[6]*32);
    /* Validate every index before giving the assembly scanout a pointer. */
    for (u16 offset=0; offset<360; offset+=20){
        LadxCacheRead(base+12+16+offset, buffer, 20);
        for (u8 i=0; i<20; ++i) if (buffer[i]>=header[7]) return 0;
    }
    SetUserRamTilesCount(header[6]);
    WaitVsync(1);
    Vm14SetPalette(palette);
    LadxCacheRead(base+12+16, vram, 360);
    link_tile=header[7];
    ladx_room=header[5];
    sprites[0].tileIndex=link_tile;
    sprites[0].flags=SPRITE_RAM | SPRITE_SIZE_16;
    sprites[0].x=spawn_x;
    sprites[0].y=spawn_y;
    room_index=index;
    SetSpriteVisibility(true);
    return 1;
}

/* Test the destination before changing rooms, keeping a blocked edge stable.
 * The full destination checksum is verified by LoadRoom before it is shown. */
static u8 CanEnter(u8 index, u8 x, u8 y)
{
    u8 header[12], flag;
    u8 cells[4]={((y+8-16)>>4)*10+((x+3)>>4), ((y+8-16)>>4)*10+((x+12)>>4),
                 ((y+15-16)>>4)*10+((x+3)>>4), ((y+15-16)>>4)*10+((x+12)>>4)};
    u32 base=(u32)index*LADX_RECORD_SIZE;
    if (!LadxCacheRead(base,header,sizeof(header))) return 0;
    if (memcmp(header,"LAR1",4) || header[4]!=2 || header[6]<5 || header[6]>RAM_TILES_COUNT-9) return 0;
    base+=LADX_PHYSICS_OFFSET(header[6]);
    for (u8 i=0;i<4;++i){
        if (!LadxCacheRead(base+cells[i],&flag,1) || !Walkable(flag)) return 0;
    }
    return 1;
}

static u8 Step(s8 dx, s8 dy)
{
    s16 x=(s16)sprites[0].x+dx, y=(s16)sprites[0].y+dy;
    u8 next=255;
    if (x<0){ if (room_index==1) next=0; x=144; }
    else if (x>144){ if (room_index==0) next=1; x=0; }
    else if (y<16){ if (room_index==2) next=0; y=128; }
    else if (y>128){ if (room_index==0) next=2; y=16; }
    else {
        if (CanStand(x,y)){ sprites[0].x=x; sprites[0].y=y; return 1; }
        ladx_blocked |= dx ? 1 : 2;
        return 1;
    }
    if (next==255 || !CanEnter(next,x,y)){ ladx_blocked |= dx ? 1 : 2; return 1; }
    ladx_ready=0;
    if (!LoadRoom(next)) return 0;
    sprites[0].x=x; sprites[0].y=y;
    ladx_ready=1;
    return 1;
}

int main(void)
{
    u16 previous=0;
    memset(ram_tiles, 0, RAM_TILES_COUNT*VM14_TILE_BYTES);
    memset(vram, 0, VRAM_SIZE);
    for (u8 i=0; i<MAX_SPRITES; ++i) sprites[i].flags=SPRITE_OFF;
    SetSpriteVisibility(false);
    if (!LadxStorageInit()) goto error;
    if (!LoadRoom(0)){ ladx_storage_status=7; goto error; }
    ladx_ready=1;
    for (;;){
        WaitVsync(1);
        ++ladx_frames;
        ladx_blocked=0;
        u16 keys=ReadJoypad(0), pressed=keys & ~previous;
        previous=keys;
        if (pressed & BTN_A){
            ladx_ready=0;
            if (!LoadRoom((room_index+1)%LADX_ROOM_COUNT)){ ladx_storage_status=7; goto error; }
            ladx_ready=1;
        }
        if (pressed & BTN_START){ sprites[0].x=spawn_x; sprites[0].y=spawn_y; }
        s8 dx=((keys & BTN_RIGHT)!=0)-((keys & BTN_LEFT)!=0);
        s8 dy=((keys & BTN_DOWN)!=0)-((keys & BTN_UP)!=0);
        if ((dx && !Step(dx,0)) || (dy && !Step(0,dy))){ ladx_storage_status=7; goto error; }
        if (pressed & BTN_B) sprites[0].flags ^= SPRITE_FLIP_X;
    }
error:
    ladx_ready=0;
    SetSpriteVisibility(false);
    /* Visible red bars encode the status even without the API debugger. */
    memset(vram,0,VRAM_SIZE);
    memset(ram_tiles,0x11,32);
    {
        u8 colors[16]={0,7};
        Vm14SetPalette(colors);
        memset(ram_tiles+32,0,32);
        for (u16 i=0;i<VRAM_SIZE;++i) vram[i]=1;
        for (u8 i=0;i<ladx_storage_status;++i) vram[20+i*2]=0;
    }
    for (;;) WaitVsync(1);
}

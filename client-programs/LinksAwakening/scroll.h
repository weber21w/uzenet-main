/* 128 KiB layout: combined attributes at 19400, palette at 19700,
   and a 320x128 (or 160x256) packed image at 1A000..1EFFF.
   Gameplay's scratch tiles become staging space while actors are paused. */
static void ScrollRoute(u8 room,u8 x,u8 y,u8 direction){
    u8 horizontal=direction>=2,reverse=direction==1 || direction==2;
    u8 stride=horizontal?160:80,columns=horizontal?40:20;
    u8 oldpal=0,newpal=0,limit=horizontal?20:16;
    scroll_state=1;scroll_step=0;live_busy=1;
    /* Input/warp checks may have used part of this frame. Start SD staging
       with a full user-time interval rather than its remaining tail. */
    ScrollWait(1);
    for(u16 i=0;i<320;++i)if((attributes[i]&7)>=oldpal)oldpal=(attributes[i]&7)+1;
    if(!WorldLoad(room)){live_error=3;goto failed;}
#if CHAIN_IMAGE == 6
    /* WorldLoad may finish near its last SD interval's deadline. Give
     * destination patches and the first staged row their own intervals. */
    if(interior==241)ScrollWait(1);
#endif
    RoomPatches(room);
#if CHAIN_IMAGE == 6
    if(interior==241)ScrollWait(1);
#endif
    SpiRamReadInto(0,ASSET_ATTRIBUTES,pixels,320);
    for(u16 i=0;i<320;++i)if(((u8*)pixels)[i]>=newpal)newpal=((u8*)pixels)[i]+1;
    if(oldpal+newpal>7){
        /* Some dungeon pairs need eight independent BG palettes. Keep their
           exact colors and use a direct redraw rather than corrupt a palette. */
        world_room=room;LoadOpening(4);OpeningBackground();
        actors[0].x=x;actors[0].y=y;actors[0].dir=direction;OpeningHud();goto failed;
    }
    memcpy(pixels,live_palette,128);
    SpiRamReadInto(0,ASSET_PALETTES,(u8*)pixels+oldpal*16,newpal*16);
    SpiRamWriteFrom(1,0x9700,pixels,128);
    /* Build both panels without touching the currently scanned framebuffer. */
    for(u8 row=0;row<16;++row){
        u16 oldbase=0xa000+(u16)row*8*stride+(reverse?(horizontal?80:10240):0);
        u16 newbase=0xa000+(u16)row*8*stride+(!reverse?(horizontal?80:10240):0);
        SpiRamReadInto(0,(u16)row*640,pixels,640);
        for(u8 col=0;col<20;++col)vram[col]=col;
        for(u8 line=0;line<8;++line){
            SpiRamReadInto(1,FRAMEBUFFER+((u16)row*8+line)*80,sprite,80);
            SpiRamWriteFrom(1,oldbase+(u16)line*stride,sprite,80);
            FlushRun(newbase+(u16)line*stride,vram,20,line*4);
        }
        u16 oldattr=0x9400+(u16)row*columns+(reverse?(horizontal?20:320):0);
        u16 newattr=0x9400+(u16)row*columns+(!reverse?(horizontal?20:320):0);
        SpiRamWriteFrom(1,oldattr,attributes+row*20,20);
        SpiRamReadInto(0,ASSET_ATTRIBUTES+row*20,sprite,20);
        for(u8 col=0;col<20;++col)sprite[col]+=oldpal;
        SpiRamWriteFrom(1,newattr,sprite,20);
        ScrollWait(1);
    }
    SpiRamReadInto(1,0x9700,live_palette,128);
    scroll_state=2;live_stride=stride;
    for(u8 step=0;step<=limit;++step){
        u8 offset=reverse?limit-step:step;
        for(u8 row=0;row<16;++row)
            SpiRamReadInto(1,0x9400+(u16)row*columns+(horizontal?offset:(u16)offset*20),attributes+row*20,20);
        live_origin=0xa000+(horizontal?(u16)offset*4:(u16)offset*640);
        scroll_step=step; /* Publish only after its attributes and source. */
        ScrollWait(1);
    }
    /* Keep showing the last scroll frame while restoring the gameplay image. */
    scroll_state=3;
    for(u8 row=0;row<16;++row){
        SpiRamReadInto(0,(u16)row*640,pixels,640);
        for(u8 col=0;col<20;++col)vram[col]=col;
        for(u8 line=0;line<8;++line)FlushRun(FRAMEBUFFER+((u16)row*8+line)*80,vram,20,line*4);
        ScrollWait(1);
    }
    memset(vram,255,360);previous_count=live_count=0;
    live_origin=FRAMEBUFFER;live_stride=80;world_room=room;
    LoadOpening(4);actors[0].x=x;actors[0].y=y;actors[0].dir=direction;
    OpeningHud();
failed:
    scroll_state=0;live_busy=0;
}

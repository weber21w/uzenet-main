/* Original changed-camera block from Prepare. */
static void DescriptorWindowReference(u8 tx,u8 ty){
    if(tx!=cached_x||ty!=cached_y){
        s16 dx=((tx-cached_x+32)&63)-32,dy=ty-cached_y;
        u8 reuse=cached_x!=255&&dx>=-1&&dx<=1&&dy>=-1&&dy<=1;
        for(u8 i=0;i<25;++i){
            u8 y=reuse&&dy<0?24-i:i;
            u8 *row=(u8 *)pgm_read_word(s240_map_rows+y);
            u8 world_y=ty+y;if(world_y>=60)world_y=59;
            s8 source_y=y+dy;
            if(reuse&&source_y>=0&&source_y<25){
                u8 *source=(u8 *)pgm_read_word(s240_map_rows+source_y);
                MoveDescriptors(row+(dx<0),source+(dx>0),dx?30:31);
                if(dx){
                    u8 edge=dx>0?30:0,world_x=tx+edge;
#if GAUNTLET_WRAP_RENDERER
                    world_x&=63;
#else
                    if(world_x>=64)world_x=63;
#endif
                    ReadDescriptors(7968+(u16)world_y*64+world_x,row+edge,1);
                }
                continue;
            }
            u8 n=64-tx;if(n>31)n=31;
            ReadDescriptors(7968+(u16)world_y*64+tx,row,n);
#if GAUNTLET_WRAP_RENDERER
            if(n<31)ReadDescriptors(7968+(u16)world_y*64,row+n,31-n);
#else
            if(n<31)row[30]=row[n-1];
#endif
        }
        cached_x=tx;cached_y=ty;++gauntlet_vram_updates;
        if(s240_busy)s240_busy=2;
    }
}

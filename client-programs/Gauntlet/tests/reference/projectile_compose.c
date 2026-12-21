/* Original per-projectile loop from PlayerSpritesDraw, for differential tests. */
static void ComposeProjectileReference(s16 px,s16 py){
    u8 *art=s240_pair_lut,*slots=art+144;
    u8 fx=px&7,fy=py&7,left=((u16)px&511)>>3;
    ProjectileSlots(left,py>>3,slots);
    for(u8 y=0;y<8;++y){
        u8 yy=y+fy,*line=slots+(yy>>3)*3;
        const u8 *source=art+y*4;
        if(line[0]==254||line[1]==254){
            u8 mask=ProjectileRowMask(source,fx);
            for(u8 col=0;col<2;++col,mask>>=1){
                if(!(mask&1)||line[col]!=254)continue;
                if(sprite_count>=26){line[col]=255;continue;}
                u8 tx=(left+col)&63,ty=(py+y)>>3;
                u8 *row=(u8 *)pgm_read_word(s240_map_rows+ty-cached_y);
                line[col]=SpriteBackground(tx,ty,row[(tx-cached_x)&63]-((u16)s240_lut>>8));
                art[155]=0;
            }
        }
        ComposeHeroRow(source,line,s240_cache+(u16)(yy&7)*256,fx,0,4);
    }
}

/* Original projectile selection/loading loop from PlayerSpritesDraw. */
static void DrawShotsReference(u8 budget){
    u8 *art=s240_pair_lut;
    art[254]=budget;art[255]=0;
    u8 first=monster_tick%10;
    for(u8 draw=0;draw<12;++draw){
        u8 i=draw;
        if(draw>=2){i+=first;if(i>=12)i-=10;}
        Shot *shot=i<2?shots+i:(Shot *)(art+248);
        if(i>=2){if((i&1)!=(monster_tick&1)||!art[254])continue;FireballGet(i-2,shot);}
        if(!shot->life)continue;
        if(i>=2)--art[254];
        u8 bank=player_count==2?i:0;
        if(i<2)TestRead(126400UL+(u16)bank*256+(u16)shot->direction*32,art,32);
        else if(!art[255]){FireballArt();art[255]=1;}
        s16 px=(s16)shot->x-2,py=(s16)shot->y-2;
        ComposeProjectile(px,py);
    }
}

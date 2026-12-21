/* Original NES corridor guidance. Retained for assembly equivalence checks. */
static u8 PlayerGuideReference(s8 x,s8 y){
    for(s8 side=-1;side<=1;side+=2){
        s8 gx=x?x:side,gy=y?y:side;
        if(!PlayerClear((s16)player_px+gx,(s16)player_py+gy,0))continue;
        u8 speed=pgm_read_byte(hero_diagonal+(player_class|(player_upgrades&4)));
        while(speed>1&&!PlayerClear((s16)player_px+gx*speed,(s16)player_py+gy*speed,0))--speed;
        player_px+=gx*speed;player_py+=gy*speed;player_moves+=2*speed;player_attack=0;
        player_direction=gy>0?(gx>0?1:7):(gx>0?3:5);
        return 1;
    }
    return 0;
}

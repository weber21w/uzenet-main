/* Original movement dispatch and its inlined PlayerStep helper. */
static void PlayerStepReference(s8 x,s8 y){
    if(!PlayerObstruction((s16)player_px+x,(s16)player_py+y)){
        player_px+=x;player_py+=y;++player_moves;player_attack=0;
    }
}
static void PlayerAxisReference(s8 x,s8 y,u8 speed,u8 guide,u8 prior_work){
    s16 px=player_px+x*speed,py=player_py+y*speed;
    if(!PlayerObstruction(px,py)){player_px=px;player_py=py;player_moves+=speed;player_attack=0;}
    else {
        u16 hit=PlayerObstruction((s16)player_px+x,(s16)player_py+y);
        if(hit&256){BumpMonster(hit);return;}
        if(hit&512){BumpObject(hit);return;}
        if(hit&&interaction_work==prior_work&&guide&&PlayerGuide(x,y))return;
        for(u8 i=0;i<speed&&!player_transition&&interaction_work==prior_work;++i)PlayerStepReference(x,y);
    }
}

/* MKPROP decoy_proc: independent child, visited immediately after its owner.
 * Keep full roots and the actual captured object image through interruptions. */
static void CloneStart(u8 i){
    mk_clone_stamp[i]=mk_input_clock;
    AudioHit(MK_CLONE_BURST_SFX,i);
    if(PsxDistance()<4)return;
    volatile MkClone *c=&mk_clone[i];
    c->x=NativeX(i)+(48L<<16);
    c->y=(s32)prop_origin[i]*65536L+prop_fraction[i];
    clone_first=c->y<=mk_clone[1-i].y?i:1-i;
    c->picture=prop_saved[i]|((u16)attack_facing[i]<<15);
    c->death=0;c->age=1;
}
static void CloneStep(u8 i){
    volatile MkClone *c=&mk_clone[i];if(!c->age)return;
    if(c->death){if(!--c->death)c->age=0;return;}
    u8 age=c->age-1,end=10+((1-i)&&!mk_game_mode?32:42),hit=0;
    if(age<10)c->x+=(c->picture&0x8000?3L:-3L)*65536L;
    if(age>10){
        u8 target=1-i;
        u8 block=target&&!mk_game_mode?(!mk_action[target]&&mk_stance[target]>=2&&mk_stance[target]<=3):
            (CombatKeys(target)&BTN_X)&&!mk_no_block[target]&&!PsxAirborne(target);
        if(!block){
            PsxBox b=PsxImageBox(1,c->picture);
            s16 w=b.right-b.left,h=b.bottom-b.top;
            s16 sx=(w>>3)+(w>>2),sy=(h>>3)+(h>>2);
            s16 x=c->x>>16,y=(s16)(c->y>>16)-pgm_read_byte(psx_ground+1);
            b.left+=sx+x;b.right+=x-sx;b.top+=sy+y;b.bottom+=y-sy;
            hit=PsxOverlap(b,PsxHurt(target,128));
            if(hit){react_pending[target]=254;mk_button_mode[target]=0;}
        }
    }
    if(hit||age==end+36){c->death=3;AudioHit(MK_CLONE_BURST_SFX,i);}
    else if(age>=end&&(age-end)%3==0)c->x+=((age-end)%6? -3L:3L)*65536L;
    c->age++;
}

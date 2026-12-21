/* Native hideout combat. Art, room geometry, doors and dialogue are ROM exports. */
static u8 hideout_step,hideout_phase,hideout_timer,hideout_intro,hideout_hurt[6];
static u8 hideout_shots,hideout_lift,hideout_jump,hideout_death;
static s8 hideout_dx;
static u8 HideoutFlags(void){return SpiRamReadU8(1,BOWWOW_FLAGS+selection);}
static void HideoutFlag(u8 bit){SpiRamWriteU8(1,BOWWOW_FLAGS+selection,HideoutFlags()|bit);}
static void HideoutLoad(void){
    hideout_step=hideout_phase=hideout_intro=hideout_shots=hideout_lift=hideout_jump=hideout_death=0;
    hideout_timer=32;memset(hideout_hurt,0,sizeof hideout_hurt);
    for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;
        e->hp=e->stun==228?8:e->stun==109?1:2;
        if(!(SpiRamReadU8(1,TAIL_ITEMS+selection)&TAIL_FULL_MOON_CELLO) ||
           (HideoutFlags()&2) || (e->stun==228 && (HideoutFlags()&1)))e->hp=0;
        e->dir=e->stun==20?2:0;
    }
}
static void HideoutText(void){
    /* This frozen scene owns the scroll staging buffer until it closes. */
    for(u16 i=0;i<640;i+=32){
        SpiRamReadInto(0,21000+i,sprite,32);SpiRamWriteFrom(1,0x9800+i,sprite,32);
    }
    dialogue=254;dialogue_page=0;dialogue_base=0x1800;
    dialogue_pages=SpiRamReadU8(1,0x9800);attack=0;DialogueBox();
}
static void HideoutActor(Actor *e,u8 index){
    if(hideout_hurt[index]&4)return;
    u8 pose=e->dir*2+((opening_tick>>3)&1);
    if(e->stun==228){
        pose=(hideout_phase==3?12:hideout_phase==2?4:hideout_phase==1?2:0)+((opening_tick>>3)&1);
        if(e->dir==2 && pose<6)pose+=6;
    }else if(e->stun==109)pose=(opening_tick>>4)&1;
    else if(e->stun==12){Draw(e->x,e->y,59+(e->dir&3));return;}
    const u8 *at=hideout_poses+pgm_read_word(hideout_poses_offsets+world_room)+(u16)pose*13;
    u8 n=pgm_read_byte(at++);
    while(n--){
        s8 dx=pgm_read_byte(at++),dy=pgm_read_byte(at++);u8 frame=pgm_read_byte(at++);
        s16 x=(s16)e->x+dx,y=(s16)e->y+dy-(e->stun==228?hideout_lift:0);
        if(x>=0 && x<=144 && y>=0 && y<=112)Draw(x,y,192+frame);
    }
}
static void HideoutDoors(void){
    if(world_room>=3 || exploration)return;
    u8 count=world_room?4:2,alive=0;
    for(u8 i=0;i<entity_count;++i)if(actors[i+1].hp && actors[i+1].stun!=12)alive=1;
    if(!hideout_step){
        if(alive && ((world_room==1 && actors[0].y>96) || (world_room==2 && actors[0].x<24)))return;
        hideout_step=alive?1:count+2;
    }
    if(hideout_step==count+1){if(alive)return;++hideout_step;Sfx(SFX_TREASURE);}
    if(hideout_step>count*2+1)return;
    u8 opened=hideout_step>count,part=hideout_step-(opened?count+2:1);
    static const u8 cells[3][4] PROGMEM={{1,2,0,0},{71,72,39,49},{30,40,39,49}};
    u8 cell=pgm_read_byte(&cells[world_room][part]);
    PatchObject(cell,12408+(u16)(part+(opened?count:0))*132);physics[cell]=opened?0:1;
    ++hideout_step;
}
static void HideoutDamage(u8 amount){
    if(invincible || jump_time)return;
    actors[0].hp=actors[0].hp>amount?actors[0].hp-amount:0;
    invincible=60;Sfx(SFX_HURT);OpeningHud();
}
static void HideoutShot(Actor *e){
    Actor *p=FreeActor();if(!p)return;
    *p=(Actor){e->x,e->y,ChaseDirection(e),1,12,0};Sfx(SFX_ARROW);
}
static void HideoutKing(Actor *e){
    if(hideout_death){
        if(!--hideout_death){e->hp=0;e->stun=0;HideoutFlag(1);Sfx(SFX_TREASURE);}
        return;
    }
    if(!hideout_intro){
        if(hideout_timer)--hideout_timer;
        else{hideout_intro=1;HideoutText();hideout_timer=128;}
        return;
    }
    if(hideout_timer)--hideout_timer;
    if(hideout_phase==0){
        u8 t=opening_tick%12;hideout_lift=t*(12-t)/16;
        e->dir=actors[0].x<e->x?2:3;
        if(!(opening_tick&31))HideoutShot(e);
        if(!(opening_tick&1) && e->y>24 && e->y<88)Move(e,0,actors[0].y>e->y?1:-1);
        if(!hideout_timer){hideout_phase=1;hideout_timer=48;hideout_shots=0;}
    }else if(hideout_phase==1){
        hideout_lift=0;e->dir=actors[0].x<e->x?2:3;
        if(!hideout_timer){hideout_phase=2;hideout_timer=34;hideout_dx=Dx(e->dir);}
    }else if(hideout_phase==2){
        u8 wall=e->x<=20 || e->x>=120;
        for(u8 i=0;i<2 && !wall;++i)wall=!Move(e,hideout_dx,0);
        if(wall){hideout_phase=3;hideout_timer=96;hideout_jump=26;Sfx(SFX_BUMP);}
        else if(!hideout_timer){hideout_phase=4;hideout_timer=64;}
    }else if(hideout_phase==3){
        if(hideout_jump){u8 t=--hideout_jump;hideout_lift=(u16)t*(26-t)/10;}
        else hideout_lift=0;
        if(!hideout_timer){hideout_phase=4;hideout_timer=64;}
    }else if(!hideout_timer){hideout_phase=0;hideout_timer=128;}
}
static void HideoutFrame(void){
    Actor *a=actors;u8 sx=0,sy=0;
    if(attack==14)Sword(&sx,&sy);
    if(world_room==0 && actors[1].hp && !hideout_intro && ++hideout_timer>=64){hideout_intro=1;HideoutText();return;}
    for(u8 i=0;i<entity_count;++i){
        Actor *e=actors+i+1;
        if(hideout_hurt[i])--hideout_hurt[i];
        if(!e->hp){DropUpdate(e);continue;}
        if(e->stun==109){
            if(!(HideoutFlags()&2) && Near(a->x,a->y,e->x,e->y,16)){
                HideoutFlag(2);HideoutText();MusicEvent(0x10);
            }else if((HideoutFlags()&2) && !Near(a->x,a->y,e->x,e->y,24) && !(opening_tick&1))
                Move(e,Dx(ChaseDirection(e)),Dy(ChaseDirection(e)));
            continue;
        }
        if(e->stun==12){
            if(e->x<8 || e->x>136 || e->y<8 || e->y>104 || !Move(e,Dx(e->dir)*2,Dy(e->dir)*2)){e->hp=0;e->stun=0;continue;}
            if(!jump_time && Near(a->x,a->y,e->x,e->y,10)){
                if(shield_use && Facing(a,e))Sfx(SFX_SHIELD);else HideoutDamage(1);
                e->hp=e->stun=0;
            }
            continue;
        }
        if(e->stun==228){HideoutKing(e);if(!e->hp || dialogue || hideout_death)continue;}
        if(!hideout_hurt[i] && attack==14 && Near(sx,sy,e->x,e->y,e->stun==228?18:13)){
            u8 vulnerable=e->stun==228?hideout_phase==3:e->stun!=20 || !Facing(e,a);
            if(vulnerable){
                --e->hp;hideout_hurt[i]=32;Sfx(SFX_HIT);
                if(!e->hp){
                    if(e->stun==228){e->hp=255;hideout_death=96;hideout_phase=3;hideout_jump=hideout_lift=0;Sfx(SFX_EXPLODE);}
                    else{e->hp=0;e->stun=DROP_POOF;e->frame=16;e->dir=DropChoice(e->x,e->y);}
                    continue;
                }
            }else Sfx(SFX_POKE);
        }
        if(e->stun!=228 && !hideout_hurt[i]){
            if(e->frame)--e->frame;
            else{e->frame=32;e->dir=ChaseDirection(e);if(e->stun==11)HideoutShot(e);}
            if(!(opening_tick&1) && !Move(e,Dx(e->dir),Dy(e->dir)))e->dir^=1;
        }
        if(e->hp && !(e->stun==228 && hideout_phase==3) && Near(a->x,a->y,e->x,e->y,e->stun==228?18:12)){
            if(e->stun!=228 && shield_use && Facing(a,e))Sfx(SFX_SHIELD);
            else HideoutDamage(e->stun==228 && hideout_phase==2?2:1);
        }
    }
}

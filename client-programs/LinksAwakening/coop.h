/* Permanent facts are merged, not replayed as commands. A repeated snapshot
 * cannot duplicate a reward. Each physical player's selected file gets the
 * shared key equipment and one copy of each shared one-time reward. */
static u8 coop_patch_index;
static u16 coop_hud;
static void CoopResetView(void){coop_dirty=coop_patch_index=coop_hud=0;}
static u16 CoopEvents(void){
    u8 bit=1<<selection;
    return !!(shields&bit) | (!!(swords&bit)<<1) | (!!(field_shells&bit)<<2) |
        (!!(forest_chests&bit)<<3) | (!!(cave_chests&bit)<<4) |
        (!!(owl_seen&bit)<<5) | (!!(forest_seen&bit)<<6) | ((u16)FieldFlags(selection)<<7);
}
static void CoopPose(volatile u8 *p){
    p[0]=opening_room?world_room:0xa2;
    p[1]=screen!=4 || scroll_state || opening_phase!=3?255:opening_room?interior:254;
    p[2]=actors[0].x;p[3]=actors[0].y;
    p[4]=(opening_graphic&31)|(dialogue?32:0)|(attack?64:0)|(!actors[0].hp?128:0);
}
static void CoopApply(void){
    if(!link_events || selection!=link_slot)return;
    u16 added=link_events&~CoopEvents();u8 bit=1<<selection;
    if(!added)return;
    if(added&1)shields|=bit;
    if(added&2){
        swords|=bit;
        /* A partner's sword unlock changes swordless field music too, without
           interrupting this player's personal dialogue or pickup sequence. */
        if(music_resume==0x1d){music_resume=5;opening_music=5;}
        if(screen==4 && opening_phase==3 && !dialogue && music_track==0x1d)OpeningMusic();
    }
    if(added&4){
        field_shells|=bit;if(seashells[selection]<99)++seashells[selection];
        if(opening_room && !interior && world_room==0xa3)
            for(u8 i=0;i<entity_count;++i)if(actors[i+1].stun==61)actors[i+1].hp=0;
    }
    if(added&8){forest_chests|=bit;if(seashells[selection]<99)++seashells[selection];}
    if(added&16){cave_chests|=bit;wallets[selection]=wallets[selection]>949?999:wallets[selection]+50;}
    if(added&32)owl_seen|=bit;
    if(added&64)forest_seen|=bit;
    if(added&0x780){
        ShellGrant((added>>7)&15);
        if(opening_room && !interior && ShellGone())
            for(u8 i=0;i<entity_count;++i)if(actors[i+1].stun==61)actors[i+1].hp=0;
    }
    if(added&0x800){
        SpiRamWriteU8(1,SHELL_FLAGS+selection,FieldFlags(selection)|16);
        if(opening_room && !interior && world_room==0x50)
            for(u8 i=0;i<entity_count;++i)if(actors[i+1].stun==58)actors[i+1].hp=0;
    }
    if(added&0x1000){PowderGrant(0);coop_hud|=0x3800;}
    if(added&0x6000)SpiRamWriteU8(1,SHELL_FLAGS+selection,FieldFlags(selection)|(added>>7));
    coop_dirty|=(added&24)|((added&0x6000)>>8);
    coop_hud|=((added&1)?15:0)|((added&2)?240:0)|((added&16)?0x700:0);
}
static void CoopHud(void){
    /* One changed HUD tile per frame, before the sprite cache owns pixels[0]. */
    if(!coop_hud)return;
    u8 i=0;while(!(coop_hud&(1U<<i)))++i;coop_hud&=~(1U<<i);
    u16 money=wallets[selection];
    if(i<8){
        u8 part=i&3,item=i>>2;
        OpeningTile(321+item*5+(part?19+part:0),part<2?(item?173:175)+part:175+part);
    }else if(i<11)OpeningTile(342+i,163+(i==8?money/100:i==9?(money/10)%10:money%10));
    else{u8 powder=PowderCount()&31;OpeningTile(344+i,i==11?180:163+(i==12?powder/10:powder%10));}
}
static void CoopRender(void){
    if(!coop_dirty)return;
    u16 fact=opening_room?ChestFact(world_room):0;u8 here=fact|(fact>>8);
    if(opening_room && !interior && world_room==0xd3)here=64;
    if(!(coop_dirty&here)){coop_dirty=coop_patch_index=0;return;}
    /* Bound remote event work too: four small chest tiles over four frames.
       A room reload always applies the complete permanent state at once. */
    u16 cell=(here==8?208:here==64?52:128)+(coop_patch_index>>1)*20+(coop_patch_index&1);
    u16 at=OPENING_CHEST+(u16)coop_patch_index*33;
    attributes[cell]=SpiRamReadU8(0,at);SpiRamWriteFrom(0,ASSET_ATTRIBUTES+cell,attributes+cell,1);
    UpdateTile(cell,at+1);
    if(++coop_patch_index==4){if(here==64){physics[16]=3;SpiRamWriteU8(0,ASSET_PHYSICS+16,3);}coop_dirty=coop_patch_index=0;}
}

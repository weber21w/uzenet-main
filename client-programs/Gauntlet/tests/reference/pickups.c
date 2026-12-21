static void __attribute__((optimize("tree-ter"))) TouchReference(u8 object){
    if(!object||interaction_work)return;
    u8 slot=object-1,kind=SpiRamReadU8(0,(u16)LEVEL_OBJECT_KIND+slot);
    if(kind==0x4a&&slot<2){
        Sack sack;Read1((u16)SACK_BASE+slot*6,&sack,6);
        player_upgrades|=SpiRamReadU8(1,(u16)SACK_UPGRADES+slot);
        player_keys+=sack.keys;if(player_keys>10)player_keys=10;
        player_bombs+=sack.bombs;if(player_bombs>10)player_bombs=10;
        player_treasure+=sack.treasure;
        EraseObject(slot);memset(&sack,0,6);Write1((u16)SACK_BASE+slot*6,&sack,6);GameSound(SFX_TREASURE);
        return;
    }
    u8 effect=EffectPickup(kind);
    if(effect){kind=effect;goto consume;}
    if(kind==0x4b){
        /* NES $82bf: the special sprite pickup grants shot-power equipment. */
        player_upgrades|=1;kind=SFX_EQUIPMENT;goto consume;
    }else if(kind>=0x40&&kind<0x46){
        /* NES $82c6/$82d3: all six permanent equipment pickups OR their
         * corresponding bit, including duplicates. $46 is separate. */
        player_upgrades|=GameBit(kind-0x40);kind=SFX_EQUIPMENT;goto consume;
    }else if(kind==1){
        /* $8335 loads 120 ticks; $867d then spends one dispatch clearing
         * stun before movement resumes. Bit 7 separates this from melee. */
        player_attack=128+121;kind=SFX_STUN;goto consume;
    }else if(kind==0x35){if(player_keys<10)++player_keys;kind=SFX_KEY;goto consume;}
    else if(kind==0x2e||kind==0x30){
        player_treasure+=kind==0x30?5:1;EraseObject(slot);
        GameSound(SFX_TREASURE);
    }else if(kind==0x33||kind==0x34){
        if(player_bombs<10)++player_bombs;kind=SFX_POTION;goto consume;
    }else if(kind==0x31||kind==0x32){
        u8 amount=SpiRamReadU8(0,(u16)LEVEL_OBJECT_STATE+slot);
        /* NES $8f36 adds the food value, then clamps to character/rank max. */
        u16 limit=HealthLimit();player_health=player_health+amount>limit?limit:player_health+amount;
        kind=SFX_FOOD;goto consume;
    }else if(kind==16||kind==17){
        u8 next=gauntlet_level<99?gauntlet_level+1:254;
        if(kind==17)next=SpiRamReadU8(0,(u16)LEVEL_OBJECT_STATE+slot)&127;
        if(next<100||next==254){
            u8 x,y;x=ObjectX(slot);y=NesRead(0x500+slot);
            /* NES $85fd copies integer half-pixels but preserves the starting fraction. */
            player_px=(u16)x*2+(collect_fraction&1);player_py=(u16)y*2+(collect_fraction>>1);player_x=player_px>>3;player_y=player_py>>3;
            player_exit=1;player_transition=60;exit_next=next;memset(shots,0,sizeof(shots));
            interaction_work=1;GameSound(SFX_EXIT);
        }
    }else if((kind==13||kind==14)&&player_keys){
        u8 direction=4;
        NesWrite(0x6b,DoorNeighbor(slot,&direction));
        NesWrite(0x6c,DoorNeighbor(slot,&direction));
        --player_keys;EraseDoor(slot);GameSound(SFX_DOOR);
    }else if(kind>=10&&kind<=12&&!door_group){
        door_group=SpiRamReadU8(0,(u16)LEVEL_DOOR_GROUP+slot);
        if(door_group){
            door_cursor=NesRead(0x5c+kind);
            /* NES $85bb unlinks without freeing or redrawing the trigger. */
            ObjectUnlink(slot,ObjectX(slot)>>2);GameSound(SFX_DOOR);
        }
    }
    return;
consume:
    /* Non-treasure pickups share removal and sound dispatch. */
    EraseObject(slot);if(kind!=255)GameSound(kind);
}

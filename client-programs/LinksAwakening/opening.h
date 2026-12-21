/* Native opening and connected overworld rooms. Bedroom NPCs are baked in. */
/* Tail Cave and the private hideout omit overworld-only handlers. */
#define TAIL_CAVE_ONLY (CHAIN_IMAGE == 2 || CHAIN_IMAGE == 4 || CHAIN_IMAGE == 6)
volatile u8 opening_room,opening_phase,opening_done,shields,dialogue,dialogue_page,dialogue_char;
static u16 opening_tick,dialogue_base;
static u8 dialogue_pages,opening_graphic;
#if CHAIN_IMAGE
/* Half-heart units, carried per file through the verified chain mailbox. */
static u8 max_health[3];
static u8 MaxHealth(void){return max_health[selection]?max_health[selection]:6;}
static u8 RespawnHealth(void){
    u8 hearts=MaxHealth()>>1;
    return hearts<6?6:hearts<10?10:hearts<14?14:20;
}
#else
#define MaxHealth() 6
#endif
static u8 hud_items;
static u16 hud_wallet;
volatile u8 world_room,entity_count,shield_use,swords,owl_seen;
static u8 opening_music,jump_time,cut_pending;
#if CHAIN_IMAGE == 4
static void HideoutLoad(void);
static void HideoutFrame(void);
static void HideoutActor(Actor *e,u8 index);
static void HideoutDoors(void);
#endif
#if WORLD_GAME
static u8 jump_x,jump_y,jump_room,ledge_height,ledge_frac;
static s8 ledge_speed;
#endif
static u8 cut_effect,cut_time;
volatile u8 forest_seen;
volatile u8 field_shells,seashells[3];
#define SHELL_FLAGS 0x9052U /* Low four: shells; 4: toadstool; 5: powder; 6: Tail Key; 7: gate. */
#define POWDER_COUNTS 0x9055U /* Personal charges, one byte per save file. */
#define POWDER_Y 0x9058U /* Transient cast position; timer/X reuse cut state. */
static u8 FieldFlags(u8 slot){return SpiRamReadU8(1,SHELL_FLAGS+slot);}
static u8 PowderCount(void){return SpiRamReadU8(1,POWDER_COUNTS+selection);}
static u8 ToadstoolHeld(void){return (FieldFlags(selection)&48)==16 || (PowderCount()&128);}
static u8 ToadstoolGone(void){return FieldFlags(selection)&32?PowderCount()!=0:FieldFlags(selection)&16;}
static void PowderGrant(u8 refill){
    u8 flags=FieldFlags(selection);if((flags&32) && (!refill || !(PowderCount()&128)))return;
    SpiRamWriteU8(1,SHELL_FLAGS+selection,flags|48);
    SpiRamWriteU8(1,POWDER_COUNTS+selection,20);
}
static void ShellGrant(u8 mask){
    u8 old=FieldFlags(selection),added=mask&~old;
    SpiRamWriteU8(1,SHELL_FLAGS+selection,old|mask);
    for(;added;added>>=1)if((added&1) && seashells[selection]<99)++seashells[selection];
}
static u8 ShellGone(void){
    u8 id=SpiRamReadU8(0,ROOM_SHELL);
    return id? id<5 && (FieldFlags(selection)&(1<<(id-1))):field_shells&(1<<selection);
}
volatile u8 forest_chests;
volatile u8 cave_chests;
volatile u16 wallets[3];
static u8 blocks[2],blocks_used,push_ticks,push_target,block_pending,block_from;
/* Reuse defeated actors: delayed vegetation drop, rupee, heart, death poof.
   Ordinary rewards are local to each client, never permanent co-op events. */
#define DROP_DELAY 251
#define DROP_RUPEE 252
#define DROP_HEART 253
#define DROP_POOF 254
#define DROP_FAIRY 255
#if CHAIN_IMAGE == 6
#include "bottle_feather_ai.h"
static void BottleLoad(void);
static void BottleSwitchBacking(void);
static void BottleCast(void);
static void BottleFrame(void);
static void BottlePaint(void);
static void BottleSpark(Actor *e);
static void BottleStalfosDraw(Actor *e,u8 i);
static void BottleMimicDraw(Actor *e);
static void BottleSouthDraw(Actor *e);
static void BottleChestBacking(u8 room);
static void BottleSpikedDoorBacking(u8 room);
static void BottleSouthHeld(void);
static void BottleButtonDraw(Actor *e,u8 index);
static void BottleSpikedDraw(Actor *e,u8 i);
static void BottleButtonEffects(void);
static void BottleKeyDraw(void);
static u8 BottleNorthInteract(u16 pressed);
static void BottleNorthDraw(void);
#endif
#if CHAIN_IMAGE == 5
static void BowFrame(void);
static void BowPaint(void);
#endif
static void OpeningHud(void);
static u8 ChaseDirection(Actor *e);
static u8 DropChoice(u8 x,u8 y){
    u8 roll=(opening_tick+x+y)&31;
    if(roll==31 && actors[0].hp<=2)return 3;
    roll&=3;
    return roll==1?1:roll==2?(actors[0].hp<MaxHealth()?2:1):0;
}
/* Loose hearts/rupees accept Link's blade, but a peer's sword never claims
   this client's personal pickups. Key items keep their existing handlers. */
static u8 CollectNear(Actor *e){
    if(Near(actors[0].x,actors[0].y,e->x,e->y,10))return 1;
    if(attack){u8 x,y;Sword(&x,&y);return Near(x,y,e->x,e->y,10);}
    return 0;
}
static void DropUpdate(Actor *e){
    if(e->stun==DROP_DELAY || e->stun==DROP_POOF){
        if(e->frame && !--e->frame){
            if(e->dir){e->stun=e->dir==3?DROP_FAIRY:DROP_RUPEE+e->dir-1;e->frame=180;e->dir=e->stun==DROP_FAIRY?0:16;}
            else e->stun=0;
        }
        return;
    }
    if(e->stun==DROP_FAIRY){
        if(!(opening_tick&3) && !--e->frame){e->stun=0;return;}
        if(Near(actors[0].x,actors[0].y,e->x,e->y,10)){
            actors[0].hp=MaxHealth();e->stun=e->frame=0;
#ifdef BOSS_ARENA
            Sfx(SFX_HEART);
#else
            Sfx(SFX_FAIRY);
#endif
            OpeningHud();return;
        }
        if(!(opening_tick&31))e->dir=Near(actors[0].x,actors[0].y,e->x,e->y,32)?(opening_tick+e->x)&3:ChaseDirection(e);
        if(!(opening_tick&1) && !Move(e,Dx(e->dir),Dy(e->dir)))e->dir^=1;
        return;
    }
    if(e->stun!=DROP_RUPEE && e->stun!=DROP_HEART)return;
    if(e->dir)--e->dir;
    if(!(opening_tick&3) && !--e->frame){e->stun=0;return;}
    if(e->dir>8 || !CollectNear(e))return;
    if(e->stun==DROP_HEART){
        actors[0].hp=actors[0].hp>MaxHealth()-2?MaxHealth():actors[0].hp+2;Sfx(SFX_HEART);
    }else{if(wallets[selection]<999)++wallets[selection];Sfx(SFX_RUPEE);}
    e->stun=e->frame=0;OpeningHud();
}
/* Session progress belongs to the selected file, like sword and field shell. */
static u16 CoopEvents(void);
static u8 coop_dirty;
static u16 ChestFact(u8 room){return interior==7?16:interior?0:room==0x71?8:room==0x41?0x2000:0;}
#if CHAIN_IMAGE
/* Three file-local progression bytes, beyond the chainload mailbox. */
#define TAIL_PROGRESS 0x0f50u
#define TAIL_ITEMS 0x0f53u
#define BOWWOW_FLAGS 0x0f56u
#define TAIL_FEATHER 2
#define TAIL_MOLDORM_CLEAR 32
#define TAIL_HEART_CONTAINER 64
#define TAIL_FULL_MOON_CELLO 128
#endif
#if CHAIN_IMAGE == 2
#define TAIL_CHEST_OPEN 1
#define TAIL_DOOR_OPEN 2
#define TAIL_CARDS_SOLVED 4
#define TAIL_STONE_BEAK 8
#define TAIL_CHEST_LOWER 16
#define TAIL_HARDHAT_CLEAR 32
#define TAIL_HARDHAT_KEY 64
#define TAIL_NORTH_DOOR_OPEN 128
#define TAIL_STAIRS_OPEN 1
#define TAIL_ROLLING_CLEAR 4
#define TAIL_NIGHTMARE_KEY 8
#define TAIL_BOSS_DOOR_OPEN 16
/* The bar atlas shares the scroll staging region after room scrolling ends. */
_Static_assert(TAIL_BAR_BASE>=0xa000U && TAIL_BAR_BASE+TAIL_BAR_BYTES<=0xf000UL,
               "Rolling bar exceeds scroll staging RAM");
#define TAIL_CARD_GRAPHIC 224
#define TAIL_CARD_FROZEN 160
#define TAIL_OBJECT_PATCH 12408u
static u8 tail_key_pending, tail_crystal_pending, tail_block_pending, tail_block_target, tail_spiked_pending;
static u8 tail_reward_pending, tail_chest_cell, tail_cards_check, tail_owl_x,tail_jump_x,tail_jump_y,tail_side_bounce;
static u8 rolling_phase,rolling_timer,rolling_hurt,rolling_jump,rolling_bar_state,rolling_bar_previous,rolling_bar_pose;
static s8 rolling_dy;

static u8 TailKeyCell(u8 room){
    if(room==TAIL_KEY_CHEST_ROOM)return 24;
    if(room==TAIL_BOSS_DOOR_ROOM)return 4;
    if(room==TAIL_KEY_EAST_ROOM)return 39;
    if(room==TAIL_KEY_WEST_ROOM)return 30;
    if(room==TAIL_KEY_LOWER_ROOM)return 4;
    if(room==TAIL_KEY_UPPER_ROOM)return 74;
    return 255;
}
static u8 TailDoorStride(u8 room){
    return room==TAIL_KEY_LOWER_ROOM || room==TAIL_KEY_UPPER_ROOM || room==TAIL_BOSS_DOOR_ROOM?1:10;
}
static u8 TailKeyFlags(void){return SpiRamReadU8(1,TAIL_PROGRESS+selection);}
static u8 TailItems(void){return SpiRamReadU8(1,TAIL_ITEMS+selection);}

/* Runs after a room load and before its palette and physics become live. */
static void TailObjectBacking(u8 object,u16 source){
    u16 first=(u16)(object/10)*40+(object%10)*2;
    for(u8 q=0;q<4;++q){
        u16 cell=first+(q>>1)*20+(q&1);
        SpiRamReadInto(0,source,sprite,33);
        SpiRamWriteU8(0,ASSET_ATTRIBUTES+cell,sprite[0]);
        SpiRamWriteFrom(0,cell*32,sprite+1,32);
        source+=33;
    }
}
static u16 TailChestPatch(u8 cell,u8 opened){
    return TAIL_OBJECT_PATCH+(u16)((cell==38?2:0)+opened)*132;
}
static u8 TailRewardCell(u8 room,u8 flags){
    if(room==TAIL_CARD_ROOM && (flags&TAIL_CARDS_SOLVED))return flags&TAIL_CHEST_LOWER?38:28;
    if(room==TAIL_HARDHAT_ROOM && (flags&TAIL_HARDHAT_CLEAR))return 28;
    return 0;
}
static void TailRewardRoom(u8 room){
    if(room!=TAIL_CARD_ROOM && room!=TAIL_HARDHAT_ROOM)return;
    u8 flags=TailKeyFlags(),cell=TailRewardCell(room,flags);
    if(!cell)return;
    u8 reward=room==TAIL_CARD_ROOM?TAIL_STONE_BEAK:TAIL_HARDHAT_KEY;
    TailObjectBacking(cell,TailChestPatch(cell,!!(flags&reward)));
    SpiRamWriteU8(0,ASSET_PHYSICS+cell,0x60);
    if(room==TAIL_HARDHAT_ROOM)SpiRamWriteU8(0,OPENING_ENTITIES,0);
}
static void TailKeyRoomPatches(u8 room){
    u8 object=TailKeyCell(room);
    if(interior!=240 || object==255)return;
    u8 chest=room==TAIL_KEY_CHEST_ROOM;
    u8 stride=TailDoorStride(room);
    u8 flag=chest?TAIL_CHEST_OPEN:stride==1?TAIL_NORTH_DOOR_OPEN:TAIL_DOOR_OPEN;
    if(room==TAIL_BOSS_DOOR_ROOM){if(!(TailItems()&TAIL_BOSS_DOOR_OPEN))return;}
    else if(!(TailKeyFlags()&flag))return;
    u16 source=TAIL_OBJECT_PATCH;
    for(u8 i=0;i<(chest?1:2);++i,object+=stride){
        TailObjectBacking(object,source);
        source+=132;
        if(!chest)SpiRamWriteU8(0,ASSET_PHYSICS+object,0);
    }
}
#endif
static void RoomPatches(u8 room){
#if CHAIN_IMAGE == 6
    if(interior==241){BottleSwitchBacking();BottleChestBacking(room);BottleSpikedDoorBacking(room);}
#endif
#if CHAIN_IMAGE == 2
    TailKeyRoomPatches(room);
    if(interior==240){
        TailRewardRoom(room);
        if((room==TAIL_ROLLING_ROOM || room==TAIL_ENTRY_ROOM) && (TailItems()&TAIL_ROLLING_CLEAR)){
            for(u8 group=0;group<8;++group)SpiRamWriteU8(0,ASSET_PALETTES+group*16+14,7);
        }
        if(room==TAIL_FEATHER_ROOM && (TailItems()&TAIL_FEATHER))TailObjectBacking(24,TAIL_OBJECT_PATCH);
        if(room==TAIL_NIGHTMARE_ROOM && (TailItems()&TAIL_NIGHTMARE_KEY))TailObjectBacking(14,TAIL_OBJECT_PATCH);
        if(room==TAIL_SPIKED_ROOM && (TailItems()&TAIL_STAIRS_OPEN)){
            TailObjectBacking(18,TAIL_OBJECT_PATCH);
            SpiRamWriteU8(0,ASSET_PHYSICS+18,2);
        }
    }
#endif
    u16 fact=!interior && room==0xd3?0x4000:ChestFact(room);
    if(!(fact&CoopEvents()))return;
    if(fact==0x4000)SpiRamWriteU8(0,ASSET_PHYSICS+16,3);
    for(u8 i=0;i<4;++i){
        u16 cell=(fact==8?208:fact==0x4000?52:128)+(i>>1)*20+(i&1);
        SpiRamReadInto(0,OPENING_CHEST+(u16)i*33,sprite,33);
        SpiRamWriteFrom(0,ASSET_ATTRIBUTES+cell,sprite,1);
        SpiRamWriteFrom(0,cell*32,sprite+1,32);
    }
}
static void OpeningHud(void);
static void OpeningTrack(u8 id){
    u8 busy=live_busy;live_busy=1;
    if(!TrackId(id))live_error=6;
    ScrollWait(0);live_busy=busy;
}
static void OpeningMusic(void){
    u8 next=SpiRamReadU8(0,ROOM_MUSIC);
#if CHAIN_IMAGE == 2
    if(interior==240 && world_room==5 && (TailItems()&TAIL_HEART_CONTAINER))next=0x18;
    if(interior==240 && world_room==TAIL_ROLLING_ROOM)next=(TailItems()&TAIL_ROLLING_CLEAR)?0x14:0x50;
#endif
    if(!opening_room)next=opening_done&(1<<selection)?0x0a:0x1c;
    if(!interior && opening_room && next==5 && !(swords&(1<<selection)))next=0x1d;
    if(next==opening_music && (music_track==next || (next==5 && music_track==0x31) || music_resume))return;
    opening_music=next;
    OpeningTrack(next);
}
static void OpeningPalette(u8 sleeping){
    for(u8 p=0;p<8;++p)for(u8 c=0;c<4;++c)
        if(c || !opening_room)live_palette[p*16+4+c]=pgm_read_byte(opening_colors+(sleeping?4:0)+c);
#if CHAIN_IMAGE == 5
    if(bow_actor.hp && opening_room && !interior && !exploration && bow_room==world_room && bow_ink==2)for(u8 p=0;p<8;++p)live_palette[p*16+4]=225;
#endif
}
static void OpeningBackground(void){
    live_enabled=0;
    hud_health=255;
    SpiRamReadInto(0,ASSET_ATTRIBUTES,attributes,360);memset(vram,255,360);
    for(u8 ty=0;ty<18;++ty){
        SpiRamReadInto(0,(u16)ty*640,pixels,640);
        for(u8 x=0;x<20;++x)vram[(u16)ty*20+x]=x;
        Flush();memset(vram,255,360);Music();
    }
    previous_count=live_count=0;ClearVsyncFlag();WaitVsync(1);live_enabled=1;
}
static void OpeningTile(u16 cell,u8 glyph){
    SpiRamReadInto(1,0x6000+(u16)glyph*32,pixels[0],32);attributes[cell]=7;vram[cell]=0;
    FlushRows(FRAMEBUFFER+(cell/20)*640+(cell%20)*4,vram+cell,1);
    vram[cell]=255;
}
static void LoadOpening(u8 outside){
    CoopResetView();
#if WORLD_GAME
    u8 jumping=outside==4?jump_time:0;
#endif
    live_busy=1;
    if(outside!=4){live_enabled=0;live_busy=0;}opening_room=!!outside;dialogue=0;
    if(outside!=3 && outside!=4)interior=0;
    if(outside==1)world_room=0xa2;
    if(outside && outside!=4){
        if(!interior || interior>=240){if(!WorldLoad(world_room)){live_error=3;return;}}
        else{
        char *name=(char*)sprite+96;
        u8 room=interior?interior:world_room;
        name[0]=interior?'I':'R';u8 n=room>>4;name[1]=n<10?'0'+n:'A'+n-10;
        n=room&15;name[2]=n<10?'0'+n:'A'+n-10;
        name[3]='.';name[4]='D';name[5]='A';name[6]='T';name[7]=0;
        if(!LoadFileRam(name,0,0,OPENING_BYTES)){live_error=3;return;}
        }
    }else if(!outside && !LoadFile(PSTR("BEDROOM.DAT"),0,0,OPENING_BYTES)){live_error=3;return;}
    if(outside && outside!=4)RoomPatches(world_room);
#if CHAIN_IMAGE == 2
    tail_key_pending=tail_crystal_pending=tail_reward_pending=tail_cards_check=0;
    tail_chest_cell=0;
    tail_block_pending=tail_spiked_pending=tail_jump_move=tail_side_bounce=0;
    rolling_phase=rolling_hurt=rolling_jump=rolling_bar_state=0;
    rolling_timer=16;rolling_dy=1;rolling_bar_previous=rolling_bar_pose=255;
    tail_bar_active=0;
    if(interior==240 && world_room==TAIL_ROLLING_ROOM && !(TailItems()&TAIL_ROLLING_CLEAR)){
        strcpy_P((char*)sprite+96,PSTR("ROLLBAR.DAT"));
        if(!VisibleOpen((char*)sprite+96,1) || fs.fsize!=TAIL_BAR_BYTES ||
           !TransferFile(1,TAIL_BAR_BASE,TAIL_BAR_BYTES,1,1)){live_error=3;return;}
    }
    tail_side_view=interior==240?SpiRamReadU8(0,DUNGEON_META+2):0;
    tail_owl_x=interior==240?SpiRamReadU8(0,TAIL_CARD_ENTITIES+9):0;
    if(interior==240 && (world_room==TAIL_CARD_ROOM || world_room==TAIL_HARDHAT_ROOM))
        tail_chest_cell=TailRewardCell(world_room,TailKeyFlags());
#endif
    SpiRamReadInto(0,ASSET_PHYSICS,physics,80);SpiRamReadInto(0,ASSET_PALETTES,live_palette,128);
    actors[0]=(Actor){outside?80:48,outside?66:36,0,outside==4?actors[0].hp:MaxHealth(),0,0};
    opening_phase=(outside || (opening_done&(1<<selection)))?3:0;opening_tick=0;
    if(!outside && opening_phase==3){actors[0].x=64;actors[0].y=64;}
    entity_count=outside?SpiRamReadU8(0,OPENING_ENTITIES):0;
#if CHAIN_IMAGE == 2
    u8 cards=outside && interior==240 && world_room==TAIL_CARD_ROOM && !tail_chest_cell;
    u8 hardhat=outside && interior==240 && world_room==TAIL_HARDHAT_ROOM && !tail_chest_cell;
    u8 spiked=outside && interior==240 && world_room==TAIL_SPIKED_ROOM;
    u8 rolling=outside && interior==240 && world_room==TAIL_ROLLING_ROOM;
    if(rolling)entity_count=(TailItems()&TAIL_ROLLING_CLEAR)?0:2;
    u8 side_enemies=outside && tail_side_view?SpiRamReadU8(0,TAIL_CARD_ENTITIES+10):0;
    if(side_enemies)entity_count=side_enemies;
    if(spiked)entity_count=(TailItems()&TAIL_STAIRS_OPEN)?0:2;
    if(cards)entity_count=3;
    if(hardhat)++entity_count;
#endif
    for(u8 i=0;i<entity_count;++i){
#if CHAIN_IMAGE == 2
        if(cards || spiked || side_enemies || rolling)SpiRamReadInto(0,TAIL_CARD_ENTITIES+i*3,sprite,3);
        else if(hardhat && i==entity_count-1)SpiRamReadInto(0,TAIL_CARD_ENTITIES,sprite,3);
        else
#endif
        SpiRamReadInto(0,i<4 || interior?OPENING_ENTITIES+1+i*3:ROOM_ENTITIES_EXTRA+(i-4)*3,sprite,3);
        actors[i+1]=(Actor){sprite[0],sprite[1],0,(sprite[2]==25 || sprite[2]==28 || sprite[2]==155 || (TAIL_CAVE_ONLY && (sprite[2]==44 || sprite[2]==159)))?1:2,sprite[2],0};
        if(sprite[2]==185 || sprite[2]==124 || sprite[2]==126)actors[i+1].hp=4;
        if(sprite[2]==124)actors[i+1].frame=192;
        if(sprite[2]==204){actors[i+1].hp=1;actors[i+1].frame=64+((sprite[0]+sprite[1])&127);}
#if CHAIN_IMAGE == 2
        if(sprite[2]==129){actors[i+1].hp=8;actors[i+1].dir=2;}
#endif
        if(sprite[2]==18)actors[i+1].hp=8;
        if(sprite[2]==61 && ShellGone())actors[i+1].hp=0;
        if(sprite[2]==58 && ToadstoolGone())actors[i+1].hp=0;
    }
    if(outside && world_room<0x80 && !interior){
        u8 count=world_room==0x71 || world_room==0x72 || world_room==0x73?6:4;
        if(count<entity_count)count=entity_count;
        for(u8 i=entity_count;i<count;++i)actors[i+1]=(Actor){0,0,0,0,12,0};
        entity_count=count;
    }
#if CHAIN_IMAGE == 4
    HideoutLoad();
#endif
    attack=invincible=shield_use=jump_time=cut_time=0;cut_pending=255;
#if WORLD_GAME
    jump_time=jumping;
#endif
    blocks[0]=44;blocks[1]=55;blocks_used=push_ticks=0;push_target=block_pending=255;
#if CHAIN_IMAGE == 6
    BottleLoad();
#endif
    if(outside==4)SpiRamReadInto(0,ASSET_ATTRIBUTES,attributes,360);
    else OpeningBackground();
    hud_health=255;OpeningHud();OpeningMusic();
    if(outside!=4){ClearVsyncFlag();WaitVsync(1);live_enabled=1;}
}
static void OpeningHud(void){
    /* Original two-row item slots, including the L-1 indicator. */
    u8 powder=PowderCount()&31,owned=FieldFlags(selection)&32;
    u8 equipment=(!!(shields&(1<<selection)))|((!!(swords&(1<<selection)))<<1)|(powder<<2)|(owned<<2);
    for(u8 item=0;item<2;++item){
        if(hud_health!=255 && !((equipment^hud_items)&(1<<item)))continue;
        u8 owned=(item?swords:shields)&(1<<selection);
        u16 cell=321+item*5;
        OpeningTile(cell,owned?(item?173:175):179);
        OpeningTile(cell+20,owned?(item?174:176):179);
        OpeningTile(cell+21,owned?177:179);
        OpeningTile(cell+22,owned?178:179);
    }
    if(hud_health!=actors[0].hp)
        for(u8 i=0;i<(MaxHealth()>>1);++i)OpeningTile(i<7?333+i:353+i-7,actors[0].hp>=i*2+2?160:actors[0].hp==i*2+1?161:162);
    if(hud_health==255 || ((equipment^hud_items)&252)){
        OpeningTile(MaxHealth()>14?340:355,owned?180:179);OpeningTile(MaxHealth()>14?344:356,owned?163+powder/10:179);OpeningTile(MaxHealth()>14?345:357,owned?163+powder%10:179);
    }
    u16 money=wallets[selection];
    if(hud_health==255 || hud_wallet!=money){
        OpeningTile(350,163+money/100);OpeningTile(351,163+(money/10)%10);OpeningTile(352,163+money%10);
    }
    hud_health=actors[0].hp;hud_items=equipment;hud_wallet=money;
}
static u8 RouteRoom(u8 room,u8 x,u8 y,u8 direction){
    if(exploration)return 1;
    SpiRamReadInto(1,0x7800+(u16)room*5,sprite,5);
#if WORLD_GAME
    if(jump_time&128){
        u8 low=0,high=NAV_FLY_COUNT;
        while(low<high){
            u8 mid=(low+high)>>1;
            u16 at=NAV_FLY_BASE+(u16)mid*6;
            u8 id=SpiRamReadU8(1,at);
            if(id<room)low=mid+1;
            else if(id>room)high=mid;
            else{for(u8 i=0;i<5;++i)sprite[i]|=SpiRamReadU8(1,at+1+i);break;}
        }
    }
#endif
    u8 first,last;
    if(direction>=2){first=(direction==2?8:0)+(y+8)/16;last=(direction==2?8:0)+(y+15)/16;}
    else{first=(direction==1?26:16)+(x+3)/16;last=(direction==1?26:16)+(x+12)/16;}
    return (sprite[first>>3]&(1<<(first&7))) && (sprite[last>>3]&(1<<(last&7)));
}
static void LoadRoute(u8 room,u8 x,u8 y){
    u8 hp=actors[0].hp,dir=actors[0].dir;
    world_room=room;LoadOpening(2);actors[0].x=x;actors[0].y=y;actors[0].hp=hp;actors[0].dir=dir;
    OpeningHud();
}
#include "scroll.h"
#if WORLD_GAME
#if CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
static void DungeonTravel(u8 map,u8 room,u8 x,u8 y);
#endif
static void JumpLand(void){
    jump_time=0;
    if(!CanStand(actors[0].x,actors[0].y)){
        if(actors[0].hp)--actors[0].hp;
        if(world_room!=jump_room){
#if CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
            if(interior>=240)DungeonTravel(interior-240,jump_room,jump_x,jump_y);else
#endif
            LoadRoute(jump_room,jump_x,jump_y);
        }
        else{actors[0].x=jump_x;actors[0].y=jump_y;}
        invincible=60;Sfx(SFX_HURT);OpeningHud();
    }
}
static u8 LedgeDrop(void){
    jump_x=actors[0].x;jump_y=actors[0].y;jump_room=world_room;
    u8 x=(actors[0].x+8)&0xf0,y=actors[0].y+16,span=0;
    world_jump_move=2;
    while(y<=112 && !CanStand(x,y))y+=8;
    world_jump_move=0;
    if(y>112){
        if(world_room>=0xf0)return 0;
        ScrollRoute(world_room+16,x,0,0);span=128;y=0;
        world_jump_move=2;
        while(y<=112 && !CanStand(x,y))y+=8;
        world_jump_move=0;
        if(y>112){LoadRoute(jump_room,jump_x,jump_y);return 0;}
    }
    u8 t=jump_time&63;
    ledge_height=span+y+16-jump_y;
    ledge_speed=ledge_frac=0;
    if(jump_time&128){ledge_height+=(u16)t*(32-t)>>5;ledge_speed=16-t;}
    actors[0].x=x;actors[0].y=y+5;actors[0].dir=0;actors[0].frame=0;
    attack=0;jump_time=64;opening_graphic=(shields&(1<<selection))?13:0;
    Sfx(SFX_FALL);return 1;
}
#endif
/* Dungeon identity occupies reserved co-op interior IDs 240..249. Room IDs
   are compact context indices, shared by the SD records and network poses. */
#if CHAIN_IMAGE
static u8 ChainWarp(u8 map,u8 room,u8 x,u8 y);
#endif
static void DungeonTravel(u8 map,u8 room,u8 x,u8 y){
#if CHAIN_IMAGE == 2
    if(map!=0)return;
#endif
    u8 hp=actors[0].hp,dir=actors[0].dir,changed=interior!=240+map;
    if(map==255){scroll_state=4;LoadRoute(room,x,y);scroll_state=0;return;}
#if CHAIN_IMAGE == 4
    if(map!=HIDEOUT_MAP || room>=HIDEOUT_ROOMS)return;
#else
#if CHAIN_IMAGE == 5
    if(map==FOREST_MAP){if(room>=FOREST_ROOMS)return;changed=0;}else
#endif
    if(map>=DUNGEON_COUNT || room>=pgm_read_byte(dungeon_counts+map))return;
#endif
    live_busy=1;scroll_state=4;
    interior=240+map;world_room=room;LoadOpening(3);
    actors[0].x=x;actors[0].y=y;actors[0].hp=hp;actors[0].dir=dir;OpeningHud();
#if CHAIN_IMAGE == 4
    changed=0;
#endif
    if(changed){SpiRamReadInto(1,DUNGEON_NAMES+(u16)map*20,pixels[0],20);
        SpiRamWriteFrom(1,CHAT_TEXT,pixels[0],20);BannerBegin();}
    scroll_state=0;
}
static u8 DungeonWarps(u16 keys,u16 pressed){
    if(!interior && !exploration && (world_room!=0xd3 || !(FieldFlags(selection)&128))
#if CHAIN_IMAGE == 5
       && world_room!=0x24
#endif
       )return 0;
#if CHAIN_IMAGE == 2
    if(interior==240 && (world_room==TAIL_ROLLING_ROOM || world_room==TAIL_ENTRY_ROOM) &&
       (TailItems()&TAIL_ROLLING_CLEAR) && (pressed&BTN_A) && Near(actors[0].x,actors[0].y,64,48,10)){
        u8 room=world_room==TAIL_ROLLING_ROOM?TAIL_ENTRY_ROOM:TAIL_ROLLING_ROOM;
        DungeonTravel(0,room,64,64);Sfx(SFX_VALIDATE);
        return 1;
    }
    if(interior==240 && world_room==TAIL_SPIKED_ROOM && !exploration && (!(TailItems()&TAIL_STAIRS_OPEN) || tail_spiked_pending))return 0;
#endif
    if(!(pressed&BTN_A) && !(keys&(BTN_UP|BTN_DOWN)))return 0;
    SpiRamReadInto(0,DUNGEON_META,sprite,8);
    if(sprite[0]!=0x44 || sprite[1]!=0x47)return 0;
    u8 count=sprite[3];if(count>4)return 0;
    for(u8 i=0;i<count;++i){
        SpiRamReadInto(0,DUNGEON_META+8+i*8,sprite,8);
        u8 x=sprite[0],y=sprite[1],kind=sprite[2];Actor *a=actors;
        if(kind>=3)continue; /* Pit and scene-script warps have their own triggers. */
        u8 enter=kind==2?(a->y>=104 && abs((s16)a->x-x)<=16 && (keys&BTN_DOWN)):
            kind==1?(Near(a->x,a->y,x,y,12) && ((pressed&BTN_A)
#if CHAIN_IMAGE == 2
                || (tail_side_view && (keys&BTN_UP))
#endif
            )):
            (abs((s16)a->x-x)<=8 && a->y>=y-8 && a->y<=y+2 && (keys&BTN_UP));
        if(enter){
            u8 map=sprite[3],room=sprite[4],nx=sprite[5],ny=sprite[6];
#if CHAIN_IMAGE
            if(ChainWarp(map,room,nx,ny))return 1;
#endif
            DungeonTravel(map,room,nx,ny);return 1;
        }
    }
    return 0;
}
#if CHAIN_IMAGE == 2
static void TailSideMove(s8 dx,s8 dy){
    Actor *a=actors;
    if(dx){a->dir=dx>0?3:2;Move(a,dx,0);}
    if(tail_side_bounce){
        --tail_side_bounce;
        if(!Move(a,0,-1) || !Move(a,0,-1))tail_side_bounce=0;
        return;
    }
    u8 column=(a->x+8)>>4;
    u8 feet=physics[((a->y+15)>>4)*10+column]==0xb1;
    u8 below=a->y<112 && physics[((a->y+16)>>4)*10+column]==0xb1;
    if(feet || below){
        if(dy>0 || (dy<0 && feet))Move(a,0,dy);
    }else{
        Move(a,0,1);
        Move(a,0,1);
    }
}
#endif
static u8 DungeonEdges(s8 dx,s8 dy){
    Actor *a=actors;u8 d=255,x=a->x,y=a->y;
    if(dx<0 && !x){d=2;x=144;}
    else if(dx>0 && x==144){d=3;x=0;}
    else if(dy<0 && !y){d=1;y=112;}
    else if(dy>0 && y==112){d=0;y=0;}
    if(d==255)return 0;
    u8 next=SpiRamReadU8(0,DUNGEON_META+4+d);
    if(next==255)return 0;
#if CHAIN_IMAGE == 2
    if(!exploration && ((next==5 && !(TailItems()&TAIL_HEART_CONTAINER)) ||
       (next==1 && !(TailItems()&TAIL_FULL_MOON_CELLO))))return ChainWarp(0,next,x,y);
#endif
    a->dir=d;ScrollRoute(next,x,y,d);return 1;
}
static u8 EntranceValue(u8 index,u8 field){return pgm_read_byte(&entrances[index][field]);}
static u8 Doorways(u16 keys){
    Actor *a=actors;
#if WORLD_GAME
    if(jump_time&128)return 0;
    if(!interior && world_room==0x35 && (keys&BTN_UP) && Near(a->x,a->y,96,64,9))return ChainWarp(10,0,72,96);
#endif
#if WORLD_GAME
    if(!interior && world_room==0x50 && (keys&BTN_UP) && (u8)((a->x-120)|(a->y-24))<16){
#if CHAIN_IMAGE == 5
        DungeonTravel(FOREST_MAP,0,72,108);return 1;
#else
        return ChainWarp(11,0,72,108);
#endif
    }
#endif
    if(interior && interior<240){
        u8 i=interior-1,ex=EntranceValue(i,8),ey=EntranceValue(i,9);
        u8 leave=EntranceValue(i,10)?Near(a->x,a->y,ex,ey-8,7):
            (a->x>=ex-8 && a->x<=ex+8 && a->y>=96 && (keys&BTN_DOWN));
        if(leave){
            u8 room=EntranceValue(i,0),x=EntranceValue(i,6),y=EntranceValue(i,7);
            a->dir=0;LoadRoute(room,x,y);return 1;
        }
        return 0;
    }
    for(u8 i=0;i<ENTRANCE_COUNT;++i){
        if(world_room!=EntranceValue(i,0))continue;
        u8 x=EntranceValue(i,1),y=EntranceValue(i,2),kind=EntranceValue(i,3);
        /* The well is reached by dropping from the ledge above it, not by
           walking through its solid walls. Its approach bush must be cut. */
        u8 enter=kind==2?(abs((s16)a->x-x)<7 && a->y>=y-48 && a->y<=y-40 && (keys&BTN_DOWN)):
            kind==1?Near(a->x,a->y,x,y-8,7):
            (a->x>=x-8 && a->x<=x+8 && a->y>=y-8 && a->y<=y+2 && (keys&BTN_UP));
        if(enter){
#if WORLD_GAME
            if(i==6){
#if CHAIN_IMAGE == 5
                DungeonTravel(FOREST_MAP,2,72,108);return 1;
#else
                return ChainWarp(11,2,72,108);
#endif
            }
#endif
            u8 hp=a->hp;interior=i+1;LoadOpening(3);
            a->x=EntranceValue(i,4);a->y=EntranceValue(i,5);a->dir=1;a->hp=hp;
            OpeningHud();return 1;
        }
    }
    return 0;
}
/* The box is only 18 tiles wide. Batch each scanline instead of issuing
   108 separate tile draws, and begin in a fresh user-time interval. */
static void DialogueBox(void){
    ScrollWait(1);live_busy=1;
    memset(pixels,0,3*32);
    for(u8 y=0;y<8;++y){pixels[1][y*4]=0x10;pixels[2][y*4+3]=1;}
    for(u8 row=10;row<16;++row){
        u16 cell=(u16)row*20+1;
        memset(attributes+cell,7,18);memset(vram+cell,0,18);
        vram[cell]=1;vram[cell+17]=2;
        for(u8 y=0;y<8;++y){
            u8 edge=(row==10 && !y)||(row==15 && y==7);
            if(edge)memset(pixels,0x11,3*32);
            FlushRun(FRAMEBUFFER+((u16)row*8+y)*80+4,vram+cell,18,y*4);
            if(edge){
                memset(pixels,0,3*32);
                for(u8 i=0;i<8;++i){pixels[1][i*4]=0x10;pixels[2][i*4+3]=1;}
            }
        }
        memset(vram+cell,255,18);
    }
    dialogue_char=0;live_busy=0;
}
static void DialogueRestore(void){
    /* Restore only the covered room rows. Yield between rows so music,
       link traffic and scanout continue even in the busiest rooms. */
    for(u8 row=10;row<16;++row){
        ScrollWait(1);live_busy=1;
        u16 cell=(u16)row*20+1;
#ifdef BOSS_ARENA
        for(u8 x=0;x<18;++x)Fetch(x,cell+x);
#else
        SpiRamReadInto(0,cell*32,pixels,18*32);
#endif
        SpiRamReadInto(0,ASSET_ATTRIBUTES+cell,attributes+cell,18);
        for(u8 x=0;x<18;++x)vram[cell+x]=x;
        FlushRows(FRAMEBUFFER+(u16)row*640+4,vram+cell,18);
        memset(vram+cell,255,18);live_busy=0;
    }
}
static void OpenDialogue(u8 id){
    dialogue=id+1;dialogue_page=0;dialogue_base=id>=25 && id<29?CUKE_TEXT-0x8000+(u16)(id-25)*128:pgm_read_word(dialogue_offsets+id);
#if WORLD_GAME
    if(id==32){
        ScrollWait(1);strcpy_P((char*)sprite+96,PSTR("DIALOG.DAT"));
        if(!VisibleOpen((char*)sprite+96,1) || fs.fsize!=DIALOG_BYTES ||
           !SeekAsset(dialogue_base) || !TransferFile(1,0x9800,DIALOG_BYTES-DIALOG_BOOT_BYTES,1,1)){
            live_error=3;return;
        }
        dialogue_base=0x1800;
    }
#endif
    dialogue_pages=SpiRamReadU8(1,0x8000+dialogue_base);DialogueBox();
}
static void OpenRoomDialogue(void){
    SpiRamWriteFrom(1,ROOM_TEXT,sprite,128);
    dialogue=254;dialogue_page=0;dialogue_base=ROOM_TEXT-0x8000;dialogue_pages=sprite[0];attack=0;
    DialogueBox();
}
#if CHAIN_IMAGE == 2
static void TailDialogue(u8 record){
    u16 source=TAIL_DIALOG+(u16)record*TAIL_DIALOG_STRIDE;
    SpiRamReadInto(0,source+128,sprite,TAIL_DIALOG_STRIDE-128);
    SpiRamWriteFrom(1,ROOM_TEXT+128,sprite,TAIL_DIALOG_STRIDE-128);
    SpiRamReadInto(0,source,sprite,128);
    OpenRoomDialogue();
}
#endif
static void ReadObject(void){
    /* Small room-indexed SD record: text stays outside flash and the existing
       dialogue archive. Music's physical-sector stream keeps its own cursor. */
    ScrollWait(1);live_busy=1;UINT got;
    strcpy_P((char*)sprite+96,PSTR("SIGNS.DAT"));
    if(!VisibleOpen((char*)sprite+96,1) || !SeekAsset((u16)world_room*128) || pf_read(sprite,128,&got)!=FR_OK || got!=128){live_error=3;live_busy=0;return;}
    OpenRoomDialogue();
}
static void DialogueLetter(void){
    u8 glyph=SpiRamReadU8(1,0x8001+dialogue_base+(u16)dialogue_page*32+dialogue_char);
    if(glyph>=240){glyph=names[selection][glyph-240];glyph=glyph==52?0x7e:glyph==51?0x3e:glyph;}
    OpeningTile((u16)(11+(dialogue_char/16)*2)*20+2+dialogue_char%16,glyph);++dialogue_char;
}
static Actor *FreeActor(void);
static void CutObject(u8 object,u8 burn){
    u8 mask=1<<(object&7);
    u16 address=OPENING_CUTS+(object>>3);
    u8 bits=SpiRamReadU8(0,address);
    if(!(bits&mask))return;
    bits&=~mask;SpiRamWriteFrom(0,address,&bits,1);
    physics[object]=0;cut_pending=object;
    cut_effect=object;cut_time=burn?80:16;
    if(interior!=7 && !FOREST_CAVE && !burn){
        u8 reward=DropChoice(object%10*16,object/10*16);
        for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;if(e->hp && e->stun==45 && (e->y>>4)*10+(e->x>>4)==object)reward=0;}
        if(reward){Actor *e=FreeActor();if(e)*e=(Actor){object%10*16,object/10*16,reward,0,DROP_DELAY,16};}
    }
    Sfx(burn?SFX_BURN:(interior==7 || FOREST_CAVE)?SFX_SMASH:SFX_CUT);
}
static void CutVegetation(void){u8 x,y;Sword(&x,&y);CutObject(((y+8)>>4)*10+((x+8)>>4),0);}
static void PatchGrid(u16 cell,u16 source,u8 width,u8 height){
    u8 count=width*height,mask=width-1,first=live_count;u16 start=cell;
    for(u8 i=0;i<count;++i){
        attributes[cell]=SpiRamReadU8(0,source);
        SpiRamWriteFrom(0,ASSET_ATTRIBUTES+cell,attributes+cell,1);
        UpdateTile(cell,source+1);source+=33;
        ++cell;if((i&mask)==mask)cell+=20-width;
    }
    /* Commit the small changed rectangle in row runs, then release only
       slots created for this patch. Keep cached old-sprite cells so drawing
       the next frame can reuse them without a second SPI background read. */
    u16 address=FRAMEBUFFER+(start/20)*640+(start%20)*4;
    if(live_count>live_peak)live_peak=live_count;
    for(u8 row=0;row<height;++row){
        FlushRows(address,vram+start,width);
        start+=20;address+=640;
    }
    while(live_count>first)vram[cells[--live_count]]=255;
}
static void PatchObject(u8 object,u16 source){PatchGrid((u16)(object/10)*40+(object%10)*2,source,2,2);}
static void DungeonClear(void){
    if(interior!=240 || world_room!=DUNGEON_CLEAR_ROOM || exploration || blocks_used==10)return;
    /* Leave both entry corridors clear until Link has stepped inside. */
    if(!blocks_used && (actors[0].y<16 || actors[0].x>128))return;
    u8 alive=0,count=entity_count;Actor *e=actors+1;while(count--){alive|=e->hp;++e;}
    if(blocks_used==5 && alive)return;
    if(!blocks_used)blocks_used=1;
    if(!alive && blocks_used<6)blocks_used=6;
    /* One 16x16 object per field bounds the added work in crowded co-op. */
    u8 index=blocks_used<5?blocks_used-1:blocks_used-2;
    u8 object=pgm_read_byte(dungeon_shutters+(index&3));
    PatchObject(object,DUNGEON_CLEAR_PATCH+(u16)index*132);physics[object]=index<4?1:0;
    if(++blocks_used==10)Sfx(SFX_TREASURE);
}
#if CHAIN_IMAGE == 2
static u8 RollingLift(void){
    if(rolling_phase==3)return ((u16)rolling_jump*(32-rolling_jump))>>4;
    if(!rolling_phase){u8 t=opening_tick&15;return t*(16-t)>>4;}
    return 0;
}
static void RollingDraw(Actor *e){
    u8 right=e->dir==3,walk=rolling_phase!=1 && rolling_phase!=2;
    u8 first=241+right*4+walk*2,lift=RollingLift();
    u8 x=e->x+(right?0:-8),y=e->y-lift;
    Draw(x,y,first);Draw(x+16,y,first+1);
    u8 flip=rolling_phase==3?!right:(!right)^walk;
    u8 head_x=e->x+(right?8:0);
    if(rolling_phase==3)head_x=e->x+(right?2:6);
    Draw(head_x,y-16,249+flip);
}
static void RollingBarRender(void){
    if(interior!=240 || world_room!=TAIL_ROLLING_ROOM)return;
    u8 active=entity_count==2 && actors[1].hp && actors[1].stun==129;
    if(!active && rolling_bar_previous==255)return;
    u8 x=actors[2].x,newcol=x>>3,oldcol=rolling_bar_previous==255?newcol:rolling_bar_previous>>3;
    u8 width=(x&7)?3:2;
    u8 oldwidth=rolling_bar_previous==255?width:(rolling_bar_previous&7)?3:2;
    u8 firstcol=active && newcol<oldcol?newcol:oldcol;
    u8 lastcol=oldcol+oldwidth-1;
    if(active && newcol+width-1>lastcol)lastcol=newcol+width-1;
    u8 pose=(newcol&1)*16+(x&7)*2+((opening_tick>>2)&1);
    if(active && x==rolling_bar_previous && pose==rolling_bar_pose)return;
    u8 first=live_count;
    if(first+10>CAPACITY){live_error=5;return;}
    if(!active || firstcol<newcol || lastcol>=newcol+width)
        SpiRamReadInto(1,TAIL_BAR_BASE+6144,pixels[first+6],128);
    if(active)SpiRamReadInto(1,TAIL_BAR_BASE+(u16)pose*192,pixels[first],192);
    live_count+=10;
    for(u8 row=2;row<14;++row){
        u16 start=(u16)row*20+firstcol;
        for(u8 col=firstcol;col<=lastcol;++col){
            u16 cell=(u16)row*20+col;
            u8 old=vram[cell];
            u8 source=active && col>=newcol && col<newcol+width?
                first+(row&1)*3+col-newcol:first+6+(row&1)*2+(col&1);
            if(old==255)vram[cell]=source|128;
            else{memcpy(pixels[old&127],pixels[source],32);vram[cell]=old;}

        }
        FlushRows(FRAMEBUFFER+(u16)row*640+firstcol*4,vram+start,lastcol-firstcol+1);
        for(u8 col=firstcol;col<=lastcol;++col){
            u16 cell=(u16)row*20+col;
            if((vram[cell]&127)>=first)vram[cell]=255;
        }
    }
    live_count=first;
    rolling_bar_previous=active?x:255;
    rolling_bar_pose=pose;
    tail_bar_active=active;tail_bar_col=newcol;tail_bar_width=width;tail_bar_frame=pose;
}
static void RollingShutters(void){
    if(interior!=240 || world_room!=TAIL_ROLLING_ROOM || exploration || blocks_used==10)return;
    if(TailItems()&TAIL_ROLLING_CLEAR){if(blocks_used<6)blocks_used=6;}
    else if(!blocks_used){
        if(actors[0].x<16 || actors[0].y<16)return;
        blocks_used=1;
    }
    if(blocks_used==5)return;
    u8 index=blocks_used<5?blocks_used-1:blocks_used-2;
    u8 cell=index%4<2?4+index%4:30+(index%4-2)*10;
    PatchObject(cell,TAIL_OBJECT_PATCH+(u16)index*132);
    physics[cell]=index<4?1:0;
    ++blocks_used;
}
static void TailSpikedRender(void){
    if(interior!=240 || world_room!=TAIL_SPIKED_ROOM || exploration)return;
    if(!tail_spiked_pending && !(TailItems()&TAIL_STAIRS_OPEN)){
        u8 alive=0;
        for(u8 i=0;i<entity_count;++i)alive|=actors[i+1].hp;
        if(!alive){
            SpiRamWriteU8(1,TAIL_ITEMS+selection,TailItems()|TAIL_STAIRS_OPEN);
            tail_spiked_pending=3;
        }else if(!blocks_used && actors[0].x<=128){blocks_used=1;tail_spiked_pending=5;}
    }
    if(!tail_spiked_pending)return;
    u8 phase=tail_spiked_pending--,cell,index;
    if(phase>3){index=6-phase;cell=29+(index-1)*10;physics[cell]=1;}
    else if(phase>1){index=6-phase;cell=29+(index-3)*10;physics[cell]=0;}
    else{index=0;cell=18;physics[cell]=2;Sfx(SFX_TREASURE);}
    PatchObject(cell,TAIL_OBJECT_PATCH+(u16)index*132);
    if(tail_spiked_pending==3 && phase==4)tail_spiked_pending=0;
}
static void TailPushBlock(s8 dx,s8 dy){
    if(interior!=240 || world_room!=TAIL_KEY_UPPER_ROOM || exploration || blocks_used || tail_block_pending)return;
    s16 x=actors[0].x+8+dx*8,y=actors[0].y+12+dy*8;
    if(x<0 || x>=160 || y<0 || y>=128 || (y>>4)*10+(x>>4)!=32){push_ticks=0;return;}
    u8 target=32+dx+dy*10;
    if(physics[target]){push_ticks=0;return;}
    if(++push_ticks<16)return;
    push_ticks=0;blocks_used=1;tail_block_target=target;tail_block_pending=4;
    /* Reserve the destination until the two block patches are committed. */
    physics[target]=0x60;
    Sfx(SFX_PUSH);
}
static void TailBlockRender(void){
    if(interior!=240 || world_room!=TAIL_KEY_UPPER_ROOM || exploration)return;
    /* Keep the west entry corridor open until Link has stepped inside. */
    if(!blocks_used && !tail_block_pending && actors[0].x>=16 && physics[20]!=1)tail_block_pending=6;
    if(tail_block_pending>4){
        u8 phase=6-tail_block_pending--,cell=20+phase*10;
        PatchObject(cell,TAIL_OBJECT_PATCH+(u16)(4+phase)*132);
        physics[cell]=1;
        if(tail_block_pending==4)tail_block_pending=0;
        return;
    }
    if(!tail_block_pending)return;
    u8 phase=4-tail_block_pending--,cell,index;
    if(phase<2){cell=phase?tail_block_target:32;index=phase+2;}
    else{cell=20+(phase-2)*10;index=phase+4;}
    PatchObject(cell,TAIL_OBJECT_PATCH+(u16)index*132);
    physics[cell]=phase==1?0x60:0;
    if(!tail_block_pending)Sfx(SFX_TREASURE);
}
#endif
#if CHAIN_IMAGE == 5
static void ForestPush(s8 dx,s8 dy){
    s16 x=actors[0].x+8+dx*8,y=actors[0].y+12+dy*8;
    if(x<0 || x>=160 || y<0 || y>=128){push_ticks=0;return;}
    u8 object=(y>>4)*10+(x>>4),mask=1<<(object&7);
    u16 at=FOREST_PUSH+(object>>3);u8 bits=SpiRamReadU8(0,at);
    if(!(bits&mask)){push_ticks=0;return;}
    if(push_target!=object){push_target=object;push_ticks=0;}
    if(++push_ticks<16)return;
    push_ticks=0;
    s16 nx=(object%10)*16+dx*16,ny=(object/10)*16+dy*16;
    if(!CanStand(nx,ny))return;
    u8 target=ny/16*10+nx/16;
    SpiRamWriteU8(0,at,bits&~mask);
    physics[target]=physics[object];physics[object]=0;
    block_from=object;block_pending=target;Sfx(SFX_PUSH);
}
#endif
static void PushBlock(s8 dx,s8 dy){
#if CHAIN_IMAGE == 5
    if(FOREST_CAVE){ForestPush(dx,dy);return;}
#endif
    if(interior!=7)return;
    s16 x=actors[0].x+8+dx*8,y=actors[0].y+12+dy*8;
    if(x<0 || x>=160 || y<0 || y>=128){push_ticks=0;return;}
    u8 object=(y>>4)*10+(x>>4),index=0;
    while(index<2 && blocks[index]!=object)++index;
    if(index==2 || (blocks_used&(1<<index))){push_ticks=0;return;}
    if(push_target!=object){push_target=object;push_ticks=0;}
    if(++push_ticks<16)return;
    push_ticks=0;
    s16 nx=(object%10)*16+dx*16,ny=(object/10)*16+dy*16;
    if(!CanStand(nx,ny))return;
    u8 target=ny/16*10+nx/16;
    physics[target]=physics[object];physics[object]=0;
    block_from=object;block_pending=index;blocks[index]=target;blocks_used|=1<<index;
    Sfx(SFX_PUSH);
}
#include "objects.h"
#if CHAIN_IMAGE == 2
static u8 CardSuit(const Actor *e,u8 i,u16 tick){
    return e->frame?e->dir:((tick>>4)+i)&3;
}
#endif
static void OpeningRender(void){
#if CHAIN_IMAGE != 4 && CHAIN_IMAGE != 5 && CHAIN_IMAGE != 6
    CoopHud();
#endif
    live_busy=1;
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
    live_count=0;
#else
    memcpy(sprite,cells,previous_count*2);live_count=0;
    for(u8 i=0;i<previous_count;++i){u8 slot=Cache(((u16*)sprite)[i]);if(slot!=255)vram[cells[slot]]=slot|128;}
#endif
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
    if(interior==WITCH_INTERIOR){
        u8 pose=(opening_tick>>(opening_phase==9?2:4))&3;
        if(blocks_used!=pose+1){blocks_used=pose+1;PatchGrid(128,ROOM_FLOWER+(u16)pose*264,2,4);}
    }
    /* Stationary grid-aligned actors live in the backing room image. Patch
       only on pose changes, before drawing players over their new ground. */
    if(opening_room)for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;
        if(e->hp && e->stun==126){
            u8 pose=(opening_tick&48)!=0;
            if(e->dir!=pose+1){e->dir=pose+1;PatchObject((e->y>>4)*10+(e->x>>4),ROOM_FLOWER+(u16)i*396+(u16)pose*132);}
        }
        if(e->hp && e->stun==124){
            u8 pose=(e->dir&16)?2:((e->frame>>4)&1),half=0;
            /* Spread the large visual patch over two fields. Firing and
               collision keep their normal clocks; bit 2 queues the bottom. */
            if((e->dir&3)!=pose+1)e->dir=(e->dir&248)|(pose+1)|4;
            else if(e->dir&4){half=1;e->dir&=~4;}else continue;
            PatchGrid((u16)(e->y/8-1)*20+e->x/8-1+(u16)half*40,ROOM_GIANT+(u16)pose*528+(u16)half*264,4,2);
        }
    }
#endif
#if CHAIN_IMAGE != 5 && CHAIN_IMAGE != 6
    CoopRender();
#endif
#if CHAIN_IMAGE == 6
    BottlePaint();
#endif
    DungeonClear();
#if CHAIN_IMAGE == 2
    TailBlockRender();
    TailSpikedRender();
    RollingBarRender();
    RollingShutters();
    if(tail_reward_pending){
        u16 source=(world_room==TAIL_FEATHER_ROOM || world_room==TAIL_NIGHTMARE_ROOM)?TAIL_OBJECT_PATCH:TailChestPatch(tail_chest_cell,tail_reward_pending==2);
        PatchObject(tail_chest_cell,source);
        physics[tail_chest_cell]=0x60;
        tail_reward_pending=0;
    }
    if(tail_crystal_pending){
        u8 cell=tail_crystal_pending;
        tail_crystal_pending=0;
        PatchObject(cell,TAIL_OBJECT_PATCH+(u16)(cell==52?0:cell-64)*132);
        physics[cell]=0;
    }
    if(tail_key_pending){
        u8 chest=world_room==TAIL_KEY_CHEST_ROOM;
        u8 index=(chest?1:2)-tail_key_pending--;
        u8 object=TailKeyCell(world_room)+TailDoorStride(world_room)*index;
        PatchObject(object,TAIL_OBJECT_PATCH+(u16)index*132);
        if(!chest)physics[object]=0;
    }
#endif
    /* Patch the backing BG and this frame's scratch cells together, so restoring
       a sprite or closing dialogue cannot bring the bush back. */
    if(cut_pending!=255){
        PatchObject(cut_pending,OPENING_CUTS+10);
        cut_pending=255;
    }
    if(block_pending!=255){PatchObject(block_from,OPENING_CUTS+10);PatchObject(FOREST_CAVE?block_pending:blocks[block_pending],OPENING_BLOCK);block_pending=255;}
    cached_graphic=255;
#if CHAIN_IMAGE == 6
    BottleKeyDraw();
    BottleNorthDraw();
    BottleSouthHeld();
    BottleButtonEffects();
#endif
#if CHAIN_IMAGE == 5
    BowPaint();
#endif
#if CHAIN_IMAGE == 4
    HideoutDoors();
#endif
#if CHAIN_IMAGE == 2
    if((world_room==TAIL_ROLLING_ROOM || world_room==TAIL_ENTRY_ROOM) && (TailItems()&TAIL_ROLLING_CLEAR))
        Draw(64,48,253+((opening_tick>>3)&1));
    if(tail_owl_x)Draw(tail_owl_x,1,232);
#endif
    if(opening_room){
        for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;
#if CHAIN_IMAGE == 4
            if(e->hp){HideoutActor(e,i);continue;}
#endif
#if CHAIN_IMAGE == 6
            if(e->hp && interior==241 && world_room==BOTTLE_EAST_ROOM && (e->stun==66 || e->stun==102)){Draw(e->x,e->y+(e->stun==66),226+(e->stun==66));continue;}
            if(e->hp && interior==241 && world_room==BOTTLE_SPIKED_ROOM){BottleSpikedDraw(e,i-1);continue;}
            if(e->hp && interior==241 && world_room==BOTTLE_BUTTON_ROOM){BottleButtonDraw(e,i);continue;}
            if(e->hp && interior==241 && world_room==BOTTLE_SOUTH_ROOM){BottleSouthDraw(e);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_MIMIC_ROOM){BottleMimicDraw(e);continue;}
            if(e->hp && interior==241 && world_room==BOTTLE_NORTH_ROOM && e->stun==32){Draw(e->x,e->y,224+(e->dir&1));continue;}
            if(e->hp && interior==241 && world_room==BOTTLE_WEST_ROOM && (e->stun==39 || e->stun==25)){Draw(e->x,e->y,224+(e->stun==25?1+((e->dir>>6)&1):0));continue;}
            if(e->hp && interior==241 && world_room==BOTTLE_STALFOS_ROOM && (e->stun==26 || e->stun==30)){BottleStalfosDraw(e,i);continue;}
#endif
            if(!e->hp && (e->stun==DROP_RUPEE || e->stun==DROP_HEART)){
                if(e->frame>32 || (opening_tick&8)){
                    u8 lift=e->dir*(16-e->dir)/16;
                    Draw(e->x,e->y>lift?e->y-lift:0,ACTION_PICKUPS+e->stun-DROP_RUPEE);
                }
                continue;
            }
#if CHAIN_IMAGE == 2
            if(!e->hp)continue;
            if(e->stun==129){if(!(rolling_hurt&4))RollingDraw(e);continue;}
            if(e->stun==130)continue;
            if(e->stun==39){Draw(e->x,e->y,255);continue;}
            if(e->stun==159){Draw(e->x,e->y,239+((opening_tick>>3)&1));continue;}
            if(e->stun==44){Draw(e->x,e->y,235+((opening_tick>>4)&1)+((e->dir&128)?2:0));continue;}
            if(e->stun==32){Draw(e->x,e->y,233+((opening_tick>>3)&1));continue;}
            if(e->stun==144){
                Draw(e->x,e->y,TAIL_CARD_GRAPHIC+2*CardSuit(e,i,opening_tick)+(!e->frame && ((opening_tick>>3)&1)));
                continue;
            }
            u8 graphic=e->stun==25?67+(e->frame>32?((opening_tick>>3)&1):0):65+((opening_tick>>3)&1);
#else
            if(!e->hp || (e->stun==61 && !e->frame))continue;
            if(e->stun==45 && !e->frame)continue;
            if(e->stun==124 || e->stun==126)continue;
            if(e->stun==10 || e->stun==12)continue; /* Admit projectiles after both players. */
            u8 graphic=e->stun==25?67+(e->frame>32?((opening_tick>>3)&1):0):e->stun==27?63+((opening_tick>>4)&1):e->stun==28?65+((opening_tick>>3)&1):e->stun==11?51+e->dir*2+((opening_tick>>3)&1):e->stun==12?59+e->dir:e->stun==61?50:e->stun==110?48+(((opening_tick+i*8)>>3)&1):e->stun==197?29+((opening_tick>>4)&3):33+e->dir*2+((opening_tick>>3)&1);
#endif
            u8 y=e->y;
            if((e->stun==27 || e->stun==28) && e->frame<128){u8 phase=(opening_tick+i*17)&63;if(phase<24){u8 lift=phase*(24-phase)/32;y=y>lift?y-lift:0;}}
#if CHAIN_IMAGE != 6
            if(e->stun==155){graphic=HidingGraphic(e,&y);if(graphic==255)continue;}
#endif
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
            if(e->stun==198)graphic=114+((opening_tick>>3)&1);
            if(e->stun==13){
                graphic=116+(!(e->dir&128) && ((opening_tick>>4)&1));
                if(e->dir&128){u8 lift=(u16)e->frame*(34+2*((e->dir>>2)&7)-e->frame)/32;y=y>lift?y-lift:0;}
            }
            if(e->stun==45)graphic=118;
            if(e->stun==58)graphic=177;
            if(e->stun==18)graphic=165+(((opening_tick>>4)^i)&1)+((e->dir&1)?0:2);
            if(e->stun==125)graphic=169+((opening_tick>>3)&1);
            if(e->stun==204){
                graphic=171+(e->dir&1);
                if(e->dir&128){graphic=173+(e->dir&1)*2+(e->frame<24);u8 lift=(u16)e->frame*(48-e->frame)/32;y=y>lift?y-lift:0;}
            }
            if(e->stun==185){
                u8 phase=(opening_tick>>3)&3;if(phase==3)phase=1;
                graphic=(e->dir&8) && !(e->dir&4)?CUKE_FIRST+phase:127+phase+((e->dir&4)?3:0);if(graphic>=128)graphic+=32;
            }
            if(e->stun==14){graphic=LeeverGraphic(e);if(graphic==255)continue;}
            if(e->stun==122){
                graphic=123+((e->dir&3)?((opening_tick>>3)&1):0)+((e->dir&3)?(((e->dir>>2)&3)==2?2:0):(actors[0].x<e->x?2:0));
                y=y>=4?y-4:0;
            }
#endif
#if CHAIN_IMAGE == 6
            if(e->stun==22)graphic=224+((opening_tick>>1)&1);
#endif
            Draw(e->x,y,graphic);
        }
        if(!TAIL_CAVE_ONLY && world_room==0xf2 && !(swords&(1<<selection)))Draw(80,80,45);
        if(!TAIL_CAVE_ONLY && (dialogue==7 || dialogue==9))Draw(72,40,46);
#if WORLD_GAME
        if(dialogue==33)Draw(80,64,46);
        if(opening_phase==10 && opening_tick<64){
            u8 y=64-opening_tick;
            if(opening_tick&8){Draw(72,y,OWL_FIRST+32);Draw(88,y,OWL_FIRST+33);}
            else Draw(80,y,46);
        }
#endif
    }
#if CHAIN_IMAGE == 4
    asm volatile(".global hideout_actors_done\nhideout_actors_done:" ::: "memory");
#endif
#if CHAIN_IMAGE == 5
    if(bow_actor.hp && opening_room && !interior && !exploration && bow_room==world_room){
        u8 pose=bow_actor.frame?6:bow_actor.dir==2?4:bow_actor.dir==3?2:0;
        if(pose<6)pose+=(opening_tick>>3)&1;
        Draw(bow_actor.x,bow_actor.y,192+pose);
    }
#endif
    u8 draw_y=actors[0].y;
    if(!TAIL_CAVE_ONLY && opening_phase==6){u8 t=opening_tick;u8 lift=(16+18*t-t*(t-1))>>4;draw_y-=lift;}
    if(jump_time){
        u8 t=jump_time&63, lift=
#if CHAIN_IMAGE == 6
            BottleFeatherHeight(t);
#else
            ((u16)t*(32-t))>>5;
#endif
#if WORLD_GAME
        if(jump_time==64)lift=ledge_height;
#endif
#if WORLD_GAME
        if(jump_time==64)draw_y-=lift;else
#endif
        draw_y=draw_y>lift?draw_y-lift:0;
    }
    if(attack){
        const s8 *f=swing_frames[actors[0].dir*3+(attack>11?0:attack>8?1:2)];
        for(u8 i=0;i<2;++i){
            s16 x=(s16)actors[0].x+(s8)pgm_read_byte(f+2+i*2);
            s16 y=(s16)draw_y+(s8)pgm_read_byte(f+3+i*2);
            if(i || !(invincible&4))Draw(x<0?0:x>144?144:x,y<0?0:y>112?112:y,pgm_read_byte(f+i));
        }
    }else if(!(invincible&4)
#if WORLD_GAME
             && (jump_time!=64 || ledge_height<actors[0].y+16)
#endif
    )Draw(actors[0].x,draw_y,opening_graphic);
    if(!TAIL_CAVE_ONLY && (opening_phase==5 || opening_phase==7 || opening_phase==4 || dialogue==22))Draw(actors[0].x,actors[0].y>=16?actors[0].y-16:0,dialogue==22?177:opening_phase==4?102:45);
#if CHAIN_IMAGE != 4 && CHAIN_IMAGE != 5 && CHAIN_IMAGE != 6
    if(PeerHere())Draw(link_peer[2],link_peer[3],(link_peer[4]&31)|128);
#endif
    for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;
        /* The 10x10 rock can touch nine cells. Refuse it before drawing if
           its worst-case footprint would displace characters or overrun. */
        if(!TAIL_CAVE_ONLY && e->hp && (e->stun==10 || e->stun==12)){if(live_count>(e->frame?40:CAPACITY-9))e->hp=0;else Draw(e->x,ProjectileY(e),ProjectileGraphic(e));}
        if(!e->hp && e->stun==254 && e->frame)DrawEffect(e->x,e->y,ACTION_POOF+(e->frame<=8));
    }
    if(cut_time&128)Draw(cut_effect,SpiRamReadU8(1,POWDER_Y),178+((cut_time&31)>>2));
    else if(cut_time)DrawEffect(cut_effect%10*16,cut_effect/10*16,(interior==7 || FOREST_CAVE || (cut_time&64))?ACTION_POOF+((cut_time&31)<=8):ACTION_LEAVES+((16-cut_time)>>2));
    /* Harmless flying pickups yield to characters, combat and effects. Their
       centered 8x16 art touches at most six scratch cells at any offset. */
    for(u8 i=0;i<entity_count;++i){Actor *e=actors+i+1;
        if(!e->hp && e->stun==DROP_FAIRY && live_count<=CAPACITY-6 && (e->frame>32 || (opening_tick&8)))Draw(e->x,e->y,FAIRY_FIRST+32+(e->dir==2));
    }
#if CHAIN_IMAGE == 4
    asm volatile(".global hideout_sprites_done\nhideout_sprites_done:" ::: "memory");
#endif
    if(live_count>live_peak)live_peak=live_count;
#if CHAIN_IMAGE == 4 || CHAIN_IMAGE == 5 || CHAIN_IMAGE == 6
    HideoutFinish();
#else
    Flush();
    previous_count=0;
    for(u8 i=0;i<live_count;++i){u16 cell=cells[i];if(!(vram[cell]&128))cells[previous_count++]=cell;vram[cell]=255;}
#endif
    ++live_updates;live_busy=0;
}
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
static void OwlBegin(u8 text){
    OpeningTrack(0x22);
    for(u8 p=0;p<8;++p)live_palette[p*16+13]=31;
    dialogue=text+1;OpeningRender();OpenDialogue(text);
}
#endif
static u8 Facing(Actor *a,Actor *e){
    s16 dx=(s16)e->x-a->x,dy=(s16)e->y-a->y;
    return a->dir==0?dy>0 && dy>=abs(dx):a->dir==1?dy<0 && -dy>=abs(dx):a->dir==2?dx<0 && -dx>=abs(dy):dx>0 && dx>=abs(dy);
}
#if CHAIN_IMAGE == 2
static void RollingUpdate(u8 assist){
    Actor *boss=actors+1,*bar=actors+2,*a=actors;
    if(rolling_hurt)--rolling_hurt;
    u8 hit=assist && Near(assist_x,assist_y,boss->x,boss->y,18);
    if(attack==14){u8 x,y;Sword(&x,&y);hit|=Near(x,y,boss->x,boss->y,18);}
    if(hit && !rolling_hurt){
        boss->hp-=2;rolling_hurt=24;Sfx(SFX_HIT);
        if(!boss->hp){
            bar->hp=0;boss->stun=DROP_POOF;boss->dir=0;boss->frame=16;
            SpiRamWriteU8(1,TAIL_ITEMS+selection,TailItems()|TAIL_ROLLING_CLEAR);
            for(u8 group=0;group<8;++group)live_palette[group*16+14]=7;
            opening_music=255;OpeningMusic();
            Sfx(SFX_TREASURE);
            return;
        }
    }
    if(rolling_bar_state){
        u8 move=rolling_bar_state==1 || !(opening_tick&1);
        if(move){
            bar->x+=Dx(bar->dir);
            if(bar->x<=16 || bar->x>=128){
                bar->dir^=1;rolling_bar_state=2;bar->frame=32;Sfx(SFX_PUSH);
            }
        }
        if(rolling_bar_state==2 && bar->frame && !--bar->frame)rolling_bar_state=0;
    }
    if(rolling_timer)--rolling_timer;
    if(!rolling_phase){
        if(boss->x!=bar->x && !(opening_tick&1)){
            boss->dir=boss->x>bar->x?2:3;
            Move(boss,Dx(boss->dir),0);
        }
        if(!rolling_timer && !rolling_bar_state && abs((s16)boss->x-bar->x)<16){
            rolling_phase=1;rolling_timer=24;
        }
    }else if(rolling_phase==1 && !rolling_timer){
        bar->dir=boss->x>bar->x?2:3;
        rolling_bar_state=1;rolling_phase=2;rolling_timer=32;Sfx(SFX_PUSH);
    }else if(rolling_phase==2 && !rolling_timer){
        rolling_phase=3;rolling_jump=32;
        boss->dir=boss->x>72?2:3;
        rolling_dy=boss->y<56?1:-1;
        Sfx(SFX_JUMP);
    }else if(rolling_phase==3){
        if(rolling_jump)--rolling_jump;
        if(boss->x<=16 || boss->x>=128 || !rolling_jump){rolling_phase=0;rolling_timer=8;}
        else{
            Move(boss,Dx(boss->dir),0);
            if(!(opening_tick&1) && boss->y>24 && boss->y<88)Move(boss,0,rolling_dy);
        }
    }
    if(!invincible && !jump_time &&
       (Near(a->x,a->y,boss->x,boss->y,16) || abs((s16)a->x-bar->x)<12)){
        if(a->hp)--a->hp;
        invincible=60;Sfx(SFX_HURT);OpeningHud();
    }
}
static u8 GoombaUpdate(Actor *e,u8 oldy,u8 assist){
    Actor *a=actors;
    u8 sword=0;
    if(attack==14){u8 x,y;Sword(&x,&y);sword=Near(x,y,e->x,e->y,13);}
    u8 stomp=a->y>oldy && abs((s16)a->x-e->x)<12 && a->y+12<=e->y && a->y+16>=e->y;
    if(sword || stomp || (assist && Near(assist_x,assist_y,e->x,e->y,13))){
        e->hp=0;e->dir=0;
        e->stun=stomp?DROP_HEART:DROP_POOF;e->frame=stomp?180:16;
        if(stomp)tail_side_bounce=12;
        Sfx(SFX_HIT);
        return 1;
    }
    Move(e,0,1);Move(e,0,1);
    if(!(opening_tick&1)){
        if(!e->frame){e->dir=a->x<e->x?2:3;e->frame=1;}
        if(!Move(e,Dx(e->dir),0))e->dir^=1;
    }
    return 0;
}
static u8 SpikedUpdate(Actor *e,u8 assist){
    Actor *a=actors;
    u8 x=0,y=0,hit=0;
    if(attack==14){Sword(&x,&y);hit=Near(x,y,e->x,e->y,13);}
    if(e->dir&128){
        if(hit || (assist && Near(assist_x,assist_y,e->x,e->y,13))){
            e->hp=0;e->stun=DROP_POOF;e->frame=16;e->dir=DropChoice(e->x,e->y);
            Sfx(SFX_HIT);
            return 1;
        }
        if(e->frame)--e->frame;
        else{e->dir&=3;e->frame=24;}
        return 1;
    }
    if(shield_use && Facing(a,e) && Near(a->x,a->y,e->x,e->y,16)){
        e->dir=128|a->dir;e->frame=192;
        Move(e,Dx(a->dir)*3,Dy(a->dir)*3);
        Sfx(SFX_SHIELD);
        return 1;
    }
    if(hit)Sfx(SFX_POKE);
    if(e->frame)--e->frame;
    else{
        s16 dx=(s16)a->x-e->x,dy=(s16)a->y-e->y;
        e->dir=abs(dx)>abs(dy)?(dx>0?3:2):(dy>0?0:1);
        if(abs(dx)<6 || abs(dy)<6)e->dir|=64;
        e->frame=(e->dir&64)?64:32;
    }
    u8 direction=e->dir&3;
    if((e->dir&64) || !(opening_tick&1)){
        if(!Move(e,Dx(direction),Dy(direction)))e->frame=0;
        else if((e->dir&64) && (opening_tick&1))Move(e,Dx(direction),Dy(direction));
    }
    return 0;
}
static void TrapUpdate(Actor *e,u8 index){
    u8 state=e->dir&12;
    if(e->frame)--e->frame;
    if(!state){
        if(e->frame)return;
        s16 dx=(s16)actors[0].x-e->x,dy=(s16)actors[0].y-e->y;
        if(abs(dy)<18){e->dir=(dx>0?3:2)|4;e->frame=24;}
        else if(abs(dx)<18){e->dir=(dy>0?0:1)|4;e->frame=16;}
        return;
    }
    if(state==4){
        tail_jump_move=1;
        u8 moved=Move(e,Dx(e->dir&3)*2,Dy(e->dir&3)*2);
        tail_jump_move=0;
        if(!moved || !e->frame){e->dir=(e->dir&3)|8;e->frame=32;Sfx(SFX_POKE);}
    }else if(state==8){
        if(!e->frame)e->dir=(e->dir&3)|12;
    }else if(!(opening_tick&1)){
        u8 home[2];SpiRamReadInto(0,OPENING_ENTITIES+1+(u16)index*3,home,2);
        if(e->x!=home[0])e->x+=e->x<home[0]?1:-1;
        if(e->y!=home[1])e->y+=e->y<home[1]?1:-1;
        if(e->x==home[0] && e->y==home[1]){e->dir=0;e->frame=32;}
    }
}
static u8 HardhatUpdate(Actor *e){
    Actor *a=actors;
    if(e->frame){
        --e->frame;
        s8 dx=Dx(e->dir),dy=Dy(e->dir);
        for(u8 step=0;step<2;++step){
            s16 x=(s16)e->x+dx,y=(s16)e->y+dy;
            if(x<0 || x>144 || y<0 || y>112){e->frame=0;break;}
            u8 front_x=x+(dx<0?3:dx>0?12:8),front_y=y+(dy<0?8:dy>0?15:12);
            if(physics[(front_y>>4)*10+(front_x>>4)]==0x50){
                e->hp=0;e->stun=DROP_POOF;e->dir=0;e->frame=16;
                Sfx(SFX_SPLASH);
                return 1;
            }
            if(!Move(e,dx,dy)){e->frame=0;break;}
        }
        return 1;
    }
    u8 hit=0;
    if(attack==14){
        u8 x,y;
        Sword(&x,&y);
        hit=Near(x,y,e->x,e->y,13);
    }
    if(hit || (shield_use && Facing(a,e) && Near(a->x,a->y,e->x,e->y,12))){
        e->dir=a->dir;e->frame=12;
        Sfx(SFX_POKE);
        return 1;
    }
    if(!(opening_tick&3)){
        s8 dx=(a->x>e->x)-(a->x<e->x),dy=(a->y>e->y)-(a->y<e->y);
        if(dx)Move(e,dx,0);
        if(dy)Move(e,0,dy);
    }
    return 0;
}
static void TailHardhatClear(void){
    if(tail_chest_cell || Near(actors[0].x,actors[0].y,128,28,15))return;
    for(u8 i=0;i<entity_count;++i)if(actors[i+1].hp)return;
    SpiRamWriteU8(1,TAIL_PROGRESS+selection,TailKeyFlags()|TAIL_HARDHAT_CLEAR);
    tail_chest_cell=28;tail_reward_pending=1;
    Sfx(SFX_TREASURE);
}
static u8 CardUpdate(Actor *e,u8 i){
    if(e->frame){
        if(!tail_cards_check)--e->frame;
        return 1;
    }
    if(attack>10){
        u8 x,y;
        Sword(&x,&y);
        if(Near(x,y,e->x,e->y,12)){
            e->dir=CardSuit(e,i,opening_tick-1);e->frame=TAIL_CARD_FROZEN;
            Sfx(SFX_HIT);
            return 1;
        }
    }
    u8 tick=opening_tick+i*21;
    if(!(tick&31))e->dir=(e->dir+1)&3;
    if((tick&63)<32 && !(tick&1) && !Move(e,Dx(e->dir),Dy(e->dir)))e->dir^=1;
    return 0;
}
static void TailCardsMatch(void){
    if(tail_chest_cell || entity_count!=3)return;
    Actor *first=actors+1,*second=actors+2,*third=actors+3;
    if(!first->frame || !second->frame || !third->frame)return;
    if(!tail_cards_check){tail_cards_check=16;return;}
    if(--tail_cards_check)return;
    if(first->dir!=second->dir || first->dir!=third->dir){
        first->frame=second->frame=third->frame=0;
        Sfx(SFX_POKE);
        return;
    }
    u8 lower=abs((s16)actors[0].x-128)<16 && abs((s16)actors[0].y-32)<8;
    tail_chest_cell=lower?38:28;
    SpiRamWriteU8(1,TAIL_PROGRESS+selection,TailKeyFlags()|TAIL_CARDS_SOLVED|(lower?TAIL_CHEST_LOWER:0));
    entity_count=0;tail_reward_pending=1;
    Sfx(SFX_TREASURE);
}
#endif
#if CHAIN_IMAGE == 4
#include "hideout.h"
#endif
#if CHAIN_IMAGE == 5
#include "bowwow.h"
#endif
#if CHAIN_IMAGE == 6
#include "bottle.h"
#endif
static void OutdoorEntities(u8 oldx,u8 oldy){
#if CHAIN_IMAGE == 4
    (void)oldx;(void)oldy;HideoutFrame();return;
#endif
#if CHAIN_IMAGE == 5
    u8 assist=0;assist_pending=0;BowFrame();
#elif CHAIN_IMAGE == 6
    u8 assist=0;assist_pending=0;BottleFrame();
#else
    u8 assist=assist_pending && PeerHere();assist_pending=0;
#endif
    u8 powder=(cut_time&128) && (cut_time&31)<16;
    Actor *a=actors;
#if CHAIN_IMAGE == 2
    if(interior==240 && world_room==TAIL_ROLLING_ROOM && entity_count==2 && actors[1].hp)RollingUpdate(assist);
#endif
    for(u8 i=0;i<entity_count;++i){
        Actor *e=actors+i+1;
#if CHAIN_IMAGE == 6
        if(e->hp && interior==241 && world_room==BOTTLE_SPIKED_ROOM){BottleSpikedActor(e,i);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_BUTTON_ROOM){if(e->stun==102)BottleSouthCrystal(e,oldx,oldy);else BottleButtonActor(e,i);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_SOUTH_ROOM){if(e->stun==102)BottleSouthCrystal(e,oldx,oldy);else BottleSouthMoblin(e);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_MIMIC_ROOM){BottleMimicActor(e,i);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_EAST_ROOM && (e->stun==66 || e->stun==102)){BottleEastActor(e,oldx,oldy);continue;}
        if(e->hp && e->stun==22){BottleSpark(e);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_NORTH_ROOM && e->stun==32){BottleNorthBeetle(e);continue;}
        if(e->hp && interior==241 && world_room==BOTTLE_WEST_ROOM){if(e->stun==39){BottleWestTrap(e,i);continue;}if(e->stun==25){BottleWestKeese(e,i);continue;}}
        if(e->hp && interior==241 && world_room==BOTTLE_STALFOS_ROOM && (e->stun==26 || e->stun==30)){BottleStalfos(e,i);continue;}
#endif
        if(!e->hp){DropUpdate(e);continue;}
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
        if(e->stun==124){GiantFlower(e);Flower(e,assist,oldx,oldy);continue;}
        if(e->stun==126){Flower(e,assist,oldx,oldy);continue;}
        if(e->stun==125 && !Seed(e,assist))continue;
        if(e->stun==185){BuzzBlob(e,assist);continue;}
        if(e->stun==204 && !Fish(e))continue;
        if(e->stun==18 && !Ghini(e))continue;
        if(e->stun==58){
            if(Near(a->x,a->y,e->x,e->y,10)){
                if(FieldFlags(selection)&32)SpiRamWriteU8(1,POWDER_COUNTS+selection,128);
                else SpiRamWriteU8(1,SHELL_FLAGS+selection,FieldFlags(selection)|16);
                e->hp=0;attack=0;opening_graphic=47;OpenDialogue(21);OpeningRender();MusicEvent(0x10);return;
            }
            continue;
        }
        if(e->stun==45){
            if(!physics[(e->y>>4)*10+(e->x>>4)])e->frame=1;
            if(e->frame && CollectNear(e)){
                a->hp=a->hp>MaxHealth()-2?MaxHealth():a->hp+2;e->hp=e->stun=0;Sfx(SFX_HEART);
            }
            continue;
        }
        if(e->stun==13 && !Tektite(e))continue;
        if(e->stun==14 && !Leever(e))continue;
        if(e->stun==122 && !Crow(e))continue;
        if(e->stun==198){
            if(e->dir&128){if(e->frame)--e->frame;if(e->frame)continue;e->dir&=3;}
            if(e->frame)--e->frame;
            if(!e->frame){e->dir=(opening_tick+i*17)&3;e->frame=48+((opening_tick+i*31)&127);}
            if((e->dir>=2 || !(opening_tick%3)) && !Move(e,Dx(e->dir),Dy(e->dir))){e->dir^=1;e->frame=0;}
        }
        if(e->stun==10 || e->stun==12 || e->stun==125){
            if(e->stun!=125){
                if(ProjectileRecoil(e))continue;
                s16 nx=(s16)e->x+Dx(e->dir)*2,ny=(s16)e->y+Dy(e->dir)*2;
                if(nx<0 || nx>144 || ny<0 || ny>112){e->hp=0;continue;}
                if(!Move(e,Dx(e->dir)*2,Dy(e->dir)*2)){ProjectileBounce(e,0);continue;}
            }
            if(!jump_time && Near(a->x,a->y,e->x,e->y,10)){
                if(shield_use && Facing(a,e) && e->stun!=125){ProjectileBounce(e,1);continue;}
                e->hp=0;
                if(shield_use && Facing(a,e))Sfx(SFX_POKE);
                else if(!invincible){if(a->hp)--a->hp;invincible=60;Sfx(SFX_HURT);OpeningHud();}
                if(e->stun==125){e->stun=DROP_POOF;e->frame=16;e->dir=0;}
            }
            continue;
        }
        if(e->stun==9 || e->stun==11){
            if(e->frame)--e->frame;
            u8 phase=(opening_tick+i*47)&127;
            if(phase==0){
                s16 dx=(s16)a->x-e->x,dy=(s16)a->y-e->y;
                e->dir=abs(dx)>abs(dy)?(dx>0?3:2):(dy>0?0:1);
                Actor *shot=FreeActor();
                if(shot){*shot=(Actor){e->x,e->y,e->dir,1,e->stun==9?10:12,0};Move(shot,Dx(e->dir)*8,Dy(e->dir)*8);}
            }
            if(phase>=24 && !e->frame && !(opening_tick&1))
                if(!Move(e,Dx(e->dir),Dy(e->dir)))e->dir^=1;
        }
#endif
#if CHAIN_IMAGE == 2
        if(e->stun==129 || e->stun==130)continue;
        if(e->stun==39)TrapUpdate(e,i);
        if(e->stun==159 && GoombaUpdate(e,oldy,assist))continue;
        if(e->stun==44 && SpikedUpdate(e,assist))continue;
        if(e->stun==32 && HardhatUpdate(e))continue;
        if(e->stun==144 && CardUpdate(e,i))continue;
#endif
#if CHAIN_IMAGE != 6
        if(e->stun==155 && !HidingZol(e))continue;
#endif
        if(e->stun==25){
            if(!e->frame && Near(a->x,a->y,e->x,e->y,48))e->frame=96;
            if(e->frame)--e->frame;
            if(e->frame>32 && !(opening_tick&1)){
                if(e->x<a->x)++e->x;else if(e->x>a->x)--e->x;
                if(e->y<a->y)++e->y;else if(e->y>a->y)--e->y;
            }
        }
        if(e->stun==27 || e->stun==28){
            if(e->frame>=128){
                e->x=a->x;e->y=a->y;
                if(--e->frame==128){e->frame=20;Move(e,Dx(e->dir)*12,Dy(e->dir)*12);}
                continue;
            }
            if(e->frame)--e->frame;
            u8 phase=(opening_tick+i*17)&63;
            if(phase==0){
                s16 dx=(s16)a->x-e->x,dy=(s16)a->y-e->y;
                e->dir=abs(dx)>abs(dy)?(dx>0?3:2):(dy>0?0:1);
            }
            if(phase<24 && !e->frame && !(opening_tick&1))
                if(!Move(e,Dx(e->dir),Dy(e->dir)))e->dir^=1;
        }
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
        if(e->stun==110){
            /* Ambient flight ignores ground collision and never hurts Link. */
            if(!((opening_tick+i*8)&63))e->dir=(e->dir+1)&3;
            if(!(opening_tick&3)){
                s16 nx=(s16)e->x+Dx(e->dir),ny=(s16)e->y+Dy(e->dir);
                if(nx<0 || nx>144 || ny<0 || ny>112)e->dir^=1;
                else{e->x=nx;e->y=ny;}
            }
            continue;
        }
        if(e->stun==61){
            if(!e->frame && !physics[(e->y>>4)*10+(e->x>>4)])e->frame=1;
            if(e->frame && Near(a->x,a->y,e->x,e->y,10)){
                e->hp=0;u8 id=SpiRamReadU8(0,ROOM_SHELL);
                if(id)ShellGrant(1<<(id-1));
                else{field_shells|=1<<selection;if(seashells[selection]<99)++seashells[selection];}
                attack=0;OpeningRender();MusicEvent(0x10);OpenDialogue(10);return;
            }
            continue;
        }
#endif
#if CHAIN_IMAGE == 2
        u8 vulnerable=e->stun==25 || e->stun==155 || (e->stun==28 && !e->frame);
        if((attack || assist || powder) && vulnerable){
#else
        if((attack || assist || powder) && (e->stun==9 || e->stun==13 || e->stun==14 || e->stun==18 || e->stun==122 || e->stun==25 || e->stun==155 || e->stun==204 || (e->stun==198 && !(e->dir&128)) || ((e->stun==11 || e->stun==27 || e->stun==28) && !e->frame))){
#endif
            u8 x=0,y=0;if(attack)Sword(&x,&y);
            u8 burn=powder && (SpiRamReadU8(1,POWDER_ENEMIES+(e->stun>>3))&(1<<(e->stun&7))) && Near(cut_effect,SpiRamReadU8(1,POWDER_Y),e->x,e->y,13);
            if(burn || (attack && Near(x,y,e->x,e->y,13)) || (assist && Near(assist_x,assist_y,e->x,e->y,13))){
                if(burn)e->hp=0;
                else if(!TAIL_CAVE_ONLY && e->stun==27){
                    e->stun=28;e->hp=1;e->frame=20;
                    u8 slot=255;
                    for(u8 j=0;j<entity_count;++j){
                        if(!actors[j+1].hp && actors[j+1].stun<DROP_DELAY){slot=j;break;}
                        if(actors[j+1].stun==12)slot=j;
                    }
                    if(slot!=255){
                        actors[slot+1]=*e;actors[slot+1].dir=e->dir^1;
                        Move(actors+slot+1,8,0);
                    }
                    Move(e,-4,0);
                }else if(e->stun==9 || e->stun==25 || e->stun==28)e->hp=0;else{--e->hp;e->frame=20;if(e->stun==198)e->dir|=128;if(e->stun==13)e->dir=64;if(e->stun==14 || e->stun==18 || e->stun==122)e->dir|=64;}
                if(!e->hp){e->dir=DropChoice(e->x,e->y);e->stun=DROP_POOF;e->frame=16;}
                Sfx(burn?SFX_BURN:SFX_HIT);continue;
            }
        }
        if(e->stun==28){
            if(!jump_time && !e->frame && Near(a->x,a->y,e->x,e->y,8)){e->frame=173;e->dir=a->dir^1;}
            continue;
        }
        if(Near(a->x,a->y,e->x,e->y,12)){
            if(jump_time)continue;
#if CHAIN_IMAGE == 2
            /* Invulnerability lets Link pass the trap instead of being pinned
               against it throughout its pause and slow return. */
            if(e->stun!=39 || !invincible)
#endif
            {a->x=oldx;a->y=oldy;}
            if(shield_use && Facing(a,e) && !(TAIL_CAVE_ONLY && e->stun==39)){
                if(!TAIL_CAVE_ONLY && e->stun==197 && (a->x!=oldx || a->y!=oldy || (previous_buttons&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)))){
                    e->frame+=3;if(e->frame>=16){e->frame-=16;Move(e,Dx(a->dir),Dy(a->dir));Sfx(SFX_PUSH);}
                }
            }else if(!invincible){
                u8 loss=e->stun==18?2:1;a->hp=a->hp>loss?a->hp-loss:0;
                invincible=60;Sfx(SFX_HURT);OpeningHud();
            }
        }
    }
}
#if CHAIN_IMAGE == 2
static u8 TailRewardInteract(u16 pressed){
    Actor *a=actors;
    if(!(pressed&BTN_A) || a->dir!=1)return 0;
    u8 feather=world_room==TAIL_FEATHER_ROOM;
    if((feather || world_room==TAIL_NIGHTMARE_ROOM) && Near(a->x,a->y,64,feather?48:32,10)){
        u8 item=feather?TAIL_FEATHER:TAIL_NIGHTMARE_KEY;
        if(!(TailItems()&item)){
            SpiRamWriteU8(1,TAIL_ITEMS+selection,TailItems()|item);
            tail_chest_cell=feather?24:14;tail_reward_pending=2;attack=0;
            ScrollWait(1);OpeningRender();MusicEvent(0x10);TailDialogue(0);
        }
        return 1;
    }
    if(tail_owl_x && Near(a->x,a->y,tail_owl_x,16,10)){
        TailDialogue(TailKeyFlags()&TAIL_STONE_BEAK?2:1);
        return 1;
    }
    if(!tail_chest_cell || tail_reward_pending ||
       !Near(a->x,a->y,128,tail_chest_cell==38?64:48,10))return 0;
    u8 flags=TailKeyFlags();
    u8 reward=world_room==TAIL_CARD_ROOM?TAIL_STONE_BEAK:TAIL_HARDHAT_KEY;
    if(flags&reward)return 1;
    SpiRamWriteU8(1,TAIL_PROGRESS+selection,flags|reward);
    tail_reward_pending=2;attack=0;
    ScrollWait(1);OpeningRender();MusicEvent(0x10);
    if(reward==TAIL_STONE_BEAK)TailDialogue(0);else OpenDialogue(31);
    return 1;
}
static u8 TailKeyInteract(u16 keys,u16 pressed){
    if(exploration || interior!=240)return 0;
    if(TailRewardInteract(pressed))return 1;
    Actor *a=actors;
    u8 room=world_room;
    if(room==TAIL_KEY_CHEST_ROOM){
        if(!(pressed&BTN_A) || a->dir!=1 || !Near(a->x,a->y,64,48,10))return 0;
        u8 flags=TailKeyFlags();
        if(flags&TAIL_CHEST_OPEN)return 1;
        SpiRamWriteU8(1,TAIL_PROGRESS+selection,flags|TAIL_CHEST_OPEN);
        tail_key_pending=1;attack=0;
        ScrollWait(1);OpeningRender();MusicEvent(0x10);OpenDialogue(31);
        return 1;
    }
    u8 door;
    if(room==TAIL_BOSS_DOOR_ROOM){
        if(a->x<63 || a->x>81 || a->y>8 || !(keys&BTN_UP) || tail_key_pending)return 0;
        u8 items=TailItems();
        if(items&TAIL_BOSS_DOOR_OPEN)return 0;
        if(!(items&TAIL_NIGHTMARE_KEY)){if(pressed&BTN_UP){TailDialogue(0);return 1;}return 0;}
        SpiRamWriteU8(1,TAIL_ITEMS+selection,items|TAIL_BOSS_DOOR_OPEN);
        tail_key_pending=2;Sfx(SFX_TREASURE);return 0;
    }
    if(room==TAIL_KEY_LOWER_ROOM || room==TAIL_KEY_UPPER_ROOM){
        if(a->x<63 || a->x>81)return 0;
        if(room==TAIL_KEY_LOWER_ROOM?!(keys&BTN_UP) || a->y>8:
                                      !(keys&BTN_DOWN) || a->y<96)return 0;
        door=TAIL_NORTH_DOOR_OPEN;
    }else{
        if(room!=TAIL_KEY_EAST_ROOM && room!=TAIL_KEY_WEST_ROOM)return 0;
        if(a->y<39 || a->y>66)return 0;
        if(room==TAIL_KEY_EAST_ROOM?!(keys&BTN_RIGHT) || a->x<131:
                                   !(keys&BTN_LEFT) || a->x>13)return 0;
        door=TAIL_DOOR_OPEN;
    }
    if(tail_key_pending)return 0;
    u8 flags=TailKeyFlags();
    if(flags&door)return 0;
    u8 collected=!!(flags&TAIL_CHEST_OPEN)+!!(flags&TAIL_HARDHAT_KEY);
    u8 spent=!!(flags&TAIL_DOOR_OPEN)+!!(flags&TAIL_NORTH_DOOR_OPEN);
    if(collected<=spent)return 0;
    SpiRamWriteU8(1,TAIL_PROGRESS+selection,flags|door);
    tail_key_pending=2;
    Sfx(SFX_TREASURE);
    return 0;
}
#endif
static void PassOut(void){
    if(dialogue){DialogueRestore();dialogue=0;}
    opening_phase=8;opening_tick=0;entity_count=0;
    attack=invincible=shield_use=jump_time=cut_time=0;
    MusicEvent(255);OpeningHud();opening_graphic=pgm_read_byte(death_animation+23);OpeningRender();
}
static void Opening(u16 keys){
    u16 pressed=keys&~previous_buttons;previous_buttons=keys;
    if(opening_phase==8){
        if(++opening_tick>=191){ChangeScreen(5);return;}
        opening_graphic=pgm_read_byte(death_animation+((191-opening_tick)>>3));OpeningRender();return;
    }
    if(opening_phase==3 && !actors[0].hp){PassOut();return;}
#if WORLD_GAME
    if(jump_time==64){
        ++opening_tick;ledge_speed+=2;
        s8 drop=(ledge_speed+15-ledge_frac)>>4;
        ledge_frac=(ledge_frac-ledge_speed)&15;
        if(drop>=ledge_height)JumpLand();else ledge_height-=drop;
        OpeningPalette(0);OpeningRender();return;
    }
    if(opening_phase==10){
        ++opening_tick;
        if(opening_tick>=80){
            opening_phase=3;
            for(u8 p=0;p<8;++p)live_palette[p*16+13]=SpiRamReadU8(0,ASSET_PALETTES+p*16+13);
            opening_music=255;OpeningMusic();
        }
        OpeningRender();return;
    }
    if(dialogue==33){keys&=BTN_A|BTN_B;pressed&=BTN_A|BTN_B;}
#endif
    if(exploration && (keys&BTN_START)){
#if CHAIN_IMAGE == 4
        if(pressed&BTN_X){ChainWarp(255,0x35,96,80);return;}
        if(pressed&(BTN_LEFT|BTN_RIGHT)){
            u8 room=(world_room+(pressed&BTN_RIGHT?1:HIDEOUT_ROOMS-1))%HIDEOUT_ROOMS;
            DungeonTravel(HIDEOUT_MAP,room,72,64);return;
        }
#else
        if(pressed&BTN_X){
            u8 map=interior>=240?interior-239:0;
            if(map==DUNGEON_COUNT)DungeonTravel(255,0xa2,80,80);
            else DungeonTravel(map,pgm_read_byte(dungeon_starts+map),pgm_read_byte(&dungeon_spawn[map][0]),pgm_read_byte(&dungeon_spawn[map][1]));
            return;
        }
        if(interior>=240 && (pressed&(BTN_LEFT|BTN_RIGHT))){
            u8 count=pgm_read_byte(dungeon_counts+interior-240);
            u8 room=pressed&BTN_RIGHT?(world_room+1)%count:world_room?world_room-1:count-1;
            DungeonTravel(interior-240,room,72,64);return;
        }
#endif
    }
    if((keys&(BTN_START|BTN_Y))==(BTN_START|BTN_Y) && (pressed&(BTN_START|BTN_Y))){
        exploration^=1;
        memset(pixels[0],' ',20);
        memcpy_P(pixels[0],exploration?PSTR("EXPLORATION ON"):PSTR("EXPLORATION OFF"),exploration?14:15);
        SpiRamWriteFrom(1,CHAT_TEXT,pixels[0],20);BannerBegin();Sfx(SFX_VALIDATE);return;
    }
#if CHAIN_IMAGE != 4 && CHAIN_IMAGE != 5 && CHAIN_IMAGE != 6
    if((keys&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT) && (pressed&(BTN_START|BTN_SELECT))){
        LinkMode(link_role==3?0:3);Sfx(SFX_VALIDATE);return;
    }
    /* Probing Uzebus makes CUzeBox capture the PC keyboard. Only do so
       after an explicit request, never while booting or entering menus. */
    if(link_ready && (pressed&BTN_START) && (keys&(BTN_SL|BTN_SR))==(BTN_SL|BTN_SR)){
        chat_keyboard=1;Sfx(SFX_VALIDATE);return;
    }
    if((keys&BTN_SELECT) && (pressed&(BTN_SELECT|BTN_SL|BTN_SR)) && (keys&(BTN_SL|BTN_SR))){
        LinkMode((keys&(BTN_SL|BTN_SR))==(BTN_SL|BTN_SR)?0:keys&BTN_SL?1:2);
        Sfx(SFX_VALIDATE);return;
    }
#else
    if((keys&BTN_SELECT) && (keys&(BTN_START|BTN_SL|BTN_SR)))return;
#endif
    if(pressed&BTN_SELECT){ChangeScreen(1);return;}
    ++opening_tick;
    if(dialogue){
        if(dialogue_char<32){
            if(pressed&(BTN_A|BTN_B)){while(dialogue_char<32)DialogueLetter();}
            else if(!(opening_tick&1))DialogueLetter();
        }else if(pressed&(BTN_A|BTN_B)){
            Sfx(SFX_PAGE);
            if(++dialogue_page<dialogue_pages)DialogueBox();
            else{
                u8 finished=dialogue;DialogueRestore();dialogue=0;
#if WORLD_GAME
                if(finished==33){owl_seen|=8<<selection;opening_phase=10;opening_tick=0;}
#endif
                if(finished==1)opening_phase=2;
                if(finished==4){opening_phase=4;opening_tick=0;opening_graphic=47;MusicEvent(0x10);}
                if(finished==5)opening_phase=3;
                if(finished==24){opening_phase=9;opening_tick=0;}
                if(finished==25){PowderGrant(1);opening_phase=3;OpeningHud();Sfx(SFX_TREASURE);}
                if(finished==7 || finished==9){
                    if(finished==7)owl_seen|=1<<selection;
                    else forest_seen|=1<<selection;
                    for(u8 p=0;p<8;++p)live_palette[p*16+13]=SpiRamReadU8(0,ASSET_PALETTES+p*16+13);
                    opening_music=255;
                }
                if(finished==8){opening_phase=5;opening_tick=0;opening_graphic=47;}
                /* Complete the restored scene before a track load yields it
                   to scanout; this also removes the departed owl immediately. */
                ScrollWait(1);OpeningRender();
                if(finished==8){OpeningTrack(0x31);opening_music=5;}
                else if(finished==7 || finished==9)OpeningMusic();
            }
        }
        return;
    }
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
    if(opening_phase==9){
        OpeningRender();if(opening_tick>=192)OpenDialogue(24);
        return;
    }
    if(opening_phase==0){
        u8 variant=pgm_read_byte(bed_animation+((127-opening_tick/2)>>2));
        if(opening_tick>=254){variant=3;opening_phase=1;}
        opening_graphic=8+variant;OpeningPalette(variant<2);OpeningRender();
        if(opening_phase==1)OpenDialogue(0);
        return;
    }
    if(opening_phase==2){
        opening_graphic=11;
        if(keys&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)){
            /* Original bed exit: rightward speed 12/16, Z speed 18/16,
               gravity 2/16. Keep ground Y unchanged throughout the hop. */
            actors[0].dir=3;opening_graphic=6;opening_phase=6;opening_tick=0;
        }
    }else if(opening_phase==6){
        actors[0].x=48+((opening_tick*12)>>4);opening_graphic=6;
        if(opening_tick>=20){opening_phase=3;opening_done|=1<<selection;}
    }else if(opening_phase==4){
        OpeningRender();
        if(opening_tick>=128){shields|=1<<selection;OpeningHud();OpenDialogue(4);}
        return;
    }else if(opening_phase==7){
        OpeningRender();if(opening_tick>=144)OpenDialogue(7);return;
    }else if(opening_phase==5){
        OpeningRender();if(opening_tick>=82)opening_phase=3;return;
    }else
#endif
    {
        Actor *a=actors;u8 x=a->x,y=a->y;
        if(invincible)--invincible;
        if(attack)--attack;
        if(cut_time && !(--cut_time&31))cut_time=0;
#if CHAIN_IMAGE == 6
        if(bottle_switch_stage){pressed=0;keys&=BTN_B;}
        if((cut_time&128) && (cut_time&31)==7)BottleCast();
#endif
        if(!TAIL_CAVE_ONLY && (cut_time&128) && (cut_time&31)==7 && !interior){
            u8 cell=((SpiRamReadU8(1,POWDER_Y)+7)>>4)*10+((cut_effect+7)>>4);
            if(SpiRamReadU8(0,ROOM_POWDER+(cell>>3))&(1<<(cell&7)))CutObject(cell,1);
        }
        if(opening_room && (pressed&BTN_X) && !(keys&BTN_START) && !attack && !(cut_time&128) && !jump_time){
            u8 count=PowderCount();
            if(count && !(count&128)){
                s16 px=a->x+Dx(a->dir)*14,py=a->y+Dy(a->dir)*12;
                cut_effect=px<0?0:px>144?144:px;SpiRamWriteU8(1,POWDER_Y,py<0?0:py>112?112:py);
                cut_time=151;SpiRamWriteU8(1,POWDER_COUNTS+selection,count-1);OpeningHud();Sfx(SFX_POWDER);
            }
        }
        shield_use=(keys&BTN_B) && (shields&(1<<selection));
#if WORLD_GAME
        if(opening_room && (!interior || FOREST_CAVE
#if CHAIN_IMAGE == 6
            || interior==241
#endif
           ) && !exploration && (pressed&BTN_A) && (keys&BTN_B) &&
           (SpiRamReadU8(1,TAIL_ITEMS+selection)&TAIL_FEATHER) && !jump_time && !attack){
            jump_x=a->x;jump_y=a->y;jump_room=world_room;jump_time=CHAIN_IMAGE==6?161:160;
            pressed&=~BTN_A;Sfx(SFX_JUMP);
        }
#endif
#if CHAIN_IMAGE == 2
        if(!tail_side_view && !exploration && (pressed&BTN_A) && (keys&BTN_B) &&
           (TailItems()&TAIL_FEATHER) && !jump_time && !attack){
            tail_jump_x=a->x;tail_jump_y=a->y;jump_time=32;
            pressed&=~BTN_A;Sfx(SFX_JUMP);
        }
#endif
#if CHAIN_IMAGE == 4
        if(!exploration && (pressed&BTN_A) && (keys&BTN_B) && !jump_time && !attack &&
           (SpiRamReadU8(1,TAIL_ITEMS+selection)&TAIL_FEATHER)){
            jump_time=32;pressed&=~BTN_A;Sfx(SFX_JUMP);
        }
#endif
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
        if(opening_room && !interior && (pressed&BTN_A))for(u8 i=0;i<entity_count;++i){
            Actor *e=actors+i+1;
            if(e->hp && e->stun==185 && (e->dir&12)==8 && Facing(a,e) && Near(a->x,a->y,e->x,e->y,20)){
                u8 text=25+((e->dir>>4)&3);e->dir=(e->dir&15)|((e->dir+16)&48);attack=0;OpenDialogue(text);return;
            }
        }
        if(opening_room && !interior && a->dir==1 && a->y>=8 && (pressed&BTN_A)){
            u8 cell=((a->y-8)>>4)*10+((a->x+8)>>4);
            if(SpiRamReadU8(0,ROOM_READABLE+(cell>>3))&(1<<(cell&7))){ReadObject();return;}
        }
        if(interior && pressed&BTN_A){
            if(interior==WITCH_INTERIOR && a->dir==1 && Near(a->x,a->y,64,72,20)){
                attack=0;OpenDialogue(ToadstoolHeld()?23:22);return;
            }
            if(interior==4 && a->dir==1){
                static const u8 columns[4] PROGMEM={16,48,96,128};
                for(u8 i=0;i<8;++i){
                    if(i==6)continue; /* Atlas opens the future map screen. */
                    if(Near(a->x,a->y,pgm_read_byte(columns+(i&3)),(i<4?32:80)+14,12)){
                        attack=0;OpenDialogue(14+(i==7?6:i));return;
                    }
                }
            }
            if((interior==5 && Near(a->x,a->y,32,27,25)) || (interior==6 && Near(a->x,a->y,80,75,25))){
                attack=0;OpenDialogue(interior==5?12:11);return;
            }
        }
        if(opening_room && !interior && world_room==0x90 && pressed&BTN_A && a->dir==1 && Near(a->x,a->y,48,96,12)){
            attack=0;OpenDialogue(9);return;
        }
        if(!interior && world_room==0xd3 && (keys&BTN_UP) && Near(a->x,a->y,96,96,9)){
            u8 flags=FieldFlags(selection);attack=0;
            if(!(flags&64))OpenDialogue(30);
            else if(!(flags&128)){SpiRamWriteU8(1,SHELL_FLAGS+selection,flags|128);coop_dirty|=64;Sfx(SFX_TREASURE);}
            if(!(flags&128))return;
        }
        u16 chest=ChestFact(world_room);
        if(opening_room && chest && pressed&BTN_A && a->dir==1 && Near(a->x,a->y,64,chest==8?96:64,9)){
            if(!(chest&CoopEvents())){
                if(chest==8){forest_chests|=1<<selection;if(seashells[selection]<99)++seashells[selection];}
                else if(chest==16){cave_chests|=1<<selection;wallets[selection]=wallets[selection]>949?999:wallets[selection]+50;}
                else SpiRamWriteU8(1,SHELL_FLAGS+selection,FieldFlags(selection)|64);
                attack=0;RoomPatches(world_room);OpeningBackground();OpeningHud();MusicEvent(0x10);OpenDialogue(chest==8?10:chest==16?13:29);
            }
            return;
        }
#endif
#if CHAIN_IMAGE == 6
        if(BottleNorthInteract(pressed) || BottleEastInteract(pressed) || BottleSouthInteract(pressed) || BottleButtonInteract(pressed))return;
#endif
#if CHAIN_IMAGE == 2
        if(TailKeyInteract(keys,pressed))return;
        if(attack && (world_room==TAIL_CRYSTAL_ROOM || world_room==TAIL_KEY_ROUTE_ROOM) && !exploration){
            u8 sx,sy;
            Sword(&sx,&sy);
            u8 cell=((sy+8)>>4)*10+((sx+8)>>4);
            if((world_room==TAIL_KEY_ROUTE_ROOM?cell==52:cell==64 || cell==65) && (physics[cell]==0x30 || physics[cell]==1))tail_crystal_pending=cell;
        }
#endif
        if(opening_room && pressed&BTN_A && (swords&(1<<selection)) && !attack && !(cut_time&128)){
#if CHAIN_IMAGE == 6
            a->dir=BottleSwordDirection(keys,a->dir);
#endif
            attack=14;Sfx(SFX_SWORD);}
        s8 dx=((keys&BTN_RIGHT)!=0)-((keys&BTN_LEFT)!=0),dy=((keys&BTN_DOWN)!=0)-((keys&BTN_UP)!=0);
        if(attack)dx=dy=0;
        if((cut_time&128) && (cut_time&31)>9)dx=dy=0;
        if(opening_room && !interior && (opening_tick&1))
            for(u8 i=0;i<entity_count;++i)if(actors[i+1].hp && actors[i+1].stun==28 && actors[i+1].frame>=128){dx=dy=0;break;}
#if CHAIN_IMAGE == 2
        if(tail_side_view && !exploration)TailSideMove(dx,dy);
        else
#endif
        if(jump_time){
#if CHAIN_IMAGE == 4
            if(dx){a->dir=dx>0?3:2;Move(a,dx,0);}
            if(dy){a->dir=dy>0?0:1;Move(a,0,dy);}
            --jump_time;
#elif CHAIN_IMAGE == 2
            tail_jump_move=1;
            if(dx){a->dir=dx>0?3:2;Move(a,dx,0);}
            if(dy){a->dir=dy>0?0:1;Move(a,0,dy);}
            tail_jump_move=0;
            if(!--jump_time && !CanStand(a->x,a->y)){
                a->x=tail_jump_x;a->y=tail_jump_y;
                if(a->hp)--a->hp;
                invincible=60;Sfx(SFX_HURT);OpeningHud();
            }
#else
#if WORLD_GAME
            if(jump_time&128){
                world_jump_move=1;
                if(dx){a->dir=dx>0?3:2;Move(a,dx,0);}
                if(dy){a->dir=dy>0?0:1;Move(a,0,dy);}
                world_jump_move=0;
                if(--jump_time==128){
                    JumpLand();
                }
            }else
#endif
            {--jump_time;if(a->y<112)++a->y;}
#endif
        }else{
            if(!dx && !dy)push_ticks=0;
            if(dx){a->dir=dx>0?3:2;if(!Move(a,dx,0)){
#if CHAIN_IMAGE == 2
                TailPushBlock(dx,0);
#else
                PushBlock(dx,0);
#endif
            }else push_ticks=0;}
            if(dy){a->dir=dy>0?0:1;if(!Move(a,0,dy)){
#if CHAIN_IMAGE == 2
                TailPushBlock(0,dy);
#else
                PushBlock(0,dy);
#endif
            }else push_ticks=0;}
#if !WORLD_GAME
            if(!TAIL_CAVE_ONLY && opening_room && !interior && !exploration && dy>0 && y<96 && physics[((y+16)>>4)*10+((a->x+8)>>4)]==0x10 && CanStand(a->x,y+32)){jump_time=32;Sfx(SFX_JUMP);}
#endif
        }
#if CHAIN_IMAGE != 2 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 6
        if(!opening_room && (Near(a->x,a->y,72,40,10)||Near(a->x,a->y,112,64,10))){a->x=x;a->y=y;}
        if(pressed&BTN_A && !opening_room){
            if(Near(a->x,a->y,112,64,25)){OpenDialogue(shields&(1<<selection)?5:3);return;}
            if(Near(a->x,a->y,72,40,25)){OpenDialogue(1);return;}
        }
        /* Door objects are solid in the generic physics table; trigger their
           warp at the threshold before collision prevents the next step. */
        if(!opening_room && a->y>=96 && a->x>=64 && a->x<=80 && (keys&BTN_DOWN)){
            if(shields&(1<<selection)){LoadOpening(1);return;}
            a->y=96;OpenDialogue(2);return;
        }
#endif
#if WORLD_GAME
        if(!(jump_time&128))
#endif
        if(opening_room && (!interior || interior>=240) && DungeonWarps(keys,pressed))return;
        if(TAIL_CAVE_ONLY || interior>=240){
#if CHAIN_IMAGE == 5
            if(FOREST_CAVE && attack)CutVegetation();
#endif
            if(!exploration){
                OutdoorEntities(x,y);
#if CHAIN_IMAGE == 2
                if(world_room==TAIL_CARD_ROOM)TailCardsMatch();
                else if(world_room==TAIL_HARDHAT_ROOM)TailHardhatClear();
#endif
            }
            if(!a->hp){PassOut();return;}
            if(DungeonEdges(dx,dy))return;
            a->frame=(dx||dy)?((opening_tick>>3)&1):0;
            opening_graphic=((shields&(1<<selection))?(shield_use?21:13):0)+a->dir*2+a->frame;
            OpeningPalette(0);OpeningRender();return;
        }
        if(opening_room && (!exploration || interior) && Doorways(keys))return;
#if WORLD_GAME
        if(opening_room && !interior && !exploration && dy>0 && a->y<112 &&
           physics[((a->y+16)>>4)*10+((a->x+8)>>4)]==0x10 && LedgeDrop()){
            OpeningPalette(0);OpeningRender();return;
        }
#endif
        if(interior==7){if(attack)CutVegetation();OutdoorEntities(x,y);if(!a->hp){PassOut();return;}}
        if(opening_room && !interior && !exploration && world_room==0xa2 && a->x>=72 && a->x<=88 && a->y>=56 && a->y<=66 && (keys&BTN_UP)){LoadOpening(0);return;}
        if(opening_room && !interior){
            if(attack)CutVegetation();
            u8 next=world_room,nx=a->x,ny=a->y,direction=a->dir;
            if(dx<0 && a->x==0 && (world_room&15)){next--;nx=144;direction=2;}
            else if(dx>0 && a->x==144 && (world_room&15)!=15){next++;nx=0;direction=3;}
            else if(dy<0 && a->y==0 && world_room>=16){next-=16;ny=112;direction=1;}
            else if(dy>0 && a->y==112 && world_room<0xf0){next+=16;ny=0;direction=0;}
            if(next!=world_room && RouteRoom(next,nx,ny,direction)){a->dir=direction;ScrollRoute(next,nx,ny,direction);return;}
            if(!exploration)OutdoorEntities(x,y);
            if(dialogue)return;
            if(!a->hp){PassOut();return;}
#if WORLD_GAME
            if(!exploration && world_room==0xd2 && (swords&(1<<selection)) &&
               (SpiRamReadU8(1,TAIL_ITEMS+selection)&TAIL_FULL_MOON_CELLO) &&
               !(owl_seen&(8<<selection)) && !jump_time){
                attack=0;OwlBegin(32);return;
            }
#endif
            if(world_room==0x80 && (swords&(1<<selection)) && !(forest_seen&(1<<selection))){
                OwlBegin(8);return;
            }
            if(world_room==0xf2){
                if(!(owl_seen&(1<<selection)) && a->y>=52 && a->x>=56 && a->x<104){
                    OwlBegin(6);return;
                }
                if(!(swords&(1<<selection)) && Near(a->x,a->y,80,80,12)){
                    swords|=1<<selection;attack=0;opening_phase=7;opening_tick=0;opening_graphic=47;
                    OpeningHud();MusicHold(0x0f);OpeningRender();return;
                }
            }
        }
        a->frame=(dx||dy)?((opening_tick>>3)&1):0;
        opening_graphic=((shields&(1<<selection))?(shield_use?21:13):0)+a->dir*2+a->frame;
    }
    if(hud_health!=actors[0].hp)OpeningHud();
    OpeningPalette(0);OpeningRender();
}


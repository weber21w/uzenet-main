/* Tail Cave flash-transition prototype. Included after the world loader. */
#include <avr/interrupt.h>
#include <bootlib.h>

#define CHAIN_MAILBOX 0x0f10u
#define CHAIN_MAGIC 0x3341434cUL
#define CHAIN_PARENT 1
#define CHAIN_TAIL 2
#define CHAIN_BOSS 3
#define CHAIN_HIDEOUT 4
#define CHAIN_FIELD 5
#define CHAIN_BOTTLE 6

typedef struct __attribute__((may_alias)) {
    u32 magic;
    u8 image,room,x,y,slot,hp,dir;
    u8 created,opening_done,shields,swords,owl_seen,forest_seen;
    u8 field_shells,forest_chests,cave_chests;
    u8 names[3][5],shells[3],facts[6],tail_progress[3],tail_items[3],health_max[3],bowwow[3];
    u16 wallets[3],crc;
} ChainState;

_Static_assert(sizeof(ChainState)<=TAIL_PROGRESS-CHAIN_MAILBOX, "Chain mailbox overlaps dungeon progress");

volatile u8 chain_error,chain_resumed;

static u16 ChainCrc(const ChainState *state){
    const u8 *bytes=(const u8*)state;
    u16 crc=0xffff;
    for(u8 i=0;i<sizeof(*state)-2;++i){
        crc^=(u16)bytes[i]<<8;
        for(u8 bit=0;bit<8;++bit)crc=crc&0x8000?(crc<<1)^0x1021:crc<<1;
    }
    return crc;
}

static void ChainMessage(const char *message){
    sprite[19]=' ';
    memcpy_P(sprite,message,19);
    SpiRamWriteFrom(1,CHAT_TEXT,sprite,20);
    BannerBegin();
}

/* Verify the program before handing control to the resident flash writer. */
static u8 ChainVerify(u32 cluster){
    static const u32 crc_nibble[16] PROGMEM={
        0x00000000UL,0x1db71064UL,0x3b6e20c8UL,0x26d930acUL,
        0x76dc4190UL,0x6b6b51f4UL,0x4db26158UL,0x5005713cUL,
        0xedb88320UL,0xf00f9344UL,0xd6d6a3e8UL,0xcb61b38cUL,
        0x9b64c2b0UL,0x86d3d2d4UL,0xa00ae278UL,0xbdbdf21cUL
    };
    if(cluster<2 || cluster>=fs.n_fatent)return 0;
    fs.org_clust=cluster;
    fs.fsize=61952UL;
    fs.fptr=0;
    fs.flag=FA_OPENED;
    u8 *buffer=(u8*)pixels;
    UINT got;
    ScrollWait(1);
    if(pf_read(buffer,512,&got)!=FR_OK || got!=512 ||
       memcmp_P(buffer,PSTR("UZEBOX"),6) || buffer[6]!=1 || buffer[7])return 0;
    u32 size=DiskWord(buffer+8);
    if(!size || size>61440UL)return 0;
    u32 expected=DiskWord(buffer+334),crc=0xffffffffUL;
    for(u16 left=(u16)size;left;){
        ScrollWait(1);
        u16 count=left>512?512:left;
        if(pf_read(buffer,count,&got)!=FR_OK || got!=count)return 0;
        for(u16 i=0;i<count;++i){
            crc^=buffer[i];
            crc=(crc>>4)^pgm_read_dword(crc_nibble+(crc&15));
            crc=(crc>>4)^pgm_read_dword(crc_nibble+(crc&15));
        }
        left-=count;
    }
    return ~crc==expected;
}

static const char chain_invalid_room[] PROGMEM="INVALID ROOM IMAGE ";

/* Transition records are temporary, never part of the resident game loop. */
static __attribute__((noinline)) u8 ChainWarp(u8 map,u8 room,u8 x,u8 y){
    u8 target;
    u32 cluster;
#if CHAIN_IMAGE == 5
    if(!interior && map==1)target=CHAIN_BOTTLE;
    else
#endif
    if(CHAIN_IMAGE==CHAIN_BOTTLE && map==255)target=CHAIN_FIELD;
    else if(WORLD_GAME && !interior && map==11)target=CHAIN_FIELD;
    else if(WORLD_GAME && !interior && map==10)target=CHAIN_HIDEOUT;
    else if(CHAIN_IMAGE==CHAIN_HIDEOUT && map==255)target=CHAIN_PARENT;
    else if(WORLD_GAME && !interior && map==0)target=CHAIN_TAIL;
    else if(CHAIN_IMAGE==CHAIN_TAIL && interior==240 && map==255)target=CHAIN_PARENT;
    else if(CHAIN_IMAGE==CHAIN_TAIL && interior==240 && map==0 && (room==5 || room==1))target=CHAIN_BOSS;
    else if(CHAIN_IMAGE==CHAIN_BOSS && map==255)target=CHAIN_PARENT;
    else if(CHAIN_IMAGE==CHAIN_BOSS && map==0)target=CHAIN_TAIL;
    else return 0;

    if(target==CHAIN_PARENT && (SpiRamReadU8(1,BOWWOW_FLAGS+selection)&2))target=CHAIN_FIELD;

    if(link_role){
        ChainMessage(PSTR("DISCONNECT TO ENTER"));
        return 1;
    }
    u8 version=pgm_read_byte(0xf006),revision=pgm_read_byte(0xf007);
    if(pgm_read_word(0xf002)!=0x07b0 || pgm_read_word(0xf004)!=0xad10 ||
       version<0x50 || (version==0x50 && revision<6) || fs.fatbase>65535UL){
        chain_error=1;
        ChainMessage(PSTR("BOOTLOADER REQUIRED"));
        return 1;
    }

    live_busy=1;
    if(target!=CHAIN_PARENT){
        strcpy_P((char*)sprite+96,
#if CHAIN_IMAGE == 5
                 target==CHAIN_BOTTLE?PSTR("BOTTLE.UZE"):
#endif
                 target==CHAIN_FIELD?PSTR("FIELD.UZE"):
#if WORLD_GAME
                 target==CHAIN_HIDEOUT?PSTR("HIDEOUT.UZE"):PSTR("TAIL.UZE")
#elif CHAIN_IMAGE == 2
                 PSTR("BOSS.UZE")
#else
                 PSTR("TAIL.UZE")
#endif
        );
        if(!VisibleOpen((char*)sprite+96,1) || fs.fsize!=61952UL){
            live_busy=0;chain_error=2;
            ChainMessage(chain_invalid_room);
            return 1;
        }
        cluster=fs.org_clust;
    }else cluster=SpiRamReadU32(1,CHAIN_ROOT);

    if(!ChainVerify(cluster)){
        live_busy=0;chain_error=3;
        ChainMessage(chain_invalid_room);
        return 1;
    }

    /* Scanout is immutable and the CRC read is finished. Reuse two idle
       scratch tiles instead of retaining a 64-byte transition stack frame. */
    ChainState *state=(ChainState*)(void*)pixels;
    state->magic=CHAIN_MAGIC;
    state->image=target|(map==11?128:0);
    state->room=room;
    state->x=x;
    state->y=y;
    state->slot=selection;
    state->hp=actors[0].hp;
    state->dir=actors[0].dir;
    state->created=created;
    state->opening_done=opening_done;
    state->shields=shields;
    state->swords=swords;
    state->owl_seen=owl_seen;
    state->forest_seen=forest_seen;
    state->field_shells=field_shells;
    state->forest_chests=forest_chests;
    state->cave_chests=cave_chests;
    memcpy(state->health_max,max_health,sizeof(max_health));
    memcpy(state->names,names,sizeof(names));
    memcpy(state->shells,(const void*)seashells,sizeof(seashells));
    memcpy(state->wallets,(const void*)wallets,sizeof(wallets));
    SpiRamReadInto(1,SHELL_FLAGS,state->facts,sizeof(state->facts));
    SpiRamReadInto(1,TAIL_PROGRESS,state->tail_progress,sizeof(state->tail_progress));
    SpiRamReadInto(1,TAIL_ITEMS,state->tail_items,sizeof(state->tail_items));
    SpiRamReadInto(1,BOWWOW_FLAGS,state->bowwow,sizeof(state->bowwow));
    state->crc=ChainCrc(state);
    SpiRamWriteFrom(1,CHAIN_MAILBOX,state,sizeof(*state));

    sdc_struct_t sd={
        .flags=SDC_FLAGS_INIT|SDC_FLAGS_CRCOFF|
               (disk_block_addressed()?SDC_FLAGS_SDHC:0)|
               (fs.fs_type==3?SDC_FLAGS_FAT32:0),
        .bufp=(u8*)pixels,.csize=fs.csize,.fatp=fs.fatbase,.datap=fs.database,
        .rootp=fs.dirbase,.fclus=cluster,.cclus=cluster,.csec=0
    };
    live_enabled=0;
    cli();
    SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0);
    SPSR=_BV(SPI2X);
    ((void (*)(sdc_struct_t*))(0xf030u/2u))(&sd);
    for(;;){}
}

static u8 ChainRestore(ChainState *state){
    SpiRamReadInto(1,CHAIN_MAILBOX,state,sizeof(*state));
    SpiRamWriteU8(1,CHAIN_MAILBOX,0);
    if(state->magic!=CHAIN_MAGIC || (state->image!=CHAIN_IMAGE && !(CHAIN_IMAGE==CHAIN_FIELD && state->image==(CHAIN_FIELD|128))) || state->slot>=3 ||
       !state->hp || state->hp>state->health_max[state->slot] || state->dir>=4 || state->x>144 || state->y>112 ||
       state->crc!=ChainCrc(state))return 0;
#if CHAIN_IMAGE == 6
    if(state->room>=BOTTLE_ROOMS)return 0;
#endif
#if CHAIN_IMAGE == 5
    if((state->image&128) && state->room>=FOREST_ROOMS)return 0;
#endif
    for(u8 i=0;i<3;++i)if(state->health_max[i]<6 || state->health_max[i]>28 || (state->health_max[i]&1))return 0;
        memcpy(max_health,state->health_max,sizeof(max_health));
        selection=state->slot;created=state->created;opening_done=state->opening_done;
        shields=state->shields;swords=state->swords;owl_seen=state->owl_seen;
        forest_seen=state->forest_seen;field_shells=state->field_shells;
        forest_chests=state->forest_chests;cave_chests=state->cave_chests;
        memcpy(names,state->names,sizeof(names));
        memcpy((void*)wallets,state->wallets,sizeof(wallets));
        memcpy((void*)seashells,state->shells,sizeof(seashells));
        SpiRamWriteFrom(1,SHELL_FLAGS,state->facts,sizeof(state->facts));
        SpiRamWriteFrom(1,TAIL_PROGRESS,state->tail_progress,sizeof(state->tail_progress));
        SpiRamWriteFrom(1,TAIL_ITEMS,state->tail_items,sizeof(state->tail_items));
        SpiRamWriteFrom(1,BOWWOW_FLAGS,state->bowwow,sizeof(state->bowwow));
        actors[0].hp=state->hp;actors[0].dir=state->dir;
    chain_resumed=1;
    return 1;
}

/* The boot mailbox must not occupy the permanent gameplay stack frame. */
static __attribute__((noinline)) void ChainStart(void){
    ChainState *state=(ChainState*)(void*)pixels;
    screen=4;
    if(ChainRestore(state)){
#if CHAIN_IMAGE == 6
        /* A fresh dungeon entrance resets switch blocks, as source warp1968.
         * Future within-dungeon child returns keep their current state. */
        if(state->room==BOTTLE_ENTRY){SpiRamWriteU8(1,BOTTLE_SWITCH+selection,0);BottleHistoryReset(selection);}
#endif
        DungeonTravel(CHAIN_IMAGE==CHAIN_FIELD && (state->image&128)?11:CHAIN_IMAGE==CHAIN_HIDEOUT?10:CHAIN_IMAGE==CHAIN_TAIL?0:CHAIN_IMAGE==CHAIN_BOTTLE?1:255,state->room,state->x,state->y);
        chain_resumed=1;
    }else{
        u8 facts[6]={64,0,0,0,0,0};
        SpiRamWriteU8(1,0x0f60u,0);
        for(u8 slot=0;slot<9;++slot)SpiRamWriteU8(1,TAIL_PROGRESS+slot,0);
        SpiRamWriteFrom(1,SHELL_FLAGS,facts,sizeof(facts));
        created=opening_done=shields=swords=owl_seen=forest_seen=1;
        for(u8 i=0;i<3;++i)max_health[i]=6;
        actors[0].hp=MaxHealth();
        if(CHAIN_IMAGE==CHAIN_HIDEOUT)DungeonTravel(10,0,72,96);
#if CHAIN_IMAGE == 6
        else if(CHAIN_IMAGE==CHAIN_BOTTLE)DungeonTravel(1,BOTTLE_ENTRY,72,108);
#endif
        else if(CHAIN_IMAGE==CHAIN_TAIL)
            DungeonTravel(0,pgm_read_byte(dungeon_starts),pgm_read_byte(&dungeon_spawn[0][0]),
                          pgm_read_byte(&dungeon_spawn[0][1]));
        else DungeonTravel(255,0xd3,96,96);
    }
    previous_buttons=Gamepad(0);
}

static void ChangeScreen(u8 next){
    (void)next;
    actors[0].hp=RespawnHealth();
    if(CHAIN_IMAGE==CHAIN_HIDEOUT)DungeonTravel(10,0,72,96);
#if CHAIN_IMAGE == 6
    else if(CHAIN_IMAGE==CHAIN_BOTTLE){
        /* Source game-over430E resets the active dungeon's crystal state. */
        SpiRamWriteU8(1,BOTTLE_SWITCH+selection,0);BottleHistoryReset(selection);DungeonTravel(1,BOTTLE_ENTRY,72,108);
    }
#endif
    else if(CHAIN_IMAGE==CHAIN_TAIL)
        DungeonTravel(0,pgm_read_byte(dungeon_starts),pgm_read_byte(&dungeon_spawn[0][0]),
                      pgm_read_byte(&dungeon_spawn[0][1]));
    else DungeonTravel(255,0xd3,96,96);
}
static void Menu(u16 keys){(void)keys;}

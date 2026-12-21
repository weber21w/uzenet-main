/* SD character banks and a shared 16-colour overlay palette for both players.
 * Loader scratch borrows the inactive renderer, never permanent game SRAM. */
extern void HeroRemap(u8 *block,const u8 *map);
extern void ArrowExpand(u8 *block,const u8 *map);
extern void HeroTables(u8 *tables,const u8 *map);
#if GAUNTLET_TAS_COMPAT || GAUNTLET_C_REFERENCE || !GAUNTLET_BL5
static u8 __attribute__((noinline,optimize("tree-ter"))) HeroesLoad(u8 hash){
#if !GAUNTLET_TAS_COMPAT
    nes_cache_prefix=64;
#endif
    u8 *block=s240_workspace+sizeof(FATFS);
    if(player_class>3||PlayerOtherClass()>3)return 16;
    if(pf_mount(&fs)!=FR_OK)return 1;
    strcpy_P((char *)block,PSTR("HEROES.DAT"));
#if !GAUNTLET_TAS_COMPAT
    if(pf_open((char *)block)!=FR_OK)return 14;
#else
    if(pf_open((char *)block)!=FR_OK||fs.fsize!=HERO_FILE_SIZE)return 14;
#endif
    if(!ReadExact(block,16))return 15;
    if(memcmp_P(block,PSTR("GCH1"),4)||block[4]!=4||block[5]!=1||
       block[6]!=(HERO_RECORD_SIZE&255)||block[7]!=(HERO_RECORD_SIZE>>8))return 16;
    u16 expected=block[8]|((u16)block[9]<<8),crc=0xffff;
    if(StreamAsset(0xffffffffUL,HERO_FILE_SIZE-16,&crc))return 15;
    if(crc!=expected)return 16;
    if(hash){gauntlet_asset_crc=GameCrc16(gauntlet_asset_crc,crc);gauntlet_asset_crc=GameCrc16(gauntlet_asset_crc,crc>>8);}
    u8 *tables=block+552,*pool=tables+64,*maps=tables+80;
    /* Exported for this exact room and ordered pair of heroes. */
    Read(HERO_PALETTES,tables,88);
    memcpy(hero_background,tables,sizeof(hero_background));
    memcpy(hero_colors,pool,16);
    hero_colors[16]=maps[3]|(maps[7]<<4);
    /* Keep the same serialized LUT for snapshots and diagnostic readers. */
    PairLut(block,pool);
    Write(HERO_PAIR_LUT,block,257);
    for(u8 who=0;who<2;++who){
        u8 hero=who?PlayerOtherClass():player_class;
        if(pf_lseek(20UL+(u16)hero*HERO_RECORD_SIZE)!=FR_OK)return 15;
        for(u16 offset=0;offset<3072;offset+=512){
            if(!ReadExact(block,512))return 15;
            HeroRemap(block,maps+who*4);
#if !GAUNTLET_TAS_COMPAT
            SpiRamWriteFrom(1,(u16)HERO_FRAMES+(u16)who*3072+offset,block,512);
#else
            Write(HERO_FRAMES+(u16)who*3072+offset,block,512);
#endif
        }
        if(!ReadExact(block,128))return 15;
        ArrowExpand(block,maps+who*4);
#if !GAUNTLET_TAS_COMPAT
        SpiRamWriteFrom(1,(u16)HERO_ARROWS+(u16)who*256,block,256);
#else
        Write(HERO_ARROWS+(u16)who*256,block,256);
#endif
    }
    return 0;
}
#else
extern u8 HeroesLoad(u8 hash);
static u8 StreamAsset(u32,u32,u16 *) __attribute__((used));
asm(".global StreamAsset");
_Static_assert(sizeof(FATFS)==41 && HERO_RECORD_SIZE==3204 && HERO_FILE_SIZE==12832 &&
    HERO_FRAMES==120256 && HERO_ARROWS==126400 && HERO_PALETTES==126912 && HERO_PAIR_LUT==127000,
    "Update the compact hero loader layout");
#endif


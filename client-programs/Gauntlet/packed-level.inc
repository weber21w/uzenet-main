/* Cold GLZ1 loader. Only the inactive renderer workspace is borrowed.
 * Every resulting SPI byte, CRC and NES exit choice matches the raw pack. */
#define PACKED_SIZE (LEVEL_PACK_SIZE-64320U)
_Static_assert(PACKED_SIZE==43905&&LEVEL_PANORAMA==16384,"GLZ1 assembly image layout");
extern u8 PackedDelta(void *input,u8 root);
static u8 __attribute__((noinline)) PackedLoad(u16 requested_crc,u8 menu_clock){
    u8 *block=s240_workspace+sizeof(FATFS);
#if !GAUNTLET_TAS_COMPAT
    /* Low glyph bit selects red; the six visible bits keep a solid line.
     * Only the final SRAM row is displayed, outside Stamp's scratch. */
    memset(s240_pair_lut+224,252,32);DDRC=255;s240_enabled=2;
#endif
    /* The fixed pack format is checked by the exporter and whole-image CRC.
     * Keep runtime index/chain/output bounds rather than duplicate headers. */
    if(OpenAsset(ASSET_LEVELS,block,"LVLCMP.DAT")!=FR_OK||!ReadExact(block,512)||gauntlet_level>100)return 3;
    u32 offset=*(u32 *)(void *)(block+16+(u16)gauntlet_level*4);
    if(pf_lseek(offset)!=FR_OK||!ReadExact(block,4))return 3;
    u8 count=block[0],seed=block[1],salt=block[2],address=0xa8+gauntlet_level*2;
    if(!count||count>24||!ReadExact(block,(u8)(count*4)))return 3;
#if GAUNTLET_PASSWORDS
    if(address>=0xc8&&address<0xd8)seed=player_transition?SpiRamReadU8(1,(u16)PASSWORD_SPI+address-0xc8):0;
    else
#endif
    if(address==8&&player_transition)seed=menu_clock;
    else if(address>=0x13&&address<=0x1c)seed=player_transition?SpiRamReadU8(1,(u16)LEVEL_NES_RAM+address):0;
    else if(address==0xae)seed=player_keys;
    else if(address==0xb6)seed=player_treasure;
    /* AVR's C promotions otherwise pull in a signed word divider just for
     * these two bytes. libgcc's byte divider returns remainder in r25. */
    register u8 dividend asm("r24")=(u8)(game_frame-1)^seed^salt;
    register u8 divisor asm("r22")=count;
    register u8 remainder asm("r25");
    asm volatile("call __udivmodqi4":"+r"(dividend),"=r"(remainder):"r"(divisor):"r23","cc");
    u8 choice=remainder;
    if(requested_crc)for(choice=0;choice<count;++choice)
        if(*(u16 *)(void *)(block+(u8)(choice*4)+2)==requested_crc)break;
    if(choice>=count)return 3;
    u16 node=*(u16 *)(void *)(block+(u8)(choice*4));
    extern u8 PackedChain(u16 node,void *block);
    u8 error=PackedChain(node,block);if(error)return error;
#if GAUNTLET_UZENET
    if(!join_baseline)
#endif
#if GAUNTLET_COLOR_WORDS
    NativeRebuildWorld();
#else
    LinkRebuildWorld();
#endif
    return 0;
}

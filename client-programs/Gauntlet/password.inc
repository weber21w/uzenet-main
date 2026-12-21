/* NES $89a5: encode inventory and next-room group into eight password symbols.
 * The loader's indexed zero-page read can use these persistent symbols as RNG. */
static inline void __attribute__((always_inline)) Password(u8 who){
    static const u8 starts[15] PROGMEM={255,4,8,13,19,24,29,36,41,49,55,62,67,71,78};
    u8 group=14;while(gauntlet_level_request<pgm_read_byte(starts+group))--group;
    u8 inventory=player_keys*11+player_bombs,lo=player_treasure,hi=player_treasure>>8;
    /* Same 32 packed bits as $8a41, including six equipment flags. */
    u8 bits[5]={((lo<<5)&192)|(player_upgrades&63),
        (lo>>3)|(hi<<5),
        ((hi>>3)&3)|(inventory<<2),
        (inventory>>6)|(group<<1)|(player_class<<6),0};
    for(u8 j=0;j<4;++j)bits[4]^=bits[j];
    for(u8 i=0;i<8;++i){
        u8 symbol=0;
        for(u8 j=0;j<5;++j){symbol=(symbol<<1)|(bits[j]>>7);bits[j]<<=1;}
        SpiRamWriteU8(1,(u16)PASSWORD_SPI+who+i*2,symbol^password_key[who]);
    }
}

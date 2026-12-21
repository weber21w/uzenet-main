/* Original row-interleaved base-tile/base-palette restoration. */
static void LevelRestorePartReference(u8 x,u8 y,u8 mask){
    u8 refs[4],pal[4];
    for(u8 r=0;r<2;++r){
        u16 cell=(u16)(y+r)*64+x;
        ReadWorldRow((u16)LEVEL_BASE_MAP,cell,refs+r*2,2);
        ReadWorldRow((u16)LEVEL_BASE_ATTR,cell,pal+r*2,2);
    }
    Stamp(x,y,refs,pal,mask);
}

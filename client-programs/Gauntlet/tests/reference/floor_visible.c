/* Original LevelFloorFlash row visibility test, before the backing writes. */
static u8 FloorVisibleMaskReference(u16 cell){
    u8 old[2],now[2],oldpal[2],nowpal[2],mask=0;
    Read(LEVEL_BASE_MAP+cell,old,2);Read(LEVEL_MAP+cell,now,2);
    Read(LEVEL_BASE_ATTR+cell,oldpal,2);Read(LEVEL_ATTR+cell,nowpal,2);
    for(u8 c=0;c<2;++c)if(old[c]==now[c]&&oldpal[c]==nowpal[c])mask|=1<<c;
    return mask;
}

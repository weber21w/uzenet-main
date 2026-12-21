/* Original clipping, visibility probes, backing edits and final redraw. */
static void LevelFloorFlashReference(u8 x,u8 y,u8 kind,u8 visible){
    /* Offscreen cosmetic flashes need no panorama traffic. The rotating
     * refresh catches plates again after they enter this descriptor window.
     * Object replacement (mode2) always updates the complete backing world. */
    if(visible!=2){
        u8 relative=(x-cached_x)&63;
        if((relative>=31&&relative!=63)||(u16)y+1<cached_y||(u16)y>=cached_y+25U)return;
    }
    u8 art[5],pal[4],mask=0;
    Read(LEVEL_OBJECT_ART+(u16)(visible?kind:0)*5,art,5);
    memset(pal,art[4],4);
    for(u8 r=0;r<2;++r){
        u16 cell=(u16)(y+r)*64+x;
        if(visible!=2)mask|=FloorVisibleMask(cell)<<(r*2);
        Write(LEVEL_BASE_MAP+cell,art+r*2,2);Write(LEVEL_BASE_ATTR+cell,pal,2);
    }
    /* Update the backing floor under actors without erasing their drawing. */
    if(visible==2)LevelRestore(x,y);
    else if(mask)Stamp(x,y,art,pal,mask);
}

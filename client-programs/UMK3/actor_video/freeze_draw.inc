/* Frame snapshots live in SRAM; native simulation may advance between rows. */
static u8 freeze_draw_count;
static SpriteDraw freeze_draw[6];
/* Four inward margins: union is a componentwise minimum. Empty rectangles
 * use160 in every component; X spans remain even after ScreenClip. */
static u8 freeze_old[2][4],freeze_dirty[4];
static __attribute__((noinline,noclone)) void FreezeUnion(u8 *r,u8 history){
    for(u8 n=0;n<4;n++){
        u8 value=r[n];if(history)r[n]=freeze_dirty[n];
        if(value<freeze_dirty[n])freeze_dirty[n]=value;
    }
}
static void FreezePrepare(void){
    freeze_draw_count=mk_freeze_count;
    memset(freeze_dirty,160,sizeof freeze_dirty);
    MkFreezeBlast *p=mk_freeze_blast;SpriteDraw *d=freeze_draw;
    for(u8 left=freeze_draw_count;left--;p++,d++){
        SpriteRead((SpiAddress)PSX_FREEZE_BLAST_FRAMES+(u16)(u8)(p->age-1)*9,p->x-(s16)(mk_camera>>16),p->y,0);
        *d=*(SpriteDraw *)walk_cache;
        u8 rect[4]={ScreenClip(d->x),ScreenClip(d->y),160-ScreenClip(d->x+d->draw.width),160-ScreenClip(d->y+d->draw.height)};
        FreezeUnion(rect,0);
    }
    FreezeUnion(freeze_old[back-61],1);
}
static void FreezeBounds(u8 *lo,u8 *hi){
    if(line<freeze_dirty[1]||line>=160-freeze_dirty[3])return;
    if(freeze_dirty[0]<*lo)*lo=freeze_dirty[0];
    u8 right=160-freeze_dirty[2];if(right>*hi)*hi=right;
}
static void FreezeBlit(void){
    if((u8)(line-15)>=111)return;
    SpriteDraw *d=freeze_draw;
    for(u8 left=freeze_draw_count;left--;d++){
        SpriteBlit(d,0,0);
    }
}

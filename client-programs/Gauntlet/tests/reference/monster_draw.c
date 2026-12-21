/* Original art lookup, phase palette, and full monster stamp. */
static void LevelMonsterReference(u8 x,u8 y,u8 kind,u8 direction){
    u8 art[5],pal[4];
    MonsterArt(kind,direction,art);
    /* Attribute bit2 retains this drawing's CHR phase. Descriptors consume
     * only palette bits0..1; sprite backgrounds must read the same pose. */
    memset(pal,art[4]|monster_animation_phase,4);Stamp(x,y,art,pal,15);
}

/* Original packed sprite-cell restoration and count reset. */
static void PlayerSpritesRestoreReference(void){
    if(!sprite_count)return;
    RestoreSpriteCells(sprite_cells,sprite_count);
    sprite_count=0;
}

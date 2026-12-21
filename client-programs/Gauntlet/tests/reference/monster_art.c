/* Original LevelMonster art selection and teleporter expansion. */
static void MonsterArtReference(u8 kind,u8 direction,u8 *art){
    if(kind==26){
        Read(LEVEL_TELEPORTER_ART,art,2);art[4]=art[1];u8 base=art[0];
        for(u8 i=0;i<4;++i)art[i]=base?base+direction*4+i:0;
    }else Read((kind==3||kind==21)?LEVEL_OBJECT_ART+kind*5:kind==72?LEVEL_DRAGON_TAIL_ART+direction*5:kind==25?LEVEL_SLIME_ART+direction*5:kind==22?LEVEL_SORCERER_ART+direction*5:LEVEL_ENEMY_ART+(kind==24?3:kind==23?1:kind-0x12)*40+direction*5,art,5);
}

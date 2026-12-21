/* Original inventory/level-up text construction from PlayerSpritesDraw. */
static void HudInventoryTextReference(u16 health,u16 treasure){
    u8 *text=s240_pair_lut;
    text[0]=13;text[5]=12;text[6]=10;text[9]=12;text[10]=14;text[13]=12;text[14]=11;
    DecimalReference(text+5,health,4);DecimalReference(text+9,player_keys,2);
    DecimalReference(text+13,player_bombs,2);DecimalReference(text+18,treasure,3);
    if(player_notice){
        text[6]=15;text[7]=16;text[8]=17;text[9]=16;text[10]=15;text[11]=12;
        text[12]=18;text[13]=19;text[14]=12;text[15]=0;text[16]=player_rank+1;text[17]=12;
    }
}

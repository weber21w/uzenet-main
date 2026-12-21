/* Front-end shares the gameplay SPI scanout and its tile scratch space.
 * Full scene loads deliberately blank video; they never count as late gameplay.
 */
static void MenuTile(u16 cell,u8 glyph){
    SpiRamReadInto(1,0x5000+(u16)glyph*32,pixels[0],32);
    attributes[cell]=7;vram[cell]=0;
    FlushRows(FRAMEBUFFER+(cell/20)*640+(cell%20)*4,vram+cell,1);
    vram[cell]=255;
}
static void MenuNames(void){
    for(u8 slot=0;slot<3;++slot)for(u8 i=0;i<5;++i)
        MenuTile((u16)(6+slot*3)*20+5+i,names[slot][i]);
}
static void FileCursor(u8 slot,u8 visible){
    for(u8 y=0;y<3;++y)for(u8 x=0;x<2;++x)
        MenuTile((u16)(5+slot*3+y)*20+2+x,visible?58+y*2+x:52);
}
static void NameText(void){for(u8 i=0;i<5;++i)MenuTile(50+i,names[selection][i]);}
static u8 menu_repeat,menu_frame;
static u8 TitleRow(void){return title_mode==3?2:!!title_mode;}
static void TitleCursor(u8 row,u8 visible){MenuTile(285+(u16)row*20,visible?54:52);}
static void TitleCable(void){MenuTile(315,title_mode==1?55:title_mode==2?56:52);}
static void LinkLabel(void){
    static const u8 label[4][6] PROGMEM={{18,14,11,14,52,52},{11,8,13,10,52,55},{11,8,13,10,52,56},{20,25,4,13,4,19}};
    for(u8 i=0;i<6;++i)MenuTile(342+i,pgm_read_byte(&label[title_mode][i]));
}
volatile u8 name_blink;
static u16 KeyCell(u8 key){return (u16)(7+(key/16)*2)*20+2+(key%16);}
static void GameOverCursor(u8 row,u8 visible){MenuTile(204+(u16)row*60,visible?54:52);}
static void ChangeScreen(u8 next){
    if(screen==4 && next==1)title_mode=link_role;
    u8 keep_music=(screen==1 || screen==2) && (next==1 || next==2);
    live_enabled=0;live_busy=0;screen=next;
    menu_repeat=menu_frame=name_blink=0;
    if(next==4){opening_music=255;LoadOpening(0);}
#if COMBAT_DIAGNOSTIC
    else if(next==3){live_error=LoadGame();}
#endif
    else{
        const char *file=next==0?PSTR("TITLE.DAT"):next==1?PSTR("FILES.DAT"):next==5?PSTR("GOVER.DAT"):PSTR("NAME.DAT");
        if(!LoadFile(file,0,0,INTRO_BYTES)){live_error=3;return;}
        SpiRamReadInto(0,11520,attributes,360);SpiRamReadInto(0,11880,live_palette,128);
        memset(vram,255,360);
        for(u8 ty=0;ty<18;++ty){
            SpiRamReadInto(0,(u16)ty*640,pixels,640);
            for(u8 x=0;x<20;++x)vram[(u16)ty*20+x]=x;
            Flush();memset(vram,255,360);Music();
        }
        if(next==0){TitleCursor(TitleRow(),1);TitleCable();}
        if(next==1){
            MenuNames();FileCursor(selection,1);if(title_mode)LinkLabel();
            if(save_error){
                static const char warning[] PROGMEM="SAVE MEMORY FULL";
                for(u8 i=0;i<16;++i){u8 c=pgm_read_byte(warning+i);MenuTile(322+i,c>='A' && c<='Z'?c-'A':52);}
            }
        }
        if(next==2){name_cursor=name_length=0;MenuTile(49,55+selection);NameText();MenuTile(KeyCell(0),53);}
        if(next==5){name_cursor=0;GameOverCursor(0,1);}
        if(!keep_music && !TrackId(next==0?1:next==5?3:0x11))live_error=6;
    }
    previous_count=live_count=0;
    /* Resume on a fresh frame so a late loading frame cannot show half a scene. */
    ClearVsyncFlag();WaitVsync(1);live_enabled=1;
}
static void Menu(u16 keys){
    u16 pressed=keys&~previous_buttons;previous_buttons=keys;
    if(screen==5){
        if(pressed&(BTN_UP|BTN_DOWN)){GameOverCursor(name_cursor,0);name_cursor^=1;GameOverCursor(name_cursor,1);Sfx(SFX_MOVE);}
        if(pressed&(BTN_A|BTN_B|BTN_START)){
            if(name_cursor){ChangeScreen(1);return;}
            screen=4;actors[0].hp=6;actors[0].dir=1;
            if(interior>=240){u8 map=interior-240;DungeonTravel(map,pgm_read_byte(dungeon_starts+map),pgm_read_byte(&dungeon_spawn[map][0]),pgm_read_byte(&dungeon_spawn[map][1]));}
            else LoadOpening(0);
            invincible=128;previous_buttons=keys;
        }
        return;
    }
    if(screen==2){
        ++menu_frame;
        u8 blink=(menu_frame>>4)&1;
        if(blink!=name_blink){name_blink=blink;MenuTile(70+name_length,blink?53:52);}
        u16 directions=keys&(BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT);
        if(!directions)menu_repeat=0;
        else if(!(pressed&directions) && ++menu_repeat==24){menu_repeat=21;pressed|=directions;}
    }
    if(!pressed)return;
    if(screen==0){
        u8 old=TitleRow(),row=old;
        if(pressed&BTN_DOWN)row=(row+1)%3;
        if(pressed&BTN_UP)row=(row+2)%3;
        if(row!=old){
            TitleCursor(old,0);title_mode=row==2?3:row;
            TitleCursor(row,1);TitleCable();Sfx(SFX_MOVE);
        }else if(row==1 && (pressed&(BTN_LEFT|BTN_RIGHT))){
            title_mode=title_mode==1?2:1;TitleCable();Sfx(SFX_MOVE);
        }
        if(pressed&(BTN_START|BTN_A)){ChangeScreen(1);Sfx(SFX_VALIDATE);}
        return;
    }
    if(screen==1){
        if(pressed&(BTN_SL|BTN_SR|BTN_SELECT)){
            if(!(keys&BTN_START)){title_mode=(keys&(BTN_SL|BTN_SR))==(BTN_SL|BTN_SR)?3:pressed&BTN_SL?1:pressed&BTN_SR?2:0;LinkMode(title_mode);LinkLabel();Sfx(SFX_VALIDATE);return;}
        }
#if COMBAT_DIAGNOSTIC
        if((keys&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){ChangeScreen(3);return;}
#endif
        if(pressed&BTN_B){ChangeScreen(0);return;}
        u8 old=selection;
        if(pressed&BTN_DOWN)selection=(selection+1)%3;
        if(pressed&BTN_UP)selection=(selection+2)%3;
        if(old!=selection){FileCursor(old,0);FileCursor(selection,1);Sfx(SFX_MOVE);}
        if(pressed&(BTN_START|BTN_A)){
            if(created&(1<<selection)){
                if(link_role!=title_mode || link_slot!=selection)LinkMode(title_mode);
                ChangeScreen(4);
            }else ChangeScreen(2);
            Sfx(SFX_VALIDATE);
        }
        return;
    }
    if(pressed&BTN_SELECT){memset(names[selection],52,5);ChangeScreen(1);return;}
    u8 old=name_cursor;
    if(pressed&BTN_UP)name_cursor=(name_cursor-16)&63;
    else if(pressed&BTN_DOWN)name_cursor=(name_cursor+16)&63;
    else if(pressed&BTN_LEFT)name_cursor=(name_cursor-1)&63;
    else if(pressed&BTN_RIGHT)name_cursor=(name_cursor+1)&63;
    if(old!=name_cursor){MenuTile(KeyCell(old),52);MenuTile(KeyCell(name_cursor),53);Sfx(SFX_MOVE);}
    if(pressed&(BTN_A|BTN_B)){
        Sfx(pressed&BTN_A?SFX_VALIDATE:SFX_PAGE);
        MenuTile(70+name_length,52);
        if(pressed&BTN_B){if(name_length)--name_length;}
        else{names[selection][name_length]=pgm_read_byte(name_keys+name_cursor);if(name_length<4)++name_length;NameText();}
        MenuTile(70+name_length,name_blink?53:52);
    }
    if(pressed&BTN_START){
        created|=1<<selection;ChangeScreen(1);Sfx(SFX_VALIDATE);
    }
}

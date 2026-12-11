/* Mode 3: 32 x 16 tiles at 256 pixels, using the kernel's 6/5 cadence.
 * Audio/transport own the main loop; every text row yields to their pumps. */


/* Uze2A03 window, compact transport controls and DDRC color skins. */
static uint8_t mode3_button_hit(uint8_t x,uint8_t y,uint8_t width)
{
    return pointer_enabled && pointer_x>=x && pointer_x<x+width && pointer_y==y;
}
static void mode3_staged_button(uint8_t x,uint8_t y,uint8_t width,const char *label)
{
    uint8_t focus=mode3_button_hit(x,y,width);
    ui_ink=focus?64u:0u;ui_clear_inside(x,y,width);
    uint8_t len=strlen_P(label),inset=(width>len)?(width-len)/2u:0u;
    Print(x+inset,y,label);ui_ink=0u;

}
static void mode3_inline_button(uint8_t x,uint8_t y,uint8_t width,const char *label)
{
    ui_stage(y);mode3_staged_button(x,y,width,label);ui_commit();
}
static void draw_transport(void)
{
    if(transport_paint==transport_pressed)return;
    transport_paint=transport_pressed;
    for(uint8_t row=0u;row<2u;++row){
        ui_stage(RADIO_PLAYER_CONTROL_ROW+row);
        for(uint8_t action=0u;action<RADIO_TRANSPORT_COUNT;++action){
            uint8_t x=1u+2u*action;
            uint8_t active=transport_pressed==action;
            for(uint8_t col=0u;col<2u;++col)
                ui_tile(x+col,RADIO_PLAYER_CONTROL_ROW+row,
                    pgm_read_byte(&radio_transport_tiles[action][active][row*2u+col]));
        }
        ui_commit();
    }
}

static void clock_digits(uint8_t x,uint8_t y,uint8_t n)
{
    PrintChar(x,y,'0'+n/10u);PrintChar(x+1u,y,'0'+n%10u);
}
static void draw_clock(void)
{
    if(modal_visible)return;
    uint8_t ink=ui_ink;ui_ink=0u;
    uint8_t x=player_page()?12u:25u,y=player_page()?RADIO_PRESET_LABEL_ROW:1u;
    if(wall_clock.hour<24u){clock_digits(x,y,wall_clock.hour);PrintChar(x+2u,y,':');clock_digits(x+3u,y,wall_clock.minute);}
    else Print(x,y,PSTR("--:--"));
    ui_ink=ink;
}
/* Footer labels have disjoint, character-sized hit/highlight regions.
 * Paint one staged row so an adjacent label never sees an intermediate erase. */
static uint8_t footer_paint=0xffu;
static const char *footer_label(uint8_t slot)
{
    if(network_screen()){
        if(!slot)return network_ui==3u?(radio_text_shared_141+0):PSTR("UN_TOOL");
        return network_ui==2u || network_ui==3u?PSTR("RETRY"):PSTR("RESTART");
    }
    if(!slot)return browser_visible?PSTR("PLAYER"):(radio_text_shared_146+0);
    if(slot==1u)return (radio_text_shared_62+0);
    return diagnostics_visible?(radio_text_shared_141+0):PSTR("SETTINGS");
}
static uint8_t footer_x(uint8_t slot)
{
    if(network_screen())return slot?21u:3u;
    return !slot?1u:slot==1u?13u:23u;
}
static uint8_t footer_action(void)
{
    if(!pointer_enabled || network_ui==4u || pointer_y!=footer_row())return 0u;
    for(uint8_t slot=0u;slot<(network_screen()?2u:3u);++slot){
        uint8_t x=footer_x(slot);
        if(pointer_x>=x && pointer_x<x+strlen_P(footer_label(slot)))return slot+1u;
    }
    return 0u;
}
static void draw_control_bar(void)
{
    uint8_t hover=footer_action();
    uint8_t paint=(network_screen()?network_ui:0u) | (browser_visible?8u:0u) |
        (diagnostics_visible?16u:0u) | (hover<<5);
    if(paint==footer_paint)return;
    ui_stage(footer_row());
    ui_ink=0u;ui_clear_inside(1u,footer_row(),30u);
    if(network_ui==4u)Print(3u,footer_row(),PSTR("RAM CHECK FAILED"));
    else for(uint8_t slot=0u;slot<(network_screen()?2u:3u);++slot){
        ui_ink=hover==slot+1u?64u:0u;
        Print(footer_x(slot),footer_row(),footer_label(slot));
    }
    ui_ink=0u;ui_commit();footer_paint=paint;
}
static void show_intro(void)
{
    ClearVram();ui_box(0u,0u,32u,RADIO_UI_HEIGHT,(radio_text_shared_149+0));
    Print(6u,9u,PSTR("INTERNET RADIO"));Print(8u,11u,PSTR("FOR UZEBOX"));
    uint16_t previous=radio_input_buttons();
    for(uint8_t frame=0u;frame<45u;++frame){WaitVsync(1u);service_audio_bank();uint16_t b=radio_input_buttons();if(b & ~previous)break;previous=b;}
}
static uint8_t screen_page(void)
{
    return network_screen()?3u:diagnostics_visible?2u:browser_visible;
}
static void draw_ui(void)
{
    ui_ink=0u;
    ui_commit();memset(vram,RAM_TILES_COUNT,RADIO_UI_WIDTH*RADIO_UI_HEIGHT);
    list_dirty=1u;footer_paint=0xffu;radio_button_dirty=63u;
    transport_paint=254u;notice_paint=255u;
    buffer_paint=0xffffu;tooltip_paint=254u;
    station_scroll.divider=metadata_scroll.divider=status_scroll.divider=255u;
    preset_scroll.divider=browser_scroll.divider=255u;
    ui_page=screen_page();
    uint8_t player=player_page(),top=player?2u:0u;
    uint8_t height=RADIO_UI_HEIGHT-2u*player;
#if RADIO_FRAME_GUARD
    radio_frame_ready=0u;
    radio_frame_height=height*8u;
    SetRenderingParameters(FIRST_RENDER_LINE,1u);
#else
    SetRenderingParameters(FIRST_RENDER_LINE,height*8u);
#endif
    ui_box(0u,top,32u,height-top,NULL);
    spectrum_render(1u);
    if(!player)Print(2u,1u,(radio_text_shared_149+0));draw_clock();
    if(player_page()){
        Print(23u,RADIO_PLAYER_CONTROL_ROW,PSTR("BUFFER:"));
        Print(2u,RADIO_PRESET_LABEL_ROW,PSTR("PRESETS"));
    }
    draw_control_bar();ui_pointer_show();
    if(network_ui==4u){
        /* This error must be readable when external text storage is absent. */
        ui_stage(3u);Print(3u,3u,PSTR("SPI RAM DID NOT INITIALIZE"));ui_commit();
        ui_stage(5u);Print(3u,5u,PSTR("AUTO RESET IN 4 SECONDS"));ui_commit();
    }
}

static void draw_changed_ui(void)
{
    if(ui_page!=screen_page())draw_ui();
}

static void draw_list_rows(void) __attribute__((optimize("Os")));
static void draw_list_rows(void)
{
    static uint8_t previous=255u, old_mode=255u, old_count=255u,selected_length;
    uint8_t full=list_dirty || previous!=list_selected || old_mode!=list_mode || old_count!=list_count;
    if(previous!=list_selected)reset_scroll(&browser_scroll);
    previous=list_selected;old_mode=list_mode;old_count=list_count;
    char name[9];uint8_t top=list_view_top();
    if(!full){
        if(list_count)draw_scrolling_spi_line(5u,RADIO_LIST_FIRST_ROW+list_selected-top,25u,
            list_cache_base(list_mode)+(uint32_t)list_selected*list_entry_bytes(list_mode),
            selected_length,PSTR(""),&browser_scroll);
        return;
    }
    browser_scroll.divider=255u;
    for(uint8_t row=0;row<RADIO_LIST_VISIBLE_ROWS;++row){
        uint8_t y=RADIO_LIST_FIRST_ROW+row,index=top+row;
        ui_stage(y);ui_clear_inside(1u,y,30u);
        if(index<list_count){
            PrintChar(1u,y,index==list_selected?'>':' ');ui_print_number(2u,y,index+1u,0u);
            uint32_t addr=list_cache_base(list_mode)+(uint32_t)index*list_entry_bytes(list_mode);
            uint8_t len=0u,entry=list_entry_bytes(list_mode);
            while(len<entry-1u){uint8_t c=SpiRamReadU8(ur_radio_spi_bank(addr+len),ur_radio_spi_offset(addr+len));if(!c)break;++len;}
            ui_ink=0u;
            if(index!=list_selected){
                /* Only the selected station scrolls. */
                uint8_t n=len<25u?len:25u;
                for(uint8_t i=0;i<n;i+=8u){uint8_t count=n-i;if(count>8u)count=8u;SpiRamReadInto(ur_radio_spi_bank(addr+i),ur_radio_spi_offset(addr+i),(uint8_t*)name,count);name[count]=0;PrintRam(5u+i,y,name);}
            }else{selected_length=len;draw_scrolling_spi_line(5u,y,25u,addr,len,PSTR(""),&browser_scroll);}
            ui_ink=0u;
        }
        ui_commit();
    }
    if(!list_count){
        const char *empty = primary_network_error ? PSTR("CONNECTION FAILED; SEE STATUS")
            : list_loading ? (list_mode == RADIO_LIST_SEARCH ? PSTR("SEARCHING STATIONS...") : PSTR("LOADING STATIONS..."))
            : list_failed ? PSTR("REQUEST FAILED; SEE STATUS")
            : list_mode == RADIO_LIST_SEARCH ? PSTR("NO MATCHING STATIONS")
            : PSTR("NO STATIONS IN THIS LIST");
        Print(3u,9u,empty);
    }
    list_dirty=0u;
}
static void draw_radio_buttons(void)
{
    static uint8_t old_paint=255u;
    uint8_t hover=button_pointer_slot();
    if(hover!=0xffu && hover!=preset_focus){preset_focus=hover;reset_scroll(&preset_scroll);}
    uint8_t paint=preset_focus|(radio_button_active<<3);
    uint8_t dirty=radio_button_dirty || paint!=old_paint;
    radio_button_dirty=0u;old_paint=paint;
    for(uint8_t slot=0u;slot<6u;++slot){
        uint8_t repaint=dirty;
        if(!repaint && slot!=preset_focus)continue;
        uint8_t x=1u+(slot&1u)*15u,y=RADIO_BUTTON_ROW+(slot/2u);
        ui_ink=slot==preset_focus?64u:0u;
        if(repaint){
            ui_stage(y);ui_clear_inside(x,y,14u);
            PrintChar(x+1u,y,'1'+slot);PrintChar(x+2u,y,slot==radio_button_active?'*':' ');
            if(slot==preset_focus)preset_scroll.divider=255u;
        }
        scroll_state_t still={0u,0u,255u};
        draw_scrolling_spi_line(x+3u,y,10u,button_label_addr(slot),preset_lengths[slot],PSTR("EMPTY"),slot==preset_focus?&preset_scroll:&still);
        ui_ink=0u;ui_commit();
    }
}
static void draw_audio_quality(uint8_t x,uint8_t y)
{
    PrintChar(x,y,'0'+current_bits);Print(x+1u,y,current_bits==8u?PSTR("PCM"):PSTR("BIT"));
    Print(x+5u,y,audio_rate_P());
}
static void refresh_ui(void) __attribute__((optimize("Os")));
static void refresh_ui(void)
{
    draw_changed_ui();
    draw_control_bar();
    draw_status();
    if(network_screen()){
        draw_scrolling_line(1u,3u,30u,station_text,station_unknown,&station_scroll);
        draw_scrolling_spi_line(1u,5u,30u,UR_RADIO_METADATA_BASE,metadata_length,metadata_unknown,&metadata_scroll);
        ui_pointer_show();return;
    }
    if(diagnostics_visible){
        ui_stage(2u);ui_clear_inside(1u,2u,30u);Print(2u,2u,PSTR("AUDIO SETTINGS"));ui_commit();
        mode3_inline_button(2u,3u,28u,PSTR("ACCOUNT SETUP"));
        ui_stage(4u);ui_clear_inside(1u,4u,30u);Print(2u,4u,PSTR("QUALITY"));draw_audio_quality(12u,4u);ui_commit();
        ui_stage(5u);ui_clear_inside(1u,5u,30u);Print(2u,5u,PSTR("BUFFER SECONDS"));ui_print_number(24u,5u,jitter_count/47203UL,0u);ui_commit();
        ui_stage(6u);ui_clear_inside(1u,6u,30u);Print(2u,6u,PSTR("POLICY"));ui_commit();
        ui_stage(7u);ui_clear_inside(1u,7u,30u);Print(2u,7u,PSTR("TONE"));ui_commit();
        Print(2u,8u,PSTR("RATE"));
        mode3_inline_button(19u,8u,12u,PSTR("47.20 KHZ"));
        Print(2u,9u,PSTR("NORMALIZE"));
        Print(2u,RADIO_SETTINGS_RESUME_ROW,PSTR("AUTO RESUME"));
        mode3_inline_button(14u,6u,17u,preference_policy>=RADIO_POLICY_FIXED_1?PSTR("FIXED"):PSTR("AUTO 1-4 BIT"));
        mode3_inline_button(19u,7u,12u,preference_tone==1u?PSTR("WARM"):preference_tone==2u?PSTR("BRIGHT"):PSTR("FLAT"));
        mode3_inline_button(23u,9u,8u,preference_normalize?PSTR("ON"):(radio_text_shared_182+0));
        mode3_inline_button(23u,RADIO_SETTINGS_RESUME_ROW,8u,preference_auto_resume?PSTR("ON"):(radio_text_shared_182+0));
        ui_stage(RADIO_SETTINGS_DIAG_ROW);ui_clear_inside(1u,RADIO_SETTINGS_DIAG_ROW,30u);Print(2u,RADIO_SETTINGS_DIAG_ROW,PSTR("DROP"));ui_print_number(6u,RADIO_SETTINGS_DIAG_ROW,packet_drops,0u);Print(15u,RADIO_SETTINGS_DIAG_ROW,PSTR("UNDERRUN"));ui_print_number(25u,RADIO_SETTINGS_DIAG_ROW,underruns,0u);ui_commit();
        ui_stage(RADIO_SETTINGS_UPDATE_ROW);ui_clear_inside(1u,RADIO_SETTINGS_UPDATE_ROW,30u);
        if(rom_update_status==UR_UPDATER_CHECK_UPDATE)Print(2u,RADIO_SETTINGS_UPDATE_ROW,PSTR("UPDATE: SR TO RUN UZESPY"));
        ui_commit();
        Print(1u,RADIO_HELP_ROW,PSTR("CLICK A SETTING / SELECT BACK"));
    }else if(browser_visible){
        ui_stage(2u);ui_clear_inside(1u,2u,30u);Print(2u,2u,list_name_P());ui_commit();
        ui_stage(3u);ui_clear_inside(1u,3u,30u);if(list_mode==RADIO_LIST_CURATED)Print(17u,3u,curated_genre_P(curated_genre_index));ui_commit();
        if(list_mode==RADIO_LIST_CURATED){Print(1u,4u,PSTR("[-] GENRE               [+]"));}
        draw_list_rows();
        mode3_inline_button(1u,3u,14u,PSTR("NEXT LIST"));
        mode3_inline_button(1u,RADIO_BROWSER_NAV_ROW,14u,PSTR("PREVIOUS"));mode3_inline_button(16u,RADIO_BROWSER_NAV_ROW,15u,PSTR("NEXT"));
        mode3_inline_button(1u,RADIO_BROWSER_ACTION_ROW,9u,(radio_text_shared_191+0));mode3_inline_button(10u,RADIO_BROWSER_ACTION_ROW,9u,PSTR("SAVE"));mode3_inline_button(19u,RADIO_BROWSER_ACTION_ROW,12u,PSTR("SET PRESET"));
    }else{
        draw_scrolling_line(3u,RADIO_PLAYER_STATION_ROW,28u,station_text,station_unknown,&station_scroll);
        draw_scrolling_spi_line(1u,RADIO_PLAYER_TRACK_ROW,30u,UR_RADIO_METADATA_BASE,metadata_length,metadata_unknown,&metadata_scroll);
        draw_transport();
        uint16_t tenths=jitter_count/4720UL;if(tenths>999u)tenths=999u;
        if(tenths!=buffer_paint){
        buffer_paint=tenths;
        ui_stage(RADIO_PLAYER_CONTROL_ROW+1u);ui_clear_inside(23u,RADIO_PLAYER_CONTROL_ROW+1u,7u);
        ui_print_number(23u,RADIO_PLAYER_CONTROL_ROW+1u,tenths/10u,0u);
        uint8_t decimal=tenths>=100u?25u:24u;
        PrintChar(decimal,RADIO_PLAYER_CONTROL_ROW+1u,'.');PrintChar(decimal+1u,RADIO_PLAYER_CONTROL_ROW+1u,'0'+tenths%10u);
        Print(decimal+2u,RADIO_PLAYER_CONTROL_ROW+1u,PSTR("SEC"));ui_commit();
        }
        uint8_t tip_index=(pointer_y>=RADIO_PLAYER_CONTROL_ROW && pointer_y<RADIO_PLAYER_CONTROL_ROW+2u && pointer_x>=1u && pointer_x<=20u)?(pointer_x-1u)/2u:255u;
        if(tip_index!=tooltip_paint){
            tooltip_paint=tip_index;
            ui_stage(RADIO_PRESET_LABEL_ROW);ui_clear_inside(19u,RADIO_PRESET_LABEL_ROW,12u);
            if(tip_index<10u){
            const char *tip=PSTR("PREV PRESET");
            switch(tip_index){
            case 1:tip=PSTR("PAUSE");break;case 2:tip=(radio_text_shared_191+0);break;
            case 3:tip=PSTR("STOP");break;case 4:tip=PSTR("NEXT PRESET");break;
            case 5:tip=(radio_text_shared_146+0);break;case 6:tip=PSTR("VOLUME -");break;
            case 7:tip=PSTR("VOLUME +");break;case 8:tip=PSTR("SKIN -");break;
            case 9:tip=PSTR("SKIN +");break;
            }
            Print(19u,RADIO_PRESET_LABEL_ROW,tip);
            }
            ui_commit();
        }
        draw_radio_buttons();spectrum_render(0u);

    }
    ui_pointer_show();
}

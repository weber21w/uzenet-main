/* All-stage background residency/scroll tour. Included after the shared SPI,
 * SD and audio helpers. Gameplay remains the separate native Jungle path. */
static TourLevel tour_level;
static u16 tour_old_pad,tour_last_present,tour_front_camera;
static u16 tour_buffer_camera[2];
static u16 tour_column;
static u8 tour_slot,tour_row,tour_back,tour_end_wait;
static volatile u8 tour_pause;
volatile u8 tour_autoadvance=1;
volatile u16 tour_ticks,tour_camera,tour_loaded_bytes;
volatile u16 tour_draws,tour_late_draws,tour_loads;
volatile u8 tour_stage,tour_kind,tour_error;

static void tour_tick(u16 pad){
    u16 pressed=pad&~tour_old_pad;tour_old_pad=pad;
    if((pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))return;
    if(pressed&BTN_SELECT)tour_request=(tour_stage+1)%8+1;
    if(pressed&BTN_RIGHT)tour_request=(tour_stage+1)%8+1;
    if(pressed&BTN_LEFT)tour_request=(tour_stage+7)%8+1;
    if(pressed&BTN_START)tour_pause^=1;
    if(jungle_loading||tour_pause||tour_request)return;
    tour_ticks++;
    u8 at_end=0;
    if(tour_kind==1){
        if(!(tour_ticks&1)&&tour_camera)tour_camera--;
        at_end=tour_camera==0;
    }else if(tour_kind==2){
        if(!(tour_ticks%120) && tour_camera<tour_level.width-128)tour_camera+=128;
        at_end=tour_camera==tour_level.width-128;
    }else{
        if(!(tour_ticks&1)&&tour_camera<tour_level.width-128)tour_camera++;
        at_end=tour_camera==tour_level.width-128;
    }
    if(at_end && tour_autoadvance && !--tour_end_wait)tour_request=(tour_stage+1)%8+1;
}
static u16 tour_clock(void){u16 value;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){value=tour_camera;}return value;}
static u16 tour_fields(void){u16 value;ATOMIC_BLOCK(ATOMIC_RESTORESTATE){value=jungle_fields;}return value;}
static void tour_tile_row(u16 column,u16 y,u8 *destination){
    if(column>=tour_level.columns || y>=tour_level.height){memset(destination,0x11,8);return;}
    u16 id;
    read_spi(TOUR_BANK_ADDRESS+((u32)(y>>4)*tour_level.columns+column)*2,&id,2);
    read_spi(TOUR_BANK_ADDRESS+tour_level.atlas+(u16)id*128+(y&15)*8,destination,8);
}
static void tour_full_row(u16 y){
    for(u8 x=0;x<8;x++)tour_tile_row(x,y,work+x*8);
}
static void tour_publish(u16 camera,u8 back){
    u8 base=back?0:0x80,bank=back?1:0;
    u8 x=tour_kind==1?0:(camera/2)%192;
    u8 y=tour_kind==1?camera%112:0;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        video_bank=bank;video_high=base+y;video_xbyte=x;
        video_row_base=base;video_row_limit=base+112;
        tour_front_camera=camera;jungle_presented++;tour_draws++;
    }
}
static void tour_load(void){
    u8 request=tour_request;tour_request=0;
    jungle_loading=1;video_ready=0;
    ApuPulse1Amp=ApuPulse2Amp=ApuTriAmp=ApuNoiseAmp=0;
    sample_request=0;pcm_remaining=0;
    memset(pcm_ring,0,sizeof(pcm_ring));
    if(request==9){
        audio_head=audio_tail=0;audio_frame=0;
        jungle_error=load_assets();
        if(jungle_error){tour_error=jungle_error;for(;;)service_audio();}
        tour_active=0;JungleGameInit();jungle_game.old_pad=48;
        for(u8 i=0;i<24;i++)window_columns[i]=i;
        jungle_stream_column=24;jungle_stream_slot=jungle_stream_row=0;
        previous_count[0]=previous_count[1]=0;
        previous_opaque_count[0]=previous_opaque_count[1]=0;
        last_window_camera=front_camera_world=0;
        audio_due=1;service_audio();
        while(sync_phase&&sync_pulse>7)service_audio();
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
            video_bank=0;video_high=0;video_xbyte=0;video_row_base=0;video_row_limit=112;
            video_ready=1;jungle_loading=0;jungle_transition=1;
        }
        return;
    }
    tour_stage=request-1;
    memcpy_P(&tour_level,tour_levels+tour_stage,sizeof(tour_level));
    tour_kind=tour_level.kind;tour_pause=0;tour_ticks=0;tour_end_wait=120;
    tour_error=0;
    if(pf_lseek(tour_level.file_offset)!=FR_OK)tour_error=10;
    for(u16 position=0;position<tour_level.bytes && !tour_error;){
        u16 count=tour_level.bytes-position;if(count>256)count=256;
        u16 got;
        if(pf_read(work,count,&got)!=FR_OK||got!=count){tour_error=11;break;}
        SpiRamWriteFrom(1,(u16)(TOUR_BANK_ADDRESS+position),work,count);
        position+=count;service_audio();
    }
    if(tour_error)for(;;)service_audio();
    memcpy(jungle_palette,tour_level.palette,16);
    tour_camera=tour_kind==1?tour_level.height-116:0;
    tour_loaded_bytes=tour_level.bytes;
    tour_column=24;tour_slot=tour_row=0;
    for(u8 y=0;y<112;y++){
        if(tour_kind==1){
            tour_full_row(tour_camera+y);
            u8 physical=(tour_camera+y)%112;
            write_stage_row(0,(u16)(0x80+physical)<<8,64);
            write_stage_row(1,(u16)physical<<8,64);
        }else{
            /* Fill each column directly; the row scratch is shared with SD
             * and SPI helpers, so the full row is assembled without aliases. */
            for(u8 x=0;x<24;x++)tour_tile_row(x,y,work+x*8);
            memcpy(work+192,work,64);
            write_stage_row(0,(u16)(0x80+y)<<8,256);
            write_stage_row(1,(u16)y<<8,256);
        }
        service_audio();
    }
    tour_buffer_camera[0]=tour_buffer_camera[1]=tour_camera;
    tour_last_present=tour_fields();tour_back=1;
    tour_publish(tour_camera,0);tour_loads++;
    while(sync_phase&&sync_pulse>7)service_audio();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){video_ready=1;jungle_loading=0;}
    tour_last_present=tour_fields();
}
static void tour_stream(u16 camera){
    if(tour_column>=tour_level.columns)return;
    if(!tour_row){
        if(tour_column>=camera/16+23)return;
        if((tour_column-23)*16>tour_front_camera)return;
    }
    u8 budget=tour_kind==2?32:7;
    while(budget--){
        tour_tile_row(tour_column,tour_row,work);
        u8 x=tour_slot*8;
        write_stage_row(0,((u16)(0x80+tour_row)<<8)|x,8);
        write_stage_row(1,((u16)tour_row<<8)|x,8);
        if(x<64){
            write_stage_row(0,((u16)(0x80+tour_row)<<8)|(192+x),8);
            write_stage_row(1,((u16)tour_row<<8)|(192+x),8);
        }
        service_audio();
        if(++tour_row==112){
            tour_row=0;tour_column++;if(++tour_slot==24)tour_slot=0;
            break;
        }
    }
}
static void tour_draw(void){
    u16 camera=tour_clock();
    if(tour_kind==1){
        u16 previous=tour_buffer_camera[tour_back];
        for(u16 row=camera;row<previous;row++){
            tour_full_row(row);
            write_stage_row(tour_back?1:0,(u16)((tour_back?0:0x80)+row%112)<<8,64);
            service_audio();
        }
        tour_buffer_camera[tour_back]=camera;
    }else tour_stream(camera);
    while((u16)(tour_fields()-tour_last_present)<2)service_audio();
    WaitVsync(1);
    tour_publish(camera,tour_back);
    u16 fields=tour_fields();
    if((u16)(fields-tour_last_present)>2){tour_late_draws++;jungle_late_draws++;}
    tour_last_present=fields;tour_back^=1;
    asm volatile(".global TourPresented\nTourPresented:" ::: "memory");
}

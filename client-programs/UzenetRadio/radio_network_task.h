static void network_progress_P(const char *text){
    if(primary_network_error && !network_background)set_station_text_P(text);
    else set_status_P(text);
}
/* Included after the UI/transport helpers: the main loop owns this task. */
enum { NET_IDLE, NET_RESET, NET_RESTORE, NET_LINK, NET_RESUME, NET_IDENTIFY,
       NET_HELLO, NET_FAST, NET_FALLBACK, NET_READY, NET_ERROR,
       NET_UTILITY_RESET, NET_UTILITY_WAIT, NET_SD_ERROR, NET_RETRY };
static radio_boot_task_t network_boot;
static uint8_t network_state, network_reconnecting, network_utility_target;
static uint16_t network_since, network_retry_frames;
static uint8_t network_retry_attempt;
/* 0: the first link check has not run; 1: running without a reset; 2: done. */
static uint8_t network_quick;
/* Last failure, passed to UN_TOOL as the setup step to open. */
static uint8_t network_last_result;
static void network_reset_esp(void)
{
    /* Normal boot: GPIO0 released, reset asserted until NET_RESET ends. */
    DDRA&=(uint8_t)~_BV(PA7);PORTA&=(uint8_t)~_BV(PA7);
    PORTD&=(uint8_t)~_BV(PD3);DDRD|=_BV(PD3);
}
static char network_fast_failure[48];

static void network_baud_detail(char *dst,const char *speed_P)
{
    strcpy_P(dst,speed_P);
    const char *stage=PSTR("UART TX");
    switch(RadioBootFailureStage(&network_boot)){
    case RADIO_BOOT_STAGE_ESCAPE:stage=PSTR("PA7 ENTRY");break;
    case RADIO_BOOT_STAGE_UART:stage=PSTR("SET UART");break;
    case RADIO_BOOT_STAGE_VERIFY:stage=PSTR("NEW SPEED");break;
    case RADIO_BOOT_STAGE_FEATURES:stage=PSTR("ESP FEATURE FLAGS");break;
    case RADIO_BOOT_STAGE_SEND:stage=PSTR("PA7 EXIT");break;
    case RADIO_BOOT_STAGE_LINK:stage=PSTR("SSL RESPONSE");break;
    case RADIO_BOOT_STAGE_ID:stage=PSTR("ROM IDENTIFY");break;
    case RADIO_BOOT_STAGE_DRAIN:stage=PSTR("RX QUIET");break;
    }
    strcat_P(dst,stage);
    strcat_P(dst,network_boot.rejected?PSTR(" REJECTED RX "):PSTR(" TIMEOUT RX "));
    uint8_t n=network_boot.rx_count;
    uint8_t p=strlen(dst);
    if(n>=100u)dst[p++]='0'+n/100u;
    if(n>=10u)dst[p++]='0'+(n/10u)%10u;
    dst[p++]='0'+n%10u;dst[p]=0;
}

static void network_start_reset(void)
{
    network_progress_P(PSTR("RESETTING ESP FOR 100 MS"));
    network_reset_esp();
    network_since=client_frame_clock;network_state=NET_RESET;
}
static void network_link(uint16_t frames)
{
    ur_room_parser_reset(&room_parser);
    network_progress_P(PSTR("WAITING FOR SAVED UZENET SSL LINK"));
    RadioBootBegin(&network_boot,RADIO_BOOT_LINK,client_frame_clock,frames,0u,NULL);
    network_state=NET_LINK;
}
static void network_begin(uint8_t reconnecting)
{
#if defined(RADIO_FIRMWARE_DEBUG) && RADIO_FIRMWARE_DEBUG
    memset(&firmware_debug,0,sizeof(firmware_debug));
#endif
    network_reconnecting=reconnecting;network_background=reconnecting;
    network_ui=1u;bootstrap_owns_uart=1u;
    if(list_loading){list_loading=0u;list_failed=1u;list_dirty=1u;}
    if(network_background){browser_visible=diagnostics_visible=0u;}
    if(!network_background){
        set_station_text_P(PSTR("CONNECTING TO UZENET"));
        set_metadata_text_P(PSTR(""));
    }
    draw_changed_ui();
    if(radio_fast_baud){
        network_progress_P(PSTR("RESTORING DEFAULT UART BAUD"));
        RadioBootBegin(&network_boot,RADIO_BOOT_BAUD,client_frame_clock,0u,9600UL,NULL);
        network_state=NET_RESTORE;return;
    }
    UzenetBootOpenDefault();
    if(!radio_boot_attempted){
        radio_boot_attempted=1u;
        if(!network_quick){
            /* Fast 333 ms probe catches an already-open tunnel (e.g. from BL6
             * or UN_TOOL) without pulsing PA7 or resetting Wi-Fi. */
            network_quick=1u;network_link(20u);return;
        }
        network_quick=2u; /* a retry during the quick check ends it */
        network_start_reset();
    }else network_link(1500u);
}
static void network_failed(radio_network_result_t result)
{
    /* Release an asserted reset if an action interrupted the reset state. */
    DDRD&=(uint8_t)~_BV(PD3);
    if(network_reconnecting && auto_failures<255u)++auto_failures;
    /* Transient link/boot/baud failures remain recoverable without input.
     * Only an explicit incompatible capability reply is a terminal error. */
    network_last_result=result;
    /* Retrying cannot create a missing saved link: wait for A or B. */
    uint8_t retry=(result!=RADIO_NET_PROTOCOL || !protocol_incompatible) &&
                  result!=RADIO_NET_SETUP;
    network_state=retry?NET_RETRY:NET_ERROR;network_ui=2u;
    network_since=client_frame_clock;
    network_retry_frames=network_retry_attempt<2u?300u*(network_retry_attempt+1u):900u;
    if(network_retry_attempt<255u)++network_retry_attempt;
    paused=0u;streaming_requested=0u;jitter_reset();
    pending_action=RADIO_ACTION_NONE;
    if(list_loading){list_loading=0u;list_failed=1u;list_dirty=1u;}
    ur_room_parser_reset(&room_parser);
    if(!primary_network_error)draw_network_recovery(result);
    primary_network_error=1u;
    if(retry && !network_background)set_metadata_text_P(PSTR("AUTO RETRY; B RESET; A SETUP"));
    if(result==RADIO_NET_BAUD && !network_background){
        char detail[64];network_baud_detail(detail,PSTR("115200: "));
        set_station_text((const uint8_t*)network_fast_failure,strlen(network_fast_failure));
        set_metadata_text((const uint8_t*)detail,strlen(detail));
#if !RADIO_ENABLE_EXPERIMENTAL_BAUD
        if(RadioBootFailureStage(&network_boot)==RADIO_BOOT_STAGE_VERIFY ||
           RadioBootFailureStage(&network_boot)==RADIO_BOOT_STAGE_ESCAPE ||
           RadioBootFailureStage(&network_boot)==RADIO_BOOT_STAGE_DRAIN){
            strcpy_P(detail,PSTR("RX TAIL: "));uint8_t p=9u;
            uint8_t at=(network_boot.rx_tail_pos+16u-network_boot.rx_tail_count)&15u;
            for(uint8_t n=0u;n<network_boot.rx_tail_count;++n){
                uint8_t b=network_boot.rx_tail[at];at=(at+1u)&15u;
                detail[p++]=hex_digit(b>>4);detail[p++]=hex_digit(b);
                detail[p++]=' ';
            }
            if(!network_boot.rx_tail_count){memcpy_P(detail+p,PSTR("NONE"),4u);p+=4u;}
            detail[p]=0;
            set_station_text((const uint8_t*)detail,p);
        }
#endif
        refresh_ui();
    }
}
static void network_request_utility(uint8_t target)
{
    DDRD&=(uint8_t)~_BV(PD3);
    network_utility_target=target;network_background=0u;network_ui=1u;bootstrap_owns_uart=1u;
    network_progress_P(PSTR("PREPARING SD UTILITY"));
    /* Cancellation can occur halfway through UART_CUR. A normal reset gives
     * the utility a fresh session and the saved baud regardless of that phase. */
    network_reset_esp();
    radio_fast_baud=0u;UzenetBootOpenDefault();
    network_since=client_frame_clock;network_state=NET_UTILITY_RESET;
    draw_changed_ui();
}
static void network_connected(uint8_t high_depth)
{
#if defined(RADIO_STREAM_DIAGNOSTICS) && RADIO_STREAM_DIAGNOSTICS
    radio_gpio_low_seen=0u;
#endif
    if(!high_depth){network_failed(RADIO_NET_BAUD);return;}
    radio_fast_baud=1u;bootstrap_owns_uart=0u;
    network_retry_attempt=0u;network_last_result=RADIO_NET_OK;
    if(!send_tunnel_short_P(high_depth?PSTR("Link " RADIO_LINK_PROFILE_TEXT):PSTR("Link 115200"))){
        network_failed(RADIO_NET_ROOM);return;
    }
    if(high_depth && !send_tunnel_short_P(PSTR("Audio47"))){network_failed(RADIO_NET_ROOM);return;}
    network_state=NET_READY;network_ui=0u;network_background=0u;
    primary_network_error=primary_source_error=0u;
    network_progress_P(PSTR("UZENET RADIO CONNECTED"));
    (void)send_rom_update_check();(void)send_button_request();
    draw_changed_ui();
    if(network_reconnecting){
        ++local_reconnects;auto_failures=0u;stall_stage=RADIO_STALL_NONE;stream_failure=0u;
        if(queued_preset!=0xffu){uint8_t slot=queued_preset;queued_preset=0xffu;play_radio_button(slot);}
        else if(!send_resume_last())pending_action=RADIO_ACTION_FAVORITES;
    }else if(pgm_read_byte(cfg_stream)){
        if(!send_stream_command())network_progress_P((radio_text_shared_121+0));
    }else if(!send_startup())pending_action=RADIO_ACTION_FAVORITES;
}
static void network_poll(void)
{
    uint16_t now=client_frame_clock;
    if(network_state==NET_RETRY){
        if((uint16_t)(now-network_since)>=network_retry_frames){
            /* A failed UART_CUR may have left either live baud selected.
             * A normal reset restores the saved default before another probe. */
            radio_boot_attempted=0u;radio_fast_baud=0u;
            network_begin(network_reconnecting);
        }
        return;
    }
    if(network_state==NET_RESET){
        if((uint16_t)(now-network_since)>=6u){
            DDRD&=(uint8_t)~_BV(PD3);RadioUartReset();network_link(1500u);
        }
        return;
    }
    if(network_state==NET_UTILITY_RESET){
        if((uint16_t)(now-network_since)>=30u){
            DDRD&=(uint8_t)~_BV(PD3);RadioUartReset();
            network_since=now;network_state=NET_UTILITY_WAIT;
        }
        return;
    }
    if(network_state==NET_UTILITY_WAIT){
        if((uint16_t)(now-network_since)>=20u){
            network_state=NET_SD_ERROR;
            uint8_t r=network_last_result;
            boot_sd_utility((radio_boot_target_t)network_utility_target,
                r==RADIO_NET_WIFI?UZ_BOOT_REASON_NO_WIFI:
                r==RADIO_NET_SETUP?UZ_BOOT_REASON_NO_LINK:UZ_BOOT_REASON_MANUAL);
        }
        return;
    }
    if(network_state==NET_HELLO){
        if(capabilities_received){
            if(protocol_incompatible){network_failed(RADIO_NET_PROTOCOL);return;}
            bootstrap_owns_uart=1u;
#if RADIO_ENABLE_EXPERIMENTAL_BAUD
            network_progress_P(PSTR("VERIFYING HIGH SPEED AUDIO LINK"));
            RadioBootBegin(&network_boot,RADIO_BOOT_BAUD,now,0u,RADIO_LIVE_BAUD,NULL);
            network_state=NET_FAST;
#else
            network_progress_P(PSTR("VERIFYING 115200 AUDIO LINK"));
            strcpy_P(network_fast_failure,PSTR(RADIO_LIVE_BAUD_TEXT " NOT ATTEMPTED"));
            RadioBootBegin(&network_boot,RADIO_BOOT_BAUD,now,0u,115200UL,NULL);
            network_state=NET_FALLBACK;
#endif
        }else if((uint16_t)(now-network_since)>=RADIO_LOGIN_FRAMES)
            network_failed(RADIO_NET_PROTOCOL);
        return;
    }
    if(network_state==NET_IDLE || network_state==NET_READY ||
       network_state==NET_ERROR || network_state==NET_SD_ERROR)return;
    if(!RadioBootPoll(&network_boot,now))return;
    uint8_t result=network_boot.result;
    switch(network_state){
    case NET_RESTORE:
        radio_fast_baud=0u;UzenetBootOpenDefault();
        if(result!=UZENET_BOOT_OK){network_failed(RADIO_NET_ESP);break;}
        /* Restoring UART speed does not log the existing Room socket out.
         * A new identify must follow a fresh ESP/TLS connection. */
        radio_boot_attempted=0u;
        network_begin(network_reconnecting);break;
    case NET_LINK:
        if(network_quick==1u){
            network_quick=2u;
            if(result!=UZENET_BOOT_OK){
                /* Start the held UzeNet link via PA7 UN_LINK_CTRL(1) without
                 * hard-resetting the ESP and losing Wi-Fi/DHCP state. Fall
                 * back to a reset only if the ESP does not answer PA7. */
                network_progress_P(PSTR("STARTING SAVED SSL LINK"));
                RadioBootBegin(&network_boot,RADIO_BOOT_START,now,0u,0u,NULL);
                network_state=NET_RESUME;break;
            }
        }
        if(result!=UZENET_BOOT_OK){
            network_progress_P(PSTR("RESUMING SAVED SSL LINK"));
            RadioBootBegin(&network_boot,RADIO_BOOT_RESUME,now,0u,0u,NULL);
            network_state=NET_RESUME;break;
        }
        /* fall through */
    case NET_RESUME:
        if(result!=UZENET_BOOT_OK){
            if(network_boot.operation==RADIO_BOOT_START){
                if(result==UZENET_BOOT_NOT_SET_UP){
                    network_failed(RADIO_NET_SETUP);break;
                }
                if(RadioBootFailureStage(&network_boot)==RADIO_BOOT_STAGE_ESCAPE){
                    /* ESP unresponsive or left at a non-9600 baud: reset it. */
                    network_start_reset();break;
                }
                /* Link timed out after starting: diagnose Wi-Fi vs Room. */
                network_progress_P(PSTR("CHECKING ESP LINK STATUS"));
                RadioBootBegin(&network_boot,RADIO_BOOT_RESUME,now,0u,0u,NULL);
                network_state=NET_RESUME;break;
            }
            network_failed(result==UZENET_BOOT_NO_WIFI?RADIO_NET_WIFI:
                           result==UZENET_BOOT_NOT_SET_UP?RADIO_NET_SETUP:RADIO_NET_ROOM);
            break;
        }
        {
            uint8_t rom[8];memcpy_P(rom,radio_release_metadata.room_rom_id,8u);
            RadioBootBegin(&network_boot,RADIO_BOOT_IDENTIFY,now,900u,0u,rom);
        }
        network_progress_P(PSTR("IDENTIFYING RADIO TO UZENET"));network_state=NET_IDENTIFY;break;
    case NET_IDENTIFY:
        if(result!=UZENET_BOOT_OK){network_failed(RADIO_NET_LOGIN);break;}
        for(uint8_t i=0u;i<10u;++i)ur_room_parser_feed(&room_parser,network_boot.bytes[i]);
        if(!room_parser.logged_in){network_failed(RADIO_NET_LOGIN);break;}
        bootstrap_owns_uart=0u;capabilities_received=0u;protocol_incompatible=0u;
        server_protocol_version=0u;server_features=0u;rom_update_status=RADIO_UPDATE_UNKNOWN;
        network_progress_P(PSTR("NEGOTIATING UZENET RADIO V5"));
        if(!send_hello()){network_failed(RADIO_NET_ROOM);break;}
        network_since=now;network_state=NET_HELLO;break;
    case NET_FAST:
        radio_fast_baud=1u;
        if(result==UZENET_BOOT_OK){network_connected(1u);break;}
        network_baud_detail(network_fast_failure,PSTR(RADIO_LIVE_BAUD_TEXT ": "));
        network_progress_P(PSTR("TRYING STANDARD AUDIO BAUD"));
        RadioBootBegin(&network_boot,RADIO_BOOT_BAUD,now,0u,115200UL,NULL);
        network_state=NET_FALLBACK;break;
    case NET_FALLBACK:
        if(result==UZENET_BOOT_OK)network_connected(0u);
        else network_failed(RADIO_NET_BAUD);
        break;
    }
}

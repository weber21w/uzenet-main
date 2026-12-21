static u8 LinkTickReference(u16 *p0,u16 *p1){
    /* A second local controller takes precedence over background advertising. */
    if(!link_state&&player_count==2&&gn_phase!=N_OFF&&gn_phase!=N_FAILED){
        LinkInit();gn_phase=N_FAILED;
    }
    if(gn_phase==N_OFF){
        if(!gauntlet_online||player_count!=1||gauntlet_demo)return !SAVE_WAITING;
        gn_hero=player_class;net_boot=0;net_position=net_matched=net_ready=0;gn_phase=N_BOOT;net_since=gn_last_reply=Now();
        EmulatorHint(EMU_HINT_UZELINK,0);EmulatorHint(EMU_HINT_ESP8266,1);
        DDRD&=(u8)~_BV(PD3);PORTA|=_BV(PA6);DDRA|=_BV(PA6);Baud(372);
    }
    Pump();
    if(gn_phase==N_FAILED)return link_state==0;
    if(gn_phase==N_ENTRY&&serial.phase==UM_READY){gn_phase=N_FORMAT;gn_reply=0;}
    if(gn_reply&&!serial.length){
        u8 *v=serial.rx.data,n=gn_reply,status=v[2]&~UM_OOB;
        gn_reply=0;
        if(n<3||v[0]!=UM_REPLY){Fail(3);return 0;}
        if(status==UM_JOINING&&gn_phase==N_INPUT&&n==4&&v[3]==(view_player?2:1))JoinBegin();
        else if(!status&&n==3){
            /* A missing display name must not hold the world paused. */
            if(gn_phase==N_NAME){LinkJoined(0,0);gn_phase=N_BARRIER;}
        }
        else if(status!=UM_OK){Fail(3);return 0;}
        else switch(gn_phase){
        case N_FORMAT:gn_phase=N_CAPS;break;
        case N_CAPS:if(n!=7||v[3]!=2||v[4]!=16){Fail(3);return 0;}gn_phase=N_START;break;
        case N_MATCH:
            if(n!=10||(v[3]!=1&&v[3]!=2)||(v[4]!=1&&v[4]!=3)||v[5]!=2){Fail(3);return 0;}
            view_player=v[3]>>1;
            if(SAVE_WAITING&&view_player){Fail(3);return 0;}
            link_state=v[4]==1?0:2;gn_prefix=NET_DELAY;gn_phase=N_READY;break;
        case N_INPUT:{
            if(n!=7){Fail(3);return 0;}
            u16 a=v[3]|((u16)v[4]<<8),b=v[5]|((u16)v[6]<<8);
            DropSample();++link_frame;gn_phase=N_READY;
            if(!link_state)return !SAVE_WAITING;
            if(gn_control){
                if(b&0x4000){gn_hero=(b>>12)&3;gn_phase=N_RESTORE;}
                return 0;
            }
            *p0=a&4095;*p1=b&4095;um_flow(&serial,0);return !SAVE_WAITING;
        }
        case N_JOIN_BEGIN:gn_phase=N_JOIN_DATA;break;
        case N_JOIN_DATA:
            if((view_player&&n!=19)||(!view_player&&n!=3)){Fail(3);return 0;}
            if(view_player&&!gn_offset){gn_phase=N_LOAD;return 0;}
            if(view_player&&!JoinRead()){Fail(3);return 0;}
            if(JoinAdvance())gn_phase=N_JOIN_FINISH;
            break;
        case N_JOIN_FINISH:gn_phase=N_REBUILD;return 0;
        case N_NAME:
            if(n>=5&&v[3]==(view_player^1)&&v[4]<=13&&n==5+v[4])LinkJoined(v+5,v[4]);
            gn_phase=N_BARRIER;break;
        case N_BARRIER:SAVE_JOINED();link_state=3;gn_phase=N_READY;LinkResume();break;
        default:Fail(3);return 0;
        }
    }
    if(!Idle())return link_state<2&&!SAVE_WAITING;
    if(gn_phase==N_READY){
        if(input_latched>=3){Fail(3);return 0;}
        local_input[input_latched++]=gn_control?(view_player?(0x4000|((u16)gn_hero<<12)):0):*p0;
        gn_phase=N_INPUT;
    }
    static const u8 ops[] PROGMEM={0,0,0,UM_NAME_FORMAT,UM_JOIN,UM_START,UM_POLL,0,UM_EXCHANGE,
                                  UM_JOIN,UM_JOIN,UM_JOIN,UM_DISPLAY_NAME,UM_BARRIER};
    if(gn_phase<N_FAILED){u8 op=pgm_read_byte(ops+gn_phase);if(op)SendOperation(op);}
    if(gn_phase==N_START)gn_phase=N_MATCH;
    return link_state<2&&!SAVE_WAITING;
}

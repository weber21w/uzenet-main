static void BootstrapReference(void){
    u16 now=Now(),age=now-net_since;
    if(age>5000){Fail(1);return;}
    for(u8 count=0;count<32;++count){
        s16 b=GnUartRead();if(b<0)break;
        if(net_boot==5&&b=='>')net_ready=1;
        if(net_boot==2||net_boot==4){
            /* Echo can deliver the command's CR before its final LF has
             * left our one-byte TX queue. Match the response itself. */
            u8 expected=pgm_read_byte(PSTR("OK\r\n")+net_matched);
            net_matched=b==expected?net_matched+1:(b=='O');
            if(net_matched==4){net_ready=1;net_matched=0;}
        }
    }
    const char *text;
    if(net_boot==0){if(age<1105)return;text=PSTR("+++");}
    else if(net_boot==1 || net_boot==3){
        if(!GnUartTxIdle())return;
        if(!net_ready){net_ready=1;net_since=now;return;}
        if(age<(net_boot==1?1105:102))return;
        if(net_boot==3&&!net_position)Baud(30);
        text=PSTR("AT\r\n");
    }else if(net_boot==2){if(!net_ready)return;text=PSTR("AT+UART_CUR=115200,8,1,0,0\r\n");}
    else if(net_boot==4){if(!net_ready)return;text=PSTR("AT+CIPSEND\r\n");}
    else{
        if(!net_ready||!GnUartTxIdle())return;
        Baud(30);um_start(&serial,now,13,2);gn_phase=N_ENTRY;gn_last_reply=now;return;
    }
    if(text){
        u8 b;
        while((b=pgm_read_byte(text+net_position))){if(!um_write(b))return;++net_position;}
        net_position=net_matched=net_ready=0;++net_boot;net_since=now;
    }
}

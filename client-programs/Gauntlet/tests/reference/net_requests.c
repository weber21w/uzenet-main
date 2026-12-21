static u32 StateAddressReference(u16 at){
    at-=16;
    u32 base=at<7680?4128UL:at<11904?4160UL:at<30336?68800UL:89664UL;
    return base+at;
}
static void SendOperationReference(u8 op){
    u8 n=0;
    switch(op){
    case UM_NAME_FORMAT:net_body[3]=UM_NAME_UPPERCASE;net_body[4]=' ';n=2;break;
    case UM_START:
        memcpy_P(net_body+3,PSTR("GAUNTLET"),8);
        {u32 compat=GAUNTLET_NET_COMPAT;memcpy(net_body+11,&compat,4);}
        memset(net_body+15,0,4);net_body[19]=1;net_body[20]=2;net_body[21]=0x10|UM_DEFER|2;net_body[22]=NET_DELAY;net_body[23]=0;
        n=21;break;
    case UM_EXCHANGE:{u16 pad=local_input[input_latched-1];net_body[3]=pad;net_body[4]=pad>>8;n=2;}break;
    case UM_JOIN:
        if(gn_phase==N_CAPS)break;
        net_body[3]=gn_offset;net_body[4]=gn_offset>>8;
        if(gn_phase==N_JOIN_DATA){if(!view_player)JoinWrite();n=view_player?2:18;}
        else{
            net_body[3]=gn_phase==N_JOIN_BEGIN?254:255;net_body[4]=255;
            net_body[5]=gn_size;net_body[6]=gn_size>>8;n=4;
        }break;
    case UM_DISPLAY_NAME:net_body[3]=view_player^1;net_body[4]=13;n=2;break;
    case UM_BARRIER:net_body[3]=254;n=1;break;
    }
    Request(op,n);
}

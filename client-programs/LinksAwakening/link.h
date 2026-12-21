/* Link Cable protocol v3. Fixed eight-byte packets: A5,type,payload[5],CRC8.
 * One TX packet at a time; poses are replaceable, permanent event snapshots
 * repeat. Dialogue and local input never wait for the peer. No heap or IRQs.
 * Shared-room enemy ownership is deliberately not implemented by this layer.
 */
volatile u8 link_rx[32],link_tx[8];
volatile u8 link_rx_head,link_rx_tail,link_tx_tail,link_tx_count,link_overflow;
volatile u8 link_role,link_ready,link_slot,link_age,link_peer_age,link_named;
volatile u16 link_token,link_events,link_nonce,link_peer_nonce;
volatile u8 link_peer[5]; /* room, interior (255 = absent), x, y, pose */
static u8 link_packet[8],link_used,link_tick,link_ack,link_generation;
static u16 link_candidate;
static u16 CoopEvents(void);
static void CoopPose(volatile u8 *p);
static void CoopRender(void);
static void CoopHud(void);
static void CoopResetView(void);
static void ChatReset(void);
static void BannerJoined(void);
static void ChatPacket(u8 type,u8 *p);
static u8 ChatTransmit(volatile u8 *p,volatile u8 *type);
static u8 chat_delay;
static void NetBegin(void);
static void NetClose(void);
static void NetFrame(void);
static u8 PeerHere(void);
static u8 assist_nonce,assist_pending,assist_x,assist_y;
static u8 LinkCrc(u8 crc,u8 b){
    crc^=b;
    for(u8 i=0;i<8;++i)crc=crc&128?(crc<<1)^7:crc<<1;
    return crc;
}
static void LinkMode(u8 role){
    if(link_role==3)NetClose();
    ChatReset();
    UCSR0B=0;
    link_role=role;link_slot=selection;link_ready=link_age=link_tick=link_used=link_ack=link_named=0;
    link_rx_head=link_rx_tail=link_tx_tail=link_tx_count=link_overflow=0;
    link_events=0;link_candidate=0;link_peer[1]=255;link_peer_age=255;
    link_nonce=live_frames^((u16)++link_generation<<8)^(role==1?0x4c41:0x4458);
    link_token=link_peer_nonce=0;
    /* 9600 baud, 8N1; conservative enough for sync polling and loading gaps.
       F_CPU/16/(186+1) = 9571 baud. No UART interrupts. */
    UCSR0A=0;UBRR0H=0;UBRR0L=186;UCSR0C=(1<<UCSZ01)|(1<<UCSZ00);
    if(role)UCSR0B=(1<<RXEN0)|(1<<TXEN0);
    if(role==3)NetBegin();
}
static void LinkPacket(void){
    u8 *p=link_packet+2;
    if(link_packet[1]==1){
        if(p[0]!=3-link_role || p[1]!=3 || p[4]!=0x4c)return;
        u16 nonce=p[2]|(u16)p[3]<<8;
        if(nonce!=link_peer_nonce || !link_ready){
            if(nonce!=link_peer_nonce){link_ready=0;link_candidate=0;link_named=0;ChatReset();}
            link_peer_nonce=nonce;
            u16 host=link_role==1?link_nonce:nonce,guest=link_role==2?link_nonce:nonce;
            link_token=host+((guest<<5)|(guest>>11))+0x9e37;
            link_peer[1]=255;link_peer_age=255;
        }
        link_ack=1;link_age=0;
    }else if(link_packet[1]==5){
        if(p[0]!=3-link_role || p[1]!=(u8)link_nonce || p[2]!=(u8)(link_nonce>>8) ||
            p[3]!=(u8)link_peer_nonce || p[4]!=(u8)(link_peer_nonce>>8))return;
        link_ready=1;link_age=0;
    }else if(link_ready && link_packet[1]==3){
        if(p[0]!=3-link_role || p[1]!=(u8)link_token || p[2]!=(u8)(link_token>>8))return;
        /* Require each permanent fact in two valid snapshots. Isolated
         * corrupt packets that happen to pass CRC cannot grant a reward. */
        u16 events=(p[3]|(u16)p[4]<<8)&0x7fff;link_events|=link_candidate&events;link_candidate=events;link_age=0;
    }else if(link_ready && link_packet[1]==4){
        for(u8 i=0;i<5;++i)if(p[i]!=32 && !(p[i]>='A' && p[i]<='Z') && !(p[i]>='a' && p[i]<='z'))return;
        p[5]=0;SpiRamWriteFrom(1,0xf000,p,6);
        if(!link_named)BannerJoined();
        link_named=1;link_age=0;
    }else if(link_ready && (link_packet[1]==6 || link_packet[1]==7)){
        ChatPacket(link_packet[1],p);
    }else if(link_ready && link_packet[1]==2){
        /* The cable is ordered. Pose packets are ephemeral, never events. */
        if(p[1]!=255 && ((p[1]>ENTRANCE_COUNT && p[1]!=254 && !(p[1]>=240 && p[1]<250)) || p[2]>144 || p[3]>112 || (p[4]&31)>28))return;
        for(u8 i=0;i<5;++i)link_peer[i]=p[i];
        link_peer_age=0;link_age=0;
    }
}
static void LinkFrame(void){
#if CHAIN_IMAGE != 6
    /* This private image has no link mode entry and restores no link role.
       Keep SD-load callbacks consistent with the disabled main-loop hook. */
    if(!link_role)return;
    if(selection!=link_slot || screen==0 || screen==3){LinkMode(0);return;}
    if(link_role==3){NetFrame();return;}
    if(link_age<255)++link_age;
    if(link_peer_age<255)++link_peer_age;
    if(link_age>=180){if(link_ready)ChatReset();link_ready=link_named=0;link_peer[1]=255;}
    if(link_peer_age>=30)link_peer[1]=255;
    if(link_overflow){link_rx_tail=link_rx_head;link_used=0;link_overflow=0;}
    /* At most one packet per frame keeps CRC work inside the sprite budget. */
    for(u8 n=0;n<8 && link_rx_tail!=link_rx_head;++n){
        u8 b=link_rx[link_rx_tail];link_rx_tail=(link_rx_tail+1)&31;
        if(!link_used && b!=0xa5)continue;
        link_packet[link_used++]=b;
        if(link_used==8){
            u8 crc=0;for(u8 i=1;i<7;++i)crc=LinkCrc(crc,link_packet[i]);
            if(crc==b){LinkPacket();link_used=0;}
            else{
                /* Recover an embedded start after a lost byte or noise. */
                u8 i=1;while(i<8 && link_packet[i]!=0xa5)++i;
                link_used=8-i;memmove(link_packet,link_packet+i,link_used);
            }
            /* A stream of A5 noise can retain seven bytes after every failed
             * CRC. Still allow only one checksum/resync attempt per frame. */
            break;
        }
    }
    ++link_tick;if(link_tick==60)link_tick=0;
    if(chat_delay)--chat_delay;
    if(link_tx_count)return;
    volatile u8 *p=link_tx+2;
    /* Reserve the unready HELLO slot even when a peer's repeated HELLO
       keeps an ACK pending on exactly the same frame. Otherwise aligned
       retries can prevent either side from ever learning our nonce. */
    if(link_ack && (link_ready || (link_tick&15))){
        link_ack=0;link_tx[1]=5;p[0]=link_role;p[1]=link_peer_nonce;p[2]=link_peer_nonce>>8;p[3]=link_nonce;p[4]=link_nonce>>8;
    }else if(!link_tick || (!link_ready && !(link_tick&15))){
        link_tx[1]=1;p[0]=link_role;p[1]=3;p[2]=link_nonce;p[3]=link_nonce>>8;p[4]=0x4c;
    }else if(link_ready && link_tick%30==6){
        link_tx[1]=4;for(u8 i=0;i<5;++i){u8 c=names[link_slot][i];p[i]=c<26?'A'+c:c<52?'a'+c-26:32;}
    }else if(link_ready && link_tick%12==1){
        u16 events=CoopEvents();link_tx[1]=3;p[0]=link_role;p[1]=link_token;p[2]=link_token>>8;p[3]=events;p[4]=events>>8;
    }else if(link_ready && ChatTransmit(p,link_tx+1)){
    }else if(link_ready && link_tick%3==2){link_tx[1]=2;CoopPose(p);}
    else return;
    link_tx[0]=0xa5;u8 crc=0;for(u8 i=1;i<7;++i)crc=LinkCrc(crc,link_tx[i]);link_tx[7]=crc;
    link_tx_tail=0;link_tx_count=8;
#endif
}

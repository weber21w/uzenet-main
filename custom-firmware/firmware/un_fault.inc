/* Deliberately absent from production builds. One delayed outgoing datagram,
 * no allocation, sleeps, credential changes or faults in TLS/AT traffic. */
#ifdef CONFIG_UN_FAULT_INJECTION
static UnFault un_fault;
static uint8_t un_fault_packet[UV3_PACKET_MAX],un_fault_address[6],un_fault_pending;
static size_t un_fault_len;
static uint32_t un_fault_due,un_fault_overflow;
static void un_fault_poll(uint32_t now){
    if(un_fault_pending && (int32_t)(now-un_fault_due)>=0){
        un_net_send_raw(un_fault_packet,un_fault_len,un_fault_address);un_fault_pending=0;
    }
}
static void un_net_send(const uint8_t *p,size_t len,const uint8_t address[6]){
    /* Match departure must never leak into a later session via the delay slot. */
    if(uv3_is_packet(p,len) && p[UV3_HEADER_SIZE]==UV3_REC_LEAVE){
        un_net_send_raw(p,len,address);return;
    }
    uint8_t action=un_fault_next(&un_fault);
    if(action==1)return;
    if(action==4 && len<=UV3_PACKET_MAX){uint8_t corrupt[UV3_PACKET_MAX];memcpy(corrupt,p,len);
        corrupt[len-1]^=1;un_net_send_raw(corrupt,len,address);return;}
    if(action==8 && len<=UV3_PACKET_MAX){
        if(!un_fault_pending){memcpy(un_fault_packet,p,len);un_fault_len=len;memcpy(un_fault_address,address,6);
            un_fault_due=un_now()+un_fault.delay;un_fault_pending=1;return;}
        un_fault_overflow++; /* queue full: pass through, never overwrite */
    }
    un_net_send_raw(p,len,address);if(action==2)un_net_send_raw(p,len,address);
}
static uint8_t un_fault_page(uint8_t p[24]){
    memset(p,0,24);ur_put32(p,un_fault.seed);ur_put32(p+4,un_fault.seen);
    ur_put32(p+8,un_fault.affected);ur_put32(p+12,un_fault_overflow);
    p[16]=un_fault.every;p[17]=un_fault.every>>8;p[18]=un_fault.delay;p[19]=un_fault.delay>>8;
    p[20]=un_fault.mask;p[21]=un_fault_pending;return 1;
}
static uint8_t un_fault_config(const uint8_t *p,uint8_t n){
    if(n!=9 || p[6]>15 || ((uint16_t)p[7]|((uint16_t)p[8]<<8))>2000)return 0;
    memset(&un_fault,0,sizeof un_fault);un_fault_pending=0;un_fault_overflow=0;
    un_fault.seed=ur_get32(p);un_fault.every=(uint16_t)p[4]|((uint16_t)p[5]<<8);
    un_fault.mask=p[6];un_fault.delay=(uint16_t)p[7]|((uint16_t)p[8]<<8);return 1;
}
#else
#define un_net_send un_net_send_raw
#define un_fault_poll(now) ((void)0)
#endif

#ifndef QBERT_RLE_H
#define QBERT_RLE_H
#ifdef __AVR__
u8 QbertDecodeRow(u16 *remaining,u8 expected,u8 slot);
static inline u8 DecodeRowTo(u16 *remaining,u8 expected,u8 slot){
    if(!g_cp_receiving)ResumeReceive();
    PollHardwareRx();
    return QbertDecodeRow(remaining,expected,slot);
}
#else
/* Consume the page-aligned RX ring in batches. Scanout drains the hardware
 * FIFO; publish space at least every two input bytes and around long runs. */
static inline __attribute__((always_inline)) u8 ReadRowByte(u8 *tail,u16 *left,u8 *batch,u8 *value) {
    if(!*left)return 0;
    if(*tail==g_uart_rx_head) {
        g_uart_rx_tail=*tail;
        u16 guard=60000;
        do{QbertUartPoll();if(!--guard)return 0;}while(*tail==g_uart_rx_head);
    }
    *value=g_uart_rx_buf[*tail];++*tail;--*left;
    if(++*batch==2){g_uart_rx_tail=*tail;*batch=0;PollHardwareRx();}
    return 1;
}
static __attribute__((noinline)) u8 DecodeRowTo(u16 *rem,u8 expected,u8 slot) {
    if(!g_cp_receiving)ResumeReceive();
    PollHardwareRx();
    u8 tail=g_uart_rx_tail,batch=0,pos=0,control=0,value,ok=0;
    u16 left=*rem;u8 *dst=slot?g_row_aux:g_row_io,step=slot?1:2,skew=slot?0:1;qbert_cp_row_or=0;
    while(ReadRowByte(&tail,&left,&batch,&control)) {
        if(control==128){ok=pos==expected;break;}
        u8 n=control&127;
        if(!n||n>expected-pos)break;
        pos+=n;
        if(control&128) {
            if(!ReadRowByte(&tail,&left,&batch,&value))break;
            g_uart_rx_tail=tail;PollHardwareRx();qbert_cp_row_or|=value;
            while(n--){
                dst[skew]=value;dst+=step;
                if(!(n&7))PollHardwareRx();
            }
            PollHardwareRx();
        } else {
            while(n--){
                if(!ReadRowByte(&tail,&left,&batch,&value))goto done;
                qbert_cp_row_or|=value;dst[skew]=value;dst+=step;
            }
        }
    }
done:
    g_uart_rx_tail=tail;*rem=left;
    if(!ok){qbert_cp_decode_debug[0]=pos;qbert_cp_decode_debug[1]=control;qbert_cp_decode_debug[2]=left;}
    return ok;
}
#endif
static inline u8 DecodeRow(u16 *rem,u8 expected){return DecodeRowTo(rem,expected,0);}
#endif

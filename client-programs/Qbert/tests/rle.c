#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;
static u8 g_uart_rx_buf[256],g_row_io[128],g_row_aux[64],qbert_cp_decode_debug[6],qbert_cp_row_or;
static volatile u8 g_uart_rx_head,g_uart_rx_tail,g_cp_receiving;
static const u8 *input;static unsigned input_size,input_pos,polls;
static void QbertUartPoll(void){
    polls++;
    if(polls%7==0)return;
    for(unsigned i=0;i<3 && input_pos<input_size;i++){
        u8 next=g_uart_rx_head+1;if(next==g_uart_rx_tail)break;
        g_uart_rx_buf[g_uart_rx_head]=input[input_pos++];g_uart_rx_head=next;
    }
}
static void PollHardwareRx(void){QbertUartPoll();}
static void ResumeReceive(void){g_cp_receiving=1;}
#include "../QbertRle.h"
static u8 test_slot;
static u8 decode(const u8 *data,unsigned n,unsigned start,unsigned width) {
    input=data;input_size=n;input_pos=polls=0;
    g_uart_rx_head=g_uart_rx_tail=start;g_cp_receiving=0;
    memset(g_row_io,0xcd,sizeof(g_row_io));memset(g_row_aux,0xcd,sizeof(g_row_aux));
    u16 remaining=n;u8 result=DecodeRowTo(&remaining,width,test_slot);
    for(unsigned i=0;i<128;i+=2)assert(g_row_io[i]==0xcd);
    for(unsigned i=0;i<64;i++){
        if(test_slot){assert(g_row_io[i*2+1]==0xcd);if(i>=width)assert(g_row_aux[i]==0xcd);}
        else{assert(g_row_aux[i]==0xcd);if(i>=width)assert(g_row_io[i*2+1]==0xcd);}
    }
    assert(remaining<=n);return result;
}
static uint32_t random_state=12345;
static unsigned random_byte(void){random_state=random_state*1664525u+1013904223u;return random_state>>24;}
int main(void){
    for(unsigned test=0;test<8192;test++){
        test_slot=test&1;u8 encoded[192],expected[64];unsigned n=0,pos=0,width=1+random_byte()%64;
        while(pos<width){
            unsigned count=1+random_byte()%(width-pos);
            if(random_byte()&1){
                u8 value=random_byte();encoded[n++]=128|count;encoded[n++]=value;
                memset(expected+pos,value,count);pos+=count;
            }else{
                encoded[n++]=count;
                for(unsigned i=0;i<count;i++){u8 v=random_byte();encoded[n++]=v;expected[pos++]=v;}
            }
        }
        encoded[n++]=128;assert(decode(encoded,n,random_byte(),width));
        u8 row_or=0;for(unsigned i=0;i<width;i++){assert((test_slot?g_row_aux[i]:g_row_io[i*2+1])==expected[i]);row_or|=expected[i];}
        assert(qbert_cp_row_or==row_or);
        assert(!decode(encoded,n-1,random_byte(),width));
    }
    for(unsigned control=0;control<256;control++){
        u8 bad[3]={control,3,128};
        if(control==192)continue; /* Valid 64-byte repeat. */
        assert(!decode(bad,sizeof(bad),control,64));
    }
    puts("Batched RX RLE decoder passed 8192 wrapped/stalled row vectors and malformed input checks.");
}

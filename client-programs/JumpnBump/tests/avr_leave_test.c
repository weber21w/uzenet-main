#include <stdint.h>
#include <string.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
uint8_t rcproam_vm_ram_tiles[135],seed[135],uart_rx_buf[64],uart_rx_head,uart_rx_tail,um_session_reusable;
static uint8_t mode,tx[30],tx_count,tx_escape,cancels,requests;
static uint16_t fields;
extern void JnbUzeNet_Leave(void);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
extern uint8_t um_request(void *,uint8_t *,uint8_t);
static void fail(uint8_t n){core_result=n;for(;;);}
static uint8_t crc8(uint8_t c,uint8_t b){c^=b;for(uint8_t i=0;i<8;i++)c=(c<<1)^((c&128)?7:0);return c;}
static void receive(uint8_t b){uart_rx_buf[uart_rx_head]=b;uart_rx_head=(uart_rx_head+1)&63;}
uint8_t um_write(uint8_t b){
    if(b==126){
        if(tx_count){
            uint8_t crc=0;for(uint8_t i=0;i<tx_count;i++)crc=crc8(crc,tx[i]);if(crc)fail(10);
            if(tx[0]==5){
                if(tx_count!=2 || tx[1]!=27)fail(11);cancels++;
                if(mode!=2){uint8_t reply=mode?2:1;receive(126);receive(133);receive(reply);receive(crc8(crc8(0,133),reply));receive(126);}
            }else if(tx[0]==48)requests++;else fail(12);
        }
        tx_count=tx_escape=0;
    }else if(b==125)tx_escape=1;
    else{if(tx_escape){b^=32;tx_escape=0;}if(tx_count>=30)fail(13);tx[tx_count++]=b;}
    return 1;
}
void SpiRamReadInto(uint8_t bank,uint16_t addr,void *p,uint16_t n){if(bank || addr!=0xd000 || n!=135)fail(14);memcpy(p,seed,135);}
uint8_t JnbNetFree(void){return 63;}
uint16_t JnbNetTime(void){return fields*17;}
void WaitVsync(int n){if(n<=0 || n>2)fail(15);fields+=(uint16_t)n;if(fields>212)fail(15);}
int main(void){
    for(mode=0;mode<3;mode++)for(uint8_t busy=0;busy<2;busy++){
        memset(seed,0,135);uart_rx_head=uart_rx_tail=0;tx_count=tx_escape=cancels=requests=0;fields=0;
        seed[34]=6;seed[35]=1;seed[36]=7;seed[37]=9;
        if(busy){seed[44]=2;if(!um_request(seed,seed+42,0))fail(1);}
        if(!JnbCheckCoreAbi(JnbUzeNet_Leave,0,0))fail(2);
        if(um_session_reusable!=(mode==0) || !cancels || requests!=busy || rcproam_vm_ram_tiles[34]!=7)fail(3);
        if(mode==2 && fields!=212)fail(4);
        if(mode==0 && fields>2)fail(5);
        core_clocks[core_cases]=fields;core_cases++;
    }
    memset(seed,0,135);seed[34]=7;fields=0;
    if(!JnbCheckCoreAbi(JnbUzeNet_Leave,0,0) || fields!=2 || um_session_reusable)fail(6);
    core_clocks[core_cases]=fields;core_cases++;core_result=165;for(;;);
}

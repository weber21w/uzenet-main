#include <string.h>
#include "joust7800_game.h"
#include "joust7800_ram.h"
#ifndef UART_TX_BATCH
#define UART_TX_BATCH 0
#endif
#ifndef UART_TX_PART
#define UART_TX_PART 0
#endif
struct {u8 before[4];volatile u8 head,tail,buf[4];u8 after[4];} tx __attribute__((section(".bss.uart_tx_fixture")));
__asm__(".global uart_tx_head\n.set uart_tx_head,tx+4\n.global uart_tx_tail\n.set uart_tx_tail,tx+5\n.global uart_tx_buf\n.set uart_tx_buf,tx+6");
u8 uart_tx_game_canary[JOUST7800_RAM_SIZE];
#define game uart_tx_game_canary
static u8 expected[sizeof tx],byte;
volatile u8 uart_tx_result,uart_tx_error,uart_tx_marker,uart_tx_raw,uart_tx_zero;
volatile u32 uart_tx_case;
extern u8 um_write(u8),RefWrite(u8);
extern void TxInvoke(u8 (*)(u8),u8,u8);
__asm__(".section .text.TxInvoke,\"ax\",@progbits\n.global TxInvoke\n.type TxInvoke,@function\nTxInvoke:\npush r16\nmov r16,r20\nmovw r30,r24\nmov r24,r22\nsts uart_tx_marker,r16\nicall\nsts uart_tx_raw,r24\nsts uart_tx_zero,r1\ninc r16\nsts uart_tx_marker,r16\npop r16\nret\n.size TxInvoke,.-TxInvoke\n");
static void reset(void){
 u16 c=uart_tx_case+32768UL*UART_TX_PART;
 memset(tx.before,165,4);memset(tx.after,90,4);
 for(u8 i=0;i<4;i++)tx.buf[i]=c*13+i*37;
 if(UART_TX_BATCH){tx.head=UART_TX_BATCH-1;tx.tail=c>>8;byte=c;}
 else{tx.head=c&3;tx.tail=(c>>2)&255;byte=c*37+(c>>8);}
}
static void fail(u8 code){uart_tx_error=code;uart_tx_result=0x5a;for(;;){}}
static void check(void){
 reset();u8 head=tx.head,tail=tx.tail,next=(head+1)&3,buffer[4];for(u8 i=0;i<4;i++)buffer[i]=tx.buf[i];
 TxInvoke(um_write,byte,1);u8 result=uart_tx_raw;
 if(uart_tx_zero || result>1 || result!=(next!=tail) || tx.head!=(result?next:head) || tx.tail!=tail)fail(1);
 for(u8 i=0;i<4;i++)if(tx.buf[i]!=((result && i==head)?byte:buffer[i]))fail(2);
 if(memcmp(tx.before,"\245\245\245\245",4) || memcmp(tx.after,"ZZZZ",4))fail(3);
 memcpy(expected,&tx,sizeof tx);
 reset();TxInvoke(RefWrite,byte,3);
 if(uart_tx_zero || result!=uart_tx_raw || memcmp(expected,&tx,sizeof tx))fail(4);
}
int main(void){
 memset(game,105,sizeof game);
 for(uart_tx_case=0;uart_tx_case<(UART_TX_BATCH?32768UL:8192UL);uart_tx_case++)check();
 for(u16 i=0;i<sizeof game;i++)if(game[i]!=105)fail(5);
 uart_tx_result=0xa5;for(;;){}
}

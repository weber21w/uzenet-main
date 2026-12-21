/* Host UART/PA7 board for the production client; no network protocol mock. */
#include <assert.h>
#include "UzeNet.c"
// Transport tests exercise the actual input queue without drawing a view.
void Player_PredictMotion(Player *player, uint8_t input, int8_t turn){
    (void)player; (void)input; (void)turn;
}
static uint8_t join_image[64], join_done;
bool Game_PrepareJoin(void){
    for(unsigned i=0;i<sizeof(join_image);i++)join_image[i]=(i*37)^0x7e;
    return true;
}
uint16_t Game_JoinStateSize(void){return sizeof(join_image);}
uint8_t Game_JoinStateByte(uint16_t offset,bool write,uint8_t value){
    assert(offset<sizeof(join_image));if(write)join_image[offset]=value;return join_image[offset];
}
void Game_CompleteJoin(bool received){
    for(unsigned i=0;i<sizeof(join_image);i++)assert(join_image[i]==(uint8_t)((i*37)^0x7e));
    join_done=1;(void)received;
}
unsigned test_join_done(void){return join_done;}
uint8_t DDRA, PORTA, DDRD, PORTD, UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;
static uint8_t rx[64], tx[16], rh, rt, th, tt, pin = 1;
void InitUartRxBuffer(void){ rh = rt = 0; }
void InitUartTxBuffer(void){ th = tt = 0; }
u8 UartUnreadCount(void){ return (rh - rt) & 63; }
bool IsUartTxBufferEmpty(void){ return th == tt; }
s8 UartSendChar(u8 b){
    uint8_t next = (th + 1) & 15;
    if(next == tt) return -1;
    tx[th] = b; th = next; return 0;
}
s16 UartReadChar(void){
    if(rh == rt) return -1;
    uint8_t b = rx[rt]; rt = (rt + 1) & 63; return b;
}
u16 GetVsyncCounter(void){ return 0; }
void um_drive(uint8_t low){
    PORTA &= (uint8_t)~_BV(PA7);
    if(low) DDRA |= _BV(PA7); else DDRA &= (uint8_t)~_BV(PA7);
}
void un_put(uint8_t byte){ (void)byte; assert(!"client must not use un_send"); }
uint8_t um_pin(void){ return pin; }
void test_pin(uint8_t value){ pin = value; }
int test_take(void){
    if(th == tt) return -1;
    int b = tx[tt]; tt = (tt + 1) & 15; return b;
}
void test_rx(uint8_t b){
    assert(((rh + 1) & 63) != rt);
    rx[rh] = b; rh = (rh + 1) & 63;
}
unsigned test_phase(void){ return net.serial.phase; }
unsigned test_state(void){ return net.state; }
unsigned test_tag(void){ return net.serial.tag; }
unsigned test_request(void){ return net.request[2]; }
unsigned test_baud(void){ return ((unsigned)UBRR0H << 8) | UBRR0L; }
unsigned test_flow(void){ return net.serial.ready; }
unsigned test_stopped(void){ return !UCSR0B && !(PORTA & _BV(PA7)) && !(DDRA & _BV(PA7)); }
unsigned test_view_delay(void){ return net.view.delay; }
unsigned test_view_count(void){ return net.view.count; }
unsigned test_view_input(unsigned n){ return net.view.inputs[(net.view.head+n)%9]; }
int test_view_turn(unsigned n){ return net.view.turns[(net.view.head+n)%9]; }

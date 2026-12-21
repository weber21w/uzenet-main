#include <avr/io.h>
#define GAUNTLET_UZENET 1
#include "../audio/uart_rx.inc"
.text
.global test_receive
.type test_receive,@function
/* Test only: use the same producer indexing and four-cycle hook as scanout. */
test_receive:
    lds r30,link_rx_head
    andi r30,31
    ldi r31,0
    subi r30,lo8(-(link_rx))
    sbci r31,hi8(-(link_rx))
    st Z,r24
    GAUNTLET_UART_ADVANCE r30
    sts link_rx_head,r30
    ret
.size test_receive,.-test_receive

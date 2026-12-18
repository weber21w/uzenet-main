"""Execute the C paired-page consumer: odd bytes, wrap, capacity and ordering."""
import ctypes as C
from collections import deque
from pathlib import Path
import random,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as directory:
    tmp=Path(directory);(tmp/'avr').mkdir()
    (tmp/'avr/io.h').write_text('''#include <stdint.h>
extern volatile uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L;
#define _BV(x) (1u<<(x))
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
''')
    (tmp/'stub.c').write_text('''#include <stdint.h>
#include "uart.h"
volatile uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L;
void push(uint8_t b){
 uint8_t h=uos_uart_head,half=uos_uart_half,next;
 uos_uart_rx[(uint16_t)half*256+h]=b;uos_uart_half=half^1u;
 if(half){next=(uint8_t)(h+1u);if(next==uos_uart_tail)uos_uart_faults|=1;else uos_uart_head=next;}
}
''')
    lib=tmp/'uart.so'
    subprocess.run(['gcc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror',
        '-DF_CPU=28636360UL','-I'+str(tmp),'-I'+str(root/'remote'),str(root/'remote/uart.c'),str(tmp/'stub.c'),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib));dll.UosUartAvailable.restype=C.c_uint16
    dll.UosUartRead.argtypes=[C.POINTER(C.c_uint8)];dll.UosUartRead.restype=C.c_uint8
    dll.push.argtypes=[C.c_uint8]
    dll.UosUartInit(9600);value=C.c_uint8()
    for b in (0x38,0,0xff,0x36):
        dll.push(b);assert dll.UosUartAvailable()==1
        assert dll.UosUartRead(C.byref(value)) and value.value==b
        assert dll.UosUartAvailable()==0
    rng=random.Random(772);expected=deque()
    for _ in range(40000):
        if rng.randrange(2) and len(expected)<480:
            b=rng.randrange(256);dll.push(b);expected.append(b)
        else:
            for _ in range(rng.randrange(1,14)):
                result=dll.UosUartRead(C.byref(value))
                assert bool(result)==bool(expected)
                if expected:assert value.value==expected.popleft()
        assert dll.UosUartAvailable()==len(expected)
    while expected:
        assert dll.UosUartRead(C.byref(value)) and value.value==expected.popleft()
    assert C.c_uint8.in_dll(dll,'uos_uart_faults').value==0
    dll.UosUartInit(223722)
    for i in range(511):dll.push(i&255)
    assert dll.UosUartAvailable()==511
    for i in range(511):assert dll.UosUartRead(C.byref(value)) and value.value==(i&255)
    assert dll.UosUartAvailable()==0
print('PASS: actual C 512-byte paired UART ring, immediate odd bytes, 40,000 mixed actions, index wrap and 511-byte capacity')

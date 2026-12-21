#!/usr/bin/env python3
"""Two production clients + real UART-v4 ESP endpoints, with bounded UARTs.

Run with Python/gcc under Linux/WSL. The AT modem/pins and peer packet delivery
are modeled; the framing, retry, delay, barrier and endpoint code are real.
No hardware, credentials or live server are used.
"""
from pathlib import Path
import os

ROOT = Path(__file__).resolve().parents[1]
FIRMWARE = Path(os.environ.get('UZENET_FIRMWARE', ROOT.parents[2] / 'uzenet-master/custom-firmware'))
SFA = ROOT.parent / 'SFA2'


def write_stubs(tmp):
    (tmp / 'avr').mkdir()
    (tmp / 'avr/io.h').write_text('''#include <stdint.h>
#define _BV(x) (1U<<(x))
enum { PA6=6,PA7=7,PD3=3,U2X0=1,TXC0=6,RXEN0=4,TXEN0=3,UCSZ01=2,UCSZ00=1 };
extern uint8_t DDRA,PORTA,DDRD,PORTD,UBRR0H,UBRR0L,UCSR0A,UCSR0B,UCSR0C;
''')
    (tmp / 'avr/pgmspace.h').write_text('''#define PROGMEM
#define PSTR(s) (s)
#define pgm_read_byte(p) (*(const unsigned char *)(p))
#define memcpy_P memcpy
''')
    (tmp / 'uzebox.h').write_text('''#include <stdint.h>
#include <stdbool.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16; typedef int16_t s16;
void InitUartRxBuffer(void); void InitUartTxBuffer(void);
u8 UartUnreadCount(void); bool IsUartTxBufferEmpty(void);
s8 UartSendChar(u8); s16 UartReadChar(void); u16 GetVsyncCounter(void);
''')


def record(kind, payload):
    data = bytes([kind]) + bytes(payload)
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ (7 if crc & 128 else 0)) & 255
    return bytes([126]) + b''.join(bytes([125, b ^ 32]) if b in (125, 126) else bytes([b])
                                 for b in data + bytes([crc])) + bytes([126])


def main():
    # Keep the historical test entry point on the production drop-in profile.
    from test_uzenet_latejoin import main as check_late_join
    check_late_join()


if __name__ == '__main__': main()

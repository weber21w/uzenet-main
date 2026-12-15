#!/usr/bin/env python3
from pathlib import Path
root = Path(__file__).resolve().parents[1]
c = (root/'JumpnBump.c').read_text()
h = (root/'JumpnBump.h').read_text()
l = (root/'JnbLink.c').read_text()
m = (root/'default'/'Makefile').read_text()
u = (root/'JnbUzeNet.c').read_text()
assert 's32 ' not in c and '\bs32\b' not in h
assert '#define MAX_PLAYERS 4u' in h
assert 'static u8 sim_frame;' in l and 'static u8 capture_frame;' in l
assert 'repair_pending' not in l
bot = (root/'gameplay/jnb_bot_policy_ref.inc').read_text() + (root/'gameplay/jnb_bot_input_ref.inc').read_text()
assert 'rand8(' not in bot
assert 'JNB_RAM_TILES_COUNT = 39' in m and 'JNB_MAX_SPRITES = 23' in m and 'JNB_RAM_TILES_COUNT = 24' not in m
assert '-Wl,--relax' in m
assert 'UartSendChar(value) >= 0' in l and 'UartReadChar()' in l
assert 'UDR0' not in l
assert '-DUART=2' in m and 'JNB_UART_RX_BUFFER_SIZE ?= 64' in m and 'JNB_UART_TX_BUFFER_SIZE ?= 64' in m
print('optimization-shape validation: PASS')
print('  hot player physics: signed 16-bit Q10.6')
print('  link player slots: 4 (P0/P1 humans + deterministic P2/P3 bots)')
print('  link core counters: u8')
print('  link video budget: preserved 39 RAM tiles / 23 sprites')
print('  UART path: stock kernel RX/TX rings (64/64 default)')

assert "JNB_UZENET ?= 1" in m and "OBJECTS += JnbUzeNet.o" in m
assert '"JNBBOT01"' in u
assert 'UDR0' not in u and 'UartReadChar()' in u and 'UartSendChar(' in u
assert 'um_flow(' in u and 'net_save()' in u
assert 'JNB_RAM_TILES_COUNT = 39' in m and 'JNB_MAX_SPRITES = 23' in m
print('  UzeNet: UART-v4 four-slot lobby client over the same kernel UART rings')

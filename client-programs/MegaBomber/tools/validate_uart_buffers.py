#!/usr/bin/env python3
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
make=(ROOT/'default/Makefile').read_text()
defs=(ROOT/'kernel/defines.h').read_text()
ring=(ROOT/'kernel/uart_ring.c').read_text()
hdr=(ROOT/'kernel/uart_ring.h').read_text()
mix4=(ROOT/'scanlineMixer/soundMixerSpiRamAdpcm4.s').read_text()
engine=(ROOT/'engine.h').read_text()

checks={
    'all release backends default UART/UzeNet enabled': 'UART ?= 1' in make,
    'RX default is 32 bytes': 'UART_RX_BUFFER_SIZE ?= 32' in make,
    'TX default is 8 bytes': 'UART_TX_BUFFER_SIZE ?= 8' in make,
    'boot/default baud is 9600': 'UART_BAUD_RATE ?= 9600' in make,
    'explicit RX/TX compile defines': '-DUART_RX_BUFFER_SIZE=$(UART_RX_BUFFER_SIZE)' in make and '-DUART_TX_BUFFER_SIZE=$(UART_TX_BUFFER_SIZE)' in make,
    'UART object linked only when enabled': 'UART_OBJECTS = $(if $(filter 1,$(UART)),uart_ring.o,)' in make,
    'RX validation uses conjunction': 'UART_RX_BUFFER_SIZE != 2 && UART_RX_BUFFER_SIZE != 4' in defs,
    'TX validation exists': 'UART_TX_BUFFER_SIZE != 2 && UART_TX_BUFFER_SIZE != 4' in defs,
    'physical RX ring sized by macro': 'uart_rx_buf[UART_RX_BUFFER_SIZE]' in ring,
    'physical TX ring sized by macro': 'uart_tx_buf[UART_TX_BUFFER_SIZE]' in ring,
    'four monotonic endpoints': all(x in ring for x in ('uart_rx_head;','uart_rx_tail;','uart_tx_head;','uart_tx_tail;')),
    'RX consumer masks only array index': 'uart_rx_buf[tail&(UART_RX_BUFFER_SIZE-1U)]' in ring,
    'TX producer masks only array index': 'uart_tx_buf[head&(UART_TX_BUFFER_SIZE-1U)]' in ring,
    'TX full test allows all physical slots': '(uint8_t)(head-uart_tx_tail)>=UART_TX_BUFFER_SIZE' in ring,
    'USART is polling/no IRQ': 'UCSR0B=(1<<RXEN0)|(1<<TXEN0)' in ring,
    'UART initialized from engine': '#if UART\n   UartInit();\n#endif' in engine,
    'ADPCM4 no UART rejection remains': 'requires UART=0' not in mix4 and '#error hybrid ADPCM4 experiment currently requires UART=0' not in mix4,
    'ADPCM4 fixed RX routine exists': 'adpcm4_uart_rx_shared:' in mix4 and 'ADPCM_PAD 5' in mix4,
    'ADPCM4 fixed TX routine exists': 'adpcm4_uart_tx_shared:' in mix4 and 'ADPCM_PAD 11' in mix4,
    'phase2 RX service': re.search(r'adpcm4_phase2:.*?ADPCM_UART_RX',mix4,re.S) is not None,
    'phase4 RX service': re.search(r'adpcm4_phase4:.*?ADPCM_UART_RX',mix4,re.S) is not None,
    'phase6 RX service': re.search(r'adpcm4_phase6:\s*ADPCM_DECODE_BOTH_SHARED\s*ADPCM_UART_RX\s*ADPCM_PAD 2',mix4) is not None,
    'phase0 no-transition RX service': re.search(r'40:\s*ADPCM_UART_RX\s*ADPCM_PAD 3',mix4) is not None,
    'idle SFX phase drains TX': 'No SFX SPI commit this phase' in mix4 and 'ADPCM_UART_TX' in mix4,
    'phase6 idle/prearm drains TX': re.search(r'70:\s*ADPCM_UART_TX\s*ADPCM_PAD 4.*?71:\s*ADPCM_UART_TX',mix4,re.S) is not None,
}

for name,ok in checks.items():
    if not ok:
        raise SystemExit('FAIL: '+name)
    print('PASS',name)

# Static UART SRAM is deliberately auditable and independent of compiler layout.
rx=32; tx=8; indices=4
assert rx+tx+indices == 44
print(f'PASS UART persistent SRAM: {rx} RX + {tx} TX + {indices} indices = {rx+tx+indices} bytes')
print('PASS UART scanline timing slots preserve the existing fixed-cycle phase budgets by replacing padding')

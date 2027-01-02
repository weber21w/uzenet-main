#!/usr/bin/env python3
from pathlib import Path

root = Path(__file__).resolve().parents[1]
source = (root / 'UzenetRadio.c').read_text()
config = (root / 'radio_config.h').read_text()
client = (root / 'uzenet_boot_client.c').read_text() + (root / 'uzenet_boot_client.h').read_text()

for needle, why in {
    'AT+CIPSTART=': 'preferred-host SSL connect belongs to ESP autolink',
    'AT+CIPMUX=1': 'UzeNet autolink uses the single CIPMUX=0 pipe',
    'AT+CIPSSLCCONF': 'TLS configuration belongs to UNTOOL/autolink',
    'AT+UART_DEF': 'persistent baud belongs exclusively to UNTOOL',
    'UZENET_RADIO_DEVICE_CODE': 'device identity now comes from the TLS client certificate',
    'UZENET_RADIO_ROOM_HOST': 'preferred host now lives in the ESP',
}.items():
    if needle in source or needle in config or needle in client:
        raise SystemExit(f'forbidden bootstrap path {needle}: {why}')

if 'AT+CIPSEND=4,' in source:
    raise SystemExit('Radio still contains CIPMUX=1/link-id send framing')
if 'AT+CIPSEND=' in source or 'ur_esp_ipd_parser_feed' in source:
    raise SystemExit('Radio must use raw saved TLS passthrough, not command-mode framing')
if 'AT+UART_CUR=' in client:
    raise SystemExit('Radio client must use binary PA7 UN_SET_BAUD, not legacy AT+UART_CUR=')
if 'UzenetBootSetCurrentBaud' not in client or 'UN_SET_BAUD' not in client:
    raise SystemExit('high-bandwidth live-baud helper is missing')

print('PASS: Radio has no AVR host/device/TLS/persistent-baud bootstrap path')

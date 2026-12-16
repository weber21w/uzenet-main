#!/usr/bin/env python3
from pathlib import Path

root=Path(__file__).resolve().parents[2]
files=[root/'uzenet_boot_client.c', root/'uzenet_boot_client.h']
forbidden={
    'UART_DEF': 'persistent baud belongs to ESPSETUP',
    'CIPSTART': 'preferred-host/TLS connect belongs to ESP autolink',
    'CIPSSLCCONF': 'TLS setup belongs to ESPSetup/autolink',
    'device_code': 'long-term identity belongs to ESP certificate',
    'EEPROM': 'bootstrap identity/host no longer belongs to games',
}
for path in files:
    text=path.read_text()
    for needle,why in forbidden.items():
        if needle in text:
            raise SystemExit(f'{path.name}: forbidden {needle}: {why}')
print('PASS: game client contains no host/TLS/EEPROM/persistent-baud bootstrap path')

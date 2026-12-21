#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'bootfs.c').read_text()
needle='''MBSD_Release();\n    BootFsSharedSpiIdle();\n\n    if(!spi_banks){\n        spi_probe_attempted=1;\n        spi_banks=SpiRamInitGetSize();'''
if needle not in s:
    raise SystemExit('FAIL: SD is not explicitly released before SPI RAM size probe')
if 'if(SpiRamInit()) spi_banks=2U;' not in s:
    raise SystemExit('FAIL: legacy SPI RAM presence fallback missing')
print('PASS: FAT->SPI RAM handoff explicitly deselects SD and has diagnostic presence fallback')

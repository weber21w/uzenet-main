#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
info=(r/'gameinfo.properties').read_text()
mk=(r/'default/Makefile').read_text()
main=(r/'RcProAm.c').read_text()
boot=(r/'audio/m18_bootfs.c').read_text()
checks={
    'UZE metadata matches MegaBomber 4 MiB profile': 'spiram=64' in info,
    'runtime 4 MiB probe remains 64 x 64K banks': 'M18_SPI_RAM_BANKS_REQUIRED ?= 64' in mk,
    'runtime still uses destructive size probe after FAT': 'spi_banks=SpiRamInitGetSize();' in boot,
    'demo stores true angle8 values': ('uint8_t car_angle8[TEST_CAR_COUNT]={0u,64u,128u,192u};' in main or 'uint8_t car_angle8[TEST_CAR_COUNT]={0u,64u};' in main),
    'orientation is derived from angle8': 'car_angle8[i]>>2' in main,
    'angle8 wraps continuously while cars move': 'car_angle8[i]=(uint8_t)(car_angle8[i]+2u);' in main,
}
bad=False
for k,v in checks.items():
    print(('PASS' if v else 'FAIL'),k)
    bad |= not v
raise SystemExit(1 if bad else 0)

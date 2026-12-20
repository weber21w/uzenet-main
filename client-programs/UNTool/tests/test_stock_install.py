#!/usr/bin/env python3
"""Restore Espressif FW writes Espressif's exact vendor layout for each flash size.

Runs the real esp_stock.c and esp_stub.c against the built UN_TOOL.UZE with a
simulated ESP ROM loader, then compares the whole flash with the layout from
third_party/espressif-nonos-at/README.md built independently here.
"""
import subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
STOCK = ROOT / 'third_party/espressif-nonos-at'
uze = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'default/UN_TOOL.UZE'


def expected(size):
    one_m = size == 1 << 20
    image = bytearray(b'\xff' * size)
    boot = bytearray((STOCK / 'boot_v1.7.bin').read_bytes())
    boot[2] = 2                                  # DIO
    boot[3] = 0x20 if one_m else 0x50            # 40 MHz; 1 MiB or 2 MiB-C1 (map 5)
    user1 = (STOCK / ('user1.1024.new.2.bin' if one_m else 'user1.2048.new.5.bin')).read_bytes()
    init = (STOCK / 'esp_init_data_default_v08.bin').read_bytes()
    image[0:len(boot)] = boot
    image[0x1000:0x1000 + len(user1)] = user1
    at = 0xFC000 if one_m else 0x1FC000
    image[at:at + len(init)] = init
    return bytes(image)


with tempfile.TemporaryDirectory(prefix='untool-stock-') as directory:
    work = Path(directory)
    binary = work / 'stock'
    subprocess.run(['cc', '-std=gnu99', '-Wall', '-Wextra', '-Werror', '-ffunction-sections', '-fsanitize=address,undefined', '-DSCREEN_TILES_V=24',
                    '-I' + str(ROOT / 'tests/fake'), '-I' + str(ROOT), str(ROOT / 'tests/stock_install_test.c'),
                    str(ROOT / 'esp_stock.c'), str(ROOT / 'esp_stub.c'), str(ROOT / 'esp_validate.c'),
                    '-Wl,--gc-sections', '-o', str(binary)], check=True)
    for jedec, size in (('1440ef', 1 << 20), ('1540ef', 2 << 20), ('1640ef', 4 << 20)):
        out = work / f'{jedec}.bin'
        subprocess.run([str(binary), str(uze), jedec, str(out), 'none'], check=True)
        assert out.read_bytes() == expected(size), f'flash layout differs for {jedec}'
    for fault in ('crc', 'erase', 'write'):
        subprocess.run([str(binary), str(uze), '1640ef', str(work / 'fault.bin'), fault], check=True)
    # 512 KiB and 8 MiB modules are refused before anything is erased.
    for jedec in ('1340ef', '1740ef'):
        out = work / 'refused.bin'
        result = subprocess.run([str(binary), str(uze), jedec, str(out), 'none'], capture_output=True)
        assert result.returncode != 0  # the harness asserts SUCCESS; refusal aborts
print('PASS: Espressif NonOS AT 1.7.5 vendor layout for 1/2/4 MiB from the real bundle, whole-chip erase, '
      '1 MiB patch, boot header, CRC/erase/write failures and unsupported sizes')

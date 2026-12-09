"""Exercise actual bridge and direct comparison callbacks, native and sanitized."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sha = ROOT / 'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
sources = ['src/un_' + name + '.c' for name in (
    'wire', 'session', 'boot_stream', 'relay', 'client', 'direct', 'pace',
    'oob', 'game', 'endpoint', 'services', 'scores')]
with tempfile.TemporaryDirectory(prefix='un-uart-direct-') as directory:
    for sanitize in (False, True):
        for direct in (False, True):
            exe = Path(directory) / ('direct' if direct else 'bridge')
            flags = ['-O1', '-g', '-fsanitize=address,undefined',
                     '-fno-omit-frame-pointer', '-no-pie'] if sanitize else ['-Os']
            if direct:
                flags += ['-DCONFIG_UN_UART_DIRECT=1']
            subprocess.run([
                'cc', '-std=c99', '-Wall', '-Wextra', '-Werror', *flags,
                '-Iinclude', '-Itests', '-Itests/stubs', '-I' + str(sha / 'include'),
                '-DMBEDTLS_CONFIG_FILE="mac_mbedtls_config.h"', '-pthread',
                *sources, str(sha / 'library/sha256.c'),
                str(sha / 'library/platform_util.c'), 'tests/test_boot_bridge.c',
                '-lcrypto', '-o', str(exe)], cwd=ROOT, check=True)
            subprocess.run([str(exe)], cwd=ROOT, check=True, timeout=30,
                           env={**os.environ, 'ASAN_OPTIONS': 'detect_leaks=1',
                                'UBSAN_OPTIONS': 'halt_on_error=1'})
print('PASS: bridge and direct callbacks, native/ASan/UBSan')

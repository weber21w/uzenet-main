"""Test the exact heap-free backend against pinned Mbed TLS and OpenSSL."""
from pathlib import Path
import os
import subprocess

ROOT=Path(__file__).resolve().parents[1]
LIB=ROOT/'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
OUT=ROOT/'build/mac-tests'
OUT.mkdir(exist_ok=True)
for sanitize in (False,True):
    exe=OUT/('mac-asan' if sanitize else 'mac')
    cmd=[os.environ.get('CC','cc'),'-std=c99','-Os','-g','-Wall','-Wextra','-Werror',
        '-I'+str(ROOT/'include'),'-I'+str(ROOT/'tests'),'-I'+str(LIB/'include'),
        '-DMBEDTLS_CONFIG_FILE="mac_mbedtls_config.h"',str(ROOT/'tests/test_mac_sha256.c')]
    cmd += [str(LIB/'library'/name) for name in ('md.c','sha256.c','platform_util.c')]
    cmd += ['-Wl,--wrap='+symbol for symbol in ('calloc','free','mbedtls_sha256_starts','mbedtls_sha256_update','mbedtls_sha256_finish')]
    if sanitize:cmd += ['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
    cmd += ['-lcrypto','-o',str(exe)]
    subprocess.run(cmd,check=True)
    subprocess.run([str(exe)],check=True)
    bench=OUT/('bench-asan' if sanitize else 'bench')
    command=[os.environ.get('CC','cc'),'-std=c99','-Os','-g','-Wall','-Wextra','-Werror',
             '-I'+str(ROOT/'include'),str(ROOT/'tests/test_mac_bench.c'),'-o',str(bench)]
    if sanitize:command += ['-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie']
    subprocess.run(command,check=True)
    subprocess.run([str(bench)],check=True)
    print('PASS:', 'ASan/UBSan' if sanitize else 'native',flush=True)

"""Run the full relay/BL6 bridge with lazy client storage and memory checks."""
from pathlib import Path
import os,subprocess,tempfile

root=Path(__file__).resolve().parents[1]
sha=root/'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
sources=['src/un_'+name+'.c' for name in ('wire','session','boot_stream','relay','client',
    'direct','pace','oob','game','endpoint','services','scores')]
with tempfile.TemporaryDirectory(prefix='un-lazy-client-') as directory:
    for sanitize in (False,True):
        flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else ['-Os']
        for name in ('lazy_client','boot_bridge'):
            exe=Path(directory)/name
            subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',*flags,
                '-DCONFIG_UN_LAZY_CLIENT=1','-Iinclude','-Itests','-Itests/stubs','-I'+str(sha/'include'),
                '-DMBEDTLS_CONFIG_FILE="mac_mbedtls_config.h"','-pthread',*sources,
                str(sha/'library/sha256.c'),str(sha/'library/platform_util.c'),
                'tests/test_'+name+'.c','-lcrypto','-o',str(exe)],cwd=root,check=True)
            subprocess.run([str(exe)],cwd=root,check=True,timeout=40,
                env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})
print('PASS: on-demand client lifetime plus complete relay/BL6 bridge, native/ASan/UBSan')

"""Focused hardware diagnostics regressions in a private native filesystem tree."""
from pathlib import Path
import shutil, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
sha_lib=root/'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
with tempfile.TemporaryDirectory(prefix='un-diagnostics-') as directory:
    work=Path(directory)
    for name in ('include','src','firmware','tests'):
        shutil.copytree(root/name,work/name)
    core=['src/un_wire.c','src/un_session.c']
    backend=['src/un_'+n+'.c' for n in ('relay','client','direct','pace','oob','game','endpoint','services','scores')]
    for sanitize in (False,True):
        flags=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie'] if sanitize else ['-Os']
        for name,sources in [('rx_filter',['src/un_rx_filter.c']),('radio_pace',[]),('stream_record',[]),('runtime_trace',[]),('failure_record',[]),('diagnostics',core),('faults',[]),('network_policy',[]),('beacon_policy',[]),('startup_trace',[]),('net_bridge',core+backend)]:
            target=work/name
            command=['cc','-std=gnu99','-Wall','-Wextra','-Werror',*flags,'-DUN_WIRE_DIAGNOSTICS=1',
                     '-Iinclude','-Itests/stubs','-pthread',*sources,'tests/test_'+name+'.c','-lcrypto','-o',str(target)]
            if name=='net_bridge':
                command += ['-Itests','-I'+str(sha_lib/'include'),'-DMBEDTLS_CONFIG_FILE=\"mac_mbedtls_config.h\"',str(sha_lib/'library/sha256.c'),str(sha_lib/'library/platform_util.c')]
            subprocess.run(command,cwd=work,check=True)
            subprocess.run([str(target)],cwd=work,check=True)

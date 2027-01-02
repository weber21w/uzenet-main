"""ASan/UBSan on portable game/UDP code. No ESP hardware emulation."""
from pathlib import Path
import subprocess, os
root=Path(__file__).resolve().parents[1]
sha_lib=root/'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
# Bridge tests include the real heap-free ESP8266 MAC path, like check.py.
sha_flags=['-Itests','-I'+str(sha_lib/'include'),'-DMBEDTLS_CONFIG_FILE="mac_mbedtls_config.h"',
           str(sha_lib/'library/sha256.c'),str(sha_lib/'library/platform_util.c')]
boot_output=root/'build'/'sanitize_boot_stream'
subprocess.run(['cc','-std=c99','-O1','-g','-Wall','-Wextra','-Werror',
    '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-Iinclude',
    'src/un_boot_stream.c','tests/test_boot_stream.c','-o',str(boot_output)],cwd=root,check=True)
subprocess.run([str(boot_output)],cwd=root,check=True,
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})
bridge_output=root/'build'/'sanitize_boot_bridge'
subprocess.run(['cc','-std=c99','-O1','-g','-Wall','-Wextra','-Werror',
    '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-Iinclude',
    *['src/'+name+'.c' for name in ('un_wire','un_session','un_boot_stream','un_relay',
      'un_client','un_direct','un_pace','un_oob','un_game','un_endpoint','un_services','un_scores')],
    '-Itests/stubs','-pthread',*sha_flags,'tests/test_boot_bridge.c','-lcrypto','-o',str(bridge_output)],cwd=root,check=True)
subprocess.run([str(bridge_output)],cwd=root,check=True,
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})
runtime_output=root/'build'/'sanitize_runtime_bridge'
subprocess.run(['cc','-std=c99','-O1','-g','-Wall','-Wextra','-Werror',
    '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-Iinclude',
    *['src/'+name+'.c' for name in ('un_wire','un_session','un_boot_stream','un_relay',
      'un_client','un_direct','un_pace','un_oob','un_game','un_endpoint','un_services','un_scores')],
    '-Itests/stubs','-pthread',*sha_flags,'tests/test_runtime_bridge.c','-lcrypto','-o',str(runtime_output)],cwd=root,check=True)
subprocess.run([str(runtime_output)],cwd=root,check=True,
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})
combined_output=root/'build'/'sanitize_net_boot_bridge'
subprocess.run(['cc','-std=c99','-O1','-g','-Wall','-Wextra','-Werror',
    '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-Iinclude',
    *['src/'+name+'.c' for name in ('un_wire','un_session','un_boot_stream','un_relay',
      'un_client','un_direct','un_pace','un_oob','un_game','un_endpoint','un_services','un_scores')],
    '-Itests/stubs','-pthread',*sha_flags,'tests/test_net_boot_bridge.c','-lcrypto','-o',str(combined_output)],cwd=root,check=True)
subprocess.run([str(combined_output)],cwd=root,check=True,
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})
common=['cc','-std=c99','-O1','-g','-Wall','-Wextra','-Werror',
        '-fsanitize=address,undefined','-fno-omit-frame-pointer','-no-pie','-Iinclude',
        'src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','tests/relay_crypto.c']
for name in ('game','redundancy','direct','pace','oob','snapshot_stream','stream_extensions'):
    output=root/'build'/('sanitize_'+name)
    extra=['src/un_wire.c','src/un_game.c'] if name in ('game','pace','oob','snapshot_stream','stream_extensions') else []
    if name in ('snapshot_stream','stream_extensions'):extra+=['src/un_endpoint.c','src/un_services.c']
    subprocess.run(common+extra+['tests/test_'+name+'.c','-lcrypto','-o',str(output)],cwd=root,check=True)
    subprocess.run([str(output)],cwd=root,check=True,
        env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})
# Two clients and the Room over slow, lossy links.
output=root/'build'/'sanitize_slow_link'
subprocess.run(common+['src/un_services.c','src/un_room_core.c','tests/test_slow_link.c','-lcrypto','-o',str(output)],cwd=root,check=True)
subprocess.run([str(output)],cwd=root,check=True,
    env={**os.environ,'ASAN_OPTIONS':'detect_leaks=1','UBSAN_OPTIONS':'halt_on_error=1'})

"""Run host wire tests and measure the isolated AVR wire codec, not a net client."""
import json, os, pathlib, subprocess, sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
OUT=ROOT/'build'
OUT.mkdir(exist_ok=True)
def run(*args):
    try:
        return subprocess.check_output(list(map(str,args)),cwd=ROOT,text=True,stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:
        print(e.output)
        raise
cc=os.environ.get('CC','cc')
sha_lib=ROOT/'upstream/esp-at/esp-idf/components/mbedtls/mbedtls_v3/mbedtls'
sha_flags=['-Itests','-I'+str(sha_lib/'include'),'-DMBEDTLS_CONFIG_FILE=\"mac_mbedtls_config.h\"',sha_lib/'library/sha256.c',sha_lib/'library/platform_util.c']
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_boot_stream.c',
    'tests/test_boot_stream.c','-o',OUT/'test_boot_stream')
print(run(OUT/'test_boot_stream').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_boot_pace.c',
    'tests/test_boot_pace.c','-o',OUT/'test_boot_pace')
print(run(OUT/'test_boot_pace').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','tests/test_room_rate.c','-o',OUT/'test_room_rate')
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','tests/test_beacon_trace.c','-o',OUT/'test_beacon_trace')
print(run(OUT/'test_room_rate').strip())
print(run(OUT/'test_beacon_trace').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_relay.c',
    'tests/relay_crypto.c','tests/test_relay.c','-lcrypto','-o',OUT/'test_relay')
print(run(OUT/'test_relay').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c',
    'tests/relay_crypto.c','tests/test_direct.c','-lcrypto','-o',OUT/'test_direct')
print(run(OUT/'test_direct').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c',
    'tests/relay_crypto.c','tests/test_peer_replacement.c','-lcrypto','-o',OUT/'test_peer_replacement')
print(run(OUT/'test_peer_replacement').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c',
    'tests/relay_crypto.c','tests/test_redundancy.c','-lcrypto','-o',OUT/'test_redundancy')
print(run(OUT/'test_redundancy').strip())
common=['-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_wire.c']
run(cc,*common,'src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c',
    'tests/relay_crypto.c','tests/test_game.c','-lcrypto','-o',OUT/'test_game')
print(run(OUT/'test_game').strip())
run(cc,*common,'src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c',
    'tests/relay_crypto.c','tests/test_pace.c','-lcrypto','-o',OUT/'test_pace')
print(run(OUT/'test_pace').strip())
run(cc,*common,'src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c',
    'tests/relay_crypto.c','tests/test_oob.c','-lcrypto','-o',OUT/'test_oob')
print(run(OUT/'test_oob').strip())
run(cc,*common,'src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c',
    'tests/relay_crypto.c','tests/test_snapshot_stream.c','-lcrypto','-o',OUT/'test_snapshot_stream')
print(run(OUT/'test_snapshot_stream').strip())
run(cc,*common,'src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c',
    'tests/relay_crypto.c','tests/test_stream_extensions.c','-lcrypto','-o',OUT/'test_stream_extensions')
print(run(OUT/'test_stream_extensions').strip())
run(cc,*common,'tests/test_wire.c','-o',OUT/'test_wire')
print(run(OUT/'test_wire').strip())
run(cc,*common,'src/un_session.c','tests/test_saved_link.c','-o',OUT/'test_saved_link')
print(run(OUT/'test_saved_link').strip())
run(cc,*common,'src/un_session.c','tests/test_session.c','-o',OUT/'test_session')
print(run(OUT/'test_session').strip())
run(cc,*common,'src/un_session.c','-Itests/stubs','-pthread','tests/test_bridge.c','-o',OUT/'test_bridge')
print(run(OUT/'test_bridge').strip())
run(cc,*common,'src/un_session.c','-Itests/stubs','-pthread','tests/test_pa7_flow.c','-o',OUT/'test_pa7_flow')
print(run(OUT/'test_pa7_flow').strip())
run(cc,*common,'src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_net_bridge.c','-lcrypto','-o',OUT/'test_net_bridge')
print(run(OUT/'test_net_bridge').strip())
run(cc,*common,'src/un_boot_stream.c','src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_net_boot_bridge.c','-lcrypto','-o',OUT/'test_net_boot_bridge')
print('BL6 enabled: '+run(OUT/'test_net_boot_bridge').strip())
run(cc,*common,'src/un_boot_stream.c','src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_boot_bridge.c','-lcrypto','-o',OUT/'test_boot_bridge')
print(run(OUT/'test_boot_bridge').strip())
run(cc,*common,'src/un_boot_stream.c','src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_lazy_client.c','-lcrypto','-o',OUT/'test_lazy_client')
print(run(OUT/'test_lazy_client').strip())
run(cc,*common,'src/un_boot_stream.c','src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-DCONFIG_UN_UART_DIRECT=1','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_boot_bridge.c','-lcrypto','-o',OUT/'test_uart_direct')
print(run(OUT/'test_uart_direct').strip())
run(cc,*common,'src/un_boot_stream.c','src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-DCONFIG_UN_RADIO_PACING=1','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_boot_bridge.c','-lcrypto','-o',OUT/'test_radio_boot_bridge')
print('Radio pacing: '+run(OUT/'test_radio_boot_bridge').strip())
run(cc,*common,'src/un_boot_stream.c','src/un_session.c','src/un_relay.c','src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c','src/un_endpoint.c','src/un_services.c','src/un_scores.c','-Itests/stubs','-pthread',
    *sha_flags,'tests/test_runtime_bridge.c','-lcrypto','-o',OUT/'test_runtime_bridge')
print('RTC hooks enabled: '+run(OUT/'test_runtime_bridge').strip())
run('avr-gcc','-mmcu=atmega644','-Os','-Wall','-Wextra','-Werror',
    'tests/avr_pa7_probe.c','-o',OUT/'avr_pa7_probe.elf')
print('PASS: PA7 READY/PAUSE/input helpers compile for ATmega644')
run('avr-gcc','-mmcu=atmega644',*common,'-flto','-ffunction-sections','-fdata-sections',
    '-Wl,--gc-sections','tests/avr_probe.c','-o',OUT/'avr_probe.elf')
size=run('avr-size',OUT/'avr_probe.elf')
print(size.strip())
text,data,bss=map(int,size.splitlines()[-1].split()[:3])
report={'scope':'isolated UART codec plus synthetic main/sink; NOT a complete client',
        'compiler':run('avr-gcc','--version').splitlines()[0],
        'flash_bytes':text+data,'static_sram_bytes':data+bss,
        'parser_bytes':28,'stack':'not measured',
        'excludes':['UART hardware/ISR/rings','AT entry and exit','session protocol',
                    'flow control','input history','game rollback','ESP networking'],
        'input_wire_bytes_unescaped':9,'input_wire_bytes_worst_case':16}
(OUT/'size.json').write_text(json.dumps(report,indent=2)+'\n')
run('avr-gcc','-mmcu=atmega644',*common,'-Itests/reference/v3','-flto','-ffunction-sections','-fdata-sections',
    '-Wl,--gc-sections','tests/avr_game_probe.c','-o',OUT/'avr_game_probe.elf')
size=run('avr-size',OUT/'avr_game_probe.elf');print(size.strip())
text,data,bss=map(int,size.splitlines()[-1].split()[:3])
(OUT/'game-client-size.json').write_text(json.dumps({
    'scope':'codec + PLAY/TICK/CREDIT/LINK helpers + synthetic main/sink; not a full game client',
    'compiler':report['compiler'],'flash_bytes':text+data,'static_sram_bytes':data+bss,
    'parser_bytes':28,'helper_static_sram_bytes':0,'stack':'not measured',
    'excludes':['UART hardware/ISR/rings','handshake/setup state machine','retry bookkeeping','input history','rollback'],
    'sfa2_tick_request_unescaped_bytes':9,'sfa2_tick_reply_unescaped_bytes':10,
    'sfa2_tick_roundtrip_worst_encoded_bytes':32},indent=2)+'\n')
run('avr-gcc','-mmcu=atmega644',*common,'-Itests/reference/v3','-DUN_OOB_PROBE','-flto','-ffunction-sections','-fdata-sections',
    '-Wl,--gc-sections','tests/avr_game_probe.c','-o',OUT/'avr_oob_probe.elf')
size=run('avr-size',OUT/'avr_oob_probe.elf');print(size.strip())
oob_text,oob_data,oob_bss=map(int,size.splitlines()[-1].split()[:3])
(OUT/'oob-client-size.json').write_text(json.dumps(dict(
    scope='same synthetic gameplay probe plus all OOB helpers; not a complete AVR chat client',
    flash_bytes=oob_text+oob_data,static_sram_bytes=oob_data+oob_bss,
    delta_flash_bytes=oob_text+oob_data-text-data,helper_static_sram_bytes=0,
    synthetic_caller_extra_id_bytes=6,parser_bytes=28,stack='not measured',
    excludes=['UART driver/rings','text display','keyboard handling','whole-message storage','retry/session state']),indent=2)+'\n')

print(run(sys.executable, ROOT/'tools/check_diagnostics.py').strip())

run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_scores.c','tests/test_scores.c','-o',OUT/'test_scores')
print(run(OUT/'test_scores').strip())

run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/uzenet_coproc.c','src/uzenet_coproc_cpu.c',
    'tests/test_coproc.c','-o',OUT/'test_coproc')
print(run(OUT/'test_coproc').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/uzenet_coproc.c','src/uzenet_coproc_cpu.c',
    'tests/test_coproc_mesh.c','-o',OUT/'test_coproc_mesh')
print(run(OUT/'test_coproc_mesh').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-DCOPROC_MODEL_CYCLES=1','-Iinclude',
    'src/uzenet_coproc.c','src/uzenet_coproc_cpu.c','tests/test_coproc_3d.c','-o',OUT/'test_coproc_3d')
print(run(OUT/'test_coproc_3d').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-DCONFIG_ESPTOOLPY_FLASHSIZE_1MB=1','-Iinclude',
    'src/uzenet_coproc.c','src/uzenet_coproc_cpu.c','tests/test_coproc_3d.c','-o',OUT/'test_coproc_3d_1m')
print(run(OUT/'test_coproc_3d_1m').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/uzenet_coproc.c','src/uzenet_coproc_cpu.c',
    'tests/test_coproc_run4.c','-o',OUT/'test_coproc_run4')
print(run(OUT/'test_coproc_run4').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/uzenet_coproc.c','src/uzenet_coproc_cpu.c',
    'tests/test_coproc_ext.c','-lm','-o',OUT/'test_coproc_ext')
print(run(OUT/'test_coproc_ext').strip())
print('vmcc: ' + run(sys.executable, ROOT/'tools/vmcc/tests/run_tests.py').strip().splitlines()[-1])
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/uzenet_coproc.c','src/uzenet_coproc_cpu.c',
    'tests/test_coproc_client.c','-o',OUT/'test_coproc_client')
print(run(OUT/'test_coproc_client').strip())
run('avr-gcc','-std=c99','-mmcu=atmega644','-Os','-Wall','-Wextra','-Werror','-flto','-ffunction-sections','-fdata-sections',
    '-Wl,--gc-sections','tests/avr_coproc_probe.c','-o',OUT/'avr_coproc_probe.elf')
print(run('avr-size',OUT/'avr_coproc_probe.elf').strip())
run('avr-gcc','-std=c99','-mmcu=atmega644','-Os','-Wall','-Wextra','-Werror','-flto','-ffunction-sections','-fdata-sections',
    '-Wl,--gc-sections','tests/avr_coproc_smoke.c','-o',OUT/'avr_coproc_smoke.elf')
print(run('avr-size',OUT/'avr_coproc_smoke.elf').strip())
run('avr-gcc','-std=c99','-mmcu=atmega644','-Os','-Wall','-Wextra','-Werror','-flto','-ffunction-sections','-fdata-sections',
    '-Wl,--gc-sections','tests/avr_run4_smoke.c','-o',OUT/'avr_run4_smoke.elf')
print(run('avr-size',OUT/'avr_run4_smoke.elf').strip())
print('PASS: coprocessor AVR client helpers & smoke ROM compile for ATmega644')

run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_relay.c','src/un_client.c',
    'src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_services.c','src/un_room_core.c',
    'tests/relay_crypto.c','tests/test_room_core.c','-lcrypto','-o',OUT/'test_room_core')
print(run(OUT/'test_room_core').strip())
run(cc,'-std=c99','-O2','-Wall','-Wextra','-Werror','-Iinclude','src/un_relay.c','src/un_client.c',
    'src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_services.c','src/un_room_core.c',
    'tests/relay_crypto.c','tests/test_slow_link.c','-lcrypto','-o',OUT/'test_slow_link')
print(run(OUT/'test_slow_link').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_wire.c','src/un_relay.c',
    'src/un_client.c','src/un_direct.c','src/un_pace.c','src/un_oob.c','src/un_game.c',
    'src/un_endpoint.c','src/un_services.c','src/un_scores.c','src/un_room_core.c',
    'tests/relay_crypto.c','tests/test_lan_room.c','-lcrypto','-o',OUT/'test_lan_room')
print(run(OUT/'test_lan_room').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','tests/test_compact_crypto.c','-o',OUT/'test_compact_crypto')
print(run(OUT/'test_compact_crypto').strip())

run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','src/un_boot6_host.c',
    'tests/test_boot6_host.c','-o',OUT/'test_boot6_host')
print(run(OUT/'test_boot6_host').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-DBL6_COMPACT_ROMS=1','-Iinclude','src/un_boot6_host.c',
    'tests/test_boot6_compact.c','-o',OUT/'test_boot6_compact')
print(run(OUT/'test_boot6_compact').strip())
run(cc,'-std=c99','-Os','-Wall','-Wextra','-Werror','-Iinclude','-Itests/stubs','-pthread',
    'src/un_wire.c','src/un_session.c','src/un_boot6_host.c','tests/test_boot6_bridge.c',
    '-o',OUT/'test_boot6_bridge')
print(run(OUT/'test_boot6_bridge').strip())

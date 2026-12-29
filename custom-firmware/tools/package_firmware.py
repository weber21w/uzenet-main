"""Validate and package the linked pin-only PA7 application, without flashing.

Uses the pinned SDK's partition parser. The development bundle deliberately
contains only the application; factory/NVS/PKI partitions are not copied.
"""
import argparse
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def config_values(path):
    return dict(line.split('=', 1) for line in path.read_text().splitlines()
                if line.startswith('CONFIG_') and '=' in line)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--checkout', type=Path, default=ROOT / 'upstream/esp-at')
    parser.add_argument('--compiler-bin', type=Path,
                        default=Path.home() / 'esp/xtensa-lx106-elf/bin')
    parser.add_argument('--output', type=Path, default=ROOT / 'build/dist/uzebox-pa7')
    parser.add_argument('--report', type=Path, default=ROOT / 'build/package-report.json')
    parser.add_argument('--lan-terminal',action='store_true',help='Explicit matching flag for an isolated LAN terminal candidate')
    services=parser.add_mutually_exclusive_group()
    services.add_argument('--nano',dest='nano',action='store_true',default=True,help='Shared reduced AT services (default)')
    services.add_argument('--full-at-services',dest='nano',action='store_false',help='Require the full general-purpose AT comparison profile')
    parser.add_argument('--allow-mac-bench', action='store_true', help='Permit the separate development-only MAC benchmark package')
    parser.add_argument('--radio-baseline', action='store_true', help='Validate a separate bench package without relay or BL6 service')
    parser.add_argument('--uart-direct', action='store_true', help='Validate the separate direct transparent UART callback comparison')
    parser.add_argument('--lazy-client', action='store_true', help='Validate separate on-demand game-client RAM comparison')
    parser.add_argument('--uart-handoff-fix',action='store_true',help='Require isolated UART handoff ownership comparison')
    parser.add_argument('--packet-flight',action='store_true')
    parser.add_argument('--radio-generator',action='store_true')
    parser.add_argument('--generator-matrix',action='store_true')
    parser.add_argument('--uart-path-trace',action='store_true',help='Require isolated UART/AT/socket trace')
    parser.add_argument('--rx-path-trace',choices=('hold','copy'),help='Require the isolated matching RX ownership trace')
    parser.add_argument('--radio-pacing', action='store_true', help='Require the separate native47 UART pacing comparison')
    parser.add_argument('--network-bench',action='store_true',help='Require an explicitly separate development-only network trial image')
    parser.add_argument('--network-bench-sack',action='store_true',help='Require the explicitly separate SACK experiment')
    parser.add_argument('--network-bench-sack-ht',action='store_true',help='Require the explicit SACK/HT follow-up sequence')
    parser.add_argument('--beacon-inactive-seconds', type=int, choices=range(3,61), default=6,
                        help='Explicit matching flag for a nondefault beacon-timeout package')
    args = parser.parse_args()
    tree = args.checkout.resolve()
    build = tree / 'build'
    sdk = tree / 'esp-idf'
    lock = json.loads((ROOT / 'upstream.lock.json').read_text())
    for repo, key in ((tree, 'commit'), (sdk, 'sdk_commit')):
        revision = subprocess.check_output(
            ['git', '-C', str(repo), 'rev-parse', 'HEAD'], text=True).strip()
        if revision != lock[key]:
            raise SystemExit('Unexpected upstream revision: ' + str(repo))
    config = config_values(tree / 'sdkconfig')
    if args.nano:
        assert args.output.resolve()!=ROOT/'build/dist/uzebox-pa7' and args.report.resolve()!=ROOT/'build/package-report.json', 'Reduced AT packages need separate output paths'
    lan=config.get('CONFIG_UN_LAN_TERMINAL')=='y'
    assert lan==args.lan_terminal,'LAN terminal requires an explicit matching candidate package flag'
    if lan:
        assert args.output.resolve()!=ROOT/'build/dist/uzebox-pa7' and args.report.resolve()!=ROOT/'build/package-report.json','LAN terminal must not replace approved firmware packages'
    handoff_fix=config.get('CONFIG_UN_UART_HANDOFF_FIX')=='y'
    assert handoff_fix==args.uart_handoff_fix,'Handoff guard requires matching packaging flag'
    assert not handoff_fix or args.uart_path_trace,'Handoff guard must retain the trace for qualification'
    uart_trace=config.get('CONFIG_UN_UART_PATH_TRACE')=='y'
    generator=config.get('CONFIG_UN_RADIO_GENERATOR')=='y'
    matrix=config.get('CONFIG_UN_RADIO_GENERATOR_MATRIX')=='y'
    assert matrix==args.generator_matrix and(not matrix or generator),'Generator matrix requires matching isolated generator package flag'
    flight=config.get('CONFIG_UN_PACKET_FLIGHT')=='y'
    assert flight==args.packet_flight and(not flight or generator),'Flight recorder requires matching generator package flag'
    assert generator==args.radio_generator and(not generator or args.uart_path_trace),'Generator requires matching isolated trace package flag'
    assert uart_trace==args.uart_path_trace,'UART path trace requires matching packaging flag'
    assert not uart_trace or args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(),'UART trace cannot replace standard firmware'
    rx_trace=config.get('CONFIG_UN_RX_PATH_TRACE')=='y'
    assert rx_trace==bool(args.rx_path_trace),'RX trace requires its matching packaging flag'
    assert not rx_trace or args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(),'RX trace cannot replace standard firmware'
    if rx_trace:
        assert (config.get('CONFIG_UN_RX_PATH_COPY')=='y')==(args.rx_path_trace=='copy'),'RX trace ownership mode mismatch'
    lazy=config.get('CONFIG_UN_LAZY_CLIENT')=='y'
    assert lazy==args.lazy_client,'Lazy client comparison needs an explicit matching packaging flag'
    if lazy:
        assert args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(),'Lazy client comparison needs separate output'
        assert config.get('CONFIG_UN_RELAY')=='y' and config.get('CONFIG_UN_BOOT_STREAM')=='y','Lazy client comparison must retain both services'
        assert not any(config.get('CONFIG_'+key)=='y' for key in ('UN_UART_DIRECT','UN_RUNTIME_TRACE','UN_RADIO_PACING','UN_NETWORK_BENCH','UN_MAC_BENCH')),'Lazy client comparison must retain ordinary callbacks/diagnostics'
    assert (config.get('CONFIG_UN_UART_DIRECT')=='y')==args.uart_direct, 'Direct UART comparison needs an explicit matching packaging flag'
    if args.uart_direct:
        assert args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(), 'Direct UART comparison cannot replace the standard package'
        assert config.get('CONFIG_UN_BOOT_STREAM')=='y' and config.get('CONFIG_UN_RELAY')=='y', 'Direct UART comparison must retain both backend services'
        assert not any(config.get('CONFIG_'+key)=='y' for key in ('UN_RUNTIME_TRACE','UN_RADIO_PACING','UN_NETWORK_BENCH','UN_MAC_BENCH')), 'Direct UART comparison requires ordinary stream diagnostics and no other experiment'
    assert (config.get('CONFIG_UN_NETWORK_BENCH')=='y')==args.network_bench, 'Network experiment needs an explicit matching packaging flag'
    assert not args.network_bench or args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(), 'Network experiment cannot replace the standard package'
    assert (config.get('CONFIG_UN_NETWORK_BENCH_SACK')=='y')==args.network_bench_sack,'SACK experiment needs its explicit packaging flag'
    assert (config.get('CONFIG_UN_NETWORK_BENCH_SACK_HT')=='y')==args.network_bench_sack_ht,'HT sequence needs its explicit packaging flag'
    assert not args.network_bench_sack or (args.network_bench and config.get('CONFIG_LWIP_TCP_SACK_OUT')=='y'),'SACK experiment is not enabled in linked configuration'
    assert (config.get('CONFIG_UN_RADIO_PACING')=='y')==args.radio_pacing, 'Radio pacing requires a matching explicit packaging flag'
    assert not args.radio_pacing or args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(), 'Radio pacing must use separate output'
    configured_beacon=int(config.get('CONFIG_UN_BEACON_INACTIVE_SECONDS','6'))
    assert configured_beacon==args.beacon_inactive_seconds, 'Beacon comparison configuration needs a matching packaging flag'
    assert configured_beacon==6 or args.output.resolve()!=(ROOT/'build/dist/uzebox-pa7').resolve(), 'Nondefault beacon timeout needs separate output'
    if args.radio_baseline:
        assert args.output.resolve() != (ROOT/'build/dist/uzebox-pa7').resolve(), 'Baseline needs separate output'
        assert config.get('CONFIG_UN_RELAY')!='y' and config.get('CONFIG_UN_BOOT_STREAM')!='y', 'Baseline must omit both unused services'
        assert config.get('CONFIG_UN_LOW_LATENCY')=='y' and config.get('CONFIG_UN_RUNTIME_TRACE')=='y', 'Baseline needs the same awake policy and diagnostics'
    bench=config.get('CONFIG_UN_MAC_BENCH')=='y'
    if bench != args.allow_mac_bench:
        raise SystemExit('MAC benchmark configuration needs an explicit matching packaging flag')
    if bench and args.output.resolve() != (ROOT/'build/dist/mac-bench').resolve():
        raise SystemExit('MAC benchmark must use its separate development output')
    if config.get('CONFIG_MBEDTLS_SSL_OUT_CONTENT_LEN') != '2048':
        raise SystemExit('ESP8266 mutual-TLS candidate requires a 2048-byte output fragment limit')
    assert config.get('CONFIG_UN_FAULT_INJECTION') != 'y', 'Test fault-injection firmware cannot be packaged for production'
    required = ('UN_ENABLE', 'AT_ENABLE', 'AT_BASE_ON_UART',
                'AT_BASE_COMMAND_SUPPORT', 'AT_WIFI_COMMAND_SUPPORT',
                'AT_NET_COMMAND_SUPPORT', 'AT_SSL_CLIENT_SERVER_AUTH_CLIENT',
                'AT_SSL_CLIENT_CLIENT_AUTH_SERVER')
    if not args.radio_baseline:required+=('UN_RELAY',)
    for name in required:
        if config.get('CONFIG_' + name) != 'y':
            raise SystemExit('Required configuration disabled: ' + name)
    spec = importlib.util.spec_from_file_location(
        'sdk_partitions', sdk / 'components/partition_table/gen_esp32part.py')
    partitions = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(partitions)
    partition_file = build / 'partition_table/partition-table.bin'
    table = partitions.PartitionTable.from_binary(partition_file.read_bytes())
    table.verify()
    source_table = partitions.PartitionTable.from_csv(
        (tree / config['CONFIG_PARTITION_TABLE_FILENAME'].strip('"')).read_text())
    if table != source_table:
        raise SystemExit('Generated partition table differs from configured CSV.')
    app = build / 'esp-at.bin'
    app_size = app.stat().st_size
    slots = [p for p in table if p.type == partitions.APP_TYPE]
    if not slots or not app_size or any(app_size > p.size for p in slots):
        raise SystemExit('Application does not fit every configured app slot.')
    flash = json.loads((build / 'flasher_args.json').read_text())
    custom_file=build / flash['at_customize']['file']
    custom=partitions.PartitionTable.from_binary(custom_file.read_bytes())
    custom.verify()
    custom_csv=partitions.PartitionTable.from_csv(
        (tree/config['CONFIG_AT_CUSTOMIZED_PARTITION_TABLE_FILE'].strip('"')).read_text())
    if custom != custom_csv:
        raise SystemExit('Generated customization table differs from configured CSV.')
    area=table['at_customize']
    if int(flash['at_customize']['offset'],0)!=area.offset or int(config['CONFIG_AT_CUSTOMIZED_PARTITION_TABLE_OFFSET'],0)!=area.offset:
        raise SystemExit('Customization address differs between binary configuration and partition table.')
    for p in custom:
        if p.offset<area.offset+0x1000 or p.offset+p.size>area.offset+area.size:
            raise SystemExit('Customization partition exceeds its area: '+p.name)
    if int(flash['app']['offset'], 0) != table['ota_0'].offset:
        raise SystemExit('Application flash offset differs from partition table.')
    nm = args.compiler_bin / 'xtensa-lx106-elf-nm'
    names = {line.split()[-1] for line in subprocess.check_output(
        [str(nm), str(build / 'esp-at.elf')], text=True).splitlines() if line.split()}
    from nano_profile import validate as validate_services, DISABLED as OMITTED_AT_SERVICES
    validate_services(config,names,args.nano,require_game=not args.radio_baseline)
    ota_engine='un_user_ota_exec' if config.get('CONFIG_UN_COPROC')=='y' else 'esp_https_ota'
    user_ota={'at_setup_cmd_userota',ota_engine}
    if config.get('CONFIG_AT_OTA_SUPPORT')=='y':
        assert user_ota<=names, 'OTA-enabled firmware lost the USEROTA engine'
    else:
        assert not ({'at_setup_cmd_userota','esp_https_ota','un_user_ota_exec'}&names), 'Single-slot firmware still links an unusable OTA engine'
    small_alloc=config.get('CONFIG_UN_SMALL_ALLOC')=='y'
    assert small_alloc, 'Both ESP8266 profiles require the checked nothrow allocator'
    assert config.get('CONFIG_COMPILER_CXX_EXCEPTIONS')!='y'
    if config.get('CONFIG_ESPTOOLPY_FLASHSIZE_1MB')=='y':
        assert config.get('CONFIG_AT_OTA_SUPPORT')!='y'
    assert 'un_small_alloc' in names, 'Nothrow allocator was not linked'
    assert not any(n.startswith(('_Unwind_', '__cxa_throw', '_ZSt15get_new_handler', '_ZSt15set_new_handler')) for n in names), 'ESP8266 profile acquired exception/new-handler runtime'
    lan_symbols={'un_setup_lan','ul_enabled','ul_active','ul_buffers','ul_task','un_lan_page'}
    if lan:
        assert lan_symbols<=names,'LAN terminal enabled but linked components are missing'
    else:
        assert not lan_symbols&names,'Disabled LAN terminal still consumes linked code/data'
    if handoff_fix:
        assert {'__wrap_at_transparent_transmit_preprocess','un_uart_handoff_send','un_uart_handoff_stats'}<=names,'Linked handoff guard incomplete'
    if uart_trace:
        assert {'un_uart_trace_read','un_uart_trace_page','__wrap_at_transparent_transmit','__wrap_lwip_send','unut_feed'}<=names,'Linked UART path trace incomplete'
        assert {'un_uart_trace_ack_driver','un_uart_trace_ack_tcp','un_uart_trace_tcp_timer'}<=names,'Linked ACK/timer observations incomplete'
    network_trial=None
    if rx_trace:
        assert {'un_rx_path_driver','un_rx_path_free','un_rx_path_tcp','un_rx_path_mark','un_rx_path'}<=names,'Linked RX ownership trace is incomplete'
    if args.network_bench:
        nm_rows=[line.split() for line in subprocess.check_output([str(nm),'-S',str(build/'esp-at.elf')],text=True).splitlines()]
        linked={v[3]:(int(v[0],16),int(v[1],16)) for v in nm_rows if len(v)==4}
        for symbol in ('un_nb_rtc','un_network_bench_config','un_network_bench_rx','un_network_bench_free'):
            assert symbol in linked,'Network instrumentation missing: '+symbol
        assert linked['un_nb_rtc'][1]==276,'Unexpected RTC trial record layout'
        hot={n:linked[n][0] for n in ('tcp_output','tcp_send_empty_ack','tcp_enqueue_flags')}
        iram=config.get('CONFIG_UN_NETWORK_BENCH_IRAM')=='y'
        assert all(0x40100000<=v<0x40108000 for v in hot.values()) if iram else all(v>=0x40200000 for v in hot.values()),'TCP placement differs from selected comparison'
        network_trial=dict(profile=int(config['CONFIG_UN_NETWORK_BENCH_PROFILE']),seconds=int(config['CONFIG_UN_NETWORK_BENCH_SECONDS']),iram=iram,tcp_addresses={n:hex(v) for n,v in hot.items()},rtc_trial_bytes=276,rtc_total_bytes=504,settings_storage='RAM',tcp_sack_out=config.get('CONFIG_LWIP_TCP_SACK_OUT')=='y',tcp_sack_experiment=args.network_bench_sack,tcp_sack_ht_sequence=args.network_bench_sack_ht,profile_order=[0,8,7,5,6] if args.network_bench_sack_ht else None)
    required_symbols=('un_gpio_sample', 'un_worker', 'un_session_byte', 'esp_sleep_lock', 'esp_sleep_unlock',
                      'un_rx_filter_input','un_rx_filter_set_mask','un_rx_filter_get_stats',
                      'un_setup_rx_filter','un_query_rx_filter','__wrap_at_cmd_parse',
                      '__wrap_at_cmd_process','__wrap_at_sys_store_mode_is_flash',
                      '__wrap_at_nvm_sys_msg_set','__wrap_at_port_print','__wrap_esp_at_get_para_as_digit',
                      'un_feature_policy_apply','un_feature_disabled',
                      'un_lwip_feature_policy','un_mld6_feature_policy',
                      '__wrap_esp_wifi_set_mode','__wrap_esp_wifi_set_storage',
                      '__wrap_esp_smartconfig_start','__wrap_esp_smartconfig_stop',
                      '__wrap_esp_wifi_wps_enable','__wrap_esp_wifi_wps_disable',
                      '__wrap_esp_wifi_wps_start','__wrap_esp_wifi_scan_start')
    if not args.nano:required_symbols+=('un_mdns_feature_policy',)
    if not args.radio_baseline:
        required_symbols+=('uc_next', 'uc_receive', 'ur_mac', 'ud_receive', 'ud_next', 'ue_command', 'ue_start', 'ue_tick', 'us_tick', 'us_name_set', 'us_check', 'ug_push', 'up_next', 'up_run', 'up_receive', 'uo_next', 'uo_receive', 'uo_write', 'uo_read', 'uo_ack')
    for symbol in required_symbols:
        if symbol not in names:
            raise SystemExit('Required linked implementation missing: ' + symbol)
    if lazy:
        assert 'un_client' not in names and {'un_client_heap','un_client_failure'}<=names,'Lazy client allocation or retained failure is missing'
    if args.radio_baseline:
        assert not {'un_client','un_boot_up','un_boot_mode'} & names, 'Unused service state is still linked'
    for symbol in ('un_execute', 'un_query', 'un_commands',
                   'un_link_query', 'un_link_execute', 'un_link_save_query', 'un_link_save_setup', 'un_link_delete',
                   'un_crash_query', 'un_crash_clear', 'un_query_ssl_timing',
                   'un_return_query', 'un_return_setup', 'un_boot6_cmd_boot_query', 'un_boot6_cmd_boot_setup',
                   'un_boot6_cmd_presence_query', 'un_boot6_cmd_presence_setup',
                   'un_boot6_cmd_theme_query', 'un_boot6_cmd_theme_setup',
                   'un_push_query', 'un_push_setup',
                   'un_setup_lan', 'un_query_unroom', 'un_setup_unroom', 'un_query_unmux', 'un_setup_unmux'):
        if symbol in names:
            raise SystemExit('Removed AT+UN* entry still linked: ' + symbol)
    if ('un_mac_switches' in names) != bench:
        raise SystemExit('MAC benchmark scheduler hook does not match configuration')
    deferred=config.get('CONFIG_UN_DEFERRED_LINK')=='y'
    # Both boot and timer hooks must be linked, or neither (stock boot path).
    for symbol in ('__wrap_at_trans_client_init','__wrap_xTimerCreate','un_link_go','__wrap_panicHandler','__wrap_esp_restart','__wrap_at_nvm_restore'):
        if (symbol in names)!=deferred:
            raise SystemExit('Deferred saved-link hook does not match configuration: '+symbol)
    if config.get('CONFIG_UN_BOOT_STREAM')=='y':
        for symbol in ('un_boot_mode','un_boot_stream_avr','un_boot_stream_pump'):
            if symbol not in names:
                raise SystemExit('BL6 boot transport missing: '+symbol)
    # Round admission is a host-tested prototype; the browser bridge header
    # is server-only. Neither belongs to the ESP firmware overlay.
    prototypes = {'un_round.h', 'un_round.c', 'un_browser.h'}
    voice_symbols = {'un_voice_open', 'un_voice_tick'}
    if config.get('CONFIG_UN_VOICE') == 'y':
        assert voice_symbols <= names, 'Voice core enabled but linked symbols are missing'
    else:
        assert not voice_symbols & names, 'Disabled voice core still consumes linked code/data'
    installed = {p: tree/'main/un'/p.name for folder in ('include','src')
                 for p in (ROOT/folder).glob('*') if p.is_file() and p.name not in prototypes}
    installed.update({ROOT/'firmware'/name: tree/'main/interface/uart'/name for name in ('un_esp.inc','un_coproc.inc','un_sys_ctl.inc','un_lan_room.inc','un_lan.inc','un_lan_page.h','un_net.inc','un_boot.inc','un_boot_browser.inc','un_boot6.inc','un_rx_filter.inc','un_network_bench.inc','un_beacon_trace.inc','un_link_liveness.inc','un_saved_link.inc','un_tls_session.inc','un_crash.inc')})
    installed[ROOT/'firmware/un_uart_handoff.c']=tree/'main/un/un_uart_handoff.c'
    installed[ROOT/'firmware/un_uart_path_trace.c']=tree/'main/un/un_uart_path_trace.c'
    installed[ROOT/'firmware/un_radio_generator.c']=tree/'main/un/un_radio_generator.c'
    installed[ROOT/'firmware/un_compact_crypto.c']=tree/'main/un/un_compact_crypto.c'
    installed[ROOT.parent/'uzenet-common/lan_terminal.h']=tree/'main/un/lan_terminal.h'
    installed[ROOT/'firmware/un_esp.h'] = tree/'main/include/un_esp.h'
    for source, destination in installed.items():
        if not destination.exists() or source.read_bytes() != destination.read_bytes():
            raise SystemExit('Source changed since overlay install; rebuild before packaging: ' + str(source))
    symbols = {}
    for line in subprocess.check_output([str(nm),'-S',str(build/'esp-at.elf')],text=True).splitlines():
        fields=line.split()
        if len(fields)==4 and fields[3].startswith('un_') and fields[2].lower() in ('b','d'):
            symbols[fields[3]]=int(fields[1],16)
    size_output = subprocess.check_output(
        [str(args.compiler_bin / 'xtensa-lx106-elf-size'), '-A', str(build / 'esp-at.elf')],
        text=True)
    sections = {parts[0]: int(parts[1]) for line in size_output.splitlines()
                if len(parts := line.split()) == 3 and parts[0].startswith('.')}
    esptool = sdk / 'components/esptool_py/esptool/esptool.py'
    image_info = subprocess.check_output(
        [sys.executable, str(esptool), '--chip', 'esp8266', 'image_info', str(app)],
        text=True)
    if not any(line.startswith('Checksum:') and line.endswith('(valid)')
               for line in image_info.splitlines()):
        raise SystemExit('SDK image checksum validation failed.')
    # Retain every inherited command-family setting; do not publish SDK tokens.
    families = {k: v for k, v in config.items()
                if k.startswith('CONFIG_AT_') and k.endswith('_COMMAND_SUPPORT')}
    source_hashes = {p.relative_to(ROOT).as_posix(): sha(p)
                     for folder in ('firmware', 'include', 'src', 'client')
                     for p in sorted((ROOT / folder).rglob('*')) if p.is_file()}
    report = dict(status='passed', scope='Linked development application; no hardware test or flash',
                  esp_at_commit=lock['commit'], sdk_commit=lock['sdk_commit'],
                  app_bytes=app_size, app_slot_bytes=min(p.size for p in slots),
                  slot_remaining_bytes=min(p.size for p in slots) - app_size,
                  app_sha256=sha(app), elf_sha256=sha(build / 'esp-at.elf'),
                  small_nothrow_allocator=small_alloc,
                  firmware_ota_enabled=config.get('CONFIG_AT_OTA_SUPPORT')=='y',
                  reduced_at_services=args.nano,
                  omitted_at_services=list(OMITTED_AT_SERVICES) if args.nano else [],
                  sdkconfig_sha256=sha(tree / 'sdkconfig'),
                  lan_terminal_enabled=config.get('CONFIG_UN_LAN_TERMINAL')=='y',
                  lan_terminal_page_gzip=True if config.get('CONFIG_UN_LAN_TERMINAL')=='y' else False,
                  lan_terminal_page_bytes=(ROOT/'web/lan-terminal.html').stat().st_size if config.get('CONFIG_UN_LAN_TERMINAL')=='y' else 0,
                  mac_benchmark_enabled=bench,
                  mac_backend='paired-reference-wire' if bench else 'heap-free-sha256',
                  experimental_boot_grants=config.get('CONFIG_UN_BOOT_STREAM')=='y',
                  bootloader_service_enabled=config.get('CONFIG_UN_BOOT_STREAM')=='y',
                  relay_enabled=config.get('CONFIG_UN_RELAY')=='y',
                  coproc_enabled=config.get('CONFIG_UN_COPROC')=='y',
                  voice_enabled=config.get('CONFIG_UN_VOICE')=='y',
                  ipv6_disabled=config.get('CONFIG_UN_NO_IPV6')=='y',
                  uart0_fast_enabled=config.get('CONFIG_UN_UART0_FAST')=='y',
                  lan_room_enabled=config.get('CONFIG_UN_LAN_ROOM')=='y',
                  deferred_saved_link=deferred,
                  radio_baseline=args.radio_baseline,
                  uart_direct_comparison=args.uart_direct,
                  game_client_on_demand=lazy,
                  uart_handoff_ownership_guard=handoff_fix,
                  uart_path_trace=uart_trace,
                  radio_generator=generator,
                  radio_generator_matrix=matrix,
                  packet_flight_recorder=flight,
                  packet_flight_trigger_ms=500 if flight else None,
                  radio_generator_buffer_bytes=1460 if generator else 0,
                  uart_path_trace_diagnostics=('UTP2 plus UPK2 rolling32 banks frozen at first >=500ms send or generator end, all-phase completion counters; no payload storage'if flight else'UTP2 UART/AT/socket view plus UPK1 first32 packet banks; no payload storage')if uart_trace else None,
                  rx_path_trace=args.rx_path_trace,
                  rx_path_trace_diagnostics='live pages1..10, RX atom ownership; replaces ordinary retained pages'if rx_trace else None,
                  custom_mode_entry_enabled=not args.uart_direct,
                  radio_uart_pcm_pacing=args.radio_pacing,
                  tls_out_content_bytes=int(config['CONFIG_MBEDTLS_SSL_OUT_CONTENT_LEN']),
                  tls_in_content_bytes=int(config['CONFIG_MBEDTLS_SSL_IN_CONTENT_LEN']),
                  tls_keep_peer_certificate=config.get('CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE')=='y',
                  tls_configuration={k:v for k,v in config.items() if k.startswith('CONFIG_MBEDTLS_')},
                  network_low_latency=config.get('CONFIG_UN_LOW_LATENCY')=='y',
                  configured_beacon_inactive_seconds=int(config.get('CONFIG_UN_BEACON_INACTIVE_SECONDS','6')),
                  startup_trace=config.get('CONFIG_UN_STARTUP_TRACE')=='y',
                  runtime_trace=config.get('CONFIG_UN_RUNTIME_TRACE')=='y',
                  software_exp_mod_optimization='-O2' if config.get('CONFIG_UN_CRYPTO_SPEED')=='y' else '-Os',
                  partition_table_sha256=sha(partition_file),
                  customization_table_sha256=sha(custom_file),
                  customization_partitions=[dict(name=p.name,offset=p.offset,size=p.size) for p in custom],
                  flash_settings=flash['flash_settings'],
                  partitions=[dict(name=p.name, type=p.type, subtype=p.subtype,
                                   offset=p.offset, size=p.size) for p in table],
                  command_families=families, elf_sections=sections,
                  compiler_optimization='-Os' if config.get('CONFIG_COMPILER_OPTIMIZATION_LEVEL_RELEASE')=='y' else '-Og',
                  source_sha256=source_hashes, hardware_tested=False, flashed=False,
                  udp_implemented=True, udp_transport='authenticated peer UDP with retained Room relay recovery (UNR2)',
                  direct_udp_implemented=True, server_required=True, relay_retains_inputs=True,
                  redundant_inputs_implemented=True, redundant_input_samples=4,
                  udp_max_bytes=72, uart_tick_payload_bytes_sfa2=4,
                  uart_protocol_version=4, uart_game_interface='tagged START/POLL/EXCHANGE and cursor-based OOB, optional credit-limited push',
                  udp_profiles=[6,7,8,9,10,11], simulation_pacing_implemented=True,
                  dropin_profile=9, ready_lockstep_profile=10,
                  ready_lockstep_human_range=[1,4], ready_lockstep_cpu_fill=True,
                  ready_lockstep_input_bytes_per_player=[1,2,3,4],
                  ready_lockstep_max_input_packet_bytes=56,
                  ready_lockstep_roster_frozen_after_start=True,
                  snapshot_lobby_implemented=True, snapshot_bytes=14,
                  lobby_uart_opcode=24, snapshot_uart_opcode=25,
                  snapshot_uart_stream_implemented=True, snapshot_uart_stream_opt_in=True,
                  snapshot_uart_stream_opcode=38, snapshot_uart_stream_version=1,
                  snapshot_uart_stream_types=[49,178], snapshot_uart_stream_records=2,
                  snapshot_uart_stream_heartbeat_ms=1000,
                  snapshot_uart_stream_identities=['RCF1SNP2'],
                  snapshot_uart_stream_upload_ack=False,
                  snapshot_uart_stream_full_duplex=True,
                  performance_query_opcode=39, performance_version=1, performance_pages=6,
                  full_duplex_input_opcode=40, full_duplex_input_version=1,
                  full_duplex_input_batch_max=8, full_duplex_input_types=[50,179],
                  avr_stream_extensions_default=False,
                  avr_stream_extensions_define='UN_MINIMAL_STREAM_EXTENSIONS=1',
                  capture_time_query_opcode=41, timed_snapshot_types=[51,180],
                  timed_snapshot_bits=32, timed_snapshot_records=1,
                  timed_snapshot_match_options=[84,83,1,0],
                  oob_priority_order=['control','fresh_state','names_chat'],
                  oob_background_fairness_packets=8,
                  control_cancel_types=[5,133], reconnect_grace_implemented=False,
                  ready_record_bursts_implemented=True, burst_uart_opcodes=[36,37],
                  burst_version=1, burst_sources=['replay','independent_input','live','snapshot'],
                  burst_max_records=8, burst_max_record_bytes=20,
                  burst_waits_to_fill=False, burst_replay_requires_completion_ack=True,
                  independent_input_stream_implemented=True, input_stream_uart_opcodes=[32,33],
                  persistent_owner_rooms_implemented=True, live_profile=11, live_uart_opcode=34,
                  reliable_oob_implemented=True, oob_pending_flag=64, oob_capability=128,
                  oob_message_max_bytes=128, oob_uart_write_max_bytes=18, oob_uart_read_max_bytes=14,
                  oob_extra_gameplay_uart_bytes=0, oob_interval_ms=1, oob_retry_max_ms=2000,
                  oob_receive_slots_per_remote=1, oob_outgoing_slots=1,
                  pacing_progress_interval_ms=100, pacing_hard_lead_frames=24,
                  pacing_soft_lead_frames=2, pacing_input_lead_frames=8,
                  pacing_stale_ms=1000, pacing_missing_partner_timeout_ms=10000,
                  pacing_extra_uart_bytes=0, pacing_packet_bytes=48,
                  uart_tick_reply_payload_bytes_sfa2=6, uart_frame_payload_shared=False,
                  uart_link_statistics_implemented=True, active_worker_ms=1,
                  hardware_diagnostic_pages=[0,1,2,3,5,6], service_profile_static_bytes=48,
                  service_profile_timing='active-session elapsed maxima, including preemption',
                  session_services_version=5, session_services_features=255,
                  session_barriers=True, session_termination=True,
                  barrier_timeout_ms=120000, termination_timeout_ms=10000,
                  saved_local_profiles=4, profile_storage='NVS uzenet/player0..player3',
                  compact_lockstep_checksum=True,
                  session_name_max_bytes=24, session_names_utf8=True,
                  display_name_ascii=True, display_name_uppercase=True,
                  display_name_map_bytes=95, display_name_max_bytes=20,
                  compact_status_payload_bytes=4,
                  session_names_local_ownership=True, session_name_read_snapshot=True,
                  metadata_lane_independent_of_chat=True,
                  automatic_startup_delay=True, delay_negotiation_timeout_ms=10000,
                  state_checksum_slots=4, state_checksum_mismatch_stops_run=True,
                  match_sleep_disabled_and_restored=True,
                  game_rollback_implemented=False, esp_prediction_implemented=True,
                  esp_rollback_window_max=8, esp_input_delay_max=8, esp_transaction_cache=True,
                  esp_deferred_replies=True, avr_simple_policy_bytes=3,
                  entry_method='disabled for direct UART comparison' if args.uart_direct else 'PA7/GPIO0 pulse only',
                  at_un_command_implemented=False,
                  station_rx_filter_command='AT+F=HEX',
                  station_rx_filter_hex_digits_max=4,
                  station_rx_filter_supported_mask=16383,
                  station_rx_filter_default_mask=0,
                  station_rx_filter_before_pbuf=True,
                  network_experiment=args.network_bench,
                  network_trial=network_trial,
                  entry_acknowledgment='GPIO0 open-drain low >=40ms, then framed UN_ENTERED v4 after AVR READY',
                  pa7_readiness_implemented=not args.uart_direct, pa7_ready_level=0,
                  pa7_flow_version=2, pa7_max_tail_bytes=55, pa7_tx_batch_max_bytes=54,
                  pa7_batch_policy='clamp(ceil(actual_baud / 10000), 1, 54), sampled once before ENTERED',
                  pa7_baud_limits=[dict(baud=b, batch_bytes=min(54,(b+9999)//10000),
                      max_tail_bytes=min(54,(b+9999)//10000)+1)
                      for b in (9600,19200,38400,57600,115200,230400,460800,921600)],
                  uart_push_implemented=True, uart_push_max_credit=255,
                  extension_static_symbols=symbols, extension_static_bytes=sum(symbols.values()),
                  app_only_bundle=True)
    if args.radio_baseline:
        # Describe the linked comparison, without advertising omitted game
        # protocols merely because their source files exist in the checkout.
        keep=('status','scope','esp_at_commit','sdk_commit','app_bytes',
              'reduced_at_services','omitted_at_services',
              'app_slot_bytes','slot_remaining_bytes','app_sha256','elf_sha256',
              'sdkconfig_sha256','mac_benchmark_enabled','mac_backend',
              'experimental_boot_grants','bootloader_service_enabled',
              'relay_enabled','radio_baseline','tls_out_content_bytes',
              'tls_in_content_bytes','tls_keep_peer_certificate',
              'network_low_latency','configured_beacon_inactive_seconds','startup_trace','runtime_trace',
              'software_exp_mod_optimization','partition_table_sha256',
              'customization_table_sha256','customization_partitions',
              'flash_settings','partitions','command_families','elf_sections',
              'compiler_optimization','source_sha256','hardware_tested',
              'flashed','extension_static_symbols','extension_static_bytes',
              'app_only_bundle')
        report={key:report[key] for key in keep}
        report['disabled_services']=['relay/game networking','BL6 boot transport']
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    target = out / 'esp-at-un.bin'
    shutil.copyfile(app, target)
    if sha(target) != report['app_sha256']:
        raise SystemExit('Packaged application failed checksum verification.')
    (out / 'manifest.json').write_text(json.dumps(report, indent=2) + '\n')
    (out / 'SHA256SUMS.txt').write_text(report['app_sha256'] + '  esp-at-un.bin\n')
    (out / 'image-info.txt').write_text(image_info)
    (out / 'README.txt').write_text(
        'Uzenet development application\n\n'
        'This is an application image, not a full factory image. Nothing has been flashed.\n'
        'The target is ESP8266 with the ESP-AT 2.3 layout recorded in manifest.json.\n'
        'Preserve the device bootloader, partition table, OTA selection, factory pins,\n'
        'NVS, saved UART/Wi-Fi/TLS settings, and client credentials. Verify the actual\n'
        'device layout and selected application slot before installing an app update.\n'
        'No universal flash command is supplied: OTA selection determines the slot.\n\n'
        'Default operation remains stock AT. No AT+UN command/query is registered.\n'
        'PA7 is the game-mode entry method; CAPS/STATUS are available after entry.\n'
        'PA7/GPIO0 entry: after normal boot, release high for at least 100 ms,\n'
        'assert low for about 33 ms, release, observe ESP ACK low then high,\n'
        'then assert READY-low and validate framed UN_ENTERED with capability 0x20.\n'
        'Released/high pauses output. Batch = clamp(ceil(actual_baud/10000),1,54).\n'
        'Reserve batch+1 more encoded receive bytes (2 at 9600; 13 at 115200), plus\n'
        'bytes already in the AVR hardware FIFO/ISR. Continue servicing UART.\n'
        'FLOW_INFO (04), flow version 2, reports the session tail/batch and 40-ms ACK.\n'
        'Automatic batching applies from ENTERED, with no AVR setting or extra wakeups.\n'
        'Release PA7 as an input with its AVR pull-up disabled; never drive it high.\n'
        'EXIT commits to unpaced stock reception after its ordered reply.\n'
        'Release PA7 before PD3 reset; recover ambiguous handshakes by reset.\n'
        'Authenticated UDP relay requires the updated Room server and saved mutual-TLS\n'
        'passthrough at entry. UART v4 START selects game/room, seats, width, delay\n'
        'and rollback window; EXCHANGE returns all inputs with RUN/WAIT/REPAIR status.\n'
        'A new EXCHANGE after RUN acknowledges the completed simulation step.\n'
        'Transaction tags/cache make identical retries safe; WAIT requires a new tag.\n'
        'START width bit 6 defers WAIT inside the ESP until a useful reply is ready.\n'
        'Clear it for controlled polling and interleaved chat/status commands.\n'
        'The optional three-byte UnPad wrapper supplies deferred lockstep policy.\n'
        'Optional tagged SERVICE_INFO/NET_STATUS/PEER_STATUS expose ESP connection state.\n'
        'START delay bit 7 negotiates initial delay, capped by its low 7 bits (0..8).\n'
        'NAME_SET writes any locally owned seat; NAME_GET queries one seat in bounded\n'
        'chunks. Names are UTF-8, up to 24 bytes, and reads are snapshots.\n'
        'Before START, PROFILE_SET/GET configure persistent local-controller names.\n'
        'Saved NVS profiles map to owned seats automatically; stock AT settings are preserved.\n'
        'A four-byte CHECK hash uses the current confirmed lockstep grant implicitly.\n'
        'CHECK/CHECK_STATUS compare game-supplied hashes of completed confirmed frames.\n'
        'A mismatch stops further RUN grants; games still own hashing and recovery.\n'
        'Metadata uses a separate bounded reliable queue from unread game/chat data.\n'
        'AVR games retain ownership of simulation, snapshots and replay side effects.\n'
        'SETTLE (27) acknowledges the last simulated grant, then waits for actual\n'
        'inputs or returns REPAIR. Replay and settle again before asset loads.\n'
        'After SETTLE succeeds, compact CHECK hashes the last completed tick.\n'
        'SNAPSHOT_STREAM (38) explicitly enables full-duplex RCF1SNP2 racing states.\n'
        'Uploads (31 hex) and downloads (B2 hex) carry epoch16 plus 1-2 compact cars;\n'
        'uploads need no tagged reply or retransmission. Idle downloads heartbeat\n'
        'every second. Latest states replace pending states while PA7 pauses output.\n'
        'Reliable control commands retain priority and their original tags/cache.\n'
        'The option defaults off; existing games keep their original UART behavior.\n'
        'Optional PERFORMANCE (39) reads six frozen counter pages; it adds no packets.\n'
        'INPUT_STREAM (40) enables independent UART batches with asynchronous\n'
        'accepted/consumed cursors and bounded history; old input opcodes remain.\n'
        'CAPTURE_TIME (41) advertises source tick32 and local queue-age support.\n'
        'Timed snapshot rooms explicitly use match options [84,83,1,0] and mode 2;\n'
        'they remain isolated from existing RCF1 rooms and fit the same UART budget.\n'
        'Control OOB precedes fresh state, with bounded fair slots for names/chat.\n'
        'The out-of-band cancellation/CLOSE fence is preserved. Reconnect grace\n'
        'periods are a design proposal and have not been implemented.\n'
        'RCF1 build 18 requires this matching firmware or browser module.\n'
        'BURST (36) returns ready replay/input/live/snapshot records immediately,\n'
        'bounded by caller record/data budgets and the existing 24-byte payload.\n'
        'Replay BURST_ACK (37) follows local resimulation and snapshot saves.\n'
        'Legacy operations and stock AT/TCP clients retain their formats.\n'
        'Authenticated progress probes use direct paths or the updated Room relay.\n'
        'Automatic pacing adds no UART bytes or AVR clock calculations.\n'
        'Push is advisory actual-input notification and never grants a game step.\n'
        'Push credits are exact encoded bytes, capped at 255, with retry-safe tags.\n'
        'Active UART/network service wakes every 1 ms or on UART notification.\n'
        'Match setup holds CPU sleep off and disables Wi-Fi power save; EXIT/failure\n'
        'restores the saved Wi-Fi mode and releases the balanced CPU sleep lock.\n'
        'Direct peer paths use TLS pair offers and authenticated UDP probes, with\n'
        'automatic per-pair relay fallback. Room keeps recovery copies of inputs.\n'
        'START width bit 7 selects profile 7 (otherwise 6): newest plus up to three preceding\n'
        'actual frames in 48-72 byte UDP datagrams. Every room participant must opt in.\n'
        'Redundancy is handled entirely on the ESP; it adds no UART sample bytes.\n'
        'CAPS bit 0x80 advertises reliable OOB; frame bit 6 means a complete message waits.\n'
        'OOB uses separate bounded queues, sequence spaces, ACK/retry/backoff and UART\n'
        'CHAT_BEGIN/WRITE/READ/NEXT/STATUS. Max message 128 bytes, write 18/read 14 per chunk.\n'
        'No unsolicited OOB UART events; reads retain data until explicitly acknowledged.\n'
        'One outgoing message, one receive slot per remote console; busy is backpressure.\n'
        'Direct and relay delivery support private seat masks and four-player broadcast.\n'
        'All peers require the updated OOB-capable Room profiles 6/7.\n'
        'Existing profiles 6/7 (including two-player games), snapshot lobby 8,\n'
        'and two-seat drop-in 9 retain their existing selection and wire format.\n'
        'Profile 10 is opt-in: one to four humans explicitly ready, then start\n'
        'with CPU-filled empty seats and a frozen roster for that match.\n'
        'Profile 10 accepts 1-4 input bytes per player, selected by the game.\n'
        'Display-name ASCII/uppercase/custom mapping and compact polled status\n'
        'are available as fixed UART opcodes 28-31; raw names remain unchanged.\n'
        'Profile 10 does not yet provide round-boundary late joining.\n'
        'Offline LAN and game rollback are not implemented in this build.\n\n'
        'Physical acceptance: verify saved mutual-TLS startup, stock AT commands,\n'
        'PA7 ACK edges, paused ENTERED, tail <=batch+1 at every baud/pause phase,\n'
        'paused/resumed escaped frames, entry in passthrough, TCP order, reconnect,\n'
        'reset/bootloader recovery, and heap/task-stack headroom under sustained load.\n')
    if args.uart_direct:
        readme=out/'README.txt'
        readme.write_text(
            'DIRECT UART COMPARISON ONLY - not a game firmware release\n\n'
            'Custom PA7 entry is disabled throughout this image. The game-mode\n'
            'instructions below describe the retained implementation, not an\n'
            'available mode in this comparison. Fast transparent UART callbacks\n'
            'use the upstream adapter directly; TLS fixes, idle worker/backend\n'
            'storage, command mode, 9600 boot observation and owned BL6 transfers\n'
            'remain enabled. No hardware playback qualification is claimed.\n\n'+readme.read_text())
    if lazy:
        readme=out/'README.txt'
        readme.write_text('ON-DEMAND GAME CLIENT RAM COMPARISON\n\n'
            'Game support and ordinary UART callbacks remain enabled. The large\n'
            'client is allocated before PA7 entry; allocation failure refuses entry.\n'
            'Exit retains it until UDP and the authenticated control CLOSE fence\n'
            'finish, then erases and frees it. The last failure remains available\n'
            'on re-entry. Physical game/playback qualification is pending.\n\n'+readme.read_text())
    if report['experimental_boot_grants']:
        with (out/'README.txt').open('a') as f:
            f.write('\nDevelopment BL6 bootloader service is enabled. Requires the matching\n'
                    'grant-fit AVR build and a Room server emitting UNFS followed by ESC.\n'
                    'Local raw UART controls: 1E enter/probe, 1F enter/query + five bytes,\n'
                    '1D release. The ESP supplies +/zero quoting for the server.\n'
                    'Online browser release fences pending replies with Room LINK_PING/PONG;\n'
                    'up to 512 early game bytes wait locally. Requires matching Room release\n'
                    'handling for a queued takeover and resumption of ready beacons.\n'
                    'Discovery and CRC-keyed update hints are served locally; background\n'
                    'lookups refresh the cache. Explicit updates always go to the server.\n'
                    'Local UNFS confirms ESP service presence, not server connectivity.\n'
                    'Offline Update returns to the browser through a local CRC-checked X\n'
                    'exchange; no writes or deferred update are requested.\n'
                    'The UART starts at 9600, temporarily requests 3579545 baud, then\n'
                    'returns to 9600 with a ready-byte handshake before game/browser handoff.\n'
                    'NVS defaults are unchanged. Failed transfers restore 9600 and remain\n'
                    'quarantined until the old transparent connection ends; reconnect/reset\n'
                    'is required after failure. No automatic payload replay is allowed.\n'
                    'Interrupted SD installs require a fresh download; no resume/repair service.\n'
                    'Dependency CRC and size/ETA confirmation are not implemented.\n'
                    'Physical high-baud sampling, throughput and reset recovery remain unqualified.\n')
    args.report.write_text(json.dumps(report, indent=2) + '\n')
    print(f'PASS: packaged {app_size:,} bytes; {report["slot_remaining_bytes"]:,} bytes free in app slot.')
    print('Application-only development bundle: ' + str(out))


if __name__ == '__main__':
    main()

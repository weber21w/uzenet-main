"""Build the isolated ESP-AT checkout; never flash or replace approved firmware.
Run in WSL/Linux after installing pinned SDK submodules and Python dependencies.
"""
import argparse,json,os,pathlib,shutil,subprocess,sys
ROOT=pathlib.Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser()
ap.add_argument('--checkout',type=pathlib.Path,default=ROOT/'upstream/esp-at')
ap.add_argument('--python-deps',type=pathlib.Path,default=ROOT/'build/python-deps')
ap.add_argument('--compiler-bin',type=pathlib.Path,default=pathlib.Path.home()/'esp/xtensa-lx106-elf/bin')
ap.add_argument('--jobs',type=int,default=4)
ap.add_argument('--mac-bench',action='store_true',help='Explicit development-only paired HMAC measurement; separate package')
ap.add_argument('--network-policy',choices=('awake','legacy'),default='awake',help='Global low-latency policy; legacy is a separate comparison package')
ap.add_argument('--output',type=pathlib.Path,help='Separate candidate package directory; never flashes')
ap.add_argument('--runtime-trace',action='store_true',help='Bench-only numeric RTC UART trace; requires --output')
ap.add_argument('--radio-pacing',action='store_true',help='Separate Radio-only UART PCM pacing comparison; requires --output')
ap.add_argument('--network-bench',choices=('sequence','baseline'),help='Development-only retained networking comparisons; requires --output and --runtime-trace')
ap.add_argument('--network-bench-seconds',type=int,default=300,help='Steady seconds per networking trial')
ap.add_argument('--network-bench-iram',action='store_true',help='Separate fixed-baseline comparison with selected TCP output functions in IRAM')
ap.add_argument('--network-bench-sack',action='store_true',help='Separate fixed-baseline SACK comparison; keeps the original standard profile unchanged')
ap.add_argument('--network-bench-sack-ht',action='store_true',help='Separate SACK sequence: baseline, RX4, QoS/BG/RX4, QoS/BGN/RX4, AMPDU/BGN/RX4')
ap.add_argument('--radio-baseline',action='store_true',help='Bench comparison without relay or BL6 service; requires --output')
ap.add_argument('--uart-direct',action='store_true',help='Separate fast transparent UART callback comparison; keeps TLS fixes and diagnostics')
ap.add_argument('--lazy-client',action='store_true',help='Separate game-client RAM lifetime comparison with all services retained')
ap.add_argument('--packet-flight',action='store_true',help='Opt-in rolling packet history frozen on send >=500ms; requires generator')
ap.add_argument('--radio-generator',action='store_true',help='Isolated internal TCP sender with quiet UART; requires UART trace')
ap.add_argument('--generator-matrix',action='store_true',help='Bench-only PC write-size and NODELAY selection; requires generator')
ap.add_argument('--uart-handoff-fix',action='store_true',help='Separate producer/consumer ownership guard; requires UART path trace')
ap.add_argument('--uart-path-trace',action='store_true',help='Separate UART/AT/socket ownership trace; no payload storage')
ap.add_argument('--rx-path-trace',choices=('hold','copy'),help='Separate live RX ownership diagnostic; hold retains driver ownership, copy releases it early')
ap.add_argument('--data-liveness',action='store_true',help='Re-arm the station beacon timer from router data (Multiple BSSID routers); requires --output')
ap.add_argument('--deferred-link',action='store_true',help='Add AT+UNLINK: optionally hold the saved link at boot until a PA7 start pulse; requires --output')
ap.add_argument('--data-liveness-interval-ms',type=int,choices=range(20,2001),default=500,metavar='20-2000',help='Minimum interval between data-liveness re-arms')
ap.add_argument('--mbssid-beacon',action='store_true',help='Bench-only: re-arm the beacon timer from a router beacon that lists our network; requires --beacon-trace')
ap.add_argument('--beacon-trace',action='store_true',help='Bench-only router beacon/receive-pool counters in diagnostic pages 5/6; requires --output')
ap.add_argument('--beacon-inactive-seconds',type=int,choices=range(3,61),default=6,help='Separate station beacon-timeout comparison; SDK default6')
trace=ap.add_mutually_exclusive_group()
trace.add_argument('--startup-trace',action='store_true',default=None,help='Wi-Fi event/TLS phase timings (standard2MiB default); explicit comparisons require --output')
trace.add_argument('--no-startup-trace',dest='startup_trace',action='store_false',help='Separate comparison without startup timings')
ap.add_argument('--crypto-speed',action='store_true',help='Experimental O2 software exponentiation; requires --output')
peer=ap.add_mutually_exclusive_group()
peer.add_argument('--release-peer-cert',action='store_true',default=None,help='Separate TLS memory comparison package (standard2MiB builds already release the verified chain)')
peer.add_argument('--keep-peer-cert',dest='release_peer_cert',action='store_false',help='Separate compatibility/debug package retaining the parsed peer chain')
boot=ap.add_mutually_exclusive_group()
boot.add_argument('--boot-grants',action='store_true',default=None,help='Enable BL6 service and package separately (already enabled in the standard build)')
boot.add_argument('--no-boot-grants',dest='boot_grants',action='store_false',help='Build a separate compatibility package without BL6 service')
ap.add_argument('--single-slot-1m',action='store_true',help='Build a separate 1 MiB checkout without OTA')
ap.add_argument('--coproc',action='store_true',help='Enable opt-in Uzenet coprocessor (CONFIG_UN_COPROC=y)')
voice=ap.add_mutually_exclusive_group()
voice.add_argument('--voice',dest='voice',action='store_true',default=None,help='Enable UzeNet Voice core (CONFIG_UN_VOICE=y; default on --coproc builds)')
voice.add_argument('--no-voice',dest='voice',action='store_false',help='Disable UzeNet Voice core (CONFIG_UN_VOICE=n)')
ap.add_argument('--with-68k',action='store_true',help='Include Motorola 68000 retro CPU core in coprocessor (~6.2 KiB flash; default off on ESP8266)')
ap.add_argument('--lan-room',action='store_true',help='Enable opt-in SoftAP local LAN room (CONFIG_UN_LAN_ROOM=y)')
ap.add_argument('--unmux',action='store_true',help='Enable opt-in UMX1 multiplexed UDP tunnel (CONFIG_UN_MUX=y)')
ap.add_argument('--boot6',action='store_true',help='Enable opt-in Bootloader 6 thin-client host (CONFIG_UN_BOOT6_HOST=y)')
ap.add_argument('--uart0-fast',action='store_true',help='Enable opt-in clean-room IRAM high-baud UART0 driver + PHY lock & TCP ping-pong (CONFIG_UN_UART0_FAST=y)')
ipv6=ap.add_mutually_exclusive_group()
ipv6.add_argument('--no-ipv6',dest='no_ipv6',action='store_true',default=None,help='Disable IPv6 runtime via ABI-safe CONFIG_UN_NO_IPV6 (~14.5 KiB flash reclaimed; default with --coproc so voice fits in 2 MiB OTA)')
ipv6.add_argument('--ipv6',dest='no_ipv6',action='store_false',help='Retain full IPv6/ND6/MLD6 runtime even with --coproc')
ap.add_argument('--slim-tls',action='store_true',default=None,help='Trim unused mbedTLS server/PSK/DHE/renegotiation suites while keeping full TLS 1.2 mutual-auth client (auto-enabled with --coproc)')
ap.add_argument('--full-tls',dest='slim_tls',action='store_false',help='Retain all stock mbedTLS server/PSK/DHE ciphersuites')
ap.add_argument('--lan-terminal',action='store_true',help='Isolated opt-in LAN UART terminal candidate; requires --output')
services=ap.add_mutually_exclusive_group()
services.add_argument('--nano',dest='nano',action='store_true',default=True,help='Shared reduced AT services (default); no TLS or UzeNet feature cuts')
services.add_argument('--full-at-services',dest='nano',action='store_false',help='Comparison build retaining MQTT, mDNS, WPS and SmartConfig')
args=ap.parse_args();tree=args.checkout.resolve()
assert not args.nano or args.output, 'Reduced AT builds need a separate --output directory'
assert not args.lan_terminal or args.output,'LAN terminal needs an isolated output; slot fit is checked after linking'
assert not args.generator_matrix or(args.radio_generator and args.output),'Generator matrix requires isolated generator output'
assert not args.packet_flight or(args.radio_generator and args.uart_path_trace and args.output),'Flight recorder requires isolated generator'
assert not args.radio_generator or(args.uart_path_trace and args.output),'Generator requires isolated UART trace'
assert not args.uart_handoff_fix or (args.uart_path_trace and args.output),'Handoff fix requires isolated trace output'
assert not (args.uart0_fast and (args.uart_path_trace or args.uart_handoff_fix)),'CONFIG_UN_UART0_FAST cannot be combined with UART path tracing'
assert not args.uart_path_trace or (args.output and not any((args.rx_path_trace,args.network_bench,args.runtime_trace,args.radio_pacing,args.uart_direct,args.lazy_client,args.radio_baseline,args.mac_bench,args.single_slot_1m))), 'UART path tracing needs an isolated ordinary2MiB build'
assert not args.rx_path_trace or (args.output and not any((args.network_bench,args.runtime_trace,args.radio_pacing,args.uart_direct,args.lazy_client,args.radio_baseline,args.mac_bench,args.single_slot_1m))), 'RX path tracing needs an isolated ordinary2MiB comparison'
assert not args.network_bench or (args.output and args.runtime_trace and not args.radio_pacing and not args.single_slot_1m), 'Network trials need a separate runtime-trace full-feature output'
assert 60<=args.network_bench_seconds<=1800
assert not args.network_bench_iram or args.network_bench=='baseline', 'IRAM comparison needs a fixed baseline trial'
assert not args.network_bench_sack or (args.network_bench=='baseline' and not args.network_bench_iram), 'SACK comparison needs its own fixed baseline image'
assert not args.network_bench_sack_ht or args.network_bench_sack,'HT follow-up requires the separate SACK trial'
assert not args.data_liveness or args.output, 'Data liveness needs a separate --output package'
assert not args.deferred_link or args.output, 'Deferred saved link needs a separate --output package'
assert not args.mbssid_beacon or args.beacon_trace, 'The Multiple BSSID fix needs --beacon-trace'
assert not args.beacon_trace or args.output, 'Beacon counters need a separate --output package'
assert args.beacon_inactive_seconds==6 or (args.output and args.network_policy=='awake' and not args.radio_baseline), 'Nondefault beacon timeout needs a separate awake full-feature output'
assert not args.radio_baseline or (args.output and args.runtime_trace and args.network_policy=='awake' and not args.mac_bench and not args.single_slot_1m and args.boot_grants is not True), 'Radio baseline requires a separate awake standard2MiB trace output without boot grants'
assert not args.runtime_trace or (args.output and not args.mac_bench and not args.single_slot_1m), 'Runtime trace requires a separate standard2MiB output'
assert not args.uart_direct or (args.output and not any((args.radio_baseline,args.radio_pacing,args.network_bench,args.runtime_trace,args.mac_bench,args.single_slot_1m)) and args.boot_grants is not False), 'Direct UART comparison requires separate full-feature2MiB output with stream diagnostics'
assert not args.lazy_client or (args.output and not any((args.uart_direct,args.radio_baseline,args.radio_pacing,args.network_bench,args.runtime_trace,args.mac_bench,args.single_slot_1m)) and args.boot_grants is not False), 'Lazy client comparison requires separate full-feature2MiB output and ordinary callbacks/diagnostics'
assert not args.crypto_speed or args.output, 'Use --output for the crypto speed comparison'
assert args.startup_trace is None or args.output, 'Use --output for explicit startup trace comparisons'
if args.startup_trace is None:args.startup_trace=not args.mac_bench
peer_profile=args.release_peer_cert
if peer_profile is None:args.release_peer_cert=not args.mac_bench
# Both sizes retain the same UzeNet services. The single-slot profile omits
# both OTA command engines; every application still passes the hard fit gate.
boot_enabled=args.boot_grants if args.boot_grants is not None else True
assert not args.radio_pacing or (args.output and boot_enabled and not args.radio_baseline and not args.single_slot_1m), 'Radio pacing needs separate full-feature2MiB output'
if args.radio_baseline:boot_enabled=False
ninja=shutil.which('ninja') or str(ROOT/'build/build-tools/bin/ninja')
if not pathlib.Path(ninja).is_file():
    raise SystemExit('Install ninja on PATH or: python3 -m pip install --target build/build-tools ninja==1.11.1.4')
if args.single_slot_1m and tree==(ROOT/'upstream/esp-at').resolve():
    raise SystemExit('Use an isolated --checkout for the 1 MiB profile.')
assert args.jobs>0,'--jobs must be positive'
assert not (peer_profile is not None and args.mac_bench), 'Use an ordinary TLS profile for peer-chain comparisons'
lock=json.loads((ROOT/'upstream.lock.json').read_text())
for repo,expected in ((tree,lock['commit']),(tree/'esp-idf',lock['sdk_commit'])):
    assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==expected
sdk=tree/'esp-idf'
# The old SDK's CMake check automatically clones even disabled components,
# without --depth. Verify exactly the enabled dependencies ourselves instead.
for relative in ('components/json/cJSON','components/lwip/lwip',
                 'components/mbedtls/mbedtls_v3/mbedtls','components/mqtt/esp-mqtt'):
    expected=subprocess.check_output(['git','-C',str(sdk),'ls-tree','HEAD',relative],text=True).split()[2]
    actual=subprocess.check_output(['git','-C',str(sdk/relative),'rev-parse','HEAD'],text=True).strip()
    assert actual==expected,'Unpinned SDK dependency: '+relative
if shutil.disk_usage(tree).free<200*1024*1024:
    raise SystemExit('Less than 200 MiB free; free space before the firmware build.')
config=tree/'sdkconfig'
if not config.exists():
    config.write_text((tree/'module_config/module_esp8266_default/sdkconfig.defaults').read_text()+
                      '\n'+(ROOT/'firmware/sdkconfig.un.defaults').read_text())
else:
    existing=config.read_text()
    assert 'CONFIG_UN_ENABLE=y' in existing, \
        'Existing sdkconfig does not enable pin-triggered Uzenet; update using menuconfig.'
assert 'CONFIG_UN_FAULT_INJECTION=y' not in config.read_text(),'Use a private test build; fault injection cannot be packaged for release'
assert 'CONFIG_ENABLE_COAP=y' not in config.read_text(),'This build recipe has not provisioned the optional CoAP dependency'
assert 'CONFIG_MBEDTLS_V3=y' in config.read_text(),'This recipe requires the pinned module TLS v3 profile'
from nano_profile import configure
config.write_text(configure(config.read_text(),args.nano))
# Retaining the parsed peer chain is optional; verification always runs.
# Explicitly select both branches so a later normal build restores the default.
lines=[line for line in config.read_text().splitlines() if 'CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE' not in line]
config.write_text('\n'.join(lines)+'\n'+('# CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE is not set' if args.release_peer_cert else 'CONFIG_MBEDTLS_SSL_KEEP_PEER_CERTIFICATE=y')+'\n')
# The SDK default is debug -Og. Select its supported size optimization -Os;
# no command families, assertions, credentials or partition settings change.
lines=[line for line in config.read_text().splitlines() if not any(
    name in line for name in ('CONFIG_COMPILER_OPTIMIZATION_LEVEL_DEBUG',
    'CONFIG_COMPILER_OPTIMIZATION_LEVEL_RELEASE','CONFIG_OPTIMIZATION_LEVEL_DEBUG',
    'CONFIG_OPTIMIZATION_LEVEL_RELEASE','CONFIG_MBEDTLS_SSL_OUT_CONTENT_LEN',
    'CONFIG_LWIP_DHCP_DOES_ARP_CHECK','CONFIG_LWIP_DHCP_RESTORE_LAST_IP',
    'CONFIG_BOOTLOADER_FAST_BOOT','CONFIG_LOG_BOOTLOADER_LEVEL',
    'CONFIG_MBEDTLS_ECP_FIXED_POINT_OPTIM'))]
config.write_text('\n'.join(lines)+'\nCONFIG_COMPILER_OPTIMIZATION_LEVEL_RELEASE=y\n'
                  'CONFIG_MBEDTLS_SSL_OUT_CONTENT_LEN=2048\n'
                  '# CONFIG_LWIP_DHCP_DOES_ARP_CHECK is not set\n'
                  'CONFIG_LWIP_DHCP_RESTORE_LAST_IP=y\n'
                  'CONFIG_BOOTLOADER_FAST_BOOT=y\n'
                  '# CONFIG_LOG_BOOTLOADER_LEVEL_NONE is not set\n'
                  'CONFIG_LOG_BOOTLOADER_LEVEL_ERROR=y\n'
                  '# CONFIG_LOG_BOOTLOADER_LEVEL_WARN is not set\n'
                  '# CONFIG_LOG_BOOTLOADER_LEVEL_INFO is not set\n'
                  '# CONFIG_LOG_BOOTLOADER_LEVEL_DEBUG is not set\n'
                  '# CONFIG_LOG_BOOTLOADER_LEVEL_VERBOSE is not set\n'
                  'CONFIG_LOG_BOOTLOADER_LEVEL=1\n'
                  'CONFIG_MBEDTLS_ECP_FIXED_POINT_OPTIM=y\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_LOW_LATENCY' not in line and 'CONFIG_UN_TLS_HANDSHAKE_NODELAY' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_LOW_LATENCY=y' if args.network_policy=='awake' else '# CONFIG_UN_LOW_LATENCY is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_STARTUP_TRACE' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_STARTUP_TRACE=y' if args.startup_trace else '# CONFIG_UN_STARTUP_TRACE is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_BEACON_INACTIVE_SECONDS' not in line]
config.write_text('\n'.join(lines)+'\nCONFIG_UN_BEACON_INACTIVE_SECONDS='+str(args.beacon_inactive_seconds)+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_BEACON_TRACE' not in line and 'CONFIG_UN_MBSSID_BEACON' not in line and 'CONFIG_UN_DATA_LIVENESS' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_BEACON_TRACE=y' if args.beacon_trace else '# CONFIG_UN_BEACON_TRACE is not set')+'\n'+('CONFIG_UN_MBSSID_BEACON=y' if args.mbssid_beacon else '# CONFIG_UN_MBSSID_BEACON is not set')+'\n'+('CONFIG_UN_DATA_LIVENESS=y\nCONFIG_UN_DATA_LIVENESS_INTERVAL_MS='+str(args.data_liveness_interval_ms) if args.data_liveness else '# CONFIG_UN_DATA_LIVENESS is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_DEFERRED_LINK' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_DEFERRED_LINK=y' if args.deferred_link else '# CONFIG_UN_DEFERRED_LINK is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_RUNTIME_TRACE' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_RUNTIME_TRACE=y' if args.runtime_trace else '# CONFIG_UN_RUNTIME_TRACE is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_RADIO_PACING' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_RADIO_PACING=y' if args.radio_pacing else '# CONFIG_UN_RADIO_PACING is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_UART_DIRECT' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_UART_DIRECT=y' if args.uart_direct else '# CONFIG_UN_UART_DIRECT is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_LAZY_CLIENT' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_LAZY_CLIENT=y' if args.lazy_client else '# CONFIG_UN_LAZY_CLIENT is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_NETWORK_BENCH' not in line]
bench=['CONFIG_UN_NETWORK_BENCH=y','CONFIG_UN_NETWORK_BENCH_SECONDS='+str(args.network_bench_seconds),
       'CONFIG_UN_NETWORK_BENCH_PROFILE='+str(0 if args.network_bench=='baseline' else -1),
       'CONFIG_UN_NETWORK_BENCH_IRAM=y' if args.network_bench_iram else '# CONFIG_UN_NETWORK_BENCH_IRAM is not set'] if args.network_bench else ['# CONFIG_UN_NETWORK_BENCH is not set']
bench+=['CONFIG_UN_NETWORK_BENCH_SACK=y' if args.network_bench_sack else '# CONFIG_UN_NETWORK_BENCH_SACK is not set']
bench+=['CONFIG_UN_NETWORK_BENCH_SACK_HT=y' if args.network_bench_sack_ht else '# CONFIG_UN_NETWORK_BENCH_SACK_HT is not set']
config.write_text('\n'.join(lines+bench)+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_UART_HANDOFF_FIX'not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_UART_HANDOFF_FIX=y'if args.uart_handoff_fix else'# CONFIG_UN_UART_HANDOFF_FIX is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_PACKET_FLIGHT'not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_PACKET_FLIGHT=y'if args.packet_flight else'# CONFIG_UN_PACKET_FLIGHT is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_RADIO_GENERATOR'not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_RADIO_GENERATOR=y'if args.radio_generator else'# CONFIG_UN_RADIO_GENERATOR is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_RADIO_GENERATOR_MATRIX'not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_RADIO_GENERATOR_MATRIX=y'if args.generator_matrix else'# CONFIG_UN_RADIO_GENERATOR_MATRIX is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_UART_PATH_TRACE'not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_UART_PATH_TRACE=y'if args.uart_path_trace else'# CONFIG_UN_UART_PATH_TRACE is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if not any(k in line for k in ('CONFIG_UN_RX_PATH_TRACE','CONFIG_UN_RX_PATH_COPY'))]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_RX_PATH_TRACE=y'if args.rx_path_trace else'# CONFIG_UN_RX_PATH_TRACE is not set')+'\n'+('CONFIG_UN_RX_PATH_COPY=y'if args.rx_path_trace=='copy'else'# CONFIG_UN_RX_PATH_COPY is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_LWIP_TCP_SACK_OUT' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_LWIP_TCP_SACK_OUT=y' if args.network_bench_sack else '# CONFIG_LWIP_TCP_SACK_OUT is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_CRYPTO_SPEED' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_CRYPTO_SPEED=y' if args.crypto_speed else '# CONFIG_UN_CRYPTO_SPEED is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_BOOT_STREAM' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_BOOT_STREAM=y' if boot_enabled else '# CONFIG_UN_BOOT_STREAM is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_RELAY' not in line]
config.write_text('\n'.join(lines)+'\n'+('# CONFIG_UN_RELAY is not set' if args.radio_baseline else 'CONFIG_UN_RELAY=y')+'\n')
assert not (args.mac_bench and args.single_slot_1m),'Use the normal 2 MiB bench profile'
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_MAC_BENCH' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_MAC_BENCH=y' if args.mac_bench else '# CONFIG_UN_MAC_BENCH is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_SMALL_ALLOC' not in line]
config.write_text('\n'.join(lines)+'\nCONFIG_UN_SMALL_ALLOC=y\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_COPROC' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_COPROC=y' if args.coproc else '# CONFIG_UN_COPROC is not set')+'\n'+('CONFIG_UN_COPROC_CPU_68K=y' if (args.coproc and args.with_68k) else '# CONFIG_UN_COPROC_CPU_68K is not set')+'\n')
voice_enabled=bool(args.coproc) and (args.voice if args.voice is not None else True)
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_VOICE' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_VOICE=y' if voice_enabled else '# CONFIG_UN_VOICE is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_LAN_ROOM' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_LAN_ROOM=y' if args.lan_room else '# CONFIG_UN_LAN_ROOM is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_MUX' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_MUX=y' if args.unmux else '# CONFIG_UN_MUX is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_BOOT6_HOST' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_BOOT6_HOST=y' if args.boot6 else '# CONFIG_UN_BOOT6_HOST is not set')+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_UART0_FAST' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_UART0_FAST=y' if args.uart0_fast else '# CONFIG_UN_UART0_FAST is not set')+'\n')
if args.coproc:
    coproc_trim = (
        'CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_', 'CONFIG_LOG_DEFAULT_LEVEL', 'CONFIG_LOG_COLORS',
        'CONFIG_LWIP_ESP_LWIP_ASSERT', 'CONFIG_LWIP_DNS_SUPPORT_MDNS_QUERIES',
        'CONFIG_LWIP_IPV6_AUTOCONFIG', 'CONFIG_LWIP_IPV6_MEMP_NUM_ND6_QUEUE', 'CONFIG_LWIP_IPV6_ND6_NUM_NEIGHBORS',
        'CONFIG_LWIP_IP6_FRAG', 'CONFIG_LWIP_IP4_FRAG', 'CONFIG_LWIP_IP4_REASSEMBLY',
        'CONFIG_LWIP_SO_LINGER', 'CONFIG_ENABLE_MDNS',
        'CONFIG_LWIP_MAX_ACTIVE_TCP', 'CONFIG_LWIP_MAX_LISTENING_TCP',
        'CONFIG_LWIP_MAX_RAW_PCBS', 'CONFIG_LWIP_MAX_UDP_PCBS', 'CONFIG_LWIP_MAX_SOCKETS',
        'CONFIG_ESP8266_WIFI_RX_BUFFER_NUM', 'CONFIG_ESP8266_WIFI_RX_PKT_NUM', 'CONFIG_ESP8266_WIFI_TX_PKT_NUM',
        'CONFIG_ESP_TIMER_TASK_STACK_SIZE',
        'CONFIG_AT_OTA_SSL_SUPPORT', 'CONFIG_AT_SIGNALING_COMMAND_SUPPORT', 'CONFIG_AT_USERWKMCU_COMMAND_SUPPORT',
        'CONFIG_ESP_TLS_PSK_VERIFICATION',
        'CONFIG_MBEDTLS_ERROR_STRINGS', 'CONFIG_MBEDTLS_PEM_WRITE_C',
        'CONFIG_MBEDTLS_X509_CRL_PARSE_C', 'CONFIG_MBEDTLS_X509_CSR_PARSE_C',
        'CONFIG_MBEDTLS_PKCS7_C', 'CONFIG_MBEDTLS_CCM_C', 'CONFIG_MBEDTLS_DHM_C',
        'CONFIG_MBEDTLS_PSK_MODES', 'CONFIG_MBEDTLS_KEY_EXCHANGE_PSK',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_DHE_PSK', 'CONFIG_MBEDTLS_KEY_EXCHANGE_ECDHE_PSK',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_RSA_PSK', 'CONFIG_MBEDTLS_KEY_EXCHANGE_DHE_RSA',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_RSA',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_ECDH_RSA', 'CONFIG_MBEDTLS_KEY_EXCHANGE_ECDH_ECDSA',
        'CONFIG_MBEDTLS_ECP_NIST_OPTIM', 'CONFIG_MBEDTLS_ECP_FIXED_POINT_OPTIM',
        'CONFIG_MBEDTLS_ECDSA_DETERMINISTIC',
        'CONFIG_MBEDTLS_SSL_RENEGOTIATION', 'CONFIG_MBEDTLS_SSL_ALPN',
        'CONFIG_MBEDTLS_CLIENT_SSL_SESSION_TICKETS',
        'CONFIG_MBEDTLS_TLS_SERVER_AND_CLIENT', 'CONFIG_MBEDTLS_TLS_SERVER',
        'CONFIG_MBEDTLS_TLS_CLIENT_ONLY', 'CONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS',
        'CONFIG_MBEDTLS_ECP_DP_BP256R1_ENABLED', 'CONFIG_MBEDTLS_ECP_DP_BP384R1_ENABLED',
        'CONFIG_MBEDTLS_ECP_DP_BP512R1_ENABLED', 'CONFIG_MBEDTLS_ECP_DP_SECP192K1_ENABLED',
        'CONFIG_MBEDTLS_ECP_DP_SECP192R1_ENABLED', 'CONFIG_MBEDTLS_ECP_DP_SECP224K1_ENABLED',
        'CONFIG_MBEDTLS_ECP_DP_SECP224R1_ENABLED', 'CONFIG_MBEDTLS_ECP_DP_SECP256K1_ENABLED',
        'CONFIG_MBEDTLS_ECP_DP_SECP384R1_ENABLED', 'CONFIG_MBEDTLS_ECP_DP_SECP521R1_ENABLED',
        'CONFIG_LTM_FAST',
        'CONFIG_LWIP_SO_RCVBUF',
    )
    lines=[line for line in config.read_text().splitlines() if not any(
        line.startswith(k) or line.startswith('# '+k) for k in coproc_trim)]
    config.write_text('\n'.join(lines)+(
        '\nCONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_SILENT=y\n'
        '# CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_ENABLE is not set\n'
        '# CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_DISABLE is not set\n'
        'CONFIG_LOG_DEFAULT_LEVEL_NONE=y\n'
        '# CONFIG_LOG_DEFAULT_LEVEL_ERROR is not set\n'
        'CONFIG_LOG_DEFAULT_LEVEL=0\n'
        '# CONFIG_LOG_COLORS is not set\n'
        '# CONFIG_LWIP_ESP_LWIP_ASSERT is not set\n'
        '# CONFIG_LWIP_DNS_SUPPORT_MDNS_QUERIES is not set\n'
        '# CONFIG_ENABLE_MDNS is not set\n'
        '# CONFIG_LWIP_IPV6_AUTOCONFIG is not set\n'
        'CONFIG_LWIP_IPV6_MEMP_NUM_ND6_QUEUE=1\n'
        'CONFIG_LWIP_IPV6_ND6_NUM_NEIGHBORS=1\n'
        '# CONFIG_LWIP_IP6_FRAG is not set\n'
        '# CONFIG_LWIP_IP4_FRAG is not set\n'
        '# CONFIG_LWIP_IP4_REASSEMBLY is not set\n'
        '# CONFIG_LWIP_SO_LINGER is not set\n'
        'CONFIG_LWIP_MAX_ACTIVE_TCP=8\n'
        'CONFIG_LWIP_MAX_LISTENING_TCP=4\n'
        'CONFIG_LWIP_MAX_RAW_PCBS=4\n'
        'CONFIG_LWIP_MAX_UDP_PCBS=8\n'
        'CONFIG_LWIP_MAX_SOCKETS=8\n'
        'CONFIG_ESP8266_WIFI_RX_BUFFER_NUM=14\n'
        'CONFIG_ESP8266_WIFI_RX_PKT_NUM=6\n'
        'CONFIG_ESP8266_WIFI_TX_PKT_NUM=4\n'
        'CONFIG_ESP_TIMER_TASK_STACK_SIZE=2048\n'
        '# CONFIG_AT_OTA_SSL_SUPPORT is not set\n'
        '# CONFIG_AT_SIGNALING_COMMAND_SUPPORT is not set\n'
        '# CONFIG_AT_USERWKMCU_COMMAND_SUPPORT is not set\n'
        '# CONFIG_ESP_TLS_PSK_VERIFICATION is not set\n'
        '# CONFIG_MBEDTLS_ERROR_STRINGS is not set\n'
        '# CONFIG_MBEDTLS_PEM_WRITE_C is not set\n'
        '# CONFIG_MBEDTLS_X509_CRL_PARSE_C is not set\n'
        '# CONFIG_MBEDTLS_X509_CSR_PARSE_C is not set\n'
        '# CONFIG_MBEDTLS_PKCS7_C is not set\n'
        '# CONFIG_MBEDTLS_CCM_C is not set\n'
        '# CONFIG_MBEDTLS_DHM_C is not set\n'
        '# CONFIG_MBEDTLS_PSK_MODES is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_PSK is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_DHE_PSK is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_ECDHE_PSK is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_RSA_PSK is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_DHE_RSA is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_RSA is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_ECDH_RSA is not set\n'
        '# CONFIG_MBEDTLS_KEY_EXCHANGE_ECDH_ECDSA is not set\n'
        'CONFIG_MBEDTLS_ECP_NIST_OPTIM=y\n'
        '# CONFIG_MBEDTLS_ECP_FIXED_POINT_OPTIM is not set\n'
        '# CONFIG_MBEDTLS_ECDSA_DETERMINISTIC is not set\n'
        '# CONFIG_MBEDTLS_SSL_RENEGOTIATION is not set\n'
        '# CONFIG_MBEDTLS_SSL_ALPN is not set\n'
        'CONFIG_MBEDTLS_CLIENT_SSL_SESSION_TICKETS=y\n'
        '# CONFIG_MBEDTLS_TLS_SERVER_AND_CLIENT is not set\n'
        '# CONFIG_MBEDTLS_TLS_SERVER is not set\n'
        'CONFIG_MBEDTLS_TLS_CLIENT_ONLY=y\n'
        '# CONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_BP256R1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_BP384R1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_BP512R1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_SECP192K1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_SECP192R1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_SECP224K1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_SECP224R1_ENABLED is not set\n'
        '# CONFIG_MBEDTLS_ECP_DP_SECP256K1_ENABLED is not set\n'
        'CONFIG_MBEDTLS_ECP_DP_SECP384R1_ENABLED=y\n'
        '# CONFIG_MBEDTLS_ECP_DP_SECP521R1_ENABLED is not set\n'
        '# CONFIG_LTM_FAST is not set\n'
        '# CONFIG_LWIP_SO_RCVBUF is not set\n'))
slim_tls = args.slim_tls if args.slim_tls is not None else bool(args.coproc)
if slim_tls:
    # Keep full TLS 1.2 client + mutual TLS (ECDHE_RSA, ECDHE_ECDSA, RSA, AES-GCM/CBC,
    # SHA-256, client session tickets); drop unused TLS server, PSK, DHE, static ECDH,
    # renegotiation and legacy ciphers (~60-80 KiB flash reclaimed for unified COPROC+BL6).
    slim_disable = (
        'CONFIG_MBEDTLS_TLS_SERVER_AND_CLIENT',
        'CONFIG_MBEDTLS_TLS_SERVER_ONLY',
        'CONFIG_MBEDTLS_TLS_SERVER',
        'CONFIG_MBEDTLS_SERVER_SSL_SESSION_TICKETS',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_PSK',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_DHE_PSK',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_ECDHE_PSK',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_RSA_PSK',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_RSA',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_DHE_RSA',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_ECDH_ECDSA',
        'CONFIG_MBEDTLS_KEY_EXCHANGE_ECDH_RSA',
        'CONFIG_MBEDTLS_SSL_RENEGOTIATION',
        'CONFIG_MBEDTLS_CAMELLIA_C',
        'CONFIG_MBEDTLS_DES_C',
        'CONFIG_MBEDTLS_BLOWFISH_C',
        'CONFIG_MBEDTLS_RIPEMD160_C',
    )
    slim_enable = ('CONFIG_MBEDTLS_TLS_CLIENT_ONLY', 'CONFIG_MBEDTLS_TLS_CLIENT')
    all_slim = slim_disable + slim_enable
    lines=[line for line in config.read_text().splitlines() if not any(
        line.startswith(k+'=') or line.startswith('# '+k+' ') for k in all_slim)]
    lines.extend(k+'=y' for k in slim_enable)
    lines.extend('# '+k+' is not set' for k in slim_disable)
    config.write_text('\n'.join(lines)+'\n')
no_ipv6 = args.no_ipv6 if args.no_ipv6 is not None else bool(args.coproc)
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_NO_IPV6' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_NO_IPV6=y' if no_ipv6 else '# CONFIG_UN_NO_IPV6 is not set')+'\n')
if '# CONFIG_LWIP_IPV6 is not set' in config.read_text():
    lines=[line for line in config.read_text().splitlines() if not (line.startswith('CONFIG_LWIP_IPV6=') or line.startswith('# CONFIG_LWIP_IPV6 is'))]
    config.write_text('\n'.join(lines)+'\nCONFIG_LWIP_IPV6=y\n')
if args.single_slot_1m:
    lines=[line for line in config.read_text().splitlines() if 'CONFIG_AT_OTA_SUPPORT' not in line]
    config.write_text('\n'.join(lines)+'\n# CONFIG_AT_OTA_SUPPORT is not set\n')
subprocess.check_call([sys.executable,str(ROOT/'tools/build_lan_page.py')])
subprocess.check_call([sys.executable,str(ROOT/'tools/apply_overlay.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_failure_hooks.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_transport_hooks.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_close_hooks.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_tls_lifetime.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_malloc_hook.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_tls_buffers.py'),str(tree)])
# Exercise the actual patched TCP stack before producing an ESP8266 image.
# This needs only the host C compiler already required by the build tools.
subprocess.check_call([sys.executable,str(ROOT/'tools/check_tcp_recovery.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_tcp_wnd.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_rx_filter.py'),'--checkout',str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_feature_policy.py')])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_at17.py')])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_nothrow_alloc.py')])
subprocess.check_call([sys.executable,str(ROOT/'tools/check_user_ota.py'),str(tree)])
subprocess.check_call([sys.executable,str(ROOT/'tests/test_nano_profile.py')])
if args.uart_direct:subprocess.check_call([sys.executable,str(ROOT/'tools/check_uart_direct.py')])
if args.uart0_fast:subprocess.check_call([sys.executable,str(ROOT/'tools/check_uart0_fast.py')])
if args.lazy_client:subprocess.check_call([sys.executable,str(ROOT/'tools/check_lazy_client.py')])
if args.network_bench:subprocess.check_call([sys.executable,str(ROOT/'tools/check_network_bench.py'),'--checkout',str(tree)])
if args.uart_handoff_fix:subprocess.check_call([sys.executable,str(ROOT/'tools/check_uart_handoff.py')])
if args.packet_flight:subprocess.check_call([sys.executable,str(ROOT/'tools/check_packet_flight.py')])
if args.generator_matrix:subprocess.check_call([sys.executable,str(ROOT/'tools/check_generator_matrix.py')])
if args.uart_path_trace:
    subprocess.check_call([sys.executable,str(ROOT/'tools/check_uart_path.py')])
    subprocess.check_call([sys.executable,str(ROOT/'tools/check_packet_path.py')])
if args.rx_path_trace:subprocess.check_call([sys.executable,str(ROOT/'tools/check_rx_path.py'),'--checkout',str(tree)])
if args.network_bench_sack:subprocess.check_call([sys.executable,str(ROOT/'tools/check_tcp_sack.py'),str(tree)])
if args.network_bench_sack_ht:subprocess.check_call([sys.executable,str(ROOT/'tools/check_network_bench_sack_ht.py')])
if args.single_slot_1m:
    module=tree/'module_config/module_esp8266_default'
    (module/'partitions_at.csv').write_text(
        'otadata,data,ota,0x9000,8K\n'
        'nvs,data,nvs,0xB000,20K\n'
        'ota_0,app,ota_0,0x10000,0xD0000\n'
        'at_customize,0x40,0,0xE0000,0x20000\n')
    # Read the pinned baseline, never another checkout's possibly relocated CSV.
    original=subprocess.check_output(['git','-C',str(tree),'show',
        'HEAD:module_config/module_esp8266_default/at_customize.csv'],text=True)
    rows=[]
    for line in original.splitlines():
        if line and not line.startswith('#'):
            fields=line.split(','); fields[3]=hex(int(fields[3],0)-0x10000); line=','.join(fields)
        rows.append(line)
    (module/'at_customize.csv').write_text('\n'.join(rows)+'\n')
    overrides={'CONFIG_ESPTOOLPY_FLASHSIZE_1MB':'y','CONFIG_ESPTOOLPY_FLASHSIZE_2MB':'n',
        'CONFIG_ESPTOOLPY_FLASHSIZE':'"1MB"','CONFIG_SPI_FLASH_SIZE':'0x100000',
        'CONFIG_ESPTOOLPY_FLASHFREQ_80M':'n','CONFIG_ESPTOOLPY_FLASHFREQ_40M':'y',
        'CONFIG_ESPTOOLPY_FLASHFREQ':'"40m"','CONFIG_SPI_FLASH_FREQ':'0x0',
        'CONFIG_AT_CUSTOMIZED_PARTITION_TABLE_OFFSET':'0xE0000','CONFIG_AT_OTA_SUPPORT':'n'}
    lines=[line for line in config.read_text().splitlines() if not any(
        line.startswith(key+'=') or line.startswith('# '+key+' ') for key in overrides)]
    config.write_text('\n'.join(lines+[k+'='+v if v!='n' else '# '+k+' is not set' for k,v in overrides.items()])+'\n')
lines=[line for line in config.read_text().splitlines() if 'CONFIG_UN_LAN_TERMINAL' not in line]
config.write_text('\n'.join(lines)+'\n'+('CONFIG_UN_LAN_TERMINAL=y' if args.lan_terminal else '# CONFIG_UN_LAN_TERMINAL is not set')+'\n')
version=sdk/'version.txt'
version_text='v3.4-'+lock['sdk_commit'][:8]+'\n'
if not version.exists():version.write_text(version_text)
else:assert version.read_text()==version_text,'Unexpected SDK version metadata'
module_info=tree/'build/module_info.json'
module_info.parent.mkdir(exist_ok=True)
profile={'platform':'PLATFORM_ESP8266','module':'WROOM-02','silence':0}
if module_info.exists():
    current=json.loads(module_info.read_text())
    assert all(current.get(k)==v for k,v in profile.items()),'Unexpected module build profile'
else:module_info.write_text(json.dumps(profile,indent=2)+'\n')

env=os.environ.copy()
env.update(IDF_PATH=str(tree/'esp-idf'),ESP_AT_PROJECT_PATH=str(tree),
    ESP_AT_PROJECT_PLATFORM='PLATFORM_ESP8266',ESP_AT_MODULE_NAME='WROOM-02',SILENCE='0',
    PYTHONPATH=str(args.python_deps.resolve())+os.pathsep+env.get('PYTHONPATH',''),
    PATH=str(args.compiler_bin)+os.pathsep+env['PATH'])
subprocess.check_call([sys.executable,str(tree/'esp-idf/tools/check_python_dependencies.py')],env=env)
extra_flags=''
if args.coproc:
    trim_hdr=tree/'build/un_mbedtls_trim.h'
    trim_hdr.parent.mkdir(exist_ok=True)
    trim_hdr.write_text(
        '#define MBEDTLS_AES_ROM_TABLES\n'
        '#define MBEDTLS_AES_FEWER_TABLES\n'
        '#define MBEDTLS_SHA256_SMALLER\n'
        '#define MBEDTLS_SHA512_SMALLER\n'
        '#undef MBEDTLS_ECP_WINDOW_SIZE\n'
        '#define MBEDTLS_ECP_WINDOW_SIZE 2\n'
        '#undef MBEDTLS_MPI_WINDOW_SIZE\n'
        '#define MBEDTLS_MPI_WINDOW_SIZE 3\n'
        '#undef MBEDTLS_PSA_CRYPTO_C\n'
        '#undef MBEDTLS_PSA_CRYPTO_CLIENT\n'
        '#undef MBEDTLS_PSA_CRYPTO_STORAGE_C\n'
        '#undef MBEDTLS_PSA_ITS_FILE_C\n'
        '#undef MBEDTLS_USE_PSA_CRYPTO\n'
        '#undef MBEDTLS_LMS_C\n'
        '#undef MBEDTLS_LMOTS_C\n'
        '#undef MBEDTLS_CMAC_C\n'
        '#undef MBEDTLS_X509_CREATE_C\n'
        '#undef MBEDTLS_X509_CRT_WRITE_C\n'
        '#undef MBEDTLS_X509_CSR_WRITE_C\n'
        '#undef MBEDTLS_SSL_CONTEXT_SERIALIZATION\n'
        '#undef MBEDTLS_SSL_EXPORT_KEYS\n'
        '#undef MBEDTLS_SHA1_C\n'
        '#undef MBEDTLS_MD5_C\n'
        '#undef MBEDTLS_PKCS1_V21\n'
        '#undef MBEDTLS_X509_RSASSA_PSS_SUPPORT\n'
        '#undef MBEDTLS_TLS_DEFAULT_ALLOW_SHA1_IN_KEY_EXCHANGE\n'
        '#undef MBEDTLS_CIPHER_PADDING_ONE_AND_ZEROS\n'
        '#undef MBEDTLS_CIPHER_PADDING_ZEROS_AND_LEN\n'
        '#undef MBEDTLS_CIPHER_PADDING_ZEROS\n'
        '#undef MBEDTLS_SSL_ALL_ALERT_MESSAGES\n'
        '#undef MBEDTLS_SSL_MAX_FRAGMENT_LENGTH\n'
        '#undef MBEDTLS_SSL_FALLBACK_SCSV\n'
        '#undef MBEDTLS_PK_PARSE_EC_EXTENDED\n'
        '#undef MBEDTLS_PK_PARSE_EC_COMPRESSED\n'
        '#undef MBEDTLS_PK_RSA_ALT_SUPPORT\n'
        '#undef MBEDTLS_GENPRIME\n'
        '#undef MBEDTLS_FS_IO\n'
        '#undef MBEDTLS_CERTS_C\n'
        '#undef MBEDTLS_VERSION_C\n'
        '#undef MBEDTLS_VERSION_FEATURES\n'
        '#undef MBEDTLS_HMAC_DRBG_C\n'
        '#undef MBEDTLS_SSL_CACHE_C\n'
        '#undef MBEDTLS_SSL_COOKIE_C\n'
        '#undef MBEDTLS_ARIA_C\n'
        '#undef MBEDTLS_SELF_TEST\n'
        '#undef MBEDTLS_CIPHER_MODE_CFB\n'
        '#undef MBEDTLS_CIPHER_MODE_OFB\n'
        '#undef MBEDTLS_CIPHER_MODE_XTS\n'
        '#undef MBEDTLS_SSL_CBC_RECORD_SPLITTING\n'
        '#undef MBEDTLS_PKCS12_C\n'
        '#undef MBEDTLS_PKCS5_C\n')
    # In this SDK, CONFIG_..._ASSERTIONS_SILENT covers only ESP_ERROR_CHECK().
    # Make assert() silent too, as later ESP-IDF versions do. The check and the
    # restart stay; only the stored text, function and file names go. abort()
    # still prints the address. The flag makes existing build folders recompile.
    (tree/'build/assert.h').write_text(
        '#include_next <assert.h>\n'
        '#include <stdlib.h>\n'
        '#ifndef NDEBUG\n'
        '#undef assert\n'
        '#define assert(e) ((e) ? (void)0 : abort())\n'
        '#endif\n')
    extra_flags=' -fmerge-all-constants -I'+str(tree/'build')+' -DMBEDTLS_USER_CONFIG_FILE=\\"un_mbedtls_trim.h\\" -DUN_SILENT_ASSERT=1'
# Relative assertion paths keep firmware reproducible and save flash on 1/2 MiB.
subprocess.check_call(['cmake','-S',str(tree),'-B',str(tree/'build'),'-G','Ninja',
    '-DCMAKE_MAKE_PROGRAM='+ninja,
    '-DPYTHON='+sys.executable,'-DIDF_TARGET=esp8266',
    '-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE','-DGIT_FOUND=FALSE',
    *['-DCMAKE_'+lang+'_FLAGS=-mlongcalls -Wno-frame-address -fmacro-prefix-map='+str(tree)+'/='+extra_flags
      for lang in ('C','CXX')]],env=env,cwd=tree)
# This SDK's external bootloader project does not inherit PYTHON or the Git
# discovery options. Seed its cache through CMake, without editing SDK sources.
subprocess.check_call(['cmake','-S',str(sdk/'components/bootloader/subproject'),
    '-B',str(tree/'build/bootloader'),'-G','Ninja',
    '-DCMAKE_MAKE_PROGRAM='+ninja,
    '-DSDKCONFIG='+str(config),'-DIDF_PATH='+str(sdk),'-DIDF_TARGET=esp8266',
    '-DPYTHON='+sys.executable,'-DPYTHON_DEPS_CHECKED=1',
    '-DEXTRA_COMPONENT_DIRS='+str(sdk/'components/bootloader'),
    '-DLEGACY_INCLUDE_COMMON_HEADERS=',
    '-DCMAKE_DISABLE_FIND_PACKAGE_Git=TRUE','-DGIT_FOUND=FALSE'],env=env,cwd=tree)
subprocess.check_call(['cmake','--build',str(tree/'build'),'--','-j'+str(args.jobs)],env=env,cwd=tree)
package=[sys.executable,str(ROOT/'tools/package_firmware.py'),
    '--checkout',str(tree),'--compiler-bin',str(args.compiler_bin)]
if not args.nano:package+=['--full-at-services']
if args.lan_terminal:package+=['--lan-terminal']
if args.output:
    package+=['--output',str(args.output.resolve()),'--report',str(args.output.resolve()/'package-report.json')]
    if args.radio_baseline:package+=['--radio-baseline']
    if args.uart_direct:package+=['--uart-direct']
    if args.lazy_client:package+=['--lazy-client']
    if args.rx_path_trace:package+=['--rx-path-trace',args.rx_path_trace]
    if args.uart_path_trace:package+=['--uart-path-trace']
    if args.radio_generator:package+=['--radio-generator']
    if args.generator_matrix:package+=['--generator-matrix']
    if args.packet_flight:package+=['--packet-flight']
    if args.uart_handoff_fix:package+=['--uart-handoff-fix']
    if args.radio_pacing:package+=['--radio-pacing']
    if args.network_bench:package+=['--network-bench']
    if args.network_bench_sack:package+=['--network-bench-sack']
    if args.network_bench_sack_ht:package+=['--network-bench-sack-ht']
    if args.beacon_inactive_seconds!=6:package+=['--beacon-inactive-seconds',str(args.beacon_inactive_seconds)]
elif args.network_policy=='legacy':
    package+=['--output',str(ROOT/'build/dist/network-legacy'),'--report',str(ROOT/'build/package-report-network-legacy.json')]
elif peer_profile is not None:
    suffix='tls-release-peer-cert' if args.release_peer_cert else 'tls-keep-peer-cert'
    package+=['--output',str(ROOT/'build/dist'/suffix),'--report',str(ROOT/('build/package-report-'+suffix+'.json'))]
elif args.mac_bench:
    package+=['--allow-mac-bench','--output',str(ROOT/'build/dist/mac-bench'),'--report',str(ROOT/'build/package-report-mac-bench.json')]
elif args.single_slot_1m:
    suffix='1m' if boot_enabled else '1m-no-boot-grants'
    package+=['--output',str(ROOT/('build/dist/uzebox-'+suffix)),'--report',str(ROOT/('build/package-report-'+suffix+'.json'))]
elif args.boot_grants is True:
    package+=['--output',str(ROOT/'build/dist/boot-grants'),'--report',str(ROOT/'build/package-report-boot-grants.json')]
elif args.boot_grants is False:
    package+=['--output',str(ROOT/'build/dist/no-boot-grants'),'--report',str(ROOT/'build/package-report-no-boot-grants.json')]
subprocess.check_call(package,env=env)
print('Firmware linked and application-only bundle verified. Nothing was flashed.')

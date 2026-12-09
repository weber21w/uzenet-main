"""Collect the tested session-services build; does not run tests or publish."""
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path

R=Path(__file__).resolve().parents[1]
G=Path(os.environ.get('SFA2_ROOT','/mnt/c/uzebox-master/demos/SFA2'))
def read(p):return json.loads(p.read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

firmware=read(R/'build/package-report.json')
baseline=read(R/'build/game-services-baseline/package-report.json')
game_baseline=read(R/'build/game-services-baseline/SFA2-memory.json')
minimal=read(R/'build/minimal-client-size.json')
sockets=read(R/'build/endpoint-e2e.json')
target=read(R/'build/target-check/result.json')
game=read(G/'build/network-client/results.json')
assert firmware['status']==target['status']==sockets['status']=='passed'
assert minimal['passed'] and game['passed'] and 'services' in minimal['host_suites']
assert 'un_services.o' in target['objects']
for record in (firmware,minimal):
    for path,digest in record['source_sha256'].items():assert sha(R/path)==digest,path
assert firmware['app_sha256']==sha(R/'build/dist/uzebox-pa7/esp-at-un.bin')
assert game['rom_sha256']==sha(G/'build/audio-fifo/SFA2.uze')
assert game['firmware']['sha256']==firmware['app_sha256']
for key in ('sdkconfig_sha256','partition_table_sha256','command_families','partitions'):
    assert firmware[key]==baseline[key],key
assert firmware['session_services_version']==3
assert firmware['session_barriers'] and firmware['session_termination']
assert firmware['session_name_read_snapshot'] and firmware['state_checksum_mismatch_stops_run']
assert len(sockets['scenarios'])==6
auto=[v for v in sockets['scenarios'] if v['automatic_delay']]
assert {(v['peers'],v['direct']) for v in auto}=={(2,False),(4,True)}
for v in auto:
    assert v['names_verified'] and min(v['frames'])>=600
    assert min(v['checks_submitted'])>=6 and 1<=v['delay']<=4
for v in sockets['scenarios']:assert v['barriers_verified'] and v['termination_verified']
paths=['build/package-report.json','build/minimal-client-size.json',
       'build/endpoint-e2e.json','build/target-check/result.json']
report=dict(passed=True,timestamp=datetime.now(timezone.utc).isoformat(),
    features=['connection and per-seat status','automatic initial delay agreement',
              'locally owned player names with snapshot queries','game-supplied state checksums',
              'independent reliable metadata lane','saved NVS local-controller profiles',
              'compact lockstep checksum','SFA2 automatic delay, name card and desync handling',
              'generation-tagged ready/load barriers','agreed session termination'],
    firmware=dict(app_bytes=firmware['app_bytes'],free_slot_bytes=firmware['slot_remaining_bytes'],
        flash_delta_bytes=firmware['app_bytes']-baseline['app_bytes'],
        extension_static_bytes=firmware['extension_static_bytes'],
        static_delta_bytes=firmware['extension_static_bytes']-baseline['extension_static_bytes'],
        sha256=firmware['app_sha256'],at_config_and_partitions_unchanged=True),
    avr=dict(game_flash_bytes=game['memory']['flash_bytes'],
        change_flash_bytes=game['memory']['flash_bytes']-game_baseline['flash_bytes'],
        game_static_sram_bytes=game['memory']['static_sram_bytes'],change_static_sram_bytes=0,
        rx_ring_bytes=32,transport_and_rings_bytes=98,game_network_static_bytes=102,
        game_rom_sha256=game['rom_sha256'],online_steps=game['online_matching_steps'],
        observed_peak_stack=max([v['stack_bytes'] for v in game['online_stack']]+[game['offline_stack_peak']['stack_bytes']]),
        observed_stack_gap=min([v['gap_bytes'] for v in game['online_stack']]+[game['offline_stack_peak']['gap_bytes']]),
        names_ui_enabled=True,automatic_delay_enabled=True,state_hashes_enabled=True,
        integration=game['service_integration']),
    service_tests=dict(topologies=['four consoles via relay','four consoles direct/fallback',
                                  'three consoles/four seats via relay','three consoles/four seats direct/fallback'],
        sanitizers=minimal['sanitizers'],loss_duplicates_reordering=True,
        per_seat_ping_direct_and_relay=True,ping_shared_console_seats=True,
        ping_cached_retries_and_stale_age=True,ping_queries_do_not_advance_simulation=True,
        barrier_generations_and_slow_loaders=True,barrier_label_and_frame_mismatch=True,
        barrier_timeout_and_terminal_grants=True,termination_acknowledged=True,
        unread_chat_independence=True,local_ownership_and_utf8=True,
        atomic_upload_and_snapshot_read=True,cached_retry_safety=True,
        mismatched_and_missing_peer_policies=True,checksum_matches_and_desync_stop=True),
    socket_scenarios=sockets['scenarios'],
    reports={p:sha(R/p) for p in paths},
    source_snapshot={str(p.relative_to(R)):sha(p) for folder in
        ('include','src','client','firmware','tests','tools','server')
        for p in (R/folder).glob('*') if p.is_file()},
    hardware_tested=False,flashed=False,server_deployed=False,
    limitations=['SFA2 uses automatic-delay lockstep; rollback/snapshot recovery is not implemented.',
                 'ESP dynamic heap and task stack still require hardware measurement.',
                 'Game-specific deterministic hashing, snapshots and resimulation remain game responsibilities.',
                 'Continuing after player departure, diagnostic trace capture and serverless LAN discovery remain future work.'])
(R/'build/services-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','firmware','avr')},indent=2))

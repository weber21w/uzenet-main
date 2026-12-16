#!/usr/bin/env python3
"""Optional real AVR / private Room integration test (requires loopback sockets)."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', type=Path, required=True, help='TLS-enabled CUzeboxEX')
    parser.add_argument('--server-root', type=Path, required=True, help='Uzenet server checkout')
    parser.add_argument('--work-dir', type=Path)
    parser.add_argument('--emulator-tools', type=Path,
                        default=ROOT.parents[1] / 'tools/CUzeboxEX/tools')
    args = parser.parse_args()
    sys.path.insert(0, str(args.emulator_tools.resolve()))
    from uzenet_local import LocalNetwork, port
    from cuzebox_api import CUzeBoxApi

    work = args.work_dir or Path(tempfile.mkdtemp(prefix='uze8ball-pair-parent-')) / 'session'
    network = LocalNetwork(args.server_root, work)
    apis = []
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-S', str(ROOT / 'default/Uze8Ball.elf')], text=True).splitlines():
        fields = line.split()
        if len(fields) == 4 and fields[0].startswith('0080'):
            symbols[fields[3].split('.lto_priv')[0]] = (int(fields[0], 16) - 0x800000, int(fields[1], 16))

    def read(api, name):
        address, size = symbols[name]
        return api.command(f'READ_MEM SRAM {address} {size}')['values']

    def status():
        return [dict(state=read(a, 'gState')[0], phase=read(a, 'phase')[0],
                     playing=read(a, 'gNetPlaying')[0], frames=read(a, 'gNetFrames')[0],
                     error=read(a, 'error')[0]) for a in apis]

    def run(frames):
        for api in apis:
            assert api.command(f'RUN_FRAMES {frames}')['ok']
        for api in apis:
            api.wait_run_complete(30)

    def press(mask, frames=24):
        for api in apis:
            assert api.command(f'SET_INPUT 0 {mask} {frames}')['ok']
        run(frames + 16)

    def healthy():
        result = status()
        assert all(s['playing'] and not s['error'] and s['phase'] != 7 for s in result), result
        return result

    receipt = {}
    try:
        network.start()
        for i, record in enumerate(network.identities):
            config = record['config']
            config.write_text(config.read_text().replace('ResidentBootloader=1', 'ResidentBootloader=0'))
            api_port = port()
            network.launch([args.emulator.resolve(), '--headless', '--unthrottled',
                            '--config', config, '--api-port', str(api_port), ROOT / 'default/Uze8Ball.uze'],
                           cwd=config.parent,
                           env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'),
                           name=f'emulator-{i+1}')
            api = CUzeBoxApi(port=api_port)
            api.wait_ready(20)
            apis.append(api)
        run(180)
        press(128, 12)  # SNES Right: select ONLINE
        press(8, 12)    # Start: matchmaking
        for _ in range(30):
            run(60)
            result = status()
            assert all(s['phase'] != 7 for s in result), result
            if all(s['playing'] for s in result):
                break
        else:
            raise AssertionError(f'Matchmaking timed out: {result}')
        receipt['matched'] = healthy()
        press(2)  # Y: place cue
        assert all(s['state'] == 4 for s in healthy())
        press(2)  # Y: shoot
        for _ in range(40):
            run(120)
            result = healthy()
            if all(s['frames'] >= 140 for s in result):
                break
        else:
            raise AssertionError(f'Did not cross two state checks: {result}')
        receipt['after_break_and_checks'] = result
        # Both players can request pause; only the active seat's pad is used.
        press(8, 48)
        assert all(s['state'] == 2 for s in healthy())
        receipt['paused'] = healthy()
        press(8, 48)
        assert all(s['state'] != 2 for s in healthy())
        # Local quit remains available during a missing grant; then rejoin.
        press(5, 24)  # B+Select
        run(180)
        assert all(s['state'] == 0 and not s['playing'] for s in status())
        press(8, 12)
        for _ in range(30):
            run(60)
            result = status()
            assert all(s['phase'] != 7 for s in result), result
            if all(s['playing'] for s in result):
                break
        else:
            raise AssertionError(f'Rejoin timed out: {result}')
        receipt['rejoined'] = healthy()
        assert all(s['state'] == 3 for s in receipt['rejoined'])
        for i, api in enumerate(apis):
            info = api.command('SCREENSHOT_CAPTURE')
            picture = bytearray()
            for offset in range(0, info['size'], 2048):
                length = min(2048, info['size'] - offset)
                picture.extend(api.command(f'SCREENSHOT_READ {offset} {length}')['values'])
            (work / f'player-{i+1}.png').write_bytes(picture)
        (work / 'result.json').write_text(json.dumps(receipt, indent=2) + '\n')
        print(f'PASS: paired AVR matchmaking, break, state checks, pause, exit and rejoin; receipts: {work}')
    finally:
        for api in apis:
            api.close()
        network.stop()


if __name__ == '__main__':
    main()

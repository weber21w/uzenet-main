"""Connect a real Atari/FujiNet client to CUzeboxEX through a local relay."""
import argparse
import json
from pathlib import Path
import socket
import subprocess
import threading
import time

from adapter import read_exact
from reversi_tcp import ReversiGateway
from reversi_wire_fixture import Relay


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator', required=True)
    parser.add_argument('--fujinet-sd', required=True, type=Path,
                        help='Dedicated test FujiNet-PC SD directory')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    out = root / 'build/fujinet/reversi/real-atari'
    out.mkdir(parents=True, exist_ok=True)
    relay = Relay()
    gateway = ReversiGateway('127.0.0.1', relay.port)
    keys = args.fujinet_sd / 'FujiNet'
    keys.mkdir(parents=True, exist_ok=True)
    # Creator 1, app 1: lobby player name and selected server URL.
    (keys / '00010100.key').write_bytes(b'ATARI')
    (keys / '00010103.key').write_bytes(
        f'TCP://127.0.0.1:{relay.port}/'.encode('ascii'))
    listener = socket.socket()
    listener.bind(('127.0.0.1', 0))
    listener.listen(1)
    listener.settimeout(.2)
    stop = threading.Event()
    failures = []
    peers = []

    def bridge():
        try:
            while not stop.is_set():
                try:
                    wire, _ = listener.accept()
                    break
                except socket.timeout:
                    continue
            else:
                return
            peers.append(wire)
            with wire:
                wire.settimeout(None)
                while not stop.is_set():
                    op = read_exact(wire, 1)[0]
                    if op == 0x37:
                        wire.sendall(b'\x38')
                    elif op == 0x20:
                        if read_exact(wire, 8) != b'FNREVRS1':
                            raise ValueError('Expected Reversi ROM')
                    elif op == 0x26:
                        read_exact(wire, 2)
                    elif op == 0x35:
                        read_exact(wire, 1)
                        wire.sendall(b'\x36' + bytes(9))
                    elif op == 0xf8:
                        request = read_exact(wire, read_exact(wire, 1)[0])
                        for frame in gateway.handle(101, request):
                            wire.sendall(bytes([0xf8, len(frame)]) + frame)
                    else:
                        raise ValueError(f'Unexpected UART command {op:02x}')
        except (EOFError, OSError) as exc:
            if not stop.is_set():
                failures.append(str(exc))
        except Exception as exc:
            failures.append(str(exc))

    worker = threading.Thread(target=bridge, daemon=True)
    worker.start()
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        api_port = probe.getsockname()[1]
    process = None
    api = None
    try:
        with (out / 'cuex.log').open('w') as log:
            process = subprocess.Popen([
                args.emulator, '--paused', '--api-port', str(api_port),
                '--config', str(out / 'cuex.cfg')], cwd=out,
                stdout=log, stderr=log)
            for _ in range(100):
                try:
                    api = socket.create_connection(('127.0.0.1', api_port), .5)
                    break
                except OSError:
                    if process.poll() is not None:
                        raise RuntimeError('CUzeboxEX exited; see cuex.log')
                    time.sleep(.1)
            if api is None:
                raise TimeoutError('CUzeboxEX API did not start')
            api.settimeout(10)
            stream = api.makefile('rwb', buffering=0)
            stream.readline()

            def command(value):
                stream.write((value + '\n').encode())
                reply = json.loads(stream.readline())
                if reply.get('ok') != 1:
                    raise RuntimeError((value, reply))

            for value in (
                'EMU_SET resident_bootloader 0',
                'LOAD_ROM WAIT ' + str(root / 'client-programs/fujinet-reversi/default/FN_REVRS.UZE'),
                'SERIAL_SET ROUTE 0', 'SERIAL_SET TCP_HOST 127.0.0.1',
                f'SERIAL_SET TCP_PORT {listener.getsockname()[1]}',
                'SERIAL_SET TCP_MODE 0', 'SERIAL_SET ROUTE 5', 'RESUME',
            ):
                command(value)
            print(f'Local Atari relay: TCP://127.0.0.1:{relay.port}/', flush=True)
            print('Boot Reversi.atr in Altirra with BASIC and NetSIO enabled.', flush=True)
            print('In CUzeboxEX select FUJINET SERVER (ATARI), then A.', flush=True)
            print('Close CUzeboxEX or press Ctrl+C to stop. Restart for a new connection.', flush=True)
            while process.poll() is None and not failures:
                time.sleep(.2)
            if failures:
                raise RuntimeError(failures[0])
    except KeyboardInterrupt:
        pass
    finally:
        stop.set()
        if api is not None:
            api.close()
        if process is not None and process.poll() is None:
            process.terminate()
            process.wait(timeout=5)
        for peer in peers:
            try:
                peer.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
        worker.join(timeout=2)
        listener.close()
        gateway.close()
        relay.close()


if __name__ == '__main__':
    main()

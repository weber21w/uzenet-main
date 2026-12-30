"""Run an externally supplied Tank Fu 3.2 ROM through two ESP8266 instances.
Memory writes enter the game ID and optionally inject state corruption for repair tests.
Menus, confirmation, pause and resume use controller input. No ROM is bundled.
"""
import argparse
from pathlib import Path
import socket
import threading
import subprocess
import sys
import tempfile
import struct

from cuzebox_api import CUzeBoxApi


def check_terrain_pixels(path):
    """Check stored BMP pixels, independently of image-preview rendering."""
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 10)[0]
    width, height = struct.unpack_from('<ii', data, 18)
    bits = struct.unpack_from('<H', data, 28)[0]
    assert bits in (24, 32) and width >= 595 and abs(height) >= 280
    stride = ((width*bits+31)//32)*4
    def count(box):
        found = 0
        for y in range(box[1], box[3]):
            row = abs(height)-1-y if height > 0 else y
            for x in range(box[0], box[2]):
                pos = offset+row*stride+x*(bits//8)
                found += any(data[pos:pos+3])
        return found
    assert count((180,220,250,280)) > 3000, 'brick terrain missing'
    assert count((480,110,550,170)) > 3000, 'water terrain missing'
    assert count((480,0,595,45)) > 200, 'right HUD missing'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--exe', type=Path, required=True)
    parser.add_argument('--rom', type=Path, required=True)
    parser.add_argument('--elf', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--port', type=int, default=24931)
    parser.add_argument('--unthrottled', action='store_true')
    parser.add_argument('--saved-tunnel', action='store_true', help='Start with a saved local TCP transparent tunnel')
    parser.add_argument('--transport', choices=['local', 'cable', 'tunnel'], default='local')
    parser.add_argument('--check-repair', action='store_true')
    parser.add_argument('--check-disconnect', action='store_true')
    parser.add_argument('--latency-ms', type=int, default=0)
    parser.add_argument('--jitter-ms', type=int, default=0)
    parser.add_argument('--noise-ppm', type=int, default=0)
    parser.add_argument('--no-frame-merge', action='store_true')
    parser.add_argument('--packed-map', action='store_true', help='New Tank Fu build with packed level cells')
    parser.add_argument('--check-exit', action='store_true', help='Exit gameplay and verify ESP reset is released at 9600 baud')
    parser.add_argument('--check-movement', action='store_true', help='Exercise both players and compare replicated positions')
    parser.add_argument('--drop-ppm', type=int, default=0, help='Inject dropped UART cable bytes per million')
    parser.add_argument('--switch-to-tunnel', action='store_true', help='After a local game, start another game using the restored saved tunnel')
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    clients, processes, logs = [], [], []
    listener = None
    tunnel_connections = []
    stopped = threading.Event()
    if args.saved_tunnel or args.transport == 'tunnel':
        listener = socket.socket()
        listener.bind(('127.0.0.1', 0))
        listener.listen()
        listener.settimeout(0.2)
        def accept_tunnels():
            while not stopped.is_set():
                try:
                    connection, _ = listener.accept()
                    tunnel_connections.append(connection)
                except socket.timeout:
                    pass
        server = threading.Thread(target=accept_tunnels, daemon=True)
        server.start()

    def command(api, text):
        result = api.command(text)
        assert result.get('ok'), (text, result)
        return result

    def run(frames):
        for api in clients:
            command(api, f'RUN_FRAMES {frames}')
        for api in clients:
            api.wait_run_complete(frames / 30 + 15)

    def press(api, mask):
        command(api, f'SET_INPUT 0 {mask} 10')
        run(30)

    def value(api, symbol):
        return command(api, f'READ_SYMBOL {symbol}')['value']

    def wait_for(predicate, message, frames=3600):
        for _ in range(frames // 120):
            if predicate():
                return
            run(120)
        raise AssertionError(message)

    try:
        for i in range(2):
            folder = Path(tempfile.mkdtemp(prefix=f'peer-{i}-', dir=args.output.resolve()))
            (folder / 'config.cfg').write_text(
                'EspSoftApMode=2\nResidentBootloader=0\nSerialRoute="1"\n'
                'SerialEspModel="1"\nEspEmulationModel="1"\nEspAtFirmwareProfile="0"\n')
            if args.no_frame_merge:
                with (folder / 'config.cfg').open('a') as config:
                    config.write('FrameMerge=0\n')
            if args.transport == 'cable':
                with (folder / 'config.cfg').open('a') as config:
                    config.write('SerialRoute="5"\nTcpSerialHost="127.0.0.1"\n'
                                 f'TcpSerialPort="{args.port+4}"\nTcpSerialMode="{1-i}"\n'
                                 'TcpSerialAutoReconnect="1"\n')
                    if args.drop_ppm:
                        config.write(f'LinkImpairEnable="1"\nLinkImpairDropPpm="{args.drop_ppm}"\n')
                    if args.latency_ms or args.jitter_ms or args.noise_ppm:
                        config.write(f'LinkImpairEnable="1"\nLinkImpairLatencyMs="{args.latency_ms}"\n'
                                     f'LinkImpairJitterMs="{args.jitter_ms}"\nLinkImpairNoisePpm="{args.noise_ppm}"\n')
            if listener:
                with (folder / 'config.cfg').open('a') as config:
                    config.write('EspAtTranslinkEnabled="1"\nEspAtTranslinkKind="1"\n'
                                 'Baud="9600"\n'
                                 'EspAtTranslinkHost="127.0.0.1"\n'
                                 f'EspAtTranslinkPort="{listener.getsockname()[1]}"\n')
            log = (folder / 'output.log').open('w')
            logs.append(log)
            argv = [str(args.exe.resolve()), '--headless', '--paused', '--api-port', str(args.port+i)]
            if args.unthrottled:
                argv.append('--unthrottled')
            argv.append(str(args.rom.resolve()))
            processes.append(subprocess.Popen(argv, cwd=folder, stdout=log, stderr=subprocess.STDOUT))
            api = CUzeBoxApi(port=args.port+i)
            clients.append(api)
            api.wait_ready()
            command(api, f'LOAD_SYMBOLS {args.elf.resolve()}')
            command(api, 'SERIAL_TRACE ON')
        run(600)
        def pair_tunnels():
            # Boot can open a connection before the ROM resets the module.
            # Pair only the two surviving connections, not those closed at boot.
            live = []
            def tunnels_ready():
                live.clear()
                for connection in tunnel_connections:
                    connection.setblocking(False)
                    try:
                        if connection.recv(1, socket.MSG_PEEK):
                            live.append(connection)
                    except BlockingIOError:
                        live.append(connection)
                    finally:
                        connection.setblocking(True)
                return len(live) == 2
            wait_for(tunnels_ready, 'expected two ready server tunnels', 900)
            def relay(source, target):
                try:
                    while True:
                        data = source.recv(4096)
                        if not data:
                            break
                        target.sendall(data)
                except OSError:
                    pass
            for source, target in [live, live[::-1]]:
                threading.Thread(target=relay, args=(source, target), daemon=True).start()
        if args.transport == 'tunnel':
            pair_tunnels()
        for i, api in enumerate(clients):
            for _ in range(['local', 'cable', 'tunnel'].index(args.transport)):
                press(api, 128)  # Right: connection type
            for _ in range(2+i):
                press(api, 32)  # Down: Host / Join
            press(api, 8)
        def hosting():
            state = command(clients[0], 'ESP_STATUS')
            return state['wifi_mode'] == 2 and state['user_input_mode'] == 2

        if args.transport == 'local':
            wait_for(hosting, 'host did not open transparent UDP')
        else:
            wait_for(lambda: value(clients[0], 'game') == 4, 'host menu did not open')
        run(240)
        for api in clients:
            assert value(api, 'wifi_status') == 0, 'ESP startup failed'
            if args.transport == 'cable':
                assert command(api, 'READ_MEM IO 43 1')['values'][0] & 8 == 0, 'ESP not held in reset for cable'
        host_address = command(clients[0], 'READ_SYMBOL gameId')['addr']
        game_id = command(clients[0], f'READ_MEM SRAM {host_address} 9')['values']
        assert bytes(game_id[:8]).decode().isalnum(), game_id
        target = command(clients[1], 'READ_SYMBOL gameId')['addr']
        command(clients[1], f'WRITE_MEM SRAM {target} ' + ' '.join(map(str, game_id)))
        press(clients[1], 8)
        wait_for(lambda: all(value(api, 'game') == 2 for api in clients), 'host/join handshake failed')
        print('PASS: host and station joined; game ID', bytes(game_id[:8]).decode(), flush=True)
        run(180)
        for api in clients:
            press(api, 8)
            run(180)
            press(api, 8)
            run(180)
        # The game can still be in its acknowledged handle-edit transition.
        for _ in range(3):
            if all(value(api, 'game') == 3 for api in clients):
                break
            press(clients[1], 8)
            run(240)
        assert all(value(api, 'game') == 3 for api in clients), 'players did not enter gameplay'
        run(180)
        addresses = [command(api, 'READ_SYMBOL game')['addr'] for api in clients]
        level_addresses = [command(api, 'READ_SYMBOL level')['addr'] for api in clients]
        def level_maps():
            count = 375 if args.packed_map else 750
            return [sum((command(api, f'READ_MEM SRAM {addr+1+offset} {min(256, count-offset)}')['values']
                         for offset in range(0, count, 256)), [])
                    for api, addr in zip(clients, level_addresses)]
        maps = level_maps()
        assert maps[0] == maps[1], 'peers entered different level maps'
        for api in clients:
            command(api, 'SCREENSHOT before-pause.bmp')
        shots = list(args.output.glob('peer-*/before-pause.bmp'))
        assert len(shots) >= 2, 'peer screenshots were not written'
        for shot in shots:
            check_terrain_pixels(shot)
        print('PASS: stored screenshot terrain and HUD pixels', flush=True)

        def paused(expected):
            return all(command(api, f'READ_MEM SRAM {addr+2} 1')['values'] == [expected]
                       for api, addr in zip(clients, addresses))

        assert paused(0), 'game unexpectedly paused'
        press(clients[0], 8)
        wait_for(lambda: paused(1), 'host pause did not reach station', 600)
        press(clients[1], 8)
        wait_for(lambda: paused(0), 'station resume did not reach host', 600)
        # The sender sets paused before waiting for its ACK and redrawing.
        run(120)
        assert paused(0) and all(value(api, 'game') == 3 for api in clients)
        assert level_maps() == maps, 'pause/resume changed a level map'
        print('PASS: both in gameplay; host pause and station resume synchronized', flush=True)
        if args.check_repair:
            assert args.packed_map
            damaged = level_addresses[1] + 1 + 200
            original = maps[1][200]
            command(clients[1], f'WRITE_MEM SRAM {damaged} {original ^ 1}')
            assert level_maps()[0] != level_maps()[1]
            wait_for(lambda: level_maps()[0] == level_maps()[1], 'terrain repair failed', 1800)
            print('PASS: intentionally diverged terrain repaired from host', flush=True)
            scores = [command(api, 'READ_SYMBOL player1')['addr']+111 for api in clients]
            expected = command(clients[0], f'READ_MEM SRAM {scores[0]} 1')['values'][0]
            command(clients[1], f'WRITE_MEM SRAM {scores[1]} {(expected+7)%256}')
            wait_for(lambda: command(clients[1], f'READ_MEM SRAM {scores[1]} 1')['values']==[expected],
                     'player score repair failed', 600)
            print('PASS: remote player score repaired from owner', flush=True)
        if args.check_movement:
            # AVR layout: Player is 135 bytes; its last 28 bytes are NetMessage.
            # shared.x/y start 11 bytes into NetMessage. See the game's types.h.
            for i, name in enumerate(['player1', 'player2']):
                positions = [command(api, f'READ_SYMBOL {name}')['addr']+118 for api in clients]
                def xy(api, addr):
                    data = command(api, f'READ_MEM SRAM {addr} 4')['values']
                    return data[0]+256*data[1], data[2]+256*data[3]
                before = xy(clients[i], positions[i])
                command(clients[i], 'SET_INPUT 0 32 20')
                run(180)
                after = [xy(api, addr) for api, addr in zip(clients, positions)]
                assert after[i] != before, ('player did not move', name, before, after)
                assert all(abs(a-b)<=200 for a,b in zip(*after)), ('positions diverged', name, after)
            print('PASS: both players moved and replicated their positions', flush=True)
        if listener and args.transport != 'tunnel':
            assert len(tunnel_connections) >= 2, 'saved tunnel never connected'
            for connection in tunnel_connections:
                connection.settimeout(1)
                while connection.recv(4096):
                    pass
            print('PASS: saved transparent TCP connections opened and were closed before gameplay', flush=True)
        for api in clients:
            command(api, 'SCREENSHOT gameplay.bmp')
        if args.drop_ppm:
            dropped = sum(command(api, 'SERIAL_STATUS')['link']['impair']['dropped'] for api in clients)
            assert dropped > 0, 'impairment test did not actually drop bytes'
            print(f'PASS: recovered with {dropped} deliberately dropped UART bytes', flush=True)
        if args.check_disconnect:
            assert args.transport == 'cable'
            for api in clients:
                command(api, 'SERIAL_SET ROUTE 0')
            wait_for(lambda: all(value(api, 'net_status') == 3 for api in clients),
                     'disconnect was not detected', 1200)
            run(120)  # Let the failure screen finish fading in.
            for api in clients:
                assert command(api, 'READ_MEM IO 43 1')['values'][0] & 8
                command(api, 'SERIAL_SET ROUTE 5')
            for api in clients:
                press(api, 8)  # Retry setup; client then confirms joining.
            press(clients[1], 8)
            wait_for(lambda: all(value(api, 'game') == 2 for api in clients), 'retry handshake failed')
            for api in clients:
                press(api, 8); run(180); press(api, 8); run(180)
            wait_for(lambda: all(value(api, 'game') == 3 for api in clients), 'retry game did not start')
            run(300)  # Screen enum changes before level initialization/fade finishes.
            print('PASS: disconnect timeout, ESP reset release, retry and new game', flush=True)
        if args.check_exit:
            press(clients[0], 8)
            wait_for(lambda: paused(1), 'exit pause did not synchronize', 600)
            run(180)  # Pause flag precedes ACK completion and menu rendering.
            press(clients[0], 512)  # X: leave game
            wait_for(lambda: all(value(api, 'game') == 1 for api in clients), 'game exit did not reach scores', 900)
            for api in clients:
                assert command(api, 'READ_MEM IO 43 1')['values'][0] & 8, 'ESP reset not released on exit'
                assert command(api, 'READ_MEM IO 196 2')['values'] == [185, 0], 'exit did not restore 9600 baud'
            if listener and args.transport == 'local':
                wait_for(lambda: len(tunnel_connections) >= 4, 'saved tunnels did not reconnect after local game', 900)
            print('PASS: game exit released ESP reset and restored 9600 baud', flush=True)
            if args.switch_to_tunnel:
                assert listener and args.transport == 'local', 'switch test requires local mode and --saved-tunnel'
                pair_tunnels()
                for i, api in enumerate(clients):
                    press(api, 512)  # Scores -> main menu
                    assert value(api, 'game') == 0
                    press(api, 128)
                    press(api, 128)  # Local -> Cable -> Uzenet
                    for _ in range(2+i):
                        press(api, 32)
                    press(api, 8)
                press(clients[1], 8)
                wait_for(lambda: all(value(api, 'game') == 2 for api in clients), 'local-to-tunnel handshake failed')
                for api in clients:
                    press(api, 8)
                    run(180)
                    press(api, 8)
                    run(180)
                wait_for(lambda: all(value(api, 'game') == 3 for api in clients), 'local-to-tunnel game did not start')
                print('PASS: Local -> exit -> Uzenet tunnel -> second game, without restarting ROM', flush=True)
    finally:
        for api in clients:
            try:
                command(api, 'SERIAL_TRACE EXPORT COOKED')
                command(api, 'QUIT')
            except Exception:
                pass
            api.close()
        for process in processes:
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()
        for log in logs:
            log.close()
        if listener:
            stopped.set()
            server.join(timeout=2)
            listener.close()
            for connection in tunnel_connections:
                connection.close()


if __name__ == '__main__':
    main()

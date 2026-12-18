#!/usr/bin/env python3
"""Real Room + Identity + TLS regression, using only temporary local state."""
from pathlib import Path
import fcntl
import os
import json
import socket
import sqlite3
import ssl
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import queue_boot
import test_certificate_login as cert
from test_boot_stream import rom
from boot_disk import Disk, serve
from test_install_request import create_catalog
from unfs_protocol import SERVICE, greeting_reply, flash_request, completion_reply, quote_device
from unfs_fat import FatVolume
from boot_install import update_filename


def queue(*arguments, **options):
    # Room writes a job's result just before it releases the device lock, so a
    # test that has seen the result may still have to wait a moment for it.
    deadline = time.monotonic() + 5
    while True:
        try:
            return queue_boot.queue(*arguments, **options)
        except BlockingIOError:
            if time.monotonic() > deadline:
                raise
            time.sleep(.01)


def exact(peer, size):
    result = bytearray()
    while len(result) < size:
        part = peer.recv(size - len(result))
        assert part, 'unexpected TLS close'
        result.extend(part)
    return bytes(result)


def quiet(peer):
    peer.settimeout(.15)
    try:
        byte = peer.recv(1)
        raise AssertionError(f'unrequested boot data: {byte!r}')
    except socket.timeout:
        pass
    finally:
        peer.settimeout(3)


def idle_only(peer):
    # Discovery may be followed by an SD boot. Preserve the ordinary ready
    # beacon while idle; firmware ignores it without deferring its next L.
    assert exact(peer, 4) == b'!M\0\0'


def result_at(device, expected):
    deadline = time.monotonic() + 5
    while time.monotonic() < deadline:
        result = device / 'active/result'
        if result.exists() and result.read_text() == expected:
            # Room writes the durable result before releasing the device lock.
            # A following queue() must wait for both parts of completion.
            with (device / 'lock').open('rb') as lock:
                try:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                except BlockingIOError:
                    pass
                else:
                    return
        time.sleep(.01)
    raise AssertionError((expected, result.read_text() if result.exists() else 'missing result'))


def update_request(peer, command, build=42, rom_id=b'TESTROM1'):
    request = bytes([command]) + rom_id + build.to_bytes(4, 'little')
    # Deliberately split at a tunnel/header/payload boundary.
    peer.sendall(b'\xf5' + bytes([len(request)]))
    peer.sendall(request[:5])
    peer.sendall(request[5:])
    while True:
        first = exact(peer, 1)
        if first == b'!':
            assert exact(peer, 3) == b'M\0\0'
            continue
        assert first == b'\xf5', first
        length = exact(peer, 1)[0]
        return exact(peer, length)


def main():
    with tempfile.TemporaryDirectory(prefix='boot-tls-') as name:
        temporary = Path(name)
        root, database = temporary/'jobs', temporary/'accounts.db'
        server_cert, server_key = temporary/'server.crt', temporary/'server.key'
        client_cert, client_key = temporary/'device.crt', temporary/'device.key'
        other_cert, other_key = temporary/'other.crt', temporary/'other.key'
        cert.make_cert(server_cert, server_key, 'localhost')
        cert.make_uzenet_client_cert(client_cert, client_key)
        cert.make_uzenet_client_cert(other_cert, other_key)
        cert.create_accounts_db(database)
        releases = temporary/'roms'
        update_image = rom(513).ljust(61952, b'\xff') + bytes(range(256)) * 600
        create_catalog(database, releases, update_image)
        old_status_image = rom(257)
        (releases/'older-release.uze').write_bytes(old_status_image)
        with sqlite3.connect(database) as db:
            rom_id = db.execute("SELECT id FROM official_roms WHERE room_rom_id='TESTROM1'").fetchone()[0]
            for build, stored, data in ((41, 'older-release.uze', old_status_image), (42, 'immutable-release.uze', update_image)):
                db.execute('INSERT INTO official_rom_releases(rom_id,room_rom_id,build,file_name,stored_name,file_size,sha256,created_at) '
                           'VALUES(?,?,?,?,?,?,?,?)', (rom_id, 'TESTROM1', build, 'TEST.UZE', stored, len(data), '00'*32, 1))
        with sqlite3.connect(database) as db:
            db.execute('INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(1,?,?)',
                       ('updater.use', int(time.time())))
        port, identity_port, sidecar_port = cert.choose_shared_tcp_udp_port(), cert.choose_tcp_port(), cert.choose_tcp_port()
        identity_binary, room_binary = temporary/'identity', temporary/'room'
        subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror',
                        f'-DIDENTITY_TCP_PORT={identity_port}', f'-I{cert.IDENTITY / "tests/include"}',
                        '-o', str(identity_binary), str(cert.IDENTITY/'uzenet-identity-server.c'),
                        '-lcrypto', '-Wl,-l:libsqlite3.so.0'], check=True)
        subprocess.run(['gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-pthread',
                        f'-DPORT={port}', f'-DUDP_PORT={port}', f'-DIDENTITY_TCP_PORT={identity_port}',
                        f'-DROOM_SVC_TCP_PORT={sidecar_port}',
                        f'-DROOM_SVC_SOCK_PATH="{temporary / "room.sock"}"',
                        f'-DROOM_STATUS_PATH="{temporary / "room-status.json"}"',
                        f'-DCERT_FILE="{server_cert}"', f'-DKEY_FILE="{server_key}"',
                        '-o', str(room_binary), str(ROOT/'uzenet-room-server.c'),
                        str(ROOT.parent/'uzenet-audit/native.c'), '-lssl', '-lcrypto'], check=True)
        # The planner must not inherit Room's listeners, other clients or TLS
        # socket. Check descriptors before delegating to the real helper.
        helper = temporary/'check-helper.py'
        helper.write_text('import os, runpy, stat, sys\n'
                          'for name in os.listdir("/proc/self/fd"):\n'
                          '    if int(name) <= 3: continue\n'
                          '    try: os.fstat(int(name))\n'
                          '    except OSError: continue\n'
                          '    raise AssertionError("inherited Room descriptor " + name)\n'
                          'assert stat.S_ISDIR(os.fstat(3).st_mode)\n'
                          f'sys.path.insert(0, {str(ROOT/"boot")!r})\n'
                          f'runpy.run_path({str(ROOT/"boot/boot_install.py")!r}, run_name="__main__")\n')
        request_helper = temporary/'check-request-helper.py'
        request_helper.write_text('import os, runpy, sys\n'
                                 'for name in os.listdir("/proc/self/fd"):\n'
                                 '    if int(name) <= 2: continue\n'
                                 '    try: os.fstat(int(name))\n'
                                 '    except OSError: continue\n'
                                 '    raise AssertionError("inherited Room descriptor " + name)\n'
                                 f'sys.path.insert(0, {str(ROOT/"boot")!r})\n'
                                 f'runpy.run_path({str(ROOT/"boot/request_install.py")!r}, run_name="__main__")\n')
        status_helper = temporary/'check-status-helper.py'
        status_helper.write_text('import os, runpy, sys, time\n'
                                 'for name in os.listdir("/proc/self/fd"):\n'
                                 '    if int(name) <= 2: continue\n'
                                 '    try: os.fstat(int(name))\n'
                                 '    except OSError: continue\n'
                                 '    raise AssertionError("inherited Room descriptor " + name)\n'
                                 'if len(sys.argv) == 4: time.sleep(.5)\n'
                                 f'if len(sys.argv) == 3: open({str(temporary/"status-calls")!r}, "a").write(sys.argv[1]+"\\n")\n'
                                 f'sys.path.insert(0, {str(ROOT/"boot")!r})\n'
                                 f'runpy.run_path({str(ROOT/"boot/page_status.py")!r}, run_name="__main__")\n')
        env = os.environ | {'UZENET_DB_PATH': str(database), 'UZENET_DEVICE_PEPPER': cert.PEPPER,
                            'UZENET_BOOT_BYTES_PER_SECOND': '1000000', # Simulated UART, runtime ceiling.
                            'UZENET_BOOT_ROOT': str(root), 'UZENET_BOOT_HELPER': str(helper),
                            'UZENET_ROM_DIR': str(releases),
                            'UZENET_BOOT_REQUEST_HELPER': str(request_helper),
                            'UZENET_BOOT_STATUS_HELPER': str(status_helper)}
        for value in ('0', '-1', 'fast', '4294967296'):
            invalid = subprocess.run([str(room_binary)],
                                     env=env | {'UZENET_BOOT_BYTES_PER_SECOND': value},
                                     capture_output=True, text=True, timeout=5)
            assert invalid.returncode == 1 and 'UZENET_BOOT_BYTES_PER_SECOND' in invalid.stderr
        identity = subprocess.Popen([str(identity_binary)], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        room = None
        try:
            cert.wait_for_tcp(identity_port, identity)
            room = subprocess.Popen([str(room_binary)], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            cert.wait_for_tcp(port, room)
            assert cert.login(port, cert.CODE + cert.probe(), client_cert, client_key) == b'\x36\0\xff'
            with sqlite3.connect(database) as db:
                fingerprint = db.execute('SELECT hex(pubkey_sha256) FROM device_certificates').fetchone()[0].lower()
            image = rom(513)
            source = temporary/'TEST.UZE'
            source.write_bytes(image)
            device = queue(root, 1, fingerprint, source).parent
            # Validate replacement input before touching any existing job.
            truncated = temporary/'TAIL.UZE'
            bad_tail = bytearray(image)
            bad_tail[0x195:0x199] = (1).to_bytes(4, 'little')
            truncated.write_bytes(bad_tail)
            long_name = temporary/'TOO-LONG-NAME.UZE'
            long_name.write_bytes(image)
            for bad_source, mode in ((truncated, None), (long_name, 's')):
                try:
                    queue(root, 1, fingerprint, bad_source, replace=True, mode=mode)
                    raise AssertionError('invalid replacement was queued')
                except ValueError:
                    pass
                assert (device/'pending/rom.uze').read_bytes() == image
                assert not list(device.glob('archive-*'))
            try:
                queue(root, 1, fingerprint, source)
                raise AssertionError('replaced a pending request without explicit replacement')
            except ValueError:
                pass
            # Unknown certificate must not receive either a marker or ROM.
            assert cert.rejected(port, b'L', other_cert, other_key)
            assert (device/'pending/rom.uze').read_bytes() == image
            for tag in (0x10, 0x20, 0x40, 0x80):
                assert cert.rejected(port, quote_device(b'?' + bytes([tag]) + old_status_image[0x14e:0x152]), client_cert, client_key)
            assert (device/'pending/rom.uze').read_bytes() == image
            # Even a second authenticated device belonging to this account
            # cannot consume the first device's queued job.
            other_code = b'87654321'
            with sqlite3.connect(database) as db:
                db.execute('INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(1,?,?,?,?)',
                           ('Other device', cert.code_hash(other_code), '4321', int(time.time())))
            assert cert.login(port, other_code + cert.probe(), other_cert, other_key) == b'\x36\0\xff'
            with cert.tls_connect(port, other_cert, other_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)
            assert (device/'pending/rom.uze').read_bytes() == image
            # Page hints never consume a pending flash job. Identity/CRC are
            # echoed verbatim so AVR can reject replies after a page change.
            with cert.tls_connect(port, other_cert, other_key) as peer:
                assert exact(peer, 4) == b'!M\0\0'
                for index, checksum, available in ((14, old_status_image[0x14e:0x152], 1),
                        (1, update_image[0x14e:0x152], 0), (15, b'++++', 0)):
                    key = bytes([index]) + checksum
                    request = quote_device(b'?' + key)
                    peer.sendall(request[:3])
                    peer.sendall(request[3:])
                    assert exact(peer, 11) == b'=' + bytes([index]) + checksum + (bytes(ord(c)-32 for c in '+~ 6s') if available else bytes(5))
                calls = (temporary/'status-calls').read_text()
                checksum = old_status_image[0x14e:0x152]
                for index in range(16):
                    peer.sendall(quote_device(b'?' + bytes([index]) + checksum))
                    assert exact(peer, 11) == b'=' + bytes([index]) + checksum + bytes(ord(c)-32 for c in '+~ 6s')
                assert (temporary/'status-calls').read_text() == calls, 'repeated page queries bypassed the cache'
                quiet(peer)
                # The local ESP release ping follows every outstanding status
                # request. Its pong fences them before the next game begins.
                request = quote_device(b'?\x07' + checksum)
                peer.sendall(request + b'\x37')
                assert exact(peer, 12) == b'=\x07' + checksum + bytes(ord(c)-32 for c in '+~ 6s') + b'\x38'
                idle_only(peer)
                peer.sendall(cert.probe())
                assert exact(peer, 3) == b'\x36\0\xff'
            assert (device/'pending/rom.uze').read_bytes() == image
            # A running game checks and requests an exact release. Both replies
            # must stay on its connection, even with another device of this UID.
            with sqlite3.connect(database) as db:
                second_fingerprint = db.execute('SELECT lower(hex(pubkey_sha256)) FROM device_certificates '
                                                'WHERE lower(hex(pubkey_sha256)) != ?', (fingerprint,)).fetchone()[0]
            second_device = root/'1'/second_fingerprint
            disk = Disk(temporary/'requested-update.img', 16)
            try:
                with cert.tls_connect(port, client_cert, client_key) as observer, \
                     cert.tls_connect(port, other_cert, other_key) as peer:
                    for connection in (observer, peer):
                        assert exact(connection, 4) == b'!M\0\0'
                        connection.sendall(cert.probe())
                        assert exact(connection, 3) == b'\x36\0\xff'
                    for build, status in ((41, 2), (42, 1), (43, 3), (0, 2)):
                        assert update_request(peer, 1, build) == b'C' + bytes([status]) + (42).to_bytes(4, 'little')
                    assert update_request(peer, 1, rom_id=b'UNKNOWN1') == b'C\0\0\0\0\0'
                    assert update_request(peer, 4, 41) == b'I\2*\0\0\0'
                    assert not (second_device/'pending').exists()
                    assert update_request(peer, 4) == b'I\0*\0\0\0'
                    pending = second_device/'pending'
                    inode = pending.stat().st_ino
                    assert update_request(peer, 4) == b'I\0*\0\0\0'
                    assert pending.stat().st_ino == inode, 'lost queue reply created a second install'
                    assert not (second_device/'active').exists() and disk.writes == 0
                    assert (pending/'rom.uze').read_bytes() == update_image
                    quiet(observer)  # no cross-device check/install reply
                    quiet(peer)      # no boot prefix until explicit loader L
                    peer.sendall(b'L')
                    commands = serve(peer, disk, flags=1, expected_name='TEST.UZE', expected_data=update_image)
                    assert commands[-1] == b'P' and commands.count(b'W') >= 4
                    result_at(second_device, 'installed-program-accepted')
                    assert exact(peer, 4) == b'!M\0\0'
                    peer.sendall(cert.probe())
                    assert exact(peer, 3) == b'\x36\0\xff'
                    assert update_request(peer, 4) == b'I\3*\0\0\0' # consumed, never replay
                disk.check()
            finally:
                disk.close()
            with sqlite3.connect(database) as db:
                db.execute("DELETE FROM user_permissions WHERE permission='updater.use'")
            assert cert.rejected(port, b'L', client_cert, client_key)
            assert cert.rejected(port, b'?\xf0' + old_status_image[0x14e:0x152], client_cert, client_key)
            with cert.tls_connect(port, other_cert, other_key) as peer:
                assert exact(peer, 4) == b'!M\0\0'
                peer.sendall(cert.probe())
                assert exact(peer, 3) == b'\x36\0\xff'
                assert update_request(peer, 4) == b'I\5\0\0\0\0'
            assert (device/'pending').exists()
            with sqlite3.connect(database) as db:
                db.execute('INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(1,?,?)',
                           ('updater.use', int(time.time())))
            with cert.tls_connect(port, client_cert, client_key) as peer:
                # This is an already-established, certificate-authenticated link.
                assert exact(peer, 4) == b'!M\0\0'
                peer.sendall(b'L')
                assert exact(peer, 8+len(SERVICE)) == b'UNFSUNFS'+SERVICE
                assert not (device/'pending').exists() and (device/'active').is_dir()
                quiet(peer)  # Ready ACK is mandatory; no ROM body or beacon.
                started = time.monotonic()
                peer.sendall(greeting_reply(3))
                request = flash_request(image)
                assert exact(peer, len(request)) == request
                peer.sendall(completion_reply(request))
                result_at(device, 'programmed')
                assert exact(peer, 4) == b'!M\0\0', 'new game did not regain idle ready beacons'
                peer.sendall(cert.probe())
                assert exact(peer, 3) == b'\x36\0\xff', 'game handoff broke certificate login'
                # AVR reset does not necessarily reset the ESP/TCP connection.
                # Re-enter boot mode on the very same now game-identified socket.
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)
            with cert.tls_connect(port, client_cert, client_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)  # Completed jobs never replay, including reconnect.
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)
                peer.sendall(cert.probe()) # A local SD game can start without a TCP job.
                assert exact(peer, 3) == b'\x36\0\xff'
            # L and release can cross in flight. A fence must reject the
            # claimed job before its greeting, with no flash/SD command, and
            # preserve ordinary game login on this same authenticated socket.
            for mode in ('f', 'p', 's'):
                queue(root, 1, fingerprint, source, replace=True, mode=mode)
                with cert.tls_connect(port, client_cert, client_key) as peer:
                    peer.sendall(b'L\x37')
                    assert exact(peer, 10) == b'UNFSUNFS\x1b\x38'
                    result_at(device, 'rejected')
                    idle_only(peer)
                    peer.sendall(cert.probe())
                    assert exact(peer, 3) == b'\x36\0\xff'
            # Explicit Update can be abandoned before its greeting too; no
            # release helper is called and no interactive job is published.
            before_release_inode = (second_device/'active').stat().st_ino
            with cert.tls_connect(port, other_cert, other_key) as peer:
                peer.sendall(quote_device(b'?\xf0'+old_status_image[0x14e:0x152])+b'\x37')
                assert exact(peer, 6) == b'UNFS\x1b\x38'
                idle_only(peer)
                peer.sendall(cert.probe())
                assert exact(peer, 3) == b'\x36\0\xff'
            assert (second_device/'active').stat().st_ino == before_release_inode
            assert not (second_device/'pending').exists()
            with cert.tls_connect(port, client_cert, client_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)  # The rejected job is not replayed.
            queue(root, 1, fingerprint, source, replace=True)
            with cert.tls_connect(port, client_cert, client_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 8+len(SERVICE)) == b'UNFSUNFS'+SERVICE
                peer.sendall(b'\x15')
                result_at(device, 'rejected')
                quiet(peer)  # Beacons must not keep the AVR's drain timer alive.
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)
            # Server-side validation also runs, even if an administrator bypasses
            # the queue utility. An invalid job cannot cause a UZENET prefix.
            queue(root, 1, fingerprint, source, replace=True)
            invalid = bytearray(image); invalid[-1] ^= 1
            (device/'pending/rom.uze').write_bytes(invalid)
            with cert.tls_connect(port, client_cert, client_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                result_at(device, 'invalid-rom')
                idle_only(peer)
            queue(root, 1, fingerprint, source, replace=True)
            with cert.tls_connect(port, client_cert, client_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 8+len(SERVICE)) == b'UNFSUNFS'+SERVICE
                peer.sendall(greeting_reply(3))
                request = flash_request(image)
                assert exact(peer, len(request)) == request
                # Drop the final ACK: do not infer that flash failed or replay.
            result_at(device, 'unknown-do-not-retry-automatically')
            with cert.tls_connect(port, client_cert, client_key) as peer:
                peer.sendall(b'L')
                assert exact(peer, 4) == b'UNFS'
                idle_only(peer)
            # Complete file larger than SPI RAM, then replacement; independent
            # extraction and fsck verify FAT16/32, assets, and publish ordering.
            for bits, flags in ((16, 1), (32, 3)):
                disk = Disk(temporary / f'card{bits}.img', bits)
                try:
                    appended = image.ljust(61952, b'\xff') + bytes(range(256)) * 600
                    source.write_bytes(appended)
                    queue(root, 1, fingerprint, source, replace=True) # Auto SD+flash for assets.
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        commands = serve(peer, disk, flags=flags, expected_name=source.name, expected_data=appended)
                        assert commands[-1] == b'P' and commands.count(b'W') >= 4
                        result_at(device, 'installed-program-accepted')
                    disk.check()
                    progress = json.loads((device/'active/progress.json').read_text())
                    assert progress['phase'] == 'installed' and progress['seconds_remaining'] == 0
                    assert progress['bytes_per_second'] > 0 and progress['bytes_confirmed'] == progress['bytes_total']
                    source.write_bytes(rom(255))
                    queue(root, 1, fingerprint, source, replace=True, mode='s')
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        commands = serve(peer, disk, flags=flags, expected_name=source.name, expected_data=source.read_bytes())
                        assert commands[-1] == b'X' and b'P' not in commands and b'F' not in commands
                        result_at(device, 'installed')
                    disk.check()
                    font = temporary/'UZENET.FNT'; font.write_bytes(bytes(range(256))*4)
                    queue(root, 1, fingerprint, font, replace=True, mode='s')
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        serve(peer, disk, flags=flags, expected_name=font.name, expected_data=font.read_bytes())
                        result_at(device, 'installed')
                    disk.check()
                    # No SD writes or P if no card is present.
                    queue(root, 1, fingerprint, source, replace=True, mode='s')
                    before = disk.writes
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        commands = serve(peer, disk, flags=0)
                        assert commands == [b'X'] and disk.writes == before
                        result_at(device, 'no-sd')
                    # Host-side filesystem validation must fail before W/P.
                    original_boot = disk.read(0)
                    disk.write(0, bytes(512))
                    before = disk.writes
                    queue(root, 1, fingerprint, source, replace=True, mode='s')
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        commands = serve(peer, disk, flags=flags)
                        assert commands[-1] == b'X' and set(commands) <= {b'R', b'X'}
                        assert disk.writes == before
                        result_at(device, 'invalid-card')
                    disk.write(0, original_boot)
                    # A partial SD write followed by NAK must stop the plan.
                    queue(root, 1, fingerprint, source, replace=True, mode='p')
                    before = disk.writes
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        commands = serve(peer, disk, flags=flags, reject_window=0)
                        assert commands[-1] == b'W' and b'P' not in commands
                        result_at(device, 'rejected')
                        quiet(peer)
                        peer.sendall(b'L')
                        assert exact(peer, 4) == b'UNFS'
                        idle_only(peer)
                    assert disk.writes == before + 1
                    progress = json.loads((device/'active/progress.json').read_text())
                    assert progress['inflight_window'] == 0 and progress['completed_windows'] == 0
                    # Lost W completion: preserve plan + inflight journal, never P
                    # and never consume the same job automatically after reconnect.
                    queue(root, 1, fingerprint, source, replace=True, mode='p')
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        commands = serve(peer, disk, flags=flags, abort_window=0)
                        assert b'P' not in commands
                    result_at(device, 'unknown-do-not-retry-automatically')
                    assert (device/'active/plan.json').exists() and (device/'active/snapshot.bin').exists()
                    progress = json.loads((device/'active/progress.json').read_text())
                    assert progress['inflight_window'] == 0 and progress['completed_windows'] == 0
                    with cert.tls_connect(port, client_cert, client_key) as peer:
                        peer.sendall(b'L')
                        assert exact(peer, 4) == b'UNFS'
                        idle_only(peer)
                    disk.check()
                finally:
                    disk.close()
            # Browser Select: no queued job or L needed. Preserve the installed
            # name even when the latest official release has a different name.
            for bits, flags in ((16, 1), (32, 3)):
                disk = Disk(temporary / f'browser-update{bits}.img', bits)
                try:
                    if bits == 32:
                        # A different old release permits another explicit job;
                        # the same consumed request is deliberately not replayed.
                        old_status_image = rom(259)
                        (releases/'older-fat32.uze').write_bytes(old_status_image)
                        with sqlite3.connect(database) as db:
                            db.execute('INSERT INTO official_rom_releases(rom_id,room_rom_id,build,file_name,stored_name,file_size,sha256,created_at) '
                                       'VALUES(?,?,?,?,?,?,?,?)', (rom_id, 'TESTROM1', 40, 'TEST.UZE', 'older-fat32.uze', len(old_status_image), '00'*32, 1))
                    old_crc = old_status_image[0x14e:0x152]
                    plan = FatVolume(disk.read).install('mygame.uze', old_status_image)
                    for write in plan.writes:
                        disk.write(write.lba, write.data)
                    assert update_filename(FatVolume(disk.read), int.from_bytes(old_crc, 'little')) == 'mygame.uze'
                    request = quote_device(b'?\xff' + old_crc)
                    with cert.tls_connect(port, other_cert, other_key) as peer:
                        assert exact(peer, 4) == b'!M\0\0'
                        peer.sendall(request)
                        commands = serve(peer, disk, flags=flags, expected_name='mygame.uze', expected_data=update_image, update=True)
                        assert commands[-1] == b'P' and b'W' in commands and b'\1' in commands[:commands.index(b'W')]
                        result_at(second_device, 'installed-program-accepted')
                        assert exact(peer, 4) == b'!M\0\0'
                        peer.sendall(cert.probe())
                        assert exact(peer, 3) == b'\x36\0\xff'
                    assert not (second_device/'pending').exists()
                    marker = json.loads((second_device/'active/request').read_text())
                    assert marker['source_crc32'] == int.from_bytes(old_crc, 'little')
                    saved = json.loads((second_device/'active/plan.json').read_text())
                    assert saved['filename'] == 'mygame.uze'
                    disk.check()
                    before, inode = disk.writes, (second_device/'active').stat().st_ino
                    for crc in (update_image[0x14e:0x152], b'\xde\xad\xbe\xef', old_crc):
                        with cert.tls_connect(port, other_cert, other_key) as peer:
                            assert exact(peer, 4) == b'!M\0\0'
                            peer.sendall(quote_device(b'?\xf0' + crc))
                            commands = serve(peer, disk, flags=flags, update=True)
                            assert commands[-1] == b'X' and b'W' not in commands and b'P' not in commands
                        assert disk.writes == before and (second_device/'active').stat().st_ino == inode
                    with cert.tls_connect(port, other_cert, other_key) as peer:
                        assert exact(peer, 4) == b'!M\0\0'
                        peer.sendall(request)
                        assert serve(peer, disk, flags=0, update=True) == [b'X']
                    with cert.tls_connect(port, other_cert, other_key) as peer:
                        assert exact(peer, 4) == b'!M\0\0'
                        peer.sendall(request)
                        assert exact(peer, 5) == b'UNFS'+SERVICE
                        peer.sendall(b'\x15')
                        quiet(peer)
                    assert disk.writes == before and not (second_device/'pending').exists()
                finally:
                    disk.close()
            # A connection lost after an interactive claim must never leave
            # work for a later L, even though the source copy is still old.
            disk = Disk(temporary/'browser-disconnect.img', 16)
            try:
                old = rom(261)
                (releases/'older-abort.uze').write_bytes(old)
                with sqlite3.connect(database) as db:
                    db.execute('INSERT INTO official_rom_releases(rom_id,room_rom_id,build,file_name,stored_name,file_size,sha256,created_at) '
                               'VALUES(?,?,?,?,?,?,?,?)', (rom_id, 'TESTROM1', 39, 'TEST.UZE', 'older-abort.uze', len(old), '00'*32, 1))
                for write in FatVolume(disk.read).install('ABORT.UZE', old).writes:
                    disk.write(write.lba, write.data)
                with cert.tls_connect(port, other_cert, other_key) as peer:
                    assert exact(peer, 4) == b'!M\0\0'
                    peer.sendall(quote_device(b'?\xf0' + old[0x14e:0x152]))
                    commands = serve(peer, disk, flags=1, abort_window=0, update=True)
                    assert b'W' in commands and b'P' not in commands
                result_at(second_device, 'unknown-do-not-retry-automatically')
                assert not (second_device/'pending').exists()
                inode = (second_device/'active').stat().st_ino
                with cert.tls_connect(port, other_cert, other_key) as peer:
                    peer.sendall(b'L')
                    assert exact(peer, 4) == b'UNFS'
                    idle_only(peer)
                assert (second_device/'active').stat().st_ino == inode
                # Filename resolution rejects both absent and duplicate SD IDs.
                for write in FatVolume(disk.read).install('ALIAS.UZE', old).writes:
                    disk.write(write.lba, write.data)
                before = disk.writes
                for checksum in (int.from_bytes(old[0x14e:0x152], 'little'), 0xdeadbeef):
                    try:
                        update_filename(FatVolume(disk.read), checksum)
                    except ValueError:
                        pass
                    else:
                        raise AssertionError('ambiguous/missing SD identity accepted')
                assert disk.writes == before
                disk.check()
            finally:
                disk.close()
        finally:
            if sys.exc_info()[0]:
                for log in root.rglob('helper.log'):
                    print(str(log.relative_to(root)), log.read_text(), file=sys.stderr)
            room_output = cert.stop_process(room) if room else ''
            identity_output = cert.stop_process(identity)
            if room and room.returncode not in (0, -15):
                raise AssertionError(room_output)
            if identity.returncode not in (0, -15):
                raise AssertionError(identity_output)
    print('PASS: real certificate-authenticated TLS boot stream; read-only page status/quoted keys, device-scoped legacy check/install, permissions, ACK gating, '
          'game handoff, FAT16/32 full-file SD installs/replacements, SD-only font, progress, '
          'missing/invalid card, partial write rejection and durable no-replay after disconnect; '
          'browser Update & Play, original filename, no-update/busy/no-SD/no-RAM, same-socket game handoff')


if __name__ == '__main__':
    main()

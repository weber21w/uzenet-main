#!/usr/bin/env python3
"""A local copy of the UNTool update server, for tests and hardware checks.

Runs the real enrollment listener (uzenet-api/uzenet-enroll-server.py) and
public_tool_update.py with a throwaway SQLite catalog and a throwaway CA, on
port 34568 (the port UN_TOOL always uses). Nothing is sent to uzenet.us.

Used by tests/test_self_update_emulator.py, and on its own to let a real
Uzebox update from this machine:

  python3 tests/local_update_server.py --bind 192.168.0.103 --name lee-pc \\
      --release default/UN_TOOL.UZE --output build/local-update-server

then on the Uzebox SD card: the UN_TOOL.UZE to update from, and the UZCA.BIN
this writes to the output folder. In UN_TOOL set Tools > UzeNet host to the
--name and press (X)[3] Check for tool update. --name must resolve to --bind
on the Uzebox's network (the router's DNS usually knows this PC's hostname);
the certificate names it as a DNS name, which TLS clients do not match
against a typed IP address.

UN_TOOL installs the SD card's UZCA.BIN into the ESP (client_ca). Afterwards,
delete UZCA.BIN from the card, set the host back to uzenet.us, and run one
(X)[3] check against uzenet.us: that reinstalls the bundled trust roots.
"""
import argparse, hashlib, importlib.util, os, socket, ssl, struct, sys, threading, time, types, zlib
from pathlib import Path

API = Path(__file__).resolve().parents[3] / 'uzenet-api'
ACTIVE = 4256768
TOTAL = ACTIVE * 2 + 512
PORT = 34568


def build_of(uze):
    """(build, offset in the main program) of the UZROMID1 identity."""
    i = uze.find(b'UZROMID1', 512, 512 + 61440)
    assert i > 0, 'no UZROMID1 identity in the main program'
    return struct.unpack_from('<I', uze, i + 16)[0], i - 512


def release_crc(uze):
    """What the server advertises: published staging/journal bytes are erased."""
    return zlib.crc32(b'\xff' * (TOTAL - ACTIVE), zlib.crc32(uze[:ACTIVE]))


class Server:
    def __init__(self, root, host='127.0.0.1', name='localhost', rate=None):
        """host: address to listen on; name: the certificate name, which must
        be what UN_TOOL connects to (its UzeNet host setting)."""
        sys.path.insert(0, str(API))
        from account_store import AccountStore
        from enrollment_ca import create
        from runtime_ca import create as create_runtime
        self.root, self.host, self.name = root, host, name
        root.mkdir(parents=True)
        self.roms = root / 'roms'
        self.roms.mkdir()
        database = root / 'accounts.db'
        pepper = 'local-update-server-pepper-32-characters'
        self.store = AccountStore(str(database), pepper, scrypt_n=1024)
        self.store.initialize()
        tls, runtime = root / 'tls', root / 'runtime'
        create_runtime(runtime, name, ca_days=30, server_days=30)
        create(tls, name, days=30, runtime_ca=runtime / 'runtime-ca.crt')
        self.uzca = (tls / 'UZCA.BIN').read_bytes()
        self.ca_file = tls / 'enroll-ca.crt'
        os.environ.update({'UZENET_DB_PATH': str(database), 'UZENET_ROM_DIR': str(self.roms),
                           'UZENET_DEVICE_PEPPER': pepper, 'UZENET_SCRYPT_N': '1024',
                           'UZENET_GUEST_REGISTRATION': '0'})
        os.environ.pop('UZENET_AUDIT_SOCKET', None)
        import public_tool_update
        self.rate = min(6000, getattr(public_tool_update, 'PACE_MAX', 6000))   # clients ask for 6000
        if rate:
            # A scaled server clock paces at `rate` instead.
            f = rate / self.rate
            self.rate = rate
            public_tool_update.time = types.SimpleNamespace(monotonic=lambda: time.monotonic() * f,
                                                            sleep=lambda d: time.sleep(d / f))
        self.windows = 0
        self.plaintext = False
        self.log = (root / 'server.log').open('a', buffering=1)
        import audit_client

        def logged(event, **fields):
            """The server's own audit events, to server.log; counts windows sent."""
            if event == 'tool_update.window':
                self.windows += 1
            self.log.write(f'{time.strftime("%H:%M:%S")} {event} {fields}\n')
        audit_client.emit = logged            # enroll server and update module call audit.emit
        spec = importlib.util.spec_from_file_location('local_update_enroll', API / 'uzenet-enroll-server.py')
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        module.STORE = self.store
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(tls / 'enroll-server.crt', tls / 'enroll-server.key')
        wrap = context.wrap_socket

        def wrap_logged(*args, **kwargs):
            try:
                return wrap(*args, **kwargs)
            except Exception as error:
                self.log.write(f'{time.strftime("%H:%M:%S")} handshake error: {error!r}\n')
                if 'WRONG_VERSION_NUMBER' in repr(error):
                    self.plaintext = True
                raise
        context.wrap_socket = wrap_logged
        module.TLSServer.allow_reuse_address = True
        self.server = module.TLSServer((host, PORT), module.Handler, context)
        threading.Thread(target=self.server.serve_forever, daemon=True).start()

    def publish(self, uze):
        image = uze[:ACTIVE] + b'\xff' * (TOTAL - ACTIVE)
        (self.roms / 'tool.uze').write_bytes(image)
        with self.store.connect() as db:
            db.execute("DELETE FROM official_roms WHERE room_rom_id='UNTOOL00'")
            db.execute('INSERT INTO official_roms(room_rom_id,build,title,file_name,stored_name,file_size,'
                       'sha256,created_at,updated_at,published) VALUES(?,?,?,?,?,?,?,?,?,1)',
                       ('UNTOOL00', build_of(uze)[0], 'UzeNet Tool', 'UN_TOOL.UZE', 'tool.uze', TOTAL,
                        hashlib.sha256(image).hexdigest(), 0, 0))
        self.windows = 0

    def manifest(self):
        """The startup manifest, fetched over verified TLS as a sanity check."""
        client = ssl.create_default_context(cafile=str(self.ca_file))
        with client.wrap_socket(socket.create_connection((self.host, PORT), timeout=5),
                                server_hostname=self.name) as sock:
            sock.sendall(b'UZTOOLVER1 UNTOOL00\n')
            data = b''
            while (part := sock.recv(64)):
                data += part
        return data

    def expected_manifest(self, uze):
        return b'UZVER001UNTOOL00' + struct.pack('<III', build_of(uze)[0], TOTAL, release_crc(uze))

    def close(self):
        self.server.shutdown()
        self.server.server_close()


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    p.add_argument('--bind', required=True, help='address to listen on')
    p.add_argument('--name', required=True, help='host name UN_TOOL connects to; the certificate name')
    p.add_argument('--release', type=Path, required=True, help='UN_TOOL.UZE to publish')
    p.add_argument('--output', type=Path, required=True, help='new folder: CA, catalog, UZCA.BIN, server.log')
    p.add_argument('--rate', type=int, help='override the pacing, payload bytes/s')
    a = p.parse_args()
    release = a.release.read_bytes()
    assert len(release) == TOTAL, 'UN_TOOL.UZE must be exactly 8,514,048 bytes'
    server = Server(a.output, a.bind, a.name, a.rate)
    server.publish(release)
    assert server.manifest() == server.expected_manifest(release), 'manifest check failed'
    (a.output / 'UZCA.BIN').write_bytes(server.uzca)
    print(f'Serving build {build_of(release)[0]} (CRC {release_crc(release)}) as {a.name} on {a.bind}:{PORT}, '
          f'{server.rate} B/s', flush=True)
    print(f'Card trust roots: {a.output / "UZCA.BIN"}', flush=True)
    print(f'Log: {a.output / "server.log"}', flush=True)
    try:
        while True:
            time.sleep(3600)
    except KeyboardInterrupt:
        server.close()

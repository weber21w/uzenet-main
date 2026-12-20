from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import unittest
import contextlib
import io
import json
import struct
import time
import types

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
from tls_transport import Transport
import protocol as nb
import server


class TLSBenchTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        cls.directory = Path(cls.temp.name)
        for name in ('server', 'client'):
            subprocess.run(['openssl', 'req', '-x509', '-newkey', 'rsa:2048', '-nodes',
                            '-keyout', str(cls.directory / (name + '.key')),
                            '-out', str(cls.directory / (name + '.crt')), '-days', '1',
                            '-subj', '/CN=local-netbench-' + name],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def exchange(self, certificate=True):
        listener = socket.socket()
        listener.bind(('127.0.0.1', 0))
        listener.listen(1)
        listener.settimeout(5)
        result = {}

        def serve():
            try:
                raw, _ = listener.accept()
                with raw, Transport(raw, self.directory / 'server.crt',
                                    self.directory / 'server.key', timeout=3) as tls:
                    result['metadata'] = tls.metadata
                    # A larger record followed by a smaller record exercises
                    # record boundaries and buffered decrypted bytes.
                    tls.sendall(b'A' * 1056)
                    tls.sendall(b'B' * 528)
                    incoming = bytearray()
                    tls.setblocking(False)
                    import select
                    while len(incoming) < 4096:
                        if not tls.pending():
                            self.assertTrue(select.select([tls], [], [], 3)[0])
                        try:
                            part = tls.recv(173)
                        except ssl.SSLWantReadError:
                            continue
                        self.assertTrue(part)
                        incoming.extend(part)
                    result['bytes'] = bytes(incoming)
            except Exception as exc:
                result['error'] = exc
            finally:
                listener.close()

        worker = threading.Thread(target=serve)
        worker.start()
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        context.check_hostname = False
        context.verify_mode = ssl.CERT_NONE
        context.minimum_version = context.maximum_version = ssl.TLSVersion.TLSv1_2
        if certificate:
            context.load_cert_chain(self.directory / 'client.crt', self.directory / 'client.key')
        try:
            with socket.create_connection(listener.getsockname(), timeout=5) as raw:
                with context.wrap_socket(raw, server_hostname='local-netbench') as client:
                    incoming = bytearray()
                    while len(incoming) < 1584:
                        part = client.recv(113)
                        self.assertTrue(part)
                        incoming.extend(part)
                    self.assertEqual(incoming, b'A' * 1056 + b'B' * 528)
                    client.sendall(b'C' * 4096)
        except ssl.SSLError:
            if certificate:
                raise
        finally:
            worker.join(timeout=5)
            self.assertFalse(worker.is_alive())
        return result

    def test_self_signed_client_and_fragmented_bidirectional_records(self):
        result = self.exchange()
        self.assertNotIn('error', result)
        self.assertEqual(result['bytes'], b'C' * 4096)
        self.assertTrue(result['metadata']['client_certificate_present'])
        self.assertEqual(result['metadata']['version'], 'TLSv1.2')

    def test_missing_client_certificate_is_rejected(self):
        result = self.exchange(False)
        self.assertIn('error', result)
        self.assertNotIn('metadata', result)

    def test_full_protocol_matrix_over_client_authenticated_tls(self):
        output = self.directory / ('matrix-' + str(time.monotonic_ns()))
        args = types.SimpleNamespace(output=output, bind='127.0.0.1', port=0,
                                     accept_timeout=5, cert=self.directory / 'server.crt',
                                     key=self.directory / 'server.key', client_certificate=True,
                                     seconds=.03, soak_seconds=.15, record_frames=2)
        returned = {}

        def serve():
            with contextlib.redirect_stdout(io.StringIO()):
                returned['report'] = server.serve(args)

        worker = threading.Thread(target=serve)
        worker.start()
        deadline = time.monotonic() + 5
        while not (output / 'ready.json').exists():
            self.assertLess(time.monotonic(), deadline)
            time.sleep(.01)
        port = json.loads((output / 'ready.json').read_text())['port']
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        context.check_hostname = False
        context.verify_mode = ssl.CERT_NONE
        context.minimum_version = context.maximum_version = ssl.TLSVersion.TLSv1_2
        context.load_cert_chain(self.directory / 'client.crt', self.directory / 'client.key')

        def packet(prefix):
            return prefix + struct.pack('<I', nb.crc(prefix))

        with socket.create_connection(('127.0.0.1', port), timeout=5) as raw:
            with context.wrap_socket(raw, server_hostname='local-netbench') as client:
                client.sendall(packet(struct.pack('<4sIIHH', b'UZH1', 447443, 64000000, 512, 3)))
                while True:
                    command = server.receive_exact(client, nb.COMMAND, 5)
                    nb.checked(command, b'UZC1', nb.COMMAND)
                    phase, mode = command[4:6]
                    if not mode:
                        break
                    down, up, rate, timeout, seed = struct.unpack_from('<5I', command, 8)
                    client.sendall(packet(b'UZA1' + bytes((phase, mode, 0, 0))))
                    begin = time.monotonic()
                    for seq in range(up):
                        client.sendall(nb.frame(phase, seq, seed, nb.UP))
                    for seq in range(down):
                        nb.verify_frame(server.receive_exact(client, nb.FRAME, 5), phase, seq, seed, nb.DOWN)
                    elapsed = max(1, int((time.monotonic() - begin) * 1000000))
                    values = (down * 512, up * 512, down, up, 0, 0, 0, 0, elapsed, 0, 0, 0)
                    client.sendall(packet(b'UZR1' + bytes((phase, mode, 0, 0)) + struct.pack('<12I', *values)))
        worker.join(timeout=5)
        self.assertFalse(worker.is_alive())
        self.assertTrue(returned['report']['passed'], returned)
        self.assertEqual(len(returned['report']['phases']), 7)
        self.assertTrue(all(p['plan']['send_group'] == 2 for p in returned['report']['phases']))


if __name__ == '__main__':
    unittest.main()

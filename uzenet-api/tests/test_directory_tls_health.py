#!/usr/bin/env python3
"""Real TLS health verification, bad trust/identity/expiry and bounded failures."""
import json
from pathlib import Path
import socket
import socketserver
import ssl
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from contextlib import contextmanager
from unittest.mock import patch

API = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(API))
from account_store import AccountStore
from enrollment_ca import create
from runtime_ca import create as create_runtime
from enroll_protocol import HEALTH_REQUEST, HEALTH_REPLY
from server_directory import ServerDirectory, enrollment_tls_health


class Handler(socketserver.BaseRequestHandler):
    def handle(self):
        self.request.settimeout(1)
        line = bytearray()
        while not line.endswith(b'\n') and len(line) < 64:
            data = self.request.recv(1)
            if not data:
                break
            line.extend(data)
        self.server.requests.append(bytes(line))
        if self.server.delay:
            time.sleep(self.server.delay)
        try:
            self.request.sendall(self.server.reply)
        except OSError:
            pass  # Deliberate timeout clients have already closed.


class TLSListener(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True

    def get_request(self):
        raw, address = super().get_request()
        try:
            raw.settimeout(1)
            peer = self.context.wrap_socket(raw, server_side=True)
            self.handshakes += 1
            return peer, address
        except OSError:
            self.failures += 1
            raw.close()
            raise


@contextmanager
def listener(root, *, reply=HEALTH_REPLY, delay=0, certificate=None):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(certificate or root/'enroll-server.crt', root/'enroll-server.key')
    server = TLSListener(('127.0.0.1', 0), Handler)
    server.context = context
    server.reply, server.delay = reply, delay
    server.handshakes = server.failures = 0
    server.requests = []
    worker = threading.Thread(target=server.serve_forever, kwargs={'poll_interval': .01}, daemon=True)
    worker.start()
    try:
        yield server
    finally:
        server.shutdown()
        server.server_close()
        worker.join(timeout=2)


class HealthTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.work = tempfile.TemporaryDirectory(prefix='uzenet-directory-tls-')
        cls.base = Path(cls.work.name)
        runtime = cls.base/'runtime'
        create_runtime(runtime, 'localhost', ca_days=30, server_days=30)
        cls.good = cls.base/'enrollment'
        cls.other = cls.base/'other'
        create(cls.good, 'localhost', ca_days=30, days=30, runtime_ca=runtime/'runtime-ca.crt')
        create(cls.other, 'localhost', ca_days=30, days=30, runtime_ca=runtime/'runtime-ca.crt')
        csr, ext = cls.base/'expired.csr', cls.base/'expired.ext'
        ext.write_text('subjectAltName=DNS:localhost\n')
        subprocess.run(['openssl','req','-new','-key',str(cls.good/'enroll-server.key'),'-subj','/CN=localhost','-out',str(csr)],check=True,capture_output=True)
        cls.expired = cls.base/'expired.crt'
        subprocess.run(['openssl','x509','-req','-in',str(csr),'-CA',str(cls.good/'enroll-ca.crt'),'-CAkey',str(cls.good/'enroll-ca.key'),'-set_serial','99','-days','-1','-extfile',str(ext),'-out',str(cls.expired)],check=True,capture_output=True)

    @classmethod
    def tearDownClass(cls):
        cls.work.cleanup()

    def probe(self, root, server):
        return enrollment_tls_health(root, server.server_address[1], int(time.time()))

    def trust(self, name, *, ca=None, hostname='localhost'):
        root = self.base/name
        root.mkdir(exist_ok=True)
        (root/'enrollment.json').write_text(json.dumps({'domain': hostname}))
        (root/'enroll-ca.crt').write_bytes((ca or self.good/'enroll-ca.crt').read_bytes())
        return root

    def test_verified_tls_and_ack_without_false_failures(self):
        with listener(self.good) as server:
            for _ in range(3):
                result = self.probe(self.good, server)
                self.assertEqual(result['status'], 'online')
                self.assertTrue(result['tls_verified'])
                self.assertEqual(result['method'], 'local_tls_verified')
            self.assertEqual(server.handshakes, 3)
            self.assertEqual(server.failures, 0)
            self.assertEqual(server.requests, [(HEALTH_REQUEST+'\n').encode()]*3)

    def test_wrong_ca_and_hostname_are_rejected(self):
        with listener(self.good) as server:
            for root in (self.trust('wrong-ca',ca=self.other/'enroll-ca.crt'),self.trust('wrong-host',hostname='wrong.example.org')):
                result = self.probe(root, server)
                self.assertEqual(result['status'], 'offline')
                self.assertFalse(result['tls_verified'])
                self.assertEqual(result['reason'], 'tls_verification_failed')

    def test_expired_server_is_rejected(self):
        with listener(self.good, certificate=self.expired) as server:
            result = self.probe(self.good, server)
            self.assertEqual(result['reason'], 'tls_verification_failed')
            self.assertFalse(result['tls_verified'])

    def test_missing_trust_does_not_probe_plain_tcp(self):
        with patch('server_directory.socket.create_connection') as connect:
            result = enrollment_tls_health(self.base/'missing',34568,int(time.time()))
        connect.assert_not_called()
        self.assertEqual(result['status'], 'unknown')
        self.assertEqual(result['reason'], 'tls_config_unavailable')

    def test_bad_reply_and_early_close(self):
        for reply in (b'',b'not a health reply\n'):
            with listener(self.good, reply=reply) as server:
                result = self.probe(self.good, server)
                self.assertEqual(result['status'], 'offline')
                self.assertTrue(result['tls_verified'])
                self.assertEqual(result['reason'], 'invalid_health_reply')

    def test_deadline_covers_application_reply(self):
        with listener(self.good,delay=.3) as server, patch('server_directory.ENROLLMENT_PROBE_TIMEOUT',.1):
            started = time.monotonic()
            result = self.probe(self.good, server)
            self.assertLess(time.monotonic()-started,.8)
            self.assertTrue(result['tls_verified'])
            self.assertEqual(result['reason'], 'health_reply_failed')

    def test_closed_listener(self):
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0))
            port = sock.getsockname()[1]
        result = enrollment_tls_health(self.good,port,int(time.time()))
        self.assertEqual(result['status'],'offline')
        self.assertFalse(result['tls_verified'])

    def test_open_plain_tcp_listener_is_not_healthy_tls(self):
        class PlainHandler(socketserver.BaseRequestHandler):
            def handle(self):
                self.request.settimeout(1)
                self.request.recv(2048)
                self.request.sendall(b'HTTP/1.1 200 OK\r\n\r\n')
        server = socketserver.ThreadingTCPServer(('127.0.0.1',0),PlainHandler)
        worker = threading.Thread(target=server.serve_forever,kwargs={'poll_interval':.01},daemon=True)
        worker.start()
        try:
            result = self.probe(self.good,server)
            self.assertEqual(result['status'],'offline')
            self.assertFalse(result['tls_verified'])
        finally:
            server.shutdown();server.server_close();worker.join(timeout=2)

    def test_five_second_health_cache(self):
        store = AccountStore(str(self.base/'cache.db'),'directory-tls-test-pepper-with-at-least-32-characters',scrypt_n=1024)
        store.initialize()
        with listener(self.good) as server:
            directory = ServerDirectory(store,lambda _: {},enrollment_base=self.base,enrollment_port=server.server_address[1])
            with patch('server_directory.socket.create_connection', wraps=socket.create_connection) as connect:
                first = directory.health()
                self.assertIs(first,directory.health())
                self.assertEqual(server.handshakes,1)
                directory.cached_at = 0
                self.assertEqual(directory.health()['services']['enrollment']['status'],'online')
                self.assertEqual(server.handshakes,2)
            self.assertEqual(first['services']['enrollment']['method'],'local_tls_verified')
            self.assertEqual(server.failures,0)


if __name__ == '__main__':
    unittest.main()

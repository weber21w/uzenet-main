"""Local TLS 1.2 bench with a required, self-signed client certificate.

Like Room's handshake policy, accept the presented certificate chain here.
This isolated integrity test does not authorize an identity or carry user data.
The provisioned ESP private key stays on the ESP.
"""
import select
import socket
import ssl
import time
from OpenSSL import SSL, crypto


class Transport:
    def __init__(self, raw, cert, key, timeout=30):
        context = SSL.Context(SSL.TLS_SERVER_METHOD)
        context.set_min_proto_version(SSL.TLS1_2_VERSION)
        context.set_max_proto_version(SSL.TLS1_2_VERSION)
        context.use_certificate_file(str(cert))
        context.use_privatekey_file(str(key))
        context.check_privatekey()
        context.set_verify(SSL.VERIFY_PEER | SSL.VERIFY_FAIL_IF_NO_PEER_CERT,
                           lambda connection, certificate, errno, depth, ok: True)
        context.set_verify_depth(4)
        self.raw = raw
        self.connection = SSL.Connection(context, raw)
        self.connection.set_accept_state()
        self.timeout = timeout
        raw.setblocking(False)
        self._retry(self.connection.do_handshake, timeout)
        certificate = self.connection.get_peer_certificate()
        if certificate is None:
            raise ssl.SSLError('ESP did not present a client certificate')
        import hashlib
        self.metadata = dict(version=self.connection.get_protocol_version_name(),
                             cipher=self.connection.get_cipher_name(),
                             client_certificate_present=True,
                             client_certificate_sha256=hashlib.sha256(
                                 crypto.dump_certificate(crypto.FILETYPE_ASN1, certificate)).hexdigest())

    def _retry(self, action, timeout):
        end = time.monotonic() + timeout
        while True:
            try:
                return action()
            except (SSL.WantReadError, SSL.WantWriteError) as exc:
                left = end - time.monotonic()
                if left <= 0:
                    raise TimeoutError('Local TLS operation timed out') from exc
                read = isinstance(exc, SSL.WantReadError)
                select.select([self.raw] if read else [], [] if read else [self.raw], [], left)

    def fileno(self):
        return self.raw.fileno()

    def pending(self):
        return self.connection.pending()

    def settimeout(self, timeout):
        self.timeout = timeout

    def setblocking(self, blocking):
        self.timeout = None if blocking else 0

    def recv(self, size):
        try:
            return self.connection.recv(size)
        except SSL.WantReadError as exc:
            raise ssl.SSLWantReadError() from exc
        except SSL.WantWriteError as exc:
            raise ssl.SSLWantWriteError() from exc
        except SSL.ZeroReturnError:
            return b''

    def send(self, data):
        try:
            return self.connection.send(data)
        except SSL.WantReadError as exc:
            raise ssl.SSLWantReadError() from exc
        except SSL.WantWriteError as exc:
            raise ssl.SSLWantWriteError() from exc

    def sendall(self, data):
        offset = 0
        while offset < len(data):
            piece = data[offset:]
            offset += self._retry(lambda: self.connection.send(piece), self.timeout or 10)

    def close(self):
        try:
            self.connection.shutdown()
        except (SSL.Error, OSError):
            pass
        self.raw.close()

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.close()

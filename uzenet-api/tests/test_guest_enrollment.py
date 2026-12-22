"""Guest opt-in, persistent certificate issuance and token isolation over TLS."""
import os
from pathlib import Path
import ssl
import struct
import tempfile
from test_device_pairing import tls_request
from test_enrollment_ca_overlap_e2e import (
    create, create_runtime, start, wait_port, reserve_port, PEPPER,
)
from account_store import AccountStore
from enroll_protocol import unpack_response
from esp_at_pki import parse_items
import signup_terms


def run(root):
    runtime, tls = root/'runtime', root/'tls'
    create_runtime(runtime, 'localhost', ca_days=30, server_days=30)
    create(tls, 'localhost', days=30, runtime_ca=runtime/'runtime-ca.crt')
    dbpath = root/'accounts.db'
    store = AccountStore(str(dbpath), PEPPER, scrypt_n=1024)
    store.initialize()
    for enabled in ('0', '1'):
        os.environ['UZENET_GUEST_REGISTRATION'] = enabled
        port = reserve_port()
        proc = start(port, tls, dbpath, root/'bundles')
        try:
            wait_port(port, proc)
            response = tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 GUEST')
            if enabled == '0':
                assert unpack_response(response)['status'] == 4
                with store.connect() as db:
                    assert db.execute('SELECT COUNT(*) FROM users').fetchone()[0] == 0
                continue
            assert response[:8] == b'UZE2\x02\x06\x08\x00'
            assert len(response) == 61
            (root/'guest-start.bin').write_bytes(response)
            token = response[18:].decode('ascii')
            # Persistent guest accounts need the service agreement first.
            refused = unpack_response(tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 '+token))
            assert refused['status'] != 0 and 'AGREE' in refused['message'], refused
            with store.connect() as db: db.execute('UPDATE device_pairing SET next_poll=0')
            payload = tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 '+token+' AGREE:'+signup_terms.VERSION)
            result = unpack_response(payload)
            assert result['status'] == 0 and result['display_name'].startswith('Guest')
            (root/'guest-credential.bin').write_bytes(payload)
            cert_blob = result['certificate']
            magic, clen, klen = struct.unpack_from('<4sHH', cert_blob, 0)
            assert magic == b'UZP2' and 8 + clen + klen == len(cert_blob)
            cert_pem = parse_items(cert_blob[8:8+clen])[0][2]
            key_pem = parse_items(cert_blob[8+clen:])[0][2]
            assert b'BEGIN CERTIFICATE' in cert_pem and b'PRIVATE KEY' in key_pem
            cert_path, key_path = root/'guest.crt', root/'guest.key'
            cert_path.write_bytes(cert_pem); key_path.write_bytes(key_pem)
            # Confirm the issued PEM cert and private key form a valid mTLS identity.
            ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
            ctx.load_cert_chain(certfile=str(cert_path), keyfile=str(key_path))
            with store.connect() as db:
                assert db.execute('SELECT COUNT(*) FROM users').fetchone()[0] == 1
                assert db.execute('SELECT COUNT(*) FROM device_certificates').fetchone()[0] == 1
                assert not db.execute("SELECT 1 FROM user_permissions WHERE permission='admin.access'").fetchone()
                assert token not in str(tuple(db.execute('SELECT * FROM device_pairing').fetchone()))
                db.execute('UPDATE device_pairing SET next_poll=0')
            assert tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 '+token) == payload
            assert tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 '+'x'*43)[5] != 0
            for _ in range(2):
                assert tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 GUEST')[5] == 6
            assert tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 GUEST')[5] != 6
            with store.connect() as db: db.execute('UPDATE device_pairing SET expires_at=0')
            assert tls_request(port, tls/'enroll-ca.crt', 'UZPAIR2 '+token)[5] != 0
        finally:
            proc.terminate(); proc.wait(timeout=10)
    print('PASS: guest opt-in, TLS issuance, persistent device, replay, expiry, token isolation, rate limit')


if __name__ == '__main__':
    previous = os.environ.get('UZENET_GUEST_REGISTRATION')
    try:
        with tempfile.TemporaryDirectory() as tmp: run(Path(tmp))
    finally:
        if previous is None: os.environ.pop('UZENET_GUEST_REGISTRATION', None)
        else: os.environ['UZENET_GUEST_REGISTRATION'] = previous

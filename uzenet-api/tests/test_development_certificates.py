"""Account ownership, reusable keys, revocation and atomic issuance."""
import io
import json
import tempfile
import zipfile
from pathlib import Path
from test_admin_invites import UzeNetApplication, session
from esp_cert import CertificateError, generate_esp_certificate, parse_esp_certificate


def request(app, method, suffix='', cookie='', csrf=''):
    captured = {}
    def start(status, headers):
        captured.update(status=int(status.split()[0]), headers=dict(headers))
    body = b''.join(app({'REQUEST_METHOD': method,
        'PATH_INFO': '/api/account/development-certificates' + suffix,
        'REMOTE_ADDR': '198.51.100.5', 'HTTP_COOKIE': cookie,
        'HTTP_X_CSRF_TOKEN': csrf, 'wsgi.input': io.BytesIO()}, start))
    return captured['status'], body, captured['headers']


def files(result):
    assert result[0] == 200, result[1]
    assert 'no-store' in result[2]['Cache-Control']
    with zipfile.ZipFile(io.BytesIO(result[1])) as archive:
        return {name: archive.read(name) for name in archive.namelist()}


with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    ca = dict(parse_esp_certificate(generate_esp_certificate()))['certificate']
    (root/'server-ca.crt').write_bytes(ca)
    app = UzeNetApplication({'UZENET_DB_PATH': str(root/'accounts.db'),
        'UZENET_ROM_DIR': str(root/'roms'), 'UZENET_CERT_DOWNLOAD_DIR': str(root/'certs'),
        'UZENET_DEVICE_PEPPER': 'development-test-pepper-at-least-32-characters',
        'UZENET_SESSION_SECRET': 'development-test-session-at-least-32-characters',
        'UZENET_DEVELOPMENT_CA_CERT': str(root/'server-ca.crt'),
        'UZENET_COOKIE_SECURE': '0', 'UZENET_SCRYPT_N': '1024'})
    uid, _ = app.store.register('Developer', 'password-testing-12345', None)
    other, _ = app.store.register('OtherUser', 'password-testing-12345', None)
    cookie, csrf = session(app, uid)
    oc, ot = session(app, other)
    assert request(app, 'GET')[0] == 401
    assert request(app, 'POST', '/download', cookie, 'wrong')[0] == 401
    assert request(app, 'POST', '/5/download', cookie, csrf)[0] == 404
    first = files(request(app, 'POST', '/download', cookie, csrf))
    assert len(first) == 13
    assert all(first[f'CUEX-{n}/server-ca.crt'] == ca for n in range(1, 5))
    assert len({first[f'CUEX-{n}/client.crt'] for n in range(1, 5)}) == 4
    assert len({first[f'CUEX-{n}/client.key'] for n in range(1, 5)}) == 4
    assert files(request(app, 'POST', '/download', cookie, csrf)) == first
    with app.store.connect() as db:
        rows = db.execute('SELECT s.*,c.pubkey_sha256 FROM development_certificates s '
            'JOIN device_certificates c ON c.device_code_id=s.device_id WHERE s.user_id=?', (uid,)).fetchall()
        assert len(rows) == len({r['pubkey_sha256'] for r in rows}) == 4
        assert all('PRIVATE KEY' not in r['encrypted_bundle'] for r in rows)
    assert all(s['status'] == 'not_created' for s in json.loads(request(app, 'GET', cookie=oc)[1])['slots'])
    assert request(app, 'DELETE', '/1', oc, ot)[0] == 200
    assert files(request(app, 'POST', '/1/download', cookie, csrf))['CUEX-1/client.key'] == first['CUEX-1/client.key']
    # Physical device capacity remains ten even after creating all four slots.
    for n in range(10):
        app.store.create_device_code(uid, f'Physical {n}', None)
    assert request(app, 'DELETE', '/1', cookie, csrf)[0] == 200
    with app.store.connect() as db:
        assert db.execute('SELECT encrypted_bundle FROM development_certificates WHERE user_id=? AND slot=1', (uid,)).fetchone()[0] == ''
        assert db.execute('SELECT revoked_at FROM device_codes WHERE id=?', (rows[0]['device_id'],)).fetchone()[0]
    assert files(request(app, 'POST', '/1/download', cookie, csrf))['CUEX-1/client.key'] != first['CUEX-1/client.key']
    # Bulk revoke also removes stored private keys.
    app.store.revoke_all_device_codes(uid, None)
    with app.store.connect() as db:
        assert not db.execute("SELECT 1 FROM development_certificates WHERE user_id=? AND encrypted_bundle<>''", (uid,)).fetchone()
    # Failure midway through creating four rolls back all identities.
    original = app.development_certificates.generator
    calls = 0
    def fail_second(**kwargs):
        global calls
        calls += 1
        if calls == 2:
            raise CertificateError('Test generation failure')
        return original(**kwargs)
    app.development_certificates.generator = fail_second
    assert request(app, 'POST', '/download', oc, ot)[0] == 503
    with app.store.connect() as db:
        assert db.execute('SELECT COUNT(*) FROM device_codes WHERE user_id=?', (other,)).fetchone()[0] == 0
    app.development_certificates.generator = original
    # Expired slots are replaced; the eight-per-hour generation cap is atomic.
    other_files = files(request(app, 'POST', '/download', oc, ot))
    with app.store.connect() as db:
        db.execute('UPDATE device_certificates SET not_after_at=1 WHERE device_code_id IN '
                   '(SELECT device_id FROM development_certificates WHERE user_id=?)', (other,))
    renewed = files(request(app, 'POST', '/download', oc, ot))
    assert renewed['CUEX-1/client.key'] != other_files['CUEX-1/client.key']
    assert request(app, 'DELETE', '/1', oc, ot)[0] == 200
    assert request(app, 'POST', '/1/download', oc, ot)[0] == 400
    assert files(request(app, 'POST', '/2/download', oc, ot))['CUEX-2/client.key'] == renewed['CUEX-2/client.key']
    with app.store.connect() as db:
        db.execute("UPDATE users SET status='suspended' WHERE id=?", (uid,))
    assert request(app, 'POST', '/download', cookie, csrf)[0] in (401, 403)
print('PASS: four distinct reusable identities, ownership, CSRF, capacity, revocation, rollback, suspension')

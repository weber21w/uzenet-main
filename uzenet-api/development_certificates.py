"""Four account-owned, repeat-downloadable CUzeboxEX credentials."""
import base64
import hashlib
import io
import secrets
import time
import zipfile
from pathlib import Path

from account_store import AuthenticationError, AuthorizationError, ValidationError, encrypt_token, decrypt_token
from esp_cert import generate_esp_certificate, esp_certificate_metadata, parse_esp_certificate


class DevelopmentCertificates:
    def __init__(self, store, secret, generator=generate_esp_certificate,
                 ca_path='/etc/uzenet/runtime/runtime-ca.crt'):
        self.store = store
        self.secret = hashlib.sha256(('cuex-development-v1:' + secret).encode()).hexdigest()
        self.generator = generator
        self.ca_path = Path(ca_path)

    def list(self, uid):
        with self.store.connect() as db:
            rows = {r['slot']: r for r in db.execute(
                'SELECT s.slot,d.revoked_at,c.not_after_at FROM development_certificates s '
                'JOIN device_codes d ON d.id=s.device_id '
                'JOIN device_certificates c ON c.device_code_id=d.id WHERE s.user_id=?', (uid,))}
        now = int(time.time())
        return [dict(slot=n, label=f'CUEX {n}', status=(
            'not_created' if n not in rows else 'revoked' if rows[n]['revoked_at'] else
            'expired' if rows[n]['not_after_at'] <= now else 'ready'),
            expires_at=rows[n]['not_after_at'] if n in rows else None) for n in range(1, 5)]

    def download(self, uid, slots, remote_ip):
        if not slots or any(type(n) is not int or n not in range(1, 5) for n in slots):
            raise ValidationError('Choose a development slot from 1 to 4.')
        if not self.store.check_rate('development.download', str(uid), 60, 3600):
            raise ValidationError('Too many certificate downloads. Try again later.')
        ca = self.ca_path.read_bytes()
        if b'-----BEGIN CERTIFICATE-----' not in ca or b'PRIVATE KEY' in ca or len(ca) > 65536:
            raise ValidationError('The server CA download is not configured correctly.')
        now = int(time.time())
        bundles = {}
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            user = db.execute('SELECT status FROM users WHERE id=?', (uid,)).fetchone()
            if not user or user['status'] != 'active':
                raise AuthorizationError('An active account is required.')
            rows = {r['slot']: r for r in db.execute(
                'SELECT s.*,d.revoked_at,c.not_after_at FROM development_certificates s '
                'JOIN device_codes d ON d.id=s.device_id '
                'JOIN device_certificates c ON c.device_code_id=d.id WHERE s.user_id=?', (uid,))}
            for slot in slots:
                old = rows.get(slot)
                if old and not old['revoked_at'] and old['not_after_at'] > now:
                    try:
                        bundles[slot] = base64.b64decode(decrypt_token(old['encrypted_bundle'], self.secret))
                    except AuthenticationError as exc:
                        raise ValidationError(f'CUEX {slot} cannot be recovered. Revoke this slot and download a replacement.') from exc
                    continue
                # Generation is serialized with slot assignment to prevent duplicate identities.
                recent = db.execute('SELECT COUNT(*) FROM audit_log WHERE user_id=? '
                    'AND event=? AND created_at>?', (uid, 'development.created', now-3600)).fetchone()[0]
                if recent >= 8:
                    raise ValidationError('Certificate generation limit reached. Try again later.')
                blob = self.generator(valid_days=365, common_name=f'CUzeboxEX development {slot}')
                meta = esp_certificate_metadata(blob)
                if old:
                    db.execute('UPDATE device_codes SET revoked_at=COALESCE(revoked_at,?) WHERE id=?',
                               (now, old['device_id']))
                device = db.execute('INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) '
                    'VALUES(?,?,?,?,?)', (uid, f'CUEX {slot} (development)',
                    self.store.device_digest(secrets.token_hex(32)), '----', now)).lastrowid
                db.execute('INSERT INTO device_certificates(device_code_id,pubkey_sha256,certificate_serial,'
                    'not_before_at,not_after_at,created_at) VALUES(?,?,?,?,?,?)',
                    (device, meta['public_key_sha256'], meta['certificate_serial'],
                     meta['not_before_at'], meta['not_after_at'], now))
                encrypted = encrypt_token(base64.b64encode(blob).decode('ascii'), self.secret)
                db.execute('INSERT INTO development_certificates(user_id,slot,device_id,encrypted_bundle) '
                    'VALUES(?,?,?,?) ON CONFLICT(user_id,slot) DO UPDATE SET '
                    'device_id=excluded.device_id,encrypted_bundle=excluded.encrypted_bundle',
                    (uid, slot, device, encrypted))
                self.store._audit(db, 'development.created', uid, remote_ip, f'slot={slot};device={device}')
                bundles[slot] = blob
            self.store._audit(db, 'development.downloaded', uid, remote_ip,
                              'slots=' + ','.join(map(str, slots)))
        output = io.BytesIO()
        with zipfile.ZipFile(output, 'w', zipfile.ZIP_DEFLATED) as archive:
            for slot, blob in bundles.items():
                entries = dict(parse_esp_certificate(blob))
                archive.writestr(f'CUEX-{slot}/client.crt', entries['certificate'])
                archive.writestr(f'CUEX-{slot}/client.key', entries['private_key'])
                archive.writestr(f'CUEX-{slot}/server-ca.crt', ca)
            archive.writestr('README.txt',
                'CUzeboxEX development identities\n\n'
                'Use a different numbered folder for each emulator instance. In CONFIG > DEVICES, '
                'select the ESP module and UZENET UART V4 firmware. Select client.crt and client.key '
                'and server-ca.crt from the numbered folder, then APPLY IDENTITY & RESTART ESP. '
                'Keep server CA verification enabled. '
                'Use --config player1.cfg (and player2.cfg, etc.) for separate instance settings. '
                'Use absolute certificate paths if launching from another directory.\n\n'
                'All four certificates belong to your account and inherit its permissions. They are '
                'separate TLS identities for matchmaking, not separate registered accounts or rankings. '
                'Keep the private keys private. Downloading again returns the same keys until expiry '
                'or revocation. Revoke a slot on your account page if a key is lost or shared. '
                'The next download then creates a replacement. Certificates last one year.\n')
        return output.getvalue()

    def revoke(self, uid, slot, remote_ip):
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            row = db.execute('SELECT device_id FROM development_certificates WHERE user_id=? AND slot=?',
                             (uid, slot)).fetchone()
            if row:
                db.execute('UPDATE device_codes SET revoked_at=COALESCE(revoked_at,?) WHERE id=?',
                           (int(time.time()), row['device_id']))
                db.execute("UPDATE development_certificates SET encrypted_bundle='' WHERE user_id=? AND slot=?",
                           (uid, slot))
                self.store._audit(db, 'development.revoked', uid, remote_ip, f'slot={slot}')

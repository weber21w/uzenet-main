"""Public discovery metadata. Directory membership conveys no federation trust."""
import http.client
import ipaddress
import json
import socket
import ssl
import threading
import time
import uuid
from contextlib import closing
from pathlib import Path
from urllib.parse import urlsplit

from account_store import ValidationError
from admin_messages import AdminMessages
from enrollment_ca import read_metadata
from enroll_protocol import HEALTH_REQUEST, HEALTH_REPLY

STATES = {'online', 'degraded', 'offline', 'unknown'}
SERVICES = ('api', 'room', 'radio', 'roms', 'enrollment', 'browser', 'udp')
MANIFEST_PATH = '/api/server-info'


def origin_url(value):
    if not isinstance(value, str) or len(value) > 253:
        raise ValidationError('Enter an HTTPS server origin.')
    try:
        p = urlsplit(value)
    except ValueError as exc:
        raise ValidationError("Invalid server origin.") from exc
    if (p.scheme != 'https' or not p.hostname or p.username or p.password or
            p.path not in ('', '/') or p.query or p.fragment or p.netloc != p.hostname):
        raise ValidationError('Use https://hostname without a port, path, or login.')
    host = p.hostname
    if any(c not in 'abcdefghijklmnopqrstuvwxyz0123456789.-' for c in host) or '.' not in host:
        raise ValidationError('Use a public DNS hostname.')
    return 'https://' + host


def public_addresses(host):
    addresses = sorted({row[4][0] for row in socket.getaddrinfo(host, 443, type=socket.SOCK_STREAM)})
    if not addresses or any(not ipaddress.ip_address(ip).is_global for ip in addresses):
        raise ValidationError('Server must resolve only to public IP addresses.')
    return addresses


class PinnedHTTPS(http.client.HTTPSConnection):
    def __init__(self, host, address):
        super().__init__(host, timeout=3, context=ssl.create_default_context())
        self.address = address

    def connect(self):
        raw = socket.create_connection((self.address, 443), self.timeout)
        try:
            self.sock = self._context.wrap_socket(raw, server_hostname=self.host)
        except Exception:
            raw.close()
            raise


def fetch_manifest(origin):
    host = urlsplit(origin_url(origin)).hostname
    # Pin the validated address while still verifying TLS against the hostname.
    addresses = public_addresses(host)
    with closing(PinnedHTTPS(host, addresses[0])) as connection:
        connection.request('GET', MANIFEST_PATH, headers={'Accept': 'application/json', 'User-Agent': 'UzeNet-Directory/1'})
        response = connection.getresponse()
        if response.status == 404:
            return None
        if response.status != 200:
            raise ValueError('Unexpected response')
        if response.getheader('Content-Type', '').split(';')[0] != 'application/json':
            raise ValueError('Expected JSON')
        data = bytearray()
        deadline = time.monotonic() + 6
        while True:
            chunk = response.read1(min(8192, 65537-len(data)))
            data.extend(chunk)
            if len(data) > 65536 or time.monotonic() > deadline:
                raise ValueError('Response exceeds limit')
            if not chunk:
                break
        return json.loads(data)


def clean_manifest(value, origin):
    if not isinstance(value, dict) or value.get('schema') != 1 or value.get('origin') != origin:
        raise ValueError('Invalid manifest identity')
    server_id = str(uuid.UUID(value['server_id']))
    result = {'schema': 1, 'server_id': server_id, 'origin': origin}
    for key, limit in (('name', 80), ('region', 64)):
        text = value.get(key)
        if not isinstance(text, str) or not text.strip() or len(text) > limit or any(ord(c) < 32 for c in text):
            raise ValueError('Invalid description')
        result[key] = text
    generated = value.get('generated_at')
    if type(generated) is not int or not -30 <= time.time()-generated <= 300:
        raise ValueError('Stale manifest')
    result['generated_at'] = generated
    health = value.get('services', {})
    if not isinstance(health, dict) or not isinstance(value.get('capabilities', []), list):
        raise ValueError('Invalid capabilities or services')
    result['services'] = {name: {'status': health.get(name, {}).get('status', 'unknown')}
                          for name in SERVICES}
    if any(v['status'] not in STATES for v in result['services'].values()):
        raise ValueError('Invalid status')
    result['capabilities'] = [s for s in value.get('capabilities', [])
                              if s in ('directory-v1', 'rom-catalog-v1', 'browser-play', 'uart-v4')]
    result['federation'] = {'authentication': False, 'matchmaking': False}
    return result


ENROLLMENT_PROBE_TIMEOUT = 1.0


def enrollment_tls_health(root, port, now):
    result = {'status': 'offline', 'method': 'local_tls_verified',
              'checked_at': now, 'tls_verified': False}
    try:
        hostname = read_metadata(root)['domain']
        context = ssl.create_default_context(cafile=str(root / 'enroll-ca.crt'))
    except (OSError, ValueError, TypeError, AttributeError, KeyError):
        return {**result, 'status': 'unknown', 'reason': 'tls_config_unavailable'}
    deadline = time.monotonic() + ENROLLMENT_PROBE_TIMEOUT

    def remaining():
        timeout = deadline - time.monotonic()
        if timeout <= 0:
            raise TimeoutError('Enrollment health deadline')
        return timeout

    try:
        # Pin the local listener, but verify its configured public DNS identity
        # against the dedicated enrollment CA. Never learn trust from the peer.
        with socket.create_connection(('127.0.0.1', port), timeout=remaining()) as raw:
            raw.settimeout(remaining())
            with context.wrap_socket(raw, server_hostname=hostname) as peer:
                result['tls_verified'] = True
                peer.settimeout(remaining())
                peer.sendall((HEALTH_REQUEST + '\n').encode('ascii'))
                reply = bytearray()
                while len(reply) < len(HEALTH_REPLY):
                    peer.settimeout(remaining())
                    chunk = peer.recv(len(HEALTH_REPLY) - len(reply))
                    if not chunk:
                        break
                    reply.extend(chunk)
                if reply != HEALTH_REPLY:
                    return {**result, 'reason': 'invalid_health_reply'}
    except ssl.SSLCertVerificationError:
        return {**result, 'reason': 'tls_verification_failed'}
    except OSError:
        return {**result, 'reason': 'health_reply_failed' if result['tls_verified'] else 'connection_failed'}
    return {**result, 'status': 'online'}


class ServerDirectory:
    def __init__(self, store, runtime_status, enrollment_base="/etc/uzenet", enrollment_port=34568):
        self.store = store
        self.runtime_status = runtime_status
        self.enrollment_root = Path(enrollment_base) / "enrollment"
        self.enrollment_port = int(enrollment_port)
        if not 1 <= self.enrollment_port <= 65535:
            raise ValueError("Invalid enrollment listener port")
        self.lock = threading.Lock()
        self.cached_health = None
        self.cached_at = 0
        with store.connect() as db:
            db.execute("INSERT OR IGNORE INTO site_settings(key,value) VALUES('directory_server_id',?)", (str(uuid.uuid4()),))

    def settings(self):
        with self.store.connect() as db:
            values = dict(db.execute("SELECT key,value FROM site_settings WHERE key LIKE 'directory_%'"))
        return {'server_id': values['directory_server_id'], 'enabled': values.get('directory_enabled') == '1',
                **{k: values.get('directory_'+k, '') for k in ('origin', 'name', 'region')}}

    def configure(self, data, uid, ip):
        if set(data) != {'enabled', 'origin', 'name', 'region'} or type(data['enabled']) is not bool:
            raise ValidationError('Supply enabled, origin, name, and region.')
        origin = origin_url(data['origin'])
        for key, limit in (('name', 80), ('region', 64)):
            value = data[key]
            if not isinstance(value, str) or not value.strip() or len(value) > limit or any(ord(c) < 32 for c in value):
                raise ValidationError('Invalid server name or region.')
        with self.store.connect() as db:
            for key, value in {**data, 'origin': origin, 'enabled': '1' if data['enabled'] else '0'}.items():
                db.execute('INSERT INTO site_settings(key,value) VALUES(?,?) ON CONFLICT(key) DO UPDATE SET value=excluded.value',
                           ('directory_'+key, str(value)))
            self.store._audit(db, 'directory.configured', uid, ip)
        return self.settings()

    def health(self):
        with self.lock:
            if self.cached_health is not None and time.monotonic()-self.cached_at < 5:
                return self.cached_health
            now = int(time.time())
            services = {'api': {'status': 'online', 'method': 'request'},
                        'udp': {'status': 'unknown', 'method': 'not_measured'}}
            for name in ('room', 'radio', 'roms'):
                raw = self.runtime_status(name)
                generated = raw.get('generated_at', 0)
                valid = type(generated) is int and 0 < generated <= now+5
                services[name] = {'status': ('unknown' if not raw.get('available') or not valid else
                    'offline' if raw.get('stale') else 'online'), 'method': 'local_snapshot',
                    'checked_at': generated if valid else None}
            services['enrollment'] = enrollment_tls_health(self.enrollment_root, self.enrollment_port, now)
            for name, port in (('browser', 8765),):
                try:
                    with socket.create_connection(('127.0.0.1', port), timeout=0.2):
                        status = 'online'
                except OSError:
                    status = 'offline'
                services[name] = {'status': status, 'method': 'local_tcp_listener', 'checked_at': now}
            result = {'schema': 1, 'checked_at': now, 'services': services, 'api_up': True,
                      'room_up': services['room']['status'] == 'online', 'tv_up': None,
                      'bridge_up': services['browser']['status'] == 'online'}
            self.cached_health, self.cached_at = result, time.monotonic()
            return result

    def manifest(self):
        settings = self.settings()
        if not settings['enabled']:
            return None
        return {'schema': 1, **{k: settings[k] for k in ('server_id','origin','name','region')},
                'generated_at': int(time.time()), 'services': self.health()['services'],
                'capabilities': ['directory-v1', 'rom-catalog-v1', 'uart-v4'],
                'federation': {'authentication': False, 'matchmaking': False}}

    def add(self, origin, uid, ip):
        origin = origin_url(origin)
        with self.store.connect() as db:
            db.execute('BEGIN IMMEDIATE')
            if db.execute('SELECT COUNT(*) FROM directory_servers').fetchone()[0] >= 32:
                raise ValidationError('Directory limit: 32 servers.')
            db.execute('INSERT OR IGNORE INTO directory_servers(origin) VALUES(?)', (origin,))
            self.store._audit(db, 'directory.added', uid, ip, origin)

    def remove(self, origin, uid, ip):
        AdminMessages(self.store).withdraw('directory:'+origin_url(origin))
        with self.store.connect() as db:
            db.execute('DELETE FROM directory_servers WHERE origin=?', (origin_url(origin),))
            self.store._audit(db, 'directory.removed', uid, ip, origin)

    def listing(self, admin=False):
        now = int(time.time())
        result = []
        own = self.manifest()
        if own:
            result.append({'origin': own['origin'], 'manifest': own, 'checked_at': now,
                           'succeeded_at': now, 'observation': 'local', 'error': None})
        with self.store.connect() as db:
            rows = db.execute('SELECT * FROM directory_servers ORDER BY origin').fetchall()
        for row in rows:
            if not admin and own and row['origin'] == own['origin']:
                continue
            if not admin and row['manifest'] is None:
                continue
            item = dict(row)
            item['manifest'] = json.loads(row['manifest']) if row['manifest'] else None
            item['observation'] = ('unknown' if not row['checked_at'] or now-row['checked_at'] > 180 else
                                   'unreachable' if row['error'] else 'reachable')
            if item['manifest'] and (item['observation'] != 'reachable'):
                item['manifest']['services'] = {n: {'status': 'unknown'} for n in SERVICES}
            result.append(item)
        return {'schema': 1, 'servers': result}

    def poll(self, fetch=fetch_manifest):
        with self.store.connect() as db:
            rows = db.execute('SELECT origin,server_id FROM directory_servers').fetchall()
        inbox = AdminMessages(self.store)
        for row in rows:
            now = int(time.time())
            try:
                value = fetch(row['origin'])
                if value is None:
                    inbox.withdraw("directory:"+row["origin"])
                    with self.store.connect() as db:
                        db.execute("UPDATE directory_servers SET manifest=NULL,checked_at=?,error='Not publishing' WHERE origin=?", (now,row['origin']))
                    continue
                value = clean_manifest(value, row['origin'])
                if row['server_id'] and value['server_id'] != row['server_id']:
                    raise ValueError('Identity changed')
                with self.store.connect() as db:
                    db.execute('UPDATE directory_servers SET server_id=?,manifest=?,checked_at=?,succeeded_at=?,error=NULL WHERE origin=?',
                               (value['server_id'],json.dumps(value),now,now,row['origin']))
                inbox.withdraw("directory:"+row["origin"])
            except (OSError, ValueError, KeyError, TypeError, AttributeError, ValidationError, http.client.HTTPException):
                inbox.post("directory:"+row["origin"], "Server directory check failed", row["origin"]+" could not be verified. It may be unreachable, have invalid metadata, or have changed identity. Review Server directory before removing or re-adding it.")
                with self.store.connect() as db:
                    db.execute("UPDATE directory_servers SET checked_at=?,error='Check failed; unreachable, invalid, or changed identity' WHERE origin=?", (now,row['origin']))


if __name__ == '__main__':
    from app import UzeNetApplication
    UzeNetApplication().directory.poll()

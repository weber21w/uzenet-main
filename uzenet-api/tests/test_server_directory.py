#!/usr/bin/env python3
"""Discovery privacy, authorization, status freshness, and remote identity checks."""
import json
import tempfile
import time
import uuid
from pathlib import Path
from unittest.mock import patch
from test_admin_invites import UzeNetApplication, request, session
from server_directory import ServerDirectory, origin_url, public_addresses, ValidationError


def main():
    with tempfile.TemporaryDirectory() as temp:
        app = UzeNetApplication({
            'UZENET_ROM_DIR': str(Path(temp)/'roms'),
            'UZENET_DB_PATH': str(Path(temp)/'accounts.db'),
            'UZENET_DEVICE_PEPPER': 'directory-test-pepper-at-least-32-characters',
            'UZENET_SESSION_SECRET': 'directory-test-session-at-least-32-characters',
            'UZENET_COOKIE_SECURE': '0', 'UZENET_SCRYPT_N': '1024',
            'UZENET_CERT_DOWNLOAD_DIR': str(Path(temp)/'downloads'),
            'UZENET_ENROLLMENT_BASE': str(Path(temp)/'configured-trust'), 'UZENET_ENROLL_PORT': '23456'})
        uid,_ = app.store.register('DirAdmin', 'password-for-testing-123', None)
        ordinary,_ = app.store.register('DirectoryUser', 'password-for-testing-456', None)
        with app.store.connect() as db:
            db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?, 'admin.access', ?)", (uid,int(time.time())))
        cookie,csrf = session(app,uid)
        other,_ = session(app,ordinary)
        assert request(app,'GET','/api/server-info')[0] == 404
        assert request(app,'GET','/api/admin/directory',cookie=other)[0] == 403
        config = dict(enabled=True, origin='https://example.org', name='Example', region='Test')
        assert request(app,'PUT','/api/admin/directory',config,cookie,'bad')[0] == 401
        status,body = request(app,'PUT','/api/admin/directory',config,cookie,csrf)
        assert status == 200, body
        identity = body['settings']['server_id']
        assert ServerDirectory(app.store, lambda _: {}).settings()['server_id'] == identity
        assert request(app,'PUT','/api/admin/directory',{**config,'origin':'https://['},cookie,csrf)[0] == 400
        d = app.directory
        assert d.enrollment_root == Path(temp)/"configured-trust"/"enrollment" and d.enrollment_port == 23456
        d.cached_at = 0
        now = int(time.time())
        d.runtime_status = lambda service: {'available':service!='roms', 'stale':service=='radio', 'generated_at':now}
        with patch('server_directory.socket.create_connection', side_effect=OSError):
            health = d.health()['services']
        assert health['room']['status'] == 'online'
        assert health['radio']['status'] == 'offline'
        assert health['roms']['status'] == 'unknown'
        assert health['browser']['status'] == 'offline'
        assert health['udp']['status'] == 'unknown'
        manifest = d.manifest()
        assert 'clients' not in json.dumps(manifest) and not manifest['federation']['authentication']
        remote = 'https://remote.example.org'
        assert request(app,'POST','/api/admin/directory',{'origin':remote},cookie,csrf)[0] == 200
        assert len(d.listing()['servers']) == 1
        remote_manifest = {**manifest,'origin':remote,'server_id':str(uuid.uuid4()),'private_clients':['must-not-leak']}
        d.poll(lambda _: remote_manifest)
        listing = d.listing()
        assert len(listing['servers']) == 2 and 'must-not-leak' not in json.dumps(listing)
        assert listing['servers'][1]['observation'] == 'reachable'
        d.poll(lambda _: {**remote_manifest,'server_id':str(uuid.uuid4())})
        item = d.listing()['servers'][1]
        assert item['observation'] == 'unreachable' and item['manifest']['services']['room']['status'] == 'unknown'
        assert item['manifest']['server_id'] == remote_manifest['server_id']
        d.poll(lambda _: remote_manifest)
        with app.store.connect() as db:
            db.execute('UPDATE directory_servers SET checked_at=?',(now-181,))
        assert d.listing()['servers'][1]['observation'] == 'unknown'
        d.poll(lambda _: None)
        assert len(d.listing()['servers']) == 1
        assert len(d.listing(admin=True)['servers']) == 2
        assert request(app,'DELETE','/api/admin/directory',{'origin':remote},cookie,csrf)[0] == 200
        d.configure({**config,'enabled':False},uid,'127.0.0.1')
        assert request(app,'GET','/api/server-info')[0] == 404
    for value in ('http://example.org','https://example.org:443','https://user@example.org','https://example.org/path','https://['):
        try: origin_url(value)
        except ValidationError: pass
        else: raise AssertionError(value)
    for addresses in (['127.0.0.1'], ['8.8.8.8','10.0.0.1'], ['::1'], ['169.254.169.254']):
        with patch('server_directory.socket.getaddrinfo', return_value=[(None,None,None,None,(ip,443)) for ip in addresses]):
            try: public_addresses('example.org')
            except ValidationError: pass
            else: raise AssertionError(addresses)
    print('PASS: directory authorization, privacy, health, opt-out, identity pinning, stale checks, and private-address rejection')

if __name__ == '__main__':
    main()


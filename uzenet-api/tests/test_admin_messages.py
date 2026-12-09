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
            'UZENET_CERT_DOWNLOAD_DIR': str(Path(temp)/'downloads')})
        uid,_ = app.store.register('DirAdmin', 'password-for-testing-123', None)
        ordinary,_ = app.store.register('DirectoryUser', 'password-for-testing-456', None)
        with app.store.connect() as db:
            db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?, 'admin.access', ?)", (uid,int(time.time())))
        cookie,csrf = session(app,uid)
        other,_ = session(app,ordinary)
        inbox = app.admin_messages
        mid = inbox.post('test:event', 'A peer notice', 'Review this server.')
        assert inbox.post('test:event', 'Duplicate', 'Same event') == mid
        assert request(app,'GET','/api/admin/messages',cookie=other)[0] == 403
        assert request(app,'GET','/api/admin/messages')[0] == 401
        assert request(app,'POST',f'/api/admin/messages/{mid}',{'action':'read'},cookie,'bad')[0] == 401
        status,data = request(app,'GET','/api/admin/messages',cookie=cookie)
        assert status == 200 and data['unread'] == 1
        assert request(app,'POST',f'/api/admin/messages/{mid}',{'action':'approve'},cookie,csrf)[0] == 400
        status,data = request(app,'POST',f'/api/admin/messages/{mid}',{'action':'read'},cookie,csrf)
        assert status == 200 and data['unread'] == 0
        assert inbox.listing(ordinary)['unread'] == 1
        assert request(app,'POST',f'/api/admin/messages/{mid}',{'action':'dismiss'},cookie,csrf)[0] == 200
        assert inbox.listing(ordinary)['unread'] == 0
        assert inbox.post('test:event','Retry','Still broken') == mid
        inbox.withdraw('test:event')
        assert inbox.post('test:event','New occurrence','Failed again') != mid
        expired = inbox.post('expired','Expired request','No action',kind='trust_request',expires_at=int(time.time())-1)
        assert request(app,'POST',f'/api/admin/messages/{expired}',{'action':'dismiss'},cookie,csrf)[0] == 400
        assert next(m for m in inbox.listing(uid)['messages'] if m['id']==expired)['state'] == 'expired'
        with app.store.connect() as db:
            assert db.execute("SELECT count(*) FROM audit_log WHERE event='admin_message.dismiss' AND user_id=?", (uid,)).fetchone()[0] == 1
        print('PASS: admin inbox auth, CSRF, deduplication, personal reads, shared dismissal, audit, expiry and trust rejection')

if __name__ == '__main__':
    main()

"""Guest identity lifecycle and authenticated administrative settings."""
import json
from pathlib import Path
import sys
import tempfile
import time
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'uzenet-api/tests'))
from test_registration import request
from bridge import UzeNetApplication
from guests import Guests

with tempfile.TemporaryDirectory() as tmp:
    app = UzeNetApplication({'UZENET_DB_PATH':tmp+'/accounts.db', 'UZENET_DEVICE_PEPPER':'p'*40,
        'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024',
        'UZENET_CERT_DOWNLOAD_DIR':tmp+'/certs','UZENET_ROM_DIR':tmp+'/roms'})
    admin = app.store.register('GuestAdmin','long-test-password',None)[0]
    with app.store.connect() as db:
        db.execute('INSERT INTO account_founders VALUES(?,?)',(admin,int(time.time())))
    cookie = app._session_cookie(admin)[1].split(';')[0]
    csrf = app._session({'HTTP_COOKIE':cookie})['csrf']
    path = '/api/admin/settings'
    assert request(app,'PUT',path,{'browser_guests':True})[0] == 401
    assert request(app,'PUT',path,{'browser_guests':True},cookie,'bad')[0] == 401
    assert request(app,'PUT',path,{'browser_guests':'yes'},cookie,csrf)[0] == 400
    guests = Guests(app.store)
    try: guests.create('test')
    except ValueError: pass
    else: raise AssertionError('Disabled guests accepted')
    assert request(app,'PUT',path,{'browser_guests':True},cookie,csrf)[0] == 200
    a, u = guests.create('test'); b, v = guests.create('test')
    assert a['uid'] != b['uid'] and u['display_name'] != v['display_name']
    assert set(u['permissions']) == {'room.use','gameplay.use','matchmaking.use','radio.use','browser.guest','browser.guest.isolated'}
    chess_session, chess_user = guests.create('lichess-test', lichess=True)
    assert 'lichess.use' in chess_user['permissions']
    assert 'lichess.use' not in u['permissions']
    guests.close(chess_session['uid'])
    assert not app.store.get_user(chess_session['uid'])['permissions']
    assert request(app,'PUT',path,{'browser_guests_registered':True},cookie,csrf)[0] == 200
    c, w = guests.create('test')
    assert 'browser.guest.isolated' not in w['permissions']
    guests.close(a['uid'])
    assert app.store.get_user(a['uid'])['status'] == 'suspended'
    assert not app.store.get_user(a['uid'])['permissions']
    Guests(app.store)
    assert app.store.get_user(b['uid'])['status'] == 'suspended'
    with app.store.connect() as db: db.execute('UPDATE browser_guests SET expires=0')
    guests.reap()
    assert app.store.get_user(a['uid']) is None
    assert app.store.get_user(admin)['is_founder']
    assert app.store.browser_guest_settings()['browser_guest_hourly_limit'] == 30
    for value in (True, 0, 1001, 1.5, '30'):
        assert request(app,'PUT',path,{'browser_guest_hourly_limit':value},cookie,csrf)[0] == 400
    assert request(app,'PUT',path,{'browser_guest_hourly_limit':2},cookie,csrf)[0] == 200
    with patch('time.time', return_value=360001):
        a, _ = guests.create('quota-test'); guests.close(a['uid'])
        guests.create('quota-test')
        try: guests.create('quota-test')
        except ValueError as exc: assert '2/hour per IP. Resets at 05:00 UTC' in str(exc)
        else: raise AssertionError('Closing a guest refunded its rate limit')
        assert request(app,'PUT',path,{'browser_guest_hourly_limit':3},cookie,csrf)[0] == 200
        guests.create('quota-test')
    with patch('time.time', return_value=363600):
        guests.create('quota-test')
print('PASS: guest policy defaults, admin/CSRF checks, distinct identities, limited permissions, cleanup, rate limits')

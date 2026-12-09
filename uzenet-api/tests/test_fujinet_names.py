import tempfile
from pathlib import Path
from test_registration import UzeNetApplication, json_request


def main():
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)
        app = UzeNetApplication({
            'UZENET_DB_PATH': str(root / 'accounts.db'),
            'UZENET_DEVICE_PEPPER': 'test-only-pepper-' * 3,
            'UZENET_SESSION_SECRET': 'test-only-session-' * 3,
            'UZENET_ROM_DIR': str(root / 'roms'),
            'UZENET_ROM_UPDATER_DIR': str(root / 'updater'),
            'UZENET_CERT_DOWNLOAD_DIR': str(root / 'certs'),
        })
        with app.store.connect() as db:
            for uid in (101, 102):
                db.execute("INSERT INTO users(id,display_name,password_hash,created_at,updated_at) VALUES(?,?,?,0,0)",
                           (uid, 'Player' + str(uid), 'unused'))
        _, cookie = app._session_cookie(101)
        cookie = cookie.split(';', 1)[0]
        _, _, me = json_request(app, 'GET', '/api/me', cookie=cookie)
        csrf = me['csrf_token']
        names = dict(display_name_10='Player101', display_name_7='Player1', display_name_4='PLY1')
        assert app.store.get_user(101)['fujinet_name'] == ''
        for name, expected in [('AtariFan', 200), ('UZE_1234', 400), ('TooLong99', 400), ('bad name', 400)]:
            status, _, data = json_request(app, 'PUT', '/api/account/names',
                                          dict(names, fujinet_name=name), cookie=cookie, csrf=csrf)
            assert status == expected, (status, data)
        assert app.store.get_user(101)['fujinet_name'] == 'AtariFan'
        status, _, data = json_request(app, 'PUT', '/api/account/names', names, cookie=cookie, csrf=csrf)
        assert status == 200 and data['fujinet_name'] == 'AtariFan'
        _, other_cookie = app._session_cookie(102)
        other_cookie = other_cookie.split(';', 1)[0]
        _, _, me = json_request(app, 'GET', '/api/me', cookie=other_cookie)
        other_csrf = me['csrf_token']
        status, _, data = json_request(app, 'PUT', '/api/account/names', dict(names, fujinet_name='atarifan'),
                                      cookie=other_cookie, csrf=other_csrf)
        assert status == 400, data
        status, _, data = json_request(app, 'PUT', '/api/account/names', dict(names, fujinet_name=''), cookie=cookie, csrf=csrf)
        assert status == 200 and app.store.get_user(101)['fujinet_name'] == ''
        print('PASS: FujiNet account default, override, validation, uniqueness, legacy requests and reset')


if __name__ == '__main__':
    main()

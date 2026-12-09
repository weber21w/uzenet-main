from test_admin_invites import request, session, UzeNetApplication
from pathlib import Path
import tempfile

with tempfile.TemporaryDirectory() as tmp:
    root=Path(tmp)
    app=UzeNetApplication({"UZENET_DB_PATH":str(root/"accounts.db"),
        "UZENET_CERT_DOWNLOAD_DIR":str(root/"certs"),
        "UZENET_ROM_DIR":str(root/"roms"),
        "UZENET_PREFERENCES_ROOT":str(root/"preferences"),
        "UZENET_DEVICE_PEPPER":"timezone-test-pepper-at-least-32-characters",
        "UZENET_SESSION_SECRET":"timezone-test-secret-at-least-32-characters",
        "UZENET_COOKIE_SECURE":"0","UZENET_SCRYPT_N":"1024"})
    a,_=app.store.register("ClockOne","test-password-12345",None)
    b,_=app.store.register("ClockTwo","test-password-12345",None)
    cookie,csrf=session(app,a); other,_=session(app,b)
    url='/api/account/timezone'
    assert request(app,'GET',url)[0]==401
    assert request(app,'GET',url,cookie=cookie)[1]['timezone']=='UTC'
    assert request(app,'PUT',url,{'timezone':'America/Chicago'},cookie,'wrong')[0]==401
    for bad in ('../etc/passwd','Invalid/Zone','',None,42):
        assert request(app,'PUT',url,{'timezone':bad},cookie,csrf)[0]==400
    assert request(app,'PUT',url,{'timezone':'UTC','user_id':b},cookie,csrf)[0]==400
    app.timezones.preferences.set(a,'radio.volume','80')
    assert request(app,'PUT',url,{'timezone':'America/Chicago'},cookie,csrf)[0]==200
    assert app.timezones.preferences.get(a,'radio.volume')=='80'
    assert request(app,'GET',url,cookie=cookie)[1]['timezone']=='America/Chicago'
    assert request(app,'GET',url,cookie=other)[1]['timezone']=='UTC'
    from account_timezone import AccountTimezones
    assert AccountTimezones(root/'preferences').get(a)=='America/Chicago'
    with app.store.connect() as db:db.execute("UPDATE users SET status='suspended' WHERE id=?",(a,))
    assert request(app,'PUT',url,{'timezone':'UTC'},cookie,csrf)[0] in (401,403)
print('PASS: timezone default, persistence, isolation, validation, CSRF, suspension and unrelated preferences')

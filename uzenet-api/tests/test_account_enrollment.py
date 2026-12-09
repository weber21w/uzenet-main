from test_admin_invites import request, session, UzeNetApplication
from pathlib import Path
import tempfile, time
with tempfile.TemporaryDirectory() as tmp:
    app=UzeNetApplication({"UZENET_ROM_DIR":str(Path(tmp)/"roms"),"UZENET_DB_PATH":str(Path(tmp)/"accounts.db"),"UZENET_DEVICE_PEPPER":"enrollment-test-pepper-at-least-32-characters","UZENET_SESSION_SECRET":"enrollment-test-session-at-least-32-characters","UZENET_COOKIE_SECURE":"0","UZENET_SCRYPT_N":"1024","UZENET_CERT_DOWNLOAD_DIR":str(Path(tmp)/"certs")})
    uid,_=app.store.register("Ordinary","test-password-12345",None)
    other,_=app.store.register("OtherUser","test-password-12345",None)
    cookie,csrf=session(app,uid); oc,ot=session(app,other)
    path="/api/account/enrollment-invites"
    assert request(app,"POST",path,{})[0]==401
    assert request(app,"POST",path,{},cookie,"wrong")[0]==401
    assert request(app,"POST",path,{"user_id":other},cookie,csrf)[0]==400
    status,result=request(app,"POST",path,{},cookie,csrf);assert status==201,result
    code=result["invite_code"]; assert code.startswith("UZEN-") and len(code)==24
    assert 86390<=result["expires_at"]-time.time()<=86400
    status,own=request(app,"GET",path,cookie=cookie);assert status==200 and len(own["invites"])==1
    iid=own["invites"][0]["id"];assert code not in str(own) and "token_hash" not in str(own)
    row=app.store.list_invites(user_id=uid)[0];assert row["user_id"]==uid and row["purpose"]=="device"
    assert request(app,"GET",path,cookie=oc)[1]=={"invites":[]}
    assert request(app,"DELETE",path,{"id":iid},oc,ot)[0]==409
    assert request(app,"DELETE",path,{"id":iid},cookie,"wrong")[0]==401
    assert request(app,"POST",path,{},cookie,csrf)[0]==409
    assert request(app,"DELETE",path,{"id":iid},cookie,csrf)[0]==200
    status,new=request(app,"POST",path,{},cookie,csrf);assert status==201 and new["invite_code"]!=code
    with app.store.connect() as db:db.execute("UPDATE users SET status='suspended' WHERE id=?",(uid,))
    assert request(app,"POST",path,{},cookie,csrf)[0] in (401,403)
print("PASS: non-admin self enrollment, CSRF, ownership, expiry, pending limits, cancellation, regeneration, suspension")

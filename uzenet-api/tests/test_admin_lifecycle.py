#!/usr/bin/env python3
from __future__ import annotations

import io
import json
from pathlib import Path
import sys
import tempfile
import time
from urllib.parse import urlparse

PROJECT=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(PROJECT))

from app import UzeNetApplication
from enrollment_ca import create
from runtime_ca import create as create_runtime


def request(app, method, target, body=None, cookie="", csrf=""):
    parsed=urlparse(target); encoded=json.dumps(body).encode() if body is not None else b""
    environ={"REQUEST_METHOD":method,"PATH_INFO":parsed.path,"QUERY_STRING":parsed.query,
             "REMOTE_ADDR":"198.51.100.70","CONTENT_TYPE":"application/json" if body is not None else "",
             "CONTENT_LENGTH":str(len(encoded)),"HTTP_COOKIE":cookie,"HTTP_X_CSRF_TOKEN":csrf,
             "wsgi.input":io.BytesIO(encoded)}
    captured={}
    def start_response(status,headers): captured.update(status=status,headers=headers)
    payload=b"".join(app(environ,start_response)); return int(captured["status"].split()[0]),json.loads(payload or b"{}")


def session(app,uid):
    cookie=app._session_cookie(uid)[1].split(";",1)[0]
    status,me=request(app,"GET","/api/me",cookie=cookie); assert status==200
    return cookie,me["csrf_token"]


def main():
    with tempfile.TemporaryDirectory(prefix="uzenet-admin-life-") as temp:
        root=Path(temp); create_runtime(root/"runtime","localhost",ca_days=5000,server_days=825); create(root/"enrollment","localhost",ca_days=5000,server_days=825,runtime_ca=root/"runtime"/"runtime-ca.crt")
        app=UzeNetApplication({
            "UZENET_DB_PATH":str(root/"accounts.db"),
            "UZENET_DEVICE_PEPPER":"admin-life-pepper-with-at-least-32-characters",
            "UZENET_SESSION_SECRET":"admin-life-session-with-at-least-32-characters",
            "UZENET_COOKIE_SECURE":"0","UZENET_SCRYPT_N":"1024",
            "UZENET_ROM_DIR": str(root / "roms"),
            "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
            "UZENET_CERT_DOWNLOAD_DIR":str(root/"cert-downloads"),
            "UZENET_ENROLLMENT_BASE":str(root),
        })
        admin,_=app.store.register("LifeAdmin","administrator-password-123",None)
        user,_=app.store.register("LifeUser","ordinary-password-123",None)
        with app.store.connect() as db:
            db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",(admin,"admin.access",int(time.time())))
            now=int(time.time())
            for idx,(label,expiry) in enumerate((("Due",now+30*86400),("Good",now+500*86400),("Expired",now-1)),1):
                cur=db.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",(user,label,f"{idx:064x}",f"{idx:04d}",now))
                db.execute("INSERT INTO device_certificates(device_code_id,pubkey_sha256,certificate_serial,not_before_at,not_after_at,created_at) VALUES(?,?,?,?,?,?)",(int(cur.lastrowid),bytes([idx])*32,f"{idx:02X}",now-1,expiry,now))
        admin_cookie,_=session(app,admin); user_cookie,_=session(app,user)
        status,_=request(app,"GET","/api/admin/lifecycle",cookie=user_cookie); assert status==403
        status,life=request(app,"GET","/api/admin/lifecycle",cookie=admin_cookie); assert status==200
        assert life["state"]=="healthy" and life["phase"]=="normal"
        assert life["current"]["ca_key_present"] and life["current"]["can_renew_leaf"]
        assert life["client_certificates"]["total"]==3
        assert life["client_certificates"]["renew_now"]==1 and life["client_certificates"]["expired"]==1
        assert "enroll-ca.key" not in json.dumps(life)

        (root/"enrollment"/"enroll-ca.key").unlink()
        status,degraded=request(app,"GET","/api/admin/lifecycle",cookie=admin_cookie); assert status==200
        assert degraded["state"]=="degraded" and not degraded["current"]["can_renew_leaf"]
        assert any("private key is missing" in item for item in degraded["warnings"])
    print("PASS: admin enrollment/client-certificate lifecycle snapshot and lost-key warning")

if __name__=="__main__": main()

#!/usr/bin/env python3
from __future__ import annotations

import io
import json
from pathlib import Path
import sqlite3
import sys
import tempfile
from urllib.parse import urlparse

PROJECT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(PROJECT))

from app import UzeNetApplication  # noqa: E402


def request(app, method, target, body=None, cookie="", csrf=""):
    parsed=urlparse(target); encoded=json.dumps(body).encode() if body is not None else b""
    environ={"REQUEST_METHOD":method,"PATH_INFO":parsed.path,"QUERY_STRING":parsed.query,
             "REMOTE_ADDR":"198.51.100.44","CONTENT_TYPE":"application/json" if body is not None else "",
             "CONTENT_LENGTH":str(len(encoded)),"HTTP_COOKIE":cookie,"HTTP_X_CSRF_TOKEN":csrf,
             "wsgi.input":io.BytesIO(encoded)}
    captured={}
    def start_response(status, headers): captured.update(status=status,headers=headers)
    payload=b"".join(app(environ,start_response)); return int(captured["status"].split()[0]),json.loads(payload or b"{}")


def session(app, uid):
    cookie=app._session_cookie(uid)[1].split(";",1)[0]
    status,me=request(app,"GET","/api/me",cookie=cookie); assert status==200
    return cookie,me["csrf_token"]


def main():
    with tempfile.TemporaryDirectory(prefix="uzenet-admin-invite-") as temp:
        root=Path(temp)
        app=UzeNetApplication({
            "UZENET_DB_PATH":str(root/"accounts.db"),
            "UZENET_DEVICE_PEPPER":"admin-invite-pepper-with-at-least-32-characters",
            "UZENET_SESSION_SECRET":"admin-invite-session-with-at-least-32-characters",
            "UZENET_COOKIE_SECURE":"0","UZENET_SCRYPT_N":"1024",
            "UZENET_ROM_DIR": str(root / "roms"),
            "UZENET_ROM_UPDATER_DIR": str(root / "rom-updater"),
            "UZENET_CERT_DOWNLOAD_DIR":str(root/"cert-downloads"),
        })
        admin_id,_=app.store.register("InviteAdmin","administrator-password-123",None)
        user_id,_=app.store.register("Ordinary","ordinary-password-123",None)
        with app.store.connect() as db:
            db.execute("INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,strftime('%s','now'))",(admin_id,"admin.access"))
        admin_cookie,admin_csrf=session(app,admin_id); user_cookie,user_csrf=session(app,user_id)

        status,_=request(app,"GET","/api/admin/invites",cookie=user_cookie); assert status==403
        status,_=request(app,"POST","/api/admin/invites",{"display_name":"ForumUser","days":7},user_cookie,user_csrf); assert status==403
        status,_=request(app,"POST","/api/admin/invites",{"display_name":"ForumUser","days":7},admin_cookie,"bad"); assert status==401

        status,result=request(app,"POST","/api/admin/invites",{"display_name":"ForumUser","days":7,"note":"forum PM #42"},admin_cookie,admin_csrf)
        assert status==201
        code=result["invite_code"]; invite=result["invite"]
        assert code.startswith("UZEN-") and len(code)==24
        assert invite["state"]=="new" and invite["note"]=="forum PM #42"

        status,listing=request(app,"GET","/api/admin/invites",cookie=admin_cookie); assert status==200
        item=next(row for row in listing["invites"] if row["id"]==invite["id"])
        assert item["display_name"]=="ForumUser" and "invite_code" not in item and "token_hash" not in item
        assert code not in json.dumps(listing)

        status,_=request(app,"POST","/api/admin/invites",{"display_name":"ForumUser","days":7},admin_cookie,admin_csrf)
        assert status==409
        status,_=request(app,"POST","/api/admin/invites",{"display_name":"OtherUser","days":0},admin_cookie,admin_csrf)
        assert status==400

        status,result=request(app,"DELETE",f"/api/admin/invites/{invite['id']}",cookie=admin_cookie,csrf=admin_csrf)
        assert status==200 and result["ok"]
        status,_=request(app,"DELETE",f"/api/admin/invites/{invite['id']}",cookie=admin_cookie,csrf=admin_csrf)
        assert status==409

        # Existing active accounts can receive a DEVICE invitation through the same admin API.
        status,device_result=request(app,"POST","/api/admin/invites",{"user_id":user_id,"days":7,"note":"replacement console"},admin_cookie,admin_csrf)
        assert status==201 and device_result["invite"]["purpose"]=="device"
        assert device_result["invite"]["user_id"]==user_id and device_result["invite"]["display_name"]=="Ordinary"
        status,device_listing=request(app,"GET","/api/admin/invites",cookie=admin_cookie); assert status==200
        listed_device=next(row for row in device_listing["invites"] if row["id"]==device_result["invite"]["id"])
        assert listed_device["purpose"]=="device" and listed_device["user_id"]==user_id

        # A replacement/renewal invite targets one established certificate device.
        with app.store.connect() as db:
            now=int(__import__("time").time())
            cur=db.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                           (user_id,"Main Uzebox",app.store.device_digest("13572468"),"2468",now))
            old_device_id=int(cur.lastrowid)
            db.execute("INSERT INTO device_certificates(device_code_id,pubkey_sha256,created_at) VALUES(?,?,?)",
                       (old_device_id,b"R"*32,now))
        status,replacement=request(app,"POST","/api/admin/invites",
            {"user_id":user_id,"replace_device_id":old_device_id,"days":7,"note":"renew main console"},
            admin_cookie,admin_csrf)
        assert status==201 and replacement["invite"]["purpose"]=="device"
        assert replacement["invite"]["replaces_device_code_id"]==old_device_id
        status,_=request(app,"POST","/api/admin/invites",
            {"user_id":user_id,"replace_device_id":old_device_id,"days":7},admin_cookie,admin_csrf)
        assert status==409
        status,users=request(app,"GET","/api/admin/users",cookie=admin_cookie); assert status==200
        ordinary=next(row for row in users["users"] if row["id"]==user_id)
        old_view=next(row for row in ordinary["devices"] if row["id"]==old_device_id)
        assert old_view["ssl_associated"] and old_view["replacement_pending"]

        with sqlite3.connect(root/"accounts.db") as db:
            row=db.execute("SELECT state FROM account_invites WHERE id=?",(invite["id"],)).fetchone(); assert row[0]=="revoked"
            audit=db.execute("SELECT user_id,remote_ip,detail FROM audit_log WHERE event='account.invite_revoked' ORDER BY id DESC LIMIT 1").fetchone()
            assert audit[0]==admin_id and audit[1]=="198.51.100.44" and f"invite={invite['id']}" in audit[2]

    print("PASS: admin one-time invite issue/list/revoke workflow and actor audit")

if __name__=="__main__": main()

"""Console signup and login over real verified TLS, with fake email delivery."""
import importlib.util
import json
import os
from pathlib import Path
import ssl
import sqlite3
import sys
import tempfile
import threading
from unittest.mock import patch

sys.path[:0] = [str(Path(__file__).resolve().parents[1]), str(Path(__file__).resolve().parent)]
from account_store import AccountStore, AuthenticationError, ValidationError
from console_accounts import ConsoleAccounts
import signup_terms
from enroll_protocol import unpack_response
from esp_cert import esp_certificate_metadata
from signup_email import SignupEmail, token_digest
from app import UzeNetApplication
from test_registration import json_request
from test_device_pairing import tls_request
from test_enrollment_ca_overlap_e2e import create, create_runtime, PEPPER


def request(action, *fields):
    return "UZACCOUNT2 " + action + " " + " ".join(s.encode("ascii").hex() for s in fields)


def session(data, status=6):
    assert data[:6] == b"UZE2\x02" + bytes([status]), data
    assert data[6] == 8 and int.from_bytes(data[8:10], "little") == 43
    return data[18+data[7]:].decode(), data[18:18+data[7]].decode()


def run(root):
    # Upgrade an existing invitation table without losing its pending entries.
    legacy_path = root / "legacy.db"
    old_schema = (Path(__file__).parents[1] / "schema.sql").read_text().replace(
        "\tdevice_label TEXT NOT NULL DEFAULT '',\n", "")
    with sqlite3.connect(legacy_path) as db:
        db.executescript(old_schema)
    legacy = AccountStore(str(legacy_path), PEPPER, scrypt_n=1024)
    old_invite, old_code = legacy.create_invite("LegacyPlayer", expires_seconds=3600)
    legacy.initialize()
    with legacy.connect() as db:
        row = db.execute("SELECT * FROM account_invites WHERE id=?", (old_invite["id"],)).fetchone()
        assert row["token_hash"] == legacy.invite_digest(old_code) and row["device_label"] == ""
    env = {"UZENET_DEVICE_PEPPER": PEPPER, "UZENET_SCRYPT_N": "1024",
           "UZENET_DB_PATH": str(root / "accounts.db"), "UZENET_CONSOLE_SIGNUP": "1",
           "UZENET_REGISTRATION_MODE": "open", "UZENET_EMAIL_PROVIDER": "resend",
           "UZENET_RESEND_API_KEY": "fake-test-key", "UZENET_EMAIL_FROM": "signup@example.com",
           "UZENET_PUBLIC_URL": "https://example.com"}
    store = AccountStore(env["UZENET_DB_PATH"], PEPPER, scrypt_n=1024)
    store.initialize()
    runtime, tls = root / "runtime", root / "tls"
    create_runtime(runtime, "localhost", ca_days=30, server_days=30)
    create(tls, "localhost", days=30, runtime_ca=runtime / "runtime-ca.crt")
    spec = importlib.util.spec_from_file_location("console_enroll_test", Path(__file__).parents[1] / "uzenet-enroll-server.py")
    with patch.dict(os.environ, env):
        server_module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(server_module)
        server_module.STORE = store
        bundles = root / "bundles"; bundles.mkdir()
        server_module.FACTORY = server_module.CredentialFactory(bundles)
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(tls / "enroll-server.crt", tls / "enroll-server.key")
        server = server_module.TLSServer(("127.0.0.1", 0), server_module.Handler, context)
        worker = threading.Thread(target=server.serve_forever, daemon=True); worker.start()
        delivered = []
        def mail(_self, email, code):
            delivered.append((email, code))
        def send(line):
            return tls_request(server.server_address[1], tls / "enroll-ca.crt", line)
        try:
            with patch.object(SignupEmail, "send_console_code", mail):
                # Closed and invitation-only policies cannot be bypassed.
                for mode in ("closed", "invite"):
                    with patch.dict(os.environ, {"UZENET_REGISTRATION_MODE": mode}):
                        assert send(request("EMAIL", "new@example.com"))[5] == 9
                with patch.dict(os.environ, {"UZENET_CONSOLE_SIGNUP": "0"}):
                    assert send(request("EMAIL", "new@example.com"))[5] == 9
                token, _ = session(send(request("EMAIL", "New@Example.com")), 8)
                assert delivered[-1][0] == "new@example.com"
                code = delivered[-1][1]
                with store.connect() as db:
                    assert db.execute("SELECT COUNT(*) FROM users").fetchone()[0] == 0
                    row = db.execute("SELECT * FROM console_signup").fetchone()
                    assert code not in str(tuple(row)) and token not in str(tuple(row))
                wrong = "00000000" if code != "00000000" else "11111111"
                assert send(request("SIGNUP", token, wrong, "ConsoleUser", "Strong test password!"))[5] == 9
                # A correct code still needs the service agreement first.
                refused = send(request("SIGNUP", token, code, "ConsoleUser", "Strong test password!"))
                assert refused[5] == 9 and b"agree" in refused, refused
                approved = send(request("SIGNUP", token, code, "ConsoleUser", "Strong test password!") + " AGREE:" + signup_terms.VERSION)
                pair, recovery = session(approved)
                assert recovery
                uid = store.authenticate("ConsoleUser", "Strong test password!", "127.0.0.1")
                with store.connect() as db:
                    user = db.execute("SELECT * FROM users WHERE id=?", (uid,)).fetchone()
                    assert user["email"] == "new@example.com" and user["email_verified_at"]
                    assert db.execute("SELECT COUNT(*) FROM console_signup").fetchone()[0] == 0
                # Registration is one-time; no second account or recovery reset.
                assert send(request("SIGNUP", token, code, "AnotherName", "Strong test password!"))[5] == 9
                named, _ = session(send(request("NAME", pair, "Living Room Uzebox")))
                assert named == pair
                assert send(request("NAME", "x" * 43, "Stolen device"))[5] == 9
                for label in (" ", "x" * 41, "bad\nname"):
                    assert send(request("NAME", pair, label))[5] == 9
                credential = send("UZPAIR2 " + pair)
                result = unpack_response(credential)
                assert result["status"] == 0 and result["display_name"] == "ConsoleUser"
                assert result["certificate"].startswith(b"UZP2")
                devices = store.list_device_codes(uid)
                assert len(devices) == 1 and devices[0]["label"] == "Living Room Uzebox"
                assert devices[0]["ssl_associated"]
                assert devices[0]["certificate_serial"] == esp_certificate_metadata(result["certificate"])["certificate_serial"]
                # The private session cannot rename a certificate after issuance.
                assert send(request("NAME", pair, "Changed after issuance"))[5] == 9
                assert store.list_device_codes(uid)[0]["label"] == "Living Room Uzebox"
                with store.connect() as db:
                    assert db.execute("SELECT COUNT(*) FROM device_certificates").fetchone()[0] == 1
                    db.execute("UPDATE device_pairing SET next_poll=0")
                assert send("UZPAIR2 " + pair) == credential
                # Login works with signup closed and rejects incorrect passwords.
                assert send(request("LOGIN", "ConsoleUser", "incorrect"))[5] == 9
                other, _ = store.register("LoginUser", "Another strong password!", None)
                with patch.dict(os.environ, {"UZENET_REGISTRATION_MODE": "closed"}):
                    login, rec = session(send(request("LOGIN", "LoginUser", "Another strong password!")))
                    session(send(request("NAME", login, "Office Uzebox")))
                assert not rec
                issued = unpack_response(send("UZPAIR2 " + login))
                assert issued["status"] == 0 and issued["display_name"] == "LoginUser"
                assert store.list_device_codes(other)[0]["label"] == "Office Uzebox"
                assert store.list_device_codes(uid)[0]["label"] == "Living Room Uzebox"
                with store.connect() as db:
                    assert db.execute("SELECT user_id FROM device_codes WHERE user_id=?", (other,)).fetchone()
                # Active/pending device limits apply to console authentication.
                assert send(request("LOGIN", "LoginUser", "Another strong password!"))[5] == 9
                # Management authenticates without creating another device invitation.
                managed, _ = session(send(request("MANAGE", "ConsoleUser", "Strong test password!")))
                other_session, _ = session(send(request("MANAGE", "LoginUser", "Another strong password!")))
                def report(action, *fields):
                    data = send(request(action, *fields))
                    assert data[5] == 10, data
                    if len(sys.argv)>1 and action=="STATUS":
                        evidence=Path(sys.argv[1]); evidence.mkdir(parents=True,exist_ok=True)
                        (evidence/"device-report.bin").write_bytes(data)
                    return data[18:].decode()
                device_id = store.list_device_codes(uid)[0]["id"]
                other_id = store.list_device_codes(other)[0]["id"]
                assert "Living Room Uzebox" in report("DEVICES", managed)
                challenge = send(request("FINGERPRINT", managed, str(device_id)))
                again = send(request("FINGERPRINT", managed, str(device_id)))
                assert challenge[:10] == b"UZE2\x02\x0b\x08\x00\x28\x00" and len(challenge)==58
                assert challenge[26:]==bytes(esp_certificate_metadata(result["certificate"])["public_key_sha256"])
                assert challenge[18:26] != again[18:26]
                assert send(request("FINGERPRINT", other_session, str(device_id)))[5] == 9
                if len(sys.argv)>1:
                    evidence=Path(sys.argv[1]);evidence.mkdir(parents=True,exist_ok=True)
                    (evidence/"device-identity.bin").write_bytes(challenge)
                status_text = report("STATUS", managed, str(device_id))
                assert "Expires:" in status_text and "Public key SHA256:" in status_text
                assert esp_certificate_metadata(result["certificate"])["certificate_serial"] in status_text
                assert send(request("STATUS", other_session, str(device_id)))[5] == 9
                assert send(request("RENAME", managed, str(other_id), "Not mine"))[5] == 9
                report("RENAME", managed, str(device_id), "Renamed Console")
                assert store.list_device_codes(uid)[0]["label"] == "Renamed Console"
                # The account-page endpoint uses owner scope and CSRF, and
                # changes only metadata rather than key/serial/expiry fields.
                web = UzeNetApplication(dict(env, UZENET_SESSION_SECRET="console-management-web-test-session-32-characters",
                    UZENET_CERT_DOWNLOAD_DIR=str(root / "downloads"), UZENET_ROM_DIR=str(root / "roms"),
                    UZENET_PREFERENCES_ROOT=str(root / "prefs"), UZENET_COOKIE_SECURE="0"))
                status, headers, _ = json_request(web, "POST", "/api/login",
                    {"display_name": "ConsoleUser", "password": "Strong test password!"})
                assert status == 200
                cookie = headers["set-cookie"].split(";", 1)[0]
                _, _, me = json_request(web, "GET", "/api/me", cookie=cookie)
                path = "/api/device-codes/%s" % device_id
                assert json_request(web, "PATCH", path, {"label": "Web Name"})[0] == 401
                assert json_request(web, "PATCH", path, {"label": "Web Name"}, cookie=cookie)[0] in (401, 403)
                assert json_request(web, "PATCH", "/api/device-codes/%s" % other_id,
                    {"label": "Not mine"}, cookie=cookie, csrf=me["csrf_token"])[0] == 400
                with store.connect() as db:
                    cert_before = tuple(db.execute("SELECT * FROM device_certificates WHERE device_code_id=?", (device_id,)).fetchone())
                assert json_request(web, "PATCH", path, {"label": "Web Name"}, cookie=cookie, csrf=me["csrf_token"])[0] == 200
                with store.connect() as db:
                    assert tuple(db.execute("SELECT * FROM device_certificates WHERE device_code_id=?", (device_id,)).fetchone()) == cert_before
                assert json_request(web, "PATCH", path, {"label": " "}, cookie=cookie, csrf=me["csrf_token"])[0] == 400
                report("RENAME", managed, str(device_id), "Renamed Console")
                with store.connect() as db:
                    pending = db.execute("SELECT id FROM account_invites WHERE device_code_id=?", (device_id,)).fetchone()[0]
                assert send(request("RESUME", other_session, str(pending)))[5] == 9
                resumed, _ = session(send(request("RESUME", managed, str(pending))))
                assert send("UZPAIR2 " + resumed) == credential
                assert len(store.list_device_codes(uid)) == 1
                # Seed the already-proven state; the existing Identity integration
                # suite separately verifies proof/replacement activation over TCP.
                with store.connect() as db:
                    db.execute("UPDATE account_invites SET state='active' WHERE id=?", (pending,))
                assert send(request("RESUME", managed, str(pending)))[5] == 9
                assert send(request("REPAIR", other_session, str(device_id)))[5] == 9
                repaired, _ = session(send(request("REPAIR", managed, str(device_id))))
                assert send(request("REPAIR", managed, str(device_id)))[5] == 9
                replacement_blob = send("UZPAIR2 " + repaired)
                assert unpack_response(replacement_blob)["status"] == 0
                with store.connect() as db:
                    replacement = db.execute("SELECT id,device_code_id FROM account_invites WHERE replaces_device_code_id=? AND state='enrolling'", (device_id,)).fetchone()
                    assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?", (device_id,)).fetchone()[0] is None
                    assert db.execute("SELECT label FROM device_codes WHERE id=?", (replacement["device_code_id"],)).fetchone()[0] == "Renamed Console"
                report("RENAME", managed, str(device_id), "New Shared Name")
                assert {d["label"] for d in store.list_device_codes(uid)} == {"New Shared Name"}
                repair_resume, _ = session(send(request("RESUME", managed, str(replacement["id"]))))
                assert send("UZPAIR2 " + repair_resume) == replacement_blob
                store.revoke_invite(replacement["id"])
                assert send(request("RESUME", managed, str(replacement["id"])))[5] == 9
                assert len(store.list_device_codes(uid)) == 1
                with store.connect() as db:
                    assert db.execute("SELECT revoked_at FROM device_codes WHERE id=?", (device_id,)).fetchone()[0] is None
                    db.execute("UPDATE console_management SET expires_at=0 WHERE token_hash=?", (token_digest(managed),))
                assert send(request("DEVICES", managed))[5] == 9
                # Existing addresses have indistinguishable email responses.
                before = len(delivered)
                session(send(request("EMAIL", "new@example.com")), 8)
                assert len(delivered) == before
                assert send("UZACCOUNT2 LOGIN 0a " + "x".encode().hex())[5] == 9
                assert send("UZACCOUNT2 LOGIN zz 00")[5] == 9
            # Isolated IPs exercise brute-force limits, expiry and delivery cleanup.
            service = ConsoleAccounts(store, env.get)
            service.mail.send_console_code = lambda email, code: delivered.append((email, code))
            token, _ = session(service.handle(request("EMAIL", "limit@example.com"), "192.0.2.1"), 8)
            for _ in range(5):
                try: service.handle(request("SIGNUP", token, "wrong", "Limit", "Long password!"), "192.0.2.1")
                except AuthenticationError: pass
                else: raise AssertionError("bad code accepted")
            try: service.handle(request("SIGNUP", token, delivered[-1][1], "Limit", "Long password!"), "192.0.2.1")
            except AuthenticationError: pass
            else: raise AssertionError("attempt limit bypassed")
            token, _ = session(service.handle(request("EMAIL", "expired@example.com"), "192.0.2.2"), 8)
            with store.connect() as db:
                db.execute("UPDATE console_signup SET expires_at=0 WHERE token_hash=?", (token_digest(token),))
            try: service.handle(request("SIGNUP", token, delivered[-1][1], "Expired", "Long password!"), "192.0.2.2")
            except AuthenticationError: pass
            else: raise AssertionError("expired code accepted")
            def fail(*args): raise OSError("private provider details")
            service.mail.send_console_code = fail
            try: service.handle(request("EMAIL", "fail@example.com"), "192.0.2.3")
            except ValidationError as exc: assert "private" not in str(exc)
            else: raise AssertionError("delivery failure ignored")
            with store.connect() as db:
                assert not db.execute("SELECT 1 FROM console_signup WHERE email='fail@example.com'").fetchone()
            # Production provider adapters send a code message, never a web link.
            class Accepted:
                def __enter__(self): return self
                def __exit__(self, *args): pass
                def read(self, size): return b'{"id":"fake-id","data":{"succeeded":1}}'
            for provider in ("resend", "smtp2go"):
                settings = dict(env, UZENET_EMAIL_PROVIDER=provider, UZENET_SMTP2GO_API_KEY="fake-test-key")
                with patch("signup_email.request.urlopen", return_value=Accepted()) as transport:
                    SignupEmail(store, settings.get).send_console_code("mail@example.com", "12345678")
                payload = json.loads(transport.call_args.args[0].data)
                body = payload.get("text", payload.get("text_body"))
                assert "12345678" in body and "30 minutes" in body and "#verify=" not in body
                assert payload["to"] == ["mail@example.com"]
            # Save the actual server responses for the production C parser test.
            if len(sys.argv) > 1:
                out = Path(sys.argv[1]); out.mkdir(parents=True, exist_ok=True)
                (out / "account-approved.bin").write_bytes(approved)
                (out / "account-credential.bin").write_bytes(credential)
        finally:
            server.shutdown(); server.server_close(); worker.join(5)
    print("PASS: console TLS signup/email verification, login, certificate association, policies, expiry, limits and cleanup")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        run(Path(tmp))

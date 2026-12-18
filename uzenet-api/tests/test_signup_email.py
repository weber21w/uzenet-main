#!/usr/bin/env python3
"""No network or messages: exercise the real WSGI routes and SQLite transactions."""
import json
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import sys
import tempfile
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from app import UzeNetApplication
from account_store import AccountError
from signup_email import token_digest
import signup_terms
from test_registration import json_request


def main():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        sent = []
        config = {
            "UZENET_DB_PATH": str(root / "accounts.db"),
            "UZENET_DEVICE_PEPPER": "p" * 40, "UZENET_SESSION_SECRET": "s" * 40,
            "UZENET_SCRYPT_N": "1024", "UZENET_COOKIE_SECURE": "0",
            "UZENET_CERT_DOWNLOAD_DIR": str(root / "certs"), "UZENET_ROM_DIR": str(root / "roms"),
            "UZENET_TURNSTILE_SITEKEY": "test", "TURNSTILE_VERIFIER": lambda token, ip: token == "human",
            "UZENET_PUBLIC_URL": "https://uzenet.example", "UZENET_EMAIL_FROM": "signup@uzenet.example",
            "UZENET_EMAIL_VERIFICATION_REQUIRED": "1", "UZENET_REGISTRATION_MODE": "open",
            "UZENET_EMAIL_PROVIDER": "smtp2go", "UZENET_SMTP2GO_API_KEY": "", "SIGNUP_EMAIL_SENDER": lambda email, link: sent.append((email, link)),
        }
        app = UzeNetApplication(config)
        def post(path, data): return json_request(app, "POST", path, data)
        def clear_rates():
            with app.store.connect() as db: db.execute("DELETE FROM rate_limits")
        signup = {"display_name": "MailPlayer", "password": "long-test-password", "turnstile_token": "human", "terms_accepted": True, "terms_version": signup_terms.VERSION}
        assert post("/api/register", signup)[0] == 400  # Cannot bypass email with a direct request.
        assert post("/api/signup-email", {"email": "a@example.com", "turnstile_token": "bad"})[0] == 400
        assert not sent
        assert post("/api/signup-email", {"email": "a@example.com\r\nBcc:x@example.com", "turnstile_token": "human"})[0] == 400
        status, _, result = post("/api/signup-email", {"email": "A@example.com", "turnstile_token": "human"})
        assert status == 202 and "token" not in result
        email, link = sent[-1]; token = link.split("#verify=")[1]
        assert email == "a@example.com" and link.startswith("https://uzenet.example/register.html#")
        with app.store.connect() as db:
            assert db.execute("SELECT count(*) FROM users").fetchone()[0] == 0
            assert db.execute("SELECT token_hash FROM signup_email_tokens").fetchone()[0] == token_digest(token)
        # Name conflicts roll back consumption, allowing retry with another name.
        app.store.register("TakenName", "long-test-password", None)
        assert post("/api/register", dict(signup, display_name="TakenName", email_token=token))[0] == 409
        status, headers, result = post("/api/register", dict(signup, email_token=token))
        assert status == 201 and "set-cookie" in headers and result["recovery_code"]
        with app.store.connect() as db:
            row = db.execute("SELECT email,email_verified_at FROM users WHERE display_name='MailPlayer'").fetchone()
            assert row[0] == "a@example.com" and row[1]
            assert db.execute("SELECT count(*) FROM signup_email_tokens").fetchone()[0] == 0
        clear_rates()
        assert post("/api/register", dict(signup, display_name="Replay", email_token=token))[0] == 400
        assert post("/api/login", {"display_name": "MailPlayer", "password": "long-test-password"})[0] == 200
        before = len(sent)
        assert post("/api/signup-email", {"email": email, "turnstile_token": "human"})[0] == 202
        assert len(sent) == before  # Existing-account response does not disclose membership.
        post("/api/signup-email", {"email": "expired@example.com", "turnstile_token": "human"})
        expired = sent[-1][1].split("#verify=")[1]
        with app.store.connect() as db: db.execute("UPDATE signup_email_tokens SET expires_at=0")
        assert post("/api/register", dict(signup, display_name="Expired", email_token=expired))[0] == 400
        clear_rates()
        for _ in range(4): post("/api/signup-email", {"email": "resend@example.com", "turnstile_token": "human"})
        assert sum(email == "resend@example.com" for email, _ in sent) == 3
        clear_rates()
        post("/api/signup-email", {"email": "race@example.com", "turnstile_token": "human"})
        race_token = sent[-1][1].split("#verify=")[1]
        def race(name):
            return post("/api/register", dict(signup, display_name=name, email_token=race_token))[0]
        with ThreadPoolExecutor(max_workers=2) as pool:
            assert sorted(pool.map(race, ["RaceOne", "RaceTwo"])) == [201, 400]
        # Delivery errors remove only the failed token and don't disclose provider details.
        def fail(*args): raise RuntimeError("private provider detail")
        app.signup_email.sender = fail
        clear_rates()
        status, _, result = post("/api/signup-email", {"email": "fail@example.com", "turnstile_token": "human"})
        assert status == 503 and "private" not in str(result)
        with app.store.connect() as db:
            assert not db.execute("SELECT 1 FROM signup_email_tokens WHERE email='fail@example.com'").fetchone()
        # SMTP2GO can return HTTP 200 with delivery failures; reject these.
        class Response:
            def __enter__(self): return self
            def __exit__(self, *args): pass
            def read(self, limit): return json.dumps({"data": {"succeeded": 0, "failed": 1}}).encode()
        with patch("signup_email.request.urlopen", return_value=Response()):
            try: app.signup_email._smtp2go(email, link)
            except AccountError: pass
            else: raise AssertionError("HTTP 200 failure accepted")
        captured = []
        class Accepted(Response):
            def read(self, limit): return b'{"data":{"succeeded":1,"failed":0}}'
        def transport(req, timeout):
            captured.append((req, timeout))
            return Accepted()
        with patch("signup_email.request.urlopen", side_effect=transport):
            app.signup_email._smtp2go(email, link)
        req, timeout = captured[0]
        body = json.loads(req.data)
        assert req.full_url == "https://api.smtp2go.com/v3/email/send" and timeout == 10
        assert body["to"] == [email] and body["sender"] == "signup@uzenet.example"
        assert link in body["text_body"] and "api_key" not in body
        resend = UzeNetApplication(dict(config, UZENET_EMAIL_PROVIDER="resend",
            UZENET_RESEND_API_KEY="test-key-not-real", SIGNUP_EMAIL_SENDER=None))
        class ResendAccepted(Response):
            def read(self, limit): return b'{"id":"test-message-id"}'
        captured.clear()
        def resend_transport(req, timeout):
            captured.append(req)
            return ResendAccepted()
        clear_rates()
        with patch("signup_email.request.urlopen", side_effect=resend_transport):
            status, _, _ = json_request(resend, "POST", "/api/signup-email",
                {"email":"resend-provider@example.com", "turnstile_token":"human"})
        assert status == 202 and len(captured) == 1
        req = captured[0]; body = json.loads(req.data)
        assert req.full_url == "https://api.resend.com/emails"
        assert req.get_header("Authorization") == "Bearer test-key-not-real"
        assert req.get_header("Idempotency-key").startswith("signup-")
        assert body["to"] == ["resend-provider@example.com"] and body["from"] == config["UZENET_EMAIL_FROM"]
        resend_token = body["text"].split("#verify=")[1].split()[0]
        assert json_request(resend, "POST", "/api/register",
            dict(signup, display_name="ResendUser", email_token=resend_token))[0] == 201
        with patch("signup_email.request.urlopen", return_value=Response()):
            status, _, result = json_request(resend, "POST", "/api/signup-email",
                {"email":"resend-fail@example.com", "turnstile_token":"human"})
        assert status == 503 and "test-key" not in str(result)
        with resend.store.connect() as db:
            assert not db.execute("SELECT 1 FROM signup_email_tokens WHERE email='resend-fail@example.com'").fetchone()
        no_resend_key = UzeNetApplication(dict(config, UZENET_EMAIL_PROVIDER="resend",
            UZENET_RESEND_API_KEY="", UZENET_SMTP2GO_API_KEY="other-provider-key", SIGNUP_EMAIL_SENDER=None))
        assert not no_resend_key.registration_available
        unavailable = UzeNetApplication(dict(config, SIGNUP_EMAIL_SENDER=None))
        assert not unavailable.registration_available
        assert json_request(unavailable, "POST", "/api/register", signup)[0] == 503
        closed = UzeNetApplication(dict(config, UZENET_REGISTRATION_MODE="invite"))
        assert json_request(closed, "POST", "/api/signup-email", {"email": email, "turnstile_token": "human"})[0] == 503
    print("Signup email verification tests passed")


if __name__ == "__main__": main()

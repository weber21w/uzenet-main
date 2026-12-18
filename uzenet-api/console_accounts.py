"""Account enrollment for UNTool over the enrollment server's verified TLS socket.

Fields are hex-encoded ASCII, so spaces and punctuation in passwords never
become protocol delimiters. No request or credential is logged.
"""
import hashlib
import hmac
import re
import secrets
import time

from account_store import AuthenticationError, ValidationError
from device_pairing import PairingStore
from enroll_protocol import HEADER, MAGIC, VERSION
from signup_email import SignupEmail, normalize_email, token_digest

EMAIL_SENT = 8
SCHEMA = """CREATE TABLE IF NOT EXISTS console_signup (
 token_hash TEXT PRIMARY KEY, email TEXT NOT NULL, code_hash TEXT NOT NULL,
 expires_at INTEGER NOT NULL, attempts INTEGER NOT NULL DEFAULT 0,
 state TEXT NOT NULL DEFAULT 'pending');"""


def session_response(token, status=6, recovery=""):
    raw = token.encode("ascii")
    rec = recovery.encode("ascii")
    return HEADER.pack(MAGIC, VERSION, status, 8, len(rec), len(raw)) + b"ACCOUNT_" + rec + raw


def field(value, limit):
    if not re.fullmatch(r"(?:[0-9a-fA-F]{2}){1,%d}" % limit, value):
        raise ValidationError("Invalid account field.")
    raw = bytes.fromhex(value)
    if any(c < 32 or c > 126 for c in raw):
        raise ValidationError("Use printable ASCII characters in UNTool.")
    return raw.decode("ascii")


class ConsoleAccounts:
    def __init__(self, store, get, mail=None):
        self.store = store
        self.mail = mail or SignupEmail(store, get)
        # This is an explicitly enabled, email-verified alternative to the web
        # CAPTCHA. Closed/invitation-only registration still takes precedence.
        self.signup_available = (get("UZENET_CONSOLE_SIGNUP", "0") == "1"
                                 and get("UZENET_REGISTRATION_MODE", "open") == "open"
                                 and self.mail.available)
        with store.connect() as db:
            db.executescript(SCHEMA)

    def _rate(self, bucket, key, count, seconds=3600):
        if not self.store.check_rate(bucket, key, count, seconds):
            raise ValidationError("Too many attempts. Try again later.")

    def _code_hash(self, digest, code):
        return hmac.new(self.store.device_pepper, ("console-code:" + digest + ":" + code).encode(),
                        hashlib.sha256).hexdigest()

    def _associate(self, user_id, remote_ip, recovery="", pending=None):
        pairs = PairingStore(self.store)
        token, code = pending or pairs.start(remote_ip)
        pairs.approve(code, user_id, remote_ip)
        return session_response(token, recovery=recovery)

    def handle(self, line, remote_ip, *, terms_version=None):
        parts = line.split(" ")
        if len(parts)>1 and parts[1] in {"MANAGE", "DEVICES", "STATUS", "RENAME", "REPAIR", "RESUME", "FINGERPRINT"}:
            from console_devices import ConsoleDevices
            return ConsoleDevices(self.store).handle(parts, remote_ip)
        if len(parts) == 4 and parts[:2] == ["UZACCOUNT2", "NAME"]:
            token, label = field(parts[2], 43), field(parts[3], 40)
            self._rate("console-device-name.ip", remote_ip, 30)
            PairingStore(self.store).name_device(token, label, remote_ip)
            return session_response(token)
        if len(parts) == 4 and parts[:2] == ["UZACCOUNT2", "LOGIN"]:
            name, password = field(parts[2], 13), field(parts[3], 128)
            self._rate("console-login.ip", remote_ip, 20, 900)
            self._rate("console-login.name", hashlib.sha256(name.casefold().encode()).hexdigest(), 10, 900)
            uid = self.store.authenticate(name, password, remote_ip)
            return self._associate(uid, remote_ip)
        if not self.signup_available:
            raise ValidationError("UNTool signup unavailable. Use phone / PC or invite.")
        if len(parts) == 3 and parts[:2] == ["UZACCOUNT2", "EMAIL"]:
            self._rate("console-email.ip", remote_ip, 5)
            email = normalize_email(field(parts[2], 254))
            key = hashlib.sha256(email.encode()).hexdigest()
            # Share the address budget with web signup, and return the same
            # session shape for existing addresses and throttled recipients.
            allowed = self.store.check_rate("signup-email.address", key, 3, 3600)
            token, code = secrets.token_urlsafe(32), "%08d" % secrets.randbelow(100000000)
            digest, now = token_digest(token), int(time.time())
            with self.store.connect() as db:
                db.execute("DELETE FROM console_signup WHERE expires_at<=?", (now,))
                exists = db.execute("SELECT 1 FROM users WHERE email=?", (email,)).fetchone()
                if allowed and not exists:
                    db.execute("INSERT INTO console_signup(token_hash,email,code_hash,expires_at) VALUES(?,?,?,?)",
                               (digest, email, self._code_hash(digest, code), now + 1800))
            if allowed and not exists:
                try:
                    self.mail.send_console_code(email, code)
                except Exception:
                    with self.store.connect() as db:
                        db.execute("DELETE FROM console_signup WHERE token_hash=?", (digest,))
                    raise ValidationError("Email delivery unavailable. Try again later.") from None
            return session_response(token, EMAIL_SENT)
        if len(parts) == 6 and parts[:2] == ["UZACCOUNT2", "SIGNUP"]:
            token, code = field(parts[2], 43), field(parts[3], 8)
            digest = token_digest(token)
            name, password = field(parts[4], 13), field(parts[5], 128)
            self._rate("console-signup.ip", remote_ip, 20)
            now = int(time.time())
            with self.store.connect() as db:
                db.execute("BEGIN IMMEDIATE")
                row = db.execute("SELECT * FROM console_signup WHERE token_hash=?", (digest,)).fetchone()
                valid = (row and row["expires_at"] > now and row["attempts"] < 5
                         and row["state"] == "pending")
                if valid:
                    db.execute("UPDATE console_signup SET attempts=attempts+1 WHERE token_hash=?", (digest,))
                    valid = bool(re.fullmatch(r"[0-9]{8}", code) and
                                 hmac.compare_digest(row["code_hash"], self._code_hash(digest, code)))
                    if valid:
                        from signup_terms import pending as pending_agreement
                        if terms_version is not None:
                            from signup_terms import require_acceptance, remember
                            require_acceptance(True, terms_version)
                            remember(db, "console-email", digest, remote_ip, "console", row["expires_at"])
                        pending_agreement(db, "console-email", digest)
                        db.execute("UPDATE console_signup SET state='claimed' WHERE token_hash=?", (digest,))
            if not valid:
                raise AuthenticationError("Verification code invalid or expired.")
            # Only a verified session may mint a web-compatible verification
            # token; register() consumes it atomically with account creation.
            verified = secrets.token_urlsafe(32)
            try:
                pending = PairingStore(self.store).start(remote_ip)
                with self.store.connect() as db:
                    db.execute("INSERT INTO signup_email_tokens VALUES(?,?,?)",
                               (token_digest(verified), row["email"], row["expires_at"]))
                uid, recovery = self.store.register(name, password, remote_ip, email_token=verified, terms_authorization=("console-email", digest))
            except Exception:
                with self.store.connect() as db:
                    db.execute("DELETE FROM signup_email_tokens WHERE token_hash=?", (token_digest(verified),))
                    db.execute("UPDATE console_signup SET state='pending' WHERE token_hash=?", (digest,))
                raise
            with self.store.connect() as db:
                db.execute("DELETE FROM console_signup WHERE email=?", (row["email"],))
            return self._associate(uid, remote_ip, recovery, pending)
        raise ValidationError("Invalid account request.")

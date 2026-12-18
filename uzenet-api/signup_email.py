"""Email-first signup using Resend or SMTP2GO; no account is created until link redemption."""
from __future__ import annotations

import hashlib
import json
import re
import secrets
import time
from urllib import parse, request

from account_store import AccountError, ValidationError


def token_digest(token: str) -> str:
    if not re.fullmatch(r"[A-Za-z0-9_-]{43}", token):
        raise ValidationError("Signup link is invalid or expired. Request a new email.")
    return hashlib.sha256(token.encode("ascii")).hexdigest()


def normalize_email(value: str) -> str:
    value = value.strip().lower()
    if len(value) > 254 or not re.fullmatch(
        r"[a-z0-9.!#$%&'*+/=?^_`{|}~-]{1,64}@[a-z0-9](?:[a-z0-9-]*[a-z0-9])?(?:\.[a-z0-9](?:[a-z0-9-]*[a-z0-9])?)+", value
    ):
        raise ValidationError("Enter a valid email address.")
    local = value.split("@", 1)[0]
    if local.startswith(".") or local.endswith(".") or ".." in local:
        raise ValidationError("Enter a valid email address.")
    return value


class SignupEmail:
    def __init__(self, store, get, sender=None):
        self.store = store
        setting = str(get("UZENET_EMAIL_VERIFICATION_REQUIRED", "1"))
        if setting not in {"0", "1"}:
            raise RuntimeError("UZENET_EMAIL_VERIFICATION_REQUIRED must be 0 or 1")
        self.required = setting == "1"
        self.provider = str(get("UZENET_EMAIL_PROVIDER", "smtp2go")).lower()
        if self.provider not in {"resend", "smtp2go"}:
            raise RuntimeError("UZENET_EMAIL_PROVIDER must be resend or smtp2go")
        self.api_key = get("UZENET_RESEND_API_KEY" if self.provider == "resend" else "UZENET_SMTP2GO_API_KEY")
        self.from_address = get("UZENET_EMAIL_FROM")
        self.origin = str(get("UZENET_PUBLIC_URL")).rstrip("/")
        self.sender = sender or (self._resend if self.provider == "resend" else self._smtp2go)
        self.available = bool(self.origin and self.from_address and (sender or self.api_key))
        if self.origin:
            url = parse.urlsplit(self.origin)
            if (url.scheme != "https" or not url.hostname or url.username or url.password
                    or url.path or url.query or url.fragment or any(c.isspace() for c in self.origin)):
                raise RuntimeError("UZENET_PUBLIC_URL must be a fixed HTTPS origin, e.g. https://uzenet.us")
        if self.from_address:
            normalize_email(self.from_address)  # A plain mailbox, never user-controlled headers.

    @staticmethod
    def _body(link: str) -> str:
        return (f"Open this link to choose your UzeNet name and password:\n\n{link}\n\n"
                "This link expires in 30 minutes and can be used once. "
                "If you did not request it, ignore this email. Do not share the link.")

    def _resend(self, email: str, link: str, *, body: str | None = None) -> None:
        payload = {"from": self.from_address, "to": [email],
                   "subject": "Complete your UzeNet signup", "text": self._body(link) if body is None else body}
        req = request.Request("https://api.resend.com/emails",
            data=json.dumps(payload).encode(), headers={
                "Content-Type": "application/json", "Authorization": "Bearer " + self.api_key,
                "User-Agent": "UzeNet-signup/1.0",
                "Idempotency-Key": "signup-" + hashlib.sha256((email + (link if body is None else body)).encode()).hexdigest(),
            }, method="POST")
        try:
            with request.urlopen(req, timeout=10) as response:
                result = json.loads(response.read(65536))
            if not isinstance(result.get("id"), str) or not result["id"] or result.get("error"):
                raise ValueError("Message not accepted")
        except (OSError, ValueError, TypeError, AttributeError):
            raise AccountError("Email delivery is temporarily unavailable.") from None

    def _smtp2go(self, email: str, link: str, *, body: str | None = None) -> None:
        payload = {
            "sender": self.from_address, "to": [email],
            "subject": "Complete your UzeNet signup",
            "text_body": self._body(link) if body is None else body,
        }
        req = request.Request("https://api.smtp2go.com/v3/email/send",
            data=json.dumps(payload).encode(), headers={
                "Content-Type": "application/json", "X-Smtp2go-Api-Key": self.api_key,
            }, method="POST")
        # Never expose provider responses, keys, recipients, or tokens in API errors/logs.
        try:
            with request.urlopen(req, timeout=10) as response:
                result = json.loads(response.read(65536))
            data = result.get("data", {})
            if data.get("succeeded") != 1 or data.get("failed", 0) or data.get("failures"):
                raise ValueError("Message not accepted")
        except (OSError, ValueError, TypeError, AttributeError) as exc:
            raise AccountError("Email delivery is temporarily unavailable.") from None

    def send_console_code(self, email: str, code: str) -> None:
        body = (f"Enter this verification code in UNTool: {code}\n\n"
                "Before requesting a certificate, read and agree to the notice in UNTool. "
                "If using an older UNTool, accept at "
                + self.origin + "/console-agreement.html. Choose Console email signup, "
                "then enter this email address and code. Return to UNTool afterward.\n\n"
                "It expires in 30 minutes. Do not share it. "
                "If you did not request it, ignore this email.")
        deliver = self._resend if self.provider == "resend" else self._smtp2go
        deliver(email, "", body=body)

    def send(self, email: str) -> None:
        email = normalize_email(email)
        key = hashlib.sha256(email.encode()).hexdigest()
        # Same response for existing accounts and address throttling; no enumeration.
        if not self.store.check_rate("signup-email.address", key, 3, 3600):
            return
        now = int(time.time())
        token = secrets.token_urlsafe(32)
        digest = token_digest(token)
        with self.store.connect() as db:
            db.execute("DELETE FROM signup_email_tokens WHERE expires_at<=?", (now,))
            if db.execute("SELECT 1 FROM users WHERE email=?", (email,)).fetchone():
                return
            db.execute("INSERT INTO signup_email_tokens VALUES(?,?,?)", (digest, email, now + 1800))
        # Fragment keeps the bearer token out of HTTP access logs and Referer headers.
        # Resends leave earlier unexpired links valid; successful signup consumes all.
        try:
            self.sender(email, self.origin + "/register.html#verify=" + token)
        except Exception:
            with self.store.connect() as db:
                db.execute("DELETE FROM signup_email_tokens WHERE token_hash=?", (digest,))
            raise AccountError("Email delivery is temporarily unavailable.") from None

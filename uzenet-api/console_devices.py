"""Owner-authenticated device inspection and transactional recovery for UNTool."""
import hashlib
import secrets
import time

from account_store import AuthenticationError, ValidationError
from device_pairing import PairingStore
from enroll_protocol import HEADER, MAGIC, VERSION
from signup_email import token_digest

SCHEMA = """CREATE TABLE IF NOT EXISTS console_management (
 token_hash TEXT PRIMARY KEY, user_id INTEGER NOT NULL REFERENCES users(id) ON DELETE CASCADE,
 expires_at INTEGER NOT NULL);"""


def text_response(lines):
    text = "\n".join(lines).encode("ascii", "replace")
    if not text or len(text) > 3072:
        raise ValidationError("Device report too large.")
    return HEADER.pack(MAGIC, VERSION, 10, 8, 0, len(text)) + b"DEVICES_" + text


def utc(value):
    return time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(value)) if value else "Unknown / never"


class ConsoleDevices:
    def __init__(self, store):
        self.store = store
        with store.connect() as db:
            db.executescript(SCHEMA)

    def devices(self, uid):
        with self.store.connect() as db:
            development = {r[0] for r in db.execute("SELECT device_id FROM development_certificates WHERE user_id=?", (uid,))}
        return [d for d in self.store.list_device_codes(uid) if d["id"] not in development]

    def handle(self, parts, ip):
        from console_accounts import field, session_response
        action = parts[1]
        if action == "MANAGE" and len(parts) == 4:
            name, password = field(parts[2], 13), field(parts[3], 128)
            key = hashlib.sha256(name.casefold().encode()).hexdigest()
            # Share login limits with enrollment login; inspecting an account
            # must not provide a second password-guessing budget.
            if (not self.store.check_rate("console-login.ip", ip, 20, 900)
                    or not self.store.check_rate("console-login.name", key, 10, 900)):
                raise ValidationError("Too many attempts. Try again later.")
            uid = self.store.authenticate(name, password, ip)
            token = secrets.token_urlsafe(32)
            now = int(time.time())
            with self.store.connect() as db:
                db.execute("DELETE FROM console_management WHERE expires_at<=?", (now,))
                db.execute("INSERT INTO console_management VALUES(?,?,?)", (token_digest(token), uid, now + 600))
            return session_response(token)
        if len(parts) < 3:
            raise ValidationError("Invalid device request.")
        token = field(parts[2], 43)
        with self.store.connect() as db:
            row = db.execute("SELECT s.user_id FROM console_management s JOIN users u ON u.id=s.user_id "
                             "WHERE s.token_hash=? AND s.expires_at>? AND u.status='active'",
                             (token_digest(token), int(time.time()))).fetchone()
        if not row:
            raise AuthenticationError("Account session expired. Log in again.")
        uid = row["user_id"]
        if not self.store.check_rate("console-manage.ip", ip, 120, 900):
            raise ValidationError("Too many device requests.")
        if action == "DEVICES" and len(parts) == 3:
            lines = ["ACCOUNT DEVICES (select by ID)"]
            lines += ["%s: %s" % (d["id"], d["label"]) for d in self.devices(uid)]
            lines += ["", "PENDING SETUP (resume by invite ID)"]
            pending = [i for i in self.store.list_invites(user_id=uid) if i["state"] in ("new", "enrolling")]
            lines += ["Invite %s: %s" % (i["id"], i["state"]) for i in pending]
            if not pending:
                lines += ["None"]
            return text_response(lines)
        if len(parts) not in (4, 5):
            raise ValidationError("Invalid device request.")
        number = field(parts[3], 10)
        if not number.isascii() or not number.isdigit() or int(number) < 1:
            raise ValidationError("Enter the numeric ID from the device list.")
        device_id = int(number)
        if action == "RESUME" and len(parts) == 4:
            return session_response(PairingStore(self.store).resume_invite(uid, device_id, ip))
        device = next((d for d in self.devices(uid) if d["id"] == device_id), None)
        if not device:
            raise ValidationError("Device not found.")
        if action == "RENAME" and len(parts) == 5:
            self.store.rename_device(uid, device_id, field(parts[4], 40), ip)
            return text_response(["Device renamed."])
        if action == "REPAIR" and len(parts) == 4:
            invite, _ = self.store.create_replacement_invite(uid, device_id, expires_seconds=3600,
                created_by=uid, note="UNTool repair / renew", remote_ip=ip)
            return session_response(PairingStore(self.store).resume_invite(uid, invite["id"], ip))
        if action == "FINGERPRINT" and len(parts) == 4:
            with self.store.connect() as db:
                cert = db.execute("SELECT pubkey_sha256 FROM device_certificates WHERE device_code_id=?", (device_id,)).fetchone()
            if not cert:
                raise ValidationError("No certificate identity recorded for this device.")
            payload = secrets.token_bytes(8) + bytes(cert[0])
            return HEADER.pack(MAGIC, VERSION, 11, 8, 0, len(payload)) + b"PUBKEY__" + payload
        if action == "STATUS" and len(parts) == 4:
            with self.store.connect() as db:
                cert = db.execute("SELECT pubkey_sha256 FROM device_certificates WHERE device_code_id=?", (device_id,)).fetchone()
            fingerprint = bytes(cert[0]).hex().upper() if cert else "Unknown"
            return text_response([
                "Device %s: %s" % (device_id, device["label"]),
                "Account: " + self.store.get_user(uid)["display_name"],
                "Certificate: " + (device["certificate_serial"] or "Unknown"),
                "Expires: " + utc(device["not_after_at"]),
                "Last used: " + utc(device["last_used_at"]),
                "Enrollment: " + (device["invite_state"] or "active"),
                "Renewal: " + device["renewal_state"],
                "Public key SHA256:", fingerprint[:32], fingerprint[32:],
                "Replacement pending: " + ("yes" if device["replacement_pending"] else "no"),
                "Repair only the ESP in this console.",
                "Resume pending setup from the list.",
            ])
        raise ValidationError("Invalid device request.")

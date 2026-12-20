"""Short-lived browser approval bound to a secret held only by the console."""
import hashlib
import hmac
import re
import secrets
import time
from urllib.parse import urlsplit
from account_store import AuthenticationError, ConflictError, ValidationError, INVITE_ALPHABET

SCHEMA = """CREATE TABLE IF NOT EXISTS device_pairing (
 token_hash TEXT PRIMARY KEY, user_code TEXT UNIQUE NOT NULL,
 expires_at INTEGER NOT NULL, next_poll INTEGER NOT NULL DEFAULT 0,
 state TEXT NOT NULL DEFAULT 'pending', user_id INTEGER, invite_id INTEGER);
CREATE INDEX IF NOT EXISTS device_pairing_expiry ON device_pairing(expires_at);"""

# The TV shows the pairing code over composite video, where F reads as E or
# P and Q as O. The invite alphabet already leaves out 0/O and 1/I.
PAIR_ALPHABET = "".join(c for c in INVITE_ALPHABET if c not in "FQ")

# Seconds between approval checks while a device poll is held open.
POLL_HOLD_STEP = 0.25

class PairingStore:
    def __init__(self, store):
        self.store = store
        with store.connect() as db:
            db.executescript(SCHEMA)

    def _digest(self, token):
        if not re.fullmatch(r"[A-Za-z0-9_-]{43}", token):
            raise AuthenticationError("Invalid pairing session.")
        return hashlib.sha256(token.encode("ascii")).hexdigest()

    def _invite(self, digest):
        raw = hmac.new(self.store.device_pepper, b"pair-invite:" + digest.encode(), hashlib.sha256).digest()
        return "UZEN" + "".join(INVITE_ALPHABET[b % len(INVITE_ALPHABET)] for b in raw[:16])

    def start(self, remote_ip):
        if not self.store.check_rate("pair-start", remote_ip, 12, 3600):
            raise ValidationError("Too many pairing attempts.")
        token = secrets.token_urlsafe(32)
        code = "".join(secrets.choice(PAIR_ALPHABET) for _ in range(8))
        now = int(time.time())
        with self.store.connect() as db:
            db.execute("DELETE FROM device_pairing WHERE expires_at < ?", (now - 3600,))
            db.execute("INSERT INTO device_pairing(token_hash,user_code,expires_at) VALUES(?,?,?)", (self._digest(token),code,now+600))
        return token, code

    def start_guest(self, remote_ip):
        # Opt-in is checked by the TLS handler; keep issuance bounded separately.
        if not self.store.check_rate("guest-start", remote_ip, 3, 86400):
            raise ValidationError("Too many guest registrations.")
        token, code = self.start(remote_ip)
        digest = self._digest(token)
        now = int(time.time())
        display = "Guest" + secrets.token_hex(4).upper()
        with self.store.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            cur = db.execute(
                "INSERT INTO account_invites(token_hash,display_name,purpose,state,note,created_at,expires_at) "
                "VALUES(?,?,'account','new','Guest device registration',?,?)",
                (self.store.invite_digest(self._invite(digest)), display, now, now+600))
            db.execute("UPDATE device_pairing SET state='approved',invite_id=? WHERE token_hash=?",
                       (cur.lastrowid, digest))
            self.store._audit(db,"device.guest_requested",None,remote_ip,"Guest enrollment started")
        return token

    def approve(self, code, user_id, remote_ip, deny=False):
        code = str(code).replace("-", "").strip().upper()
        if not re.fullmatch(r"[A-Z2-9]{8}", code):
            raise ValidationError("Enter the eight-character code shown on your TV.")
        if not self.store.check_rate("pair-approve", str(user_id), 10, 900):
            raise ValidationError("Too many pairing attempts.")
        now = int(time.time())
        with self.store.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute("SELECT * FROM device_pairing WHERE user_code=?", (code,)).fetchone()
            if not row or row["expires_at"] <= now or row["state"] != "pending":
                raise ValidationError("Pairing code expired or already handled.")
            user = db.execute("SELECT * FROM users WHERE id=? AND status='active'", (user_id,)).fetchone()
            if not user: raise AuthenticationError("Active account required.")
            if deny:
                db.execute("UPDATE device_pairing SET state='denied' WHERE token_hash=?", (row["token_hash"],))
                return
            active = db.execute("SELECT COUNT(*) FROM device_codes WHERE user_id=? AND revoked_at IS NULL "
                "AND id NOT IN (SELECT device_id FROM development_certificates)", (user_id,)).fetchone()[0]
            pending = db.execute("SELECT COUNT(*) FROM account_invites WHERE user_id=? AND purpose='device' AND state IN ('new','enrolling') AND expires_at>?", (user_id,now)).fetchone()[0]
            if active + pending >= 10 or pending:
                raise ConflictError("Account has too many devices or a pending device invitation.")
            invite = self._invite(row["token_hash"])
            cur = db.execute("INSERT INTO account_invites(token_hash,display_name,purpose,state,user_id,created_by,note,created_at,expires_at) VALUES(?,?,'device','new',?,?,'Browser pairing',?,?)", (self.store.invite_digest(invite),user["display_name"],user_id,user_id,now,row["expires_at"]))
            db.execute("UPDATE device_pairing SET state='approved',user_id=?,invite_id=? WHERE token_hash=?", (user_id,cur.lastrowid,row["token_hash"]))
            self.store._audit(db,"device.pair_approved",user_id,remote_ip,"Browser pairing approved")

    def resume_invite(self, user_id, invite_id, remote_ip):
        token, _ = self.start(remote_ip)
        digest = self._digest(token)
        now = int(time.time())
        with self.store.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            invite = db.execute("SELECT id FROM account_invites WHERE id=? AND user_id=? "
                                "AND state IN ('new','enrolling') AND expires_at>?",
                                (int(invite_id), int(user_id), now)).fetchone()
            if not invite:
                raise ValidationError("Pending invitation not found or expired.")
            db.execute("UPDATE device_pairing SET state='approved',user_id=?,invite_id=? WHERE token_hash=?",
                       (int(user_id), int(invite_id), digest))
        return token

    def name_device(self, token, label, remote_ip):
        # The console-held token authorizes this exact approved invitation.
        # Naming closes once issuance begins, so a replay cannot rename an
        # installed certificate or another device on the same account.
        digest = self._digest(token)
        label = self.store.validate_device_label(label)
        now = int(time.time())
        with self.store.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute(
                "SELECT p.invite_id,i.user_id FROM device_pairing p "
                "JOIN account_invites i ON i.id=p.invite_id "
                "WHERE p.token_hash=? AND p.state='approved' AND p.expires_at>? "
                "AND i.state='new' AND i.expires_at>?", (digest, now, now)).fetchone()
            if not row:
                raise AuthenticationError("Device naming session invalid or expired.")
            db.execute("UPDATE account_invites SET device_label=? WHERE id=?", (label, row["invite_id"]))
            self.store._audit(db, "device.named", row["user_id"], remote_ip,
                              "invite=%s;label=%s" % (row["invite_id"], label))

    def poll(self, token, wait=0.0):
        """Invite once approved, else None. With wait, a pending poll is held
        open up to wait seconds and answers as soon as the browser approves,
        so the device need not poll fast. Polls still start 5 s apart."""
        digest = self._digest(token); now = int(time.time())
        with self.store.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute("SELECT * FROM device_pairing WHERE token_hash=?", (digest,)).fetchone()
            if not row or row["expires_at"] <= now: raise ValidationError("Pairing expired.")
            if row["state"] == "denied": raise ConflictError("Pairing denied.")
            if row["next_poll"] > now: raise ValidationError("Poll no faster than every five seconds.")
            db.execute("UPDATE device_pairing SET next_poll=? WHERE token_hash=?", (now+5,digest))
            if row["state"] == "approved": return self._invite(digest)
        deadline = time.monotonic() + wait
        while time.monotonic() < deadline:
            time.sleep(min(POLL_HOLD_STEP, max(0.0, deadline - time.monotonic())))
            with self.store.connect() as db:
                row = db.execute("SELECT state,expires_at FROM device_pairing WHERE token_hash=?",
                                 (digest,)).fetchone()
            if not row or row["expires_at"] <= int(time.time()): raise ValidationError("Pairing expired.")
            if row["state"] == "denied": raise ConflictError("Pairing denied.")
            if row["state"] == "approved": return self._invite(digest)
        return None


def start_payload(token, code, url):
    """Fixed QR v5-L, 37x37 modules; no secret in the URL or matrix."""
    import qrcode
    from enroll_protocol import pack_success, STATUS_PAIR_STARTED
    parts = urlsplit(url)
    if parts.scheme != "https" or not parts.hostname or parts.username or parts.password or parts.query or parts.fragment:
        raise ValidationError("Configure an HTTPS pairing page URL.")
    raw = url.encode("ascii")
    if len(raw)>64: raise ValidationError("Pairing URL exceeds 64 bytes.")
    qr = qrcode.QRCode(version=5,error_correction=qrcode.constants.ERROR_CORRECT_L,border=0)
    qr.add_data(url + "#" + code); qr.make(fit=False)
    matrix=qr.get_matrix(); bits=bytearray(172)
    for y in range(37):
        for x in range(37):
            if matrix[y][x]:
                i=y*37+x; bits[i//8] |= 1 << (7-i%8)
    payload=token.encode("ascii")+raw+b"\0"*(65-len(raw))+bits
    response=bytearray(pack_success(code,"",payload)); response[5]=STATUS_PAIR_STARTED
    return bytes(response)

from __future__ import annotations

import base64
import hashlib
import hmac
import ipaddress
import json
import re
import secrets
import socket
import sqlite3
import threading
import time
from pathlib import Path


KNOWN_PERMISSIONS = (
    "room.use",
    "radio.use",
    "chat.use",
    "gameplay.use",
    "matchmaking.use",
    "sideload.use",
    "updater.use",
    "lichess.use",
    "roms.download",
    "scores.submit",
    "phone.use",
    "external.proxy",
    "ssh.use",
    "browser.use",
    "unos.files",
    "unos.agent",
    "unos.vnc",
    "developer.upload",
    "admin.access",
)
DEFAULT_PERMISSIONS = KNOWN_PERMISSIONS[:11] + ("browser.use",)
GUEST_GRANTABLE_PERMISSIONS = (
    "unos.files",
    "unos.agent",
    "unos.vnc",
    "phone.use",
    "browser.use",
    "chat.use",
    "lichess.use",
    "ssh.use",
    "sideload.use",
    "updater.use",
    "scores.submit",
    "external.proxy",
)
GUEST_PASS_LABEL_RE = re.compile(r"^[A-Za-z0-9][A-Za-z0-9 _-]{1,12}$")
GUEST_PASS_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
NAME_RE = re.compile(r"^[A-Za-z0-9_-]{3,13}$")
NAME_ALIAS_RE = re.compile(r"^[A-Za-z0-9_-]+$")
SIP_HOST_RE = re.compile(r"^[A-Za-z0-9](?:[A-Za-z0-9.-]{0,126}[A-Za-z0-9])?$")
SIP_USER_RE = re.compile(r"^[A-Za-z0-9._!~*'()+-]{1,64}$")
SIP_CID_RE = re.compile(r"^[0-9A-Za-z +().-]{0,32}$")
SIP_PREFIX_RE = re.compile(r"^[0-9]{1,12}$")
# Toll-fraud defaults for the shared trunk. The phone gateway also enforces a
# built-in floor even if an admin edits or clears this list: 900 numbers, the
# 976 exchange and NPA-555-1212 under any area code, reserved area codes, all
# non-US/Canada NANP area codes, and the paid non-geographic ones (456, 500,
# 52x, 533, 544, 566, 577, 588, 600, 622, 700, 710, 880-882). The list below
# repeats that floor so admins can see it, and adds the Pacific US territories
# (Guam 671, Northern Marianas 670, American Samoa 684), which bill like
# international calls but are not in the floor, so an admin may allow them.
DEFAULT_PHONE_BLOCKED_PREFIXES = (
    "911,1911,988,1988,411,1411,1900,1976,"
    "1809,1829,1849,1876,1658,1242,1246,1264,1268,1284,"
    "1345,1441,1473,1649,1664,1721,1758,1767,1784,1868,1869,"
    "1456,1500,1521,1522,1523,1524,1525,1526,1527,1528,1529,"
    "1533,1544,1566,1577,1588,1600,1622,1700,1710,1880,1881,1882,"
    "1670,1671,1684"
)
# Personal SIP servers are user-supplied, so they must be public: the gateway
# runs inside UzeNet's network and must not be pointed at it.
_LOCAL_HOST_SUFFIXES = (".localhost", ".local", ".internal", ".lan", ".home.arpa")
RECOVERY_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
INVITE_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"
INVITE_RANDOM_CHARS = 16
_SCRYPT_LOCK = threading.Lock()
GEOIP_FRESH_SECONDS = 86400


class AccountError(Exception):
    pass


class ValidationError(AccountError):
    pass


class ConflictError(AccountError):
    pass


class NotFoundError(AccountError):
    pass


class AuthenticationError(AccountError):
    pass


class AuthorizationError(AccountError):
    pass


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).rstrip(b"=").decode("ascii")


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def _derive_key(secret: bytes, purpose: bytes) -> bytes:
    return hmac.new(secret, purpose, hashlib.sha256).digest()


def _encrypt_secret_domain(plaintext: str, secret: str, enc_purpose: bytes, mac_purpose: bytes) -> str:
    raw = plaintext.encode("utf-8")
    nonce = secrets.token_bytes(16)
    root = secret.encode("utf-8")
    enc_key = _derive_key(root, enc_purpose)
    mac_key = _derive_key(root, mac_purpose)
    stream = bytearray()
    counter = 0
    while len(stream) < len(raw):
        stream.extend(
            hmac.new(
                enc_key, nonce + counter.to_bytes(4, "big"), hashlib.sha256
            ).digest()
        )
        counter += 1
    ciphertext = bytes(a ^ b for a, b in zip(raw, stream))
    tag = hmac.new(mac_key, b"tag" + nonce + ciphertext, hashlib.sha256).digest()
    return f"v1:{nonce.hex()}:{ciphertext.hex()}:{tag.hex()}"


def _decrypt_secret_domain(value: str, secret: str, enc_purpose: bytes, mac_purpose: bytes, label: str) -> str:
    try:
        version, nonce_hex, ciphertext_hex, tag_hex = value.split(":", 3)
        if version != "v1":
            raise ValueError("unsupported secret format")
        nonce = bytes.fromhex(nonce_hex)
        ciphertext = bytes.fromhex(ciphertext_hex)
        tag = bytes.fromhex(tag_hex)
    except (ValueError, TypeError) as exc:
        raise AuthenticationError(f"Stored {label} is invalid.") from exc
    root = secret.encode("utf-8")
    enc_key = _derive_key(root, enc_purpose)
    mac_key = _derive_key(root, mac_purpose)
    expected = hmac.new(
        mac_key, b"tag" + nonce + ciphertext, hashlib.sha256
    ).digest()
    if len(nonce) != 16 or not hmac.compare_digest(tag, expected):
        raise AuthenticationError(f"Stored {label} is invalid.")
    stream = bytearray()
    counter = 0
    while len(stream) < len(ciphertext):
        stream.extend(
            hmac.new(
                enc_key, nonce + counter.to_bytes(4, "big"), hashlib.sha256
            ).digest()
        )
        counter += 1
    return bytes(a ^ b for a, b in zip(ciphertext, stream)).decode("utf-8")


def encrypt_token(token: str, secret: str) -> str:
    """Encrypt and authenticate a Lichess token using only Python stdlib."""
    return _encrypt_secret_domain(
        token, secret, b"uzenet-lichess-enc-v1", b"uzenet-lichess-mac-v1"
    )


def decrypt_token(value: str, secret: str) -> str:
    return _decrypt_secret_domain(
        value, secret, b"uzenet-lichess-enc-v1", b"uzenet-lichess-mac-v1", "Lichess token"
    )


def encrypt_phone_secret(password: str, secret: str) -> str:
    """Encrypt and authenticate a SIP password using only Python stdlib."""
    return _encrypt_secret_domain(
        password, secret, b"uzenet-phone-enc-v1", b"uzenet-phone-mac-v1"
    )


def decrypt_phone_secret(value: str, secret: str) -> str:
    return _decrypt_secret_domain(
        value, secret, b"uzenet-phone-enc-v1", b"uzenet-phone-mac-v1", "SIP password"
    )


def hash_password(password: str, n: int = 131072) -> str:
    if len(password) < 10 or len(password) > 128:
        raise ValidationError("Password must contain 10 to 128 characters.")
    salt = secrets.token_bytes(16)
    with _SCRYPT_LOCK:
        derived = hashlib.scrypt(
            password.encode("utf-8"),
            salt=salt,
            n=n,
            r=8,
            p=1,
            maxmem=256 * 1024 * 1024,
            dklen=32,
        )
    return f"scrypt${n}$8$1${_b64(salt)}${_b64(derived)}"


def verify_password(password: str, stored: str) -> bool:
    if len(password) > 128:
        return False
    try:
        algorithm, n, r, p, salt, expected = stored.split("$", 5)
        if algorithm != "scrypt":
            return False
        expected_bytes = _unb64(expected)
        with _SCRYPT_LOCK:
            actual = hashlib.scrypt(
                password.encode("utf-8"),
                salt=_unb64(salt),
                n=int(n),
                r=int(r),
                p=int(p),
                maxmem=256 * 1024 * 1024,
                dklen=len(expected_bytes),
            )
        return hmac.compare_digest(actual, expected_bytes)
    except (ValueError, TypeError):
        return False


class AccountStore:
    def __init__(
        self,
        database_path: str,
        device_pepper: str,
        schema_path: str | None = None,
        scrypt_n: int = 131072,
    ):
        if len(device_pepper) < 32:
            raise ValueError("device pepper must contain at least 32 characters")
        self.database_path = database_path
        self.device_pepper = device_pepper.encode("utf-8")
        self.schema_path = Path(schema_path or Path(__file__).with_name("schema.sql"))
        self.scrypt_n = scrypt_n

    def browser_guest_settings(self):
        with self.connect() as db:
            values = dict(db.execute("SELECT key,value FROM site_settings"))
        raw_perms = values.get("guest_permissions", "[]")
        try:
            parsed = json.loads(raw_perms) if raw_perms else []
        except Exception:
            parsed = []
        if not isinstance(parsed, list):
            parsed = []
        guest_perms = [p for p in GUEST_GRANTABLE_PERMISSIONS if p in parsed]
        return {**{key: values.get(key) == "1" for key in
                ("browser_guests", "browser_guests_registered")},
                "browser_guest_hourly_limit": int(values.get("browser_guest_hourly_limit", "30")),
                "guest_permissions": guest_perms,
                "guest_grantable_permissions": list(GUEST_GRANTABLE_PERMISSIONS)}

    def set_browser_guest_settings(self, data, user_id, remote_ip):
        keys = ("browser_guests", "browser_guests_registered")
        limit_key = "browser_guest_hourly_limit"
        if limit_key in data and (type(data[limit_key]) is not int or not 1 <= data[limit_key] <= 1000):
            raise ValidationError("browser_guest_hourly_limit must be an integer from 1 to 1000.")
        for key in keys:
            if key in data and type(data[key]) is not bool:
                raise ValidationError(key + " must be a boolean.")
        clean_perms = None
        if "guest_permissions" in data:
            raw_p = data["guest_permissions"]
            if not isinstance(raw_p, list) or not all(isinstance(p, str) for p in raw_p):
                raise ValidationError("guest_permissions must be a list of permission names.")
            invalid = [p for p in raw_p if p not in GUEST_GRANTABLE_PERMISSIONS]
            if invalid:
                raise ValidationError("Permission not grantable to guests: " + ", ".join(invalid))
            clean_perms = [p for p in GUEST_GRANTABLE_PERMISSIONS if p in raw_p]
        with self.connect() as db:
            for key in (*keys, limit_key):
                if key not in data: continue
                db.execute("INSERT INTO site_settings(key,value) VALUES(?,?) "
                           "ON CONFLICT(key) DO UPDATE SET value=excluded.value",
                           (key, str(data[key]) if key == limit_key else ("1" if data[key] else "0")))
                self._audit(db, "admin." + key, user_id, remote_ip, str(data[key]))
            if clean_perms is not None:
                enc = json.dumps(clean_perms, separators=(",", ":"))
                db.execute("INSERT INTO site_settings(key,value) VALUES('guest_permissions',?) "
                           "ON CONFLICT(key) DO UPDATE SET value=excluded.value", (enc,))
                self._audit(db, "admin.guest_permissions", user_id, remote_ip, ",".join(clean_perms) or "none")

    @staticmethod
    def _normalize_guest_pass_code(code: str) -> str:
        return re.sub(r"[^A-Za-z0-9]", "", (code or "")).upper()

    def _hash_guest_pass(self, code: str) -> str:
        norm = self._normalize_guest_pass_code(code)
        return hmac.new(self.device_pepper, b"guest-pass:" + norm.encode("ascii"), hashlib.sha256).hexdigest()

    @staticmethod
    def _validate_guest_perms(raw_perms) -> list[str]:
        if not isinstance(raw_perms, list) or not all(isinstance(p, str) for p in raw_perms):
            raise ValidationError("permissions must be a list of permission names.")
        invalid = [p for p in raw_perms if p not in GUEST_GRANTABLE_PERMISSIONS]
        if invalid:
            raise ValidationError("Permission not grantable to guests: " + ", ".join(invalid))
        return [p for p in GUEST_GRANTABLE_PERMISSIONS if p in raw_perms]

    @staticmethod
    def _guest_pass_view(row: sqlite3.Row) -> dict:
        now = int(time.time())
        try:
            perms = json.loads(row["permissions"] or "[]")
        except Exception:
            perms = []
        perms = [p for p in GUEST_GRANTABLE_PERMISSIONS if p in perms]
        exp = int(row["expires_at"]) if row["expires_at"] is not None else None
        rev = int(row["revoked_at"]) if row["revoked_at"] is not None else None
        active = (rev is None) and (exp is None or exp > now)
        return {
            "id": int(row["id"]),
            "label": str(row["label"]),
            "code_hint": str(row["code_hint"] or ""),
            "permissions": perms,
            "note": str(row["note"] or ""),
            "created_at": int(row["created_at"]),
            "expires_at": exp,
            "revoked_at": rev,
            "last_used_at": int(row["last_used_at"]) if row["last_used_at"] is not None else None,
            "active": active,
        }

    def list_guest_passes(self) -> list[dict]:
        with self.connect() as db:
            rows = db.execute(
                "SELECT id,label,code_hint,permissions,note,created_at,expires_at,revoked_at,last_used_at "
                "FROM guest_passes ORDER BY id DESC"
            ).fetchall()
        return [self._guest_pass_view(r) for r in rows]

    def create_guest_pass(
        self,
        admin_uid: int,
        label: str,
        permissions: list[str],
        expires_days: int | None,
        note: str,
        remote_ip: str,
    ) -> dict:
        clean_label = (label or "").strip()
        if not GUEST_PASS_LABEL_RE.match(clean_label):
            raise ValidationError("Guest label must be 2 to 13 characters (letters, digits, spaces, _ or -).")
        clean_perms = self._validate_guest_perms(permissions)
        clean_note = (note or "").strip()[:160]
        now = int(time.time())
        exp = None
        if expires_days is not None and expires_days != 0:
            if type(expires_days) is not int or not (1 <= expires_days <= 3650):
                raise ValidationError("expires_days must be 0 (never) or 1..3650.")
            exp = now + expires_days * 86400
        part1 = "".join(secrets.choice(GUEST_PASS_ALPHABET) for _ in range(4))
        part2 = "".join(secrets.choice(GUEST_PASS_ALPHABET) for _ in range(4))
        code = f"GP-{part1}-{part2}"
        code_hash = self._hash_guest_pass(code)
        with self.connect() as db:
            cur = db.execute(
                "INSERT INTO guest_passes(label,code_hash,code_hint,permissions,note,created_by,created_at,expires_at) "
                "VALUES(?,?,?,?,?,?,?,?)",
                (clean_label, code_hash, part2, json.dumps(clean_perms, separators=(",", ":")), clean_note, admin_uid, now, exp),
            )
            pid = int(cur.lastrowid)
            self._audit(db, "admin.guest_pass.create", admin_uid, remote_ip, f"id={pid} label={clean_label} perms={','.join(clean_perms) or 'none'}")
            row = db.execute(
                "SELECT id,label,code_hint,permissions,note,created_at,expires_at,revoked_at,last_used_at "
                "FROM guest_passes WHERE id=?",
                (pid,),
            ).fetchone()
        return {"pass": self._guest_pass_view(row), "code": code}

    def update_guest_pass(self, admin_uid: int, pass_id: int, permissions: list[str], remote_ip: str) -> dict:
        clean_perms = self._validate_guest_perms(permissions)
        with self.connect() as db:
            row = db.execute("SELECT id FROM guest_passes WHERE id=?", (pass_id,)).fetchone()
            if not row:
                raise NotFoundError("Guest pass not found.")
            db.execute(
                "UPDATE guest_passes SET permissions=? WHERE id=?",
                (json.dumps(clean_perms, separators=(",", ":")), pass_id),
            )
            self._audit(db, "admin.guest_pass.update", admin_uid, remote_ip, f"id={pass_id} perms={','.join(clean_perms) or 'none'}")
            updated = db.execute(
                "SELECT id,label,code_hint,permissions,note,created_at,expires_at,revoked_at,last_used_at "
                "FROM guest_passes WHERE id=?",
                (pass_id,),
            ).fetchone()
        return self._guest_pass_view(updated)

    def revoke_guest_pass(self, admin_uid: int, pass_id: int, remote_ip: str) -> dict:
        now = int(time.time())
        with self.connect() as db:
            row = db.execute("SELECT id FROM guest_passes WHERE id=?", (pass_id,)).fetchone()
            if not row:
                raise NotFoundError("Guest pass not found.")
            db.execute("UPDATE guest_passes SET revoked_at=? WHERE id=? AND revoked_at IS NULL", (now, pass_id))
            self._audit(db, "admin.guest_pass.revoke", admin_uid, remote_ip, f"id={pass_id}")
            updated = db.execute(
                "SELECT id,label,code_hint,permissions,note,created_at,expires_at,revoked_at,last_used_at "
                "FROM guest_passes WHERE id=?",
                (pass_id,),
            ).fetchone()
        return self._guest_pass_view(updated)

    def delete_guest_pass(self, admin_uid: int, pass_id: int, remote_ip: str) -> None:
        with self.connect() as db:
            row = db.execute("SELECT id,label FROM guest_passes WHERE id=?", (pass_id,)).fetchone()
            if not row:
                raise NotFoundError("Guest pass not found.")
            db.execute("DELETE FROM guest_passes WHERE id=?", (pass_id,))
            self._audit(db, "admin.guest_pass.delete", admin_uid, remote_ip, f"id={pass_id} label={row['label']}")

    def verify_guest_pass_code(self, code: str) -> dict | None:
        norm = self._normalize_guest_pass_code(code)
        if len(norm) < 8 or len(norm) > 24:
            return None
        digest = self._hash_guest_pass(norm)
        now = int(time.time())
        with self.connect() as db:
            row = db.execute(
                "SELECT id,label,code_hint,permissions,note,created_at,expires_at,revoked_at,last_used_at "
                "FROM guest_passes WHERE code_hash=?",
                (digest,),
            ).fetchone()
            if not row:
                return None
            view = self._guest_pass_view(row)
            if not view["active"]:
                return None
            db.execute("UPDATE guest_passes SET last_used_at=? WHERE id=?", (now, view["id"]))
            view["last_used_at"] = now
            return view

    def get_active_guest_pass(self, pass_id: int) -> dict | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT id,label,code_hint,permissions,note,created_at,expires_at,revoked_at,last_used_at "
                "FROM guest_passes WHERE id=?",
                (int(pass_id),),
            ).fetchone()
            if not row:
                return None
            view = self._guest_pass_view(row)
            return view if view["active"] else None

    def public_rom_downloads(self) -> bool:
        with self.connect() as db:
            row = db.execute("SELECT value FROM site_settings WHERE key='public_rom_downloads'").fetchone()
        return row is None or row[0] == "1"

    def set_public_rom_downloads(self, enabled: bool, user_id: int, remote_ip: str) -> None:
        if type(enabled) is not bool:
            raise ValidationError("public_rom_downloads must be a boolean.")
        with self.connect() as db:
            db.execute("INSERT INTO site_settings(key,value) VALUES('public_rom_downloads',?) "
                       "ON CONFLICT(key) DO UPDATE SET value=excluded.value", ("1" if enabled else "0",))
            self._audit(db, "admin.public_rom_downloads", user_id, remote_ip, "enabled" if enabled else "disabled")

    def connect(self) -> sqlite3.Connection:
        db = sqlite3.connect(self.database_path, timeout=5.0)
        db.row_factory = sqlite3.Row
        db.execute("PRAGMA foreign_keys=ON")
        db.execute("PRAGMA busy_timeout=5000")
        return db

    def initialize(self) -> None:
        Path(self.database_path).parent.mkdir(parents=True, exist_ok=True)
        with self.connect() as db:
            db.executescript(self.schema_path.read_text(encoding="utf-8"))
            db.execute("BEGIN IMMEDIATE")
            from signup_terms import initialize as initialize_agreements
            initialize_agreements(db)
            audit_columns = {
                row["name"] for row in db.execute("PRAGMA table_info(audit_log)")
            }
            for name, column_type in (
                ("geo_status", "TEXT"),
                ("country_code", "TEXT"),
                ("country", "TEXT"),
                ("region", "TEXT"),
                ("city", "TEXT"),
                ("latitude", "REAL"),
                ("longitude", "REAL"),
                ("timezone", "TEXT"),
                ("asn", "INTEGER"),
                ("organization", "TEXT"),
                ("geo_checked_at", "INTEGER"),
            ):
                if name not in audit_columns:
                    db.execute(f"ALTER TABLE audit_log ADD COLUMN {name} {column_type}")
            db.execute(
                "CREATE INDEX IF NOT EXISTS audit_log_remote_ip "
                "ON audit_log(remote_ip,geo_status)"
            )
            # Expiring browser guests cascades through audit history. Without
            # this lookup, every expired account scans the entire audit table.
            db.execute(
                "CREATE INDEX IF NOT EXISTS audit_log_user_id ON audit_log(user_id)"
            )
            user_columns = {
                row["name"] for row in db.execute("PRAGMA table_info(users)")
            }
            for name in ("display_name_10", "display_name_7", "display_name_4", "fujinet_name"):
                if name not in user_columns:
                    db.execute(f"ALTER TABLE users ADD COLUMN {name} TEXT NOT NULL DEFAULT '' COLLATE NOCASE")
            db.execute(
                "UPDATE users SET "
                "display_name_10=CASE WHEN display_name_10='' THEN substr(display_name,1,10) ELSE display_name_10 END,"
                "display_name_7=CASE WHEN display_name_7='' THEN substr(display_name,1,7) ELSE display_name_7 END,"
                "display_name_4=CASE WHEN display_name_4='' THEN substr(display_name,1,4) ELSE display_name_4 END"
            )
            invite_columns = {
                row["name"] for row in db.execute("PRAGMA table_info(account_invites)")
            }
            if "device_label" not in invite_columns:
                db.execute("ALTER TABLE account_invites ADD COLUMN device_label TEXT NOT NULL DEFAULT ''")
            if "purpose" not in invite_columns:
                db.execute(
                    "ALTER TABLE account_invites ADD COLUMN purpose TEXT NOT NULL DEFAULT 'account' "
                    "CHECK(purpose IN ('account','device'))"
                )
            if "replaces_device_code_id" not in invite_columns:
                db.execute(
                    "ALTER TABLE account_invites ADD COLUMN replaces_device_code_id INTEGER "
                    "REFERENCES device_codes(id) ON DELETE SET NULL"
                )
            db.execute(
                "CREATE INDEX IF NOT EXISTS account_invites_replacement "
                "ON account_invites(replaces_device_code_id,state)"
            )
            certificate_columns = {
                row["name"] for row in db.execute("PRAGMA table_info(device_certificates)")
            }
            for name, column_type in (
                ("certificate_serial", "TEXT"),
                ("not_before_at", "INTEGER"),
                ("not_after_at", "INTEGER"),
            ):
                if name not in certificate_columns:
                    db.execute(f"ALTER TABLE device_certificates ADD COLUMN {name} {column_type}")
            db.execute(
                "CREATE INDEX IF NOT EXISTS device_certificates_expiry "
                "ON device_certificates(not_after_at)"
            )
            rom_columns = {
                row["name"] for row in db.execute("PRAGMA table_info(official_roms)")
            }
            if "build" not in rom_columns:
                db.execute("ALTER TABLE official_roms ADD COLUMN build INTEGER NOT NULL DEFAULT 1")
            if "published" not in rom_columns:
                db.execute("ALTER TABLE official_roms ADD COLUMN published INTEGER NOT NULL DEFAULT 1")
            if "release_notes" not in rom_columns:
                db.execute("ALTER TABLE official_roms ADD COLUMN release_notes TEXT NOT NULL DEFAULT ''")
            if "channel" not in rom_columns:
                db.execute("ALTER TABLE official_roms ADD COLUMN channel TEXT NOT NULL DEFAULT 'official'")
            if "category" not in rom_columns:
                db.execute("ALTER TABLE official_roms ADD COLUMN category TEXT NOT NULL DEFAULT 'games'")
            db.execute(
                "CREATE TABLE IF NOT EXISTS guest_passes ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT,"
                "label TEXT NOT NULL,"
                "code_hash TEXT NOT NULL UNIQUE,"
                "code_hint TEXT NOT NULL DEFAULT '',"
                "permissions TEXT NOT NULL DEFAULT '[]',"
                "note TEXT NOT NULL DEFAULT '',"
                "created_by INTEGER,"
                "created_at INTEGER NOT NULL,"
                "expires_at INTEGER,"
                "revoked_at INTEGER,"
                "last_used_at INTEGER)"
            )
            # Preserve the current release when upgrading older catalog databases.
            db.execute(
                "INSERT OR IGNORE INTO official_rom_releases("
                "rom_id,room_rom_id,build,version,release_notes,file_name,stored_name,"
                "file_size,sha256,uploaded_by,created_at) "
                "SELECT id,room_rom_id,build,version,release_notes,file_name,stored_name,"
                "file_size,sha256,uploaded_by,updated_at FROM official_roms"
            )
            migration = db.execute(
                "SELECT 1 FROM schema_meta WHERE key='safe_defaults_v2'"
            ).fetchone()
            if not migration:
                now = int(time.time())
                active_users = [
                    int(row["id"])
                    for row in db.execute(
                        "SELECT id FROM users WHERE status='active'"
                    )
                ]
                db.executemany(
                    "INSERT OR IGNORE INTO user_permissions"
                    "(user_id,permission,granted_at) VALUES(?,?,?)",
                    (
                        (user_id, permission, now)
                        for user_id in active_users
                        for permission in KNOWN_PERMISSIONS[:10]
                    ),
                )
                db.execute(
                    "INSERT INTO schema_meta(key,value) VALUES('safe_defaults_v2','1')"
                )
            lichess_migration = db.execute(
                "SELECT 1 FROM schema_meta WHERE key='safe_defaults_v3'"
            ).fetchone()
            if not lichess_migration:
                now = int(time.time())
                db.execute(
                    "INSERT OR IGNORE INTO user_permissions"
                    "(user_id,permission,granted_at) "
                    "SELECT id,'lichess.use',? FROM users WHERE status='active'",
                    (now,),
                )
                db.execute(
                    "INSERT INTO schema_meta(key,value) VALUES('safe_defaults_v3','1')"
                )

            self._migrate_browser_defaults(db)
            self._migrate_phone_defaults(db)

    def _migrate_phone_defaults(self, db: sqlite3.Connection) -> int:
        # Grant phone.use once to registered non-guest accounts; guests are never
        # granted phone access due to PSTN toll-abuse risk.
        if db.execute(
            "SELECT 1 FROM schema_meta WHERE key='phone_defaults_v1'"
        ).fetchone():
            return 0
        registered = (
            "SELECT u.id FROM users u WHERE u.status='active' AND NOT EXISTS ("
            "SELECT 1 FROM user_permissions p WHERE p.user_id=u.id "
            "AND p.permission IN ('browser.guest','browser.guest.isolated'))"
            " AND NOT EXISTS (SELECT 1 FROM account_invites i WHERE i.user_id=u.id "
            "AND i.purpose='account' AND i.note='Guest device registration')"
        )
        if db.execute(
            "SELECT 1 FROM sqlite_master WHERE type='table' AND name='browser_guests'"
        ).fetchone():
            registered += (
                " AND NOT EXISTS (SELECT 1 FROM browser_guests g WHERE g.user_id=u.id)"
            )
        now = int(time.time())
        granted = db.execute(
            "INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) "
            "SELECT id,'phone.use',? FROM (" + registered + ")",
            (now,),
        ).rowcount
        db.execute(
            "INSERT INTO schema_meta(key,value) VALUES('phone_defaults_v1','1')"
        )
        return granted

    def _migrate_browser_defaults(
        self,
        db: sqlite3.Connection,
        actor_user_id: int | None = None,
        remote_ip: str | None = None,
    ) -> int:
        # Run once: an administrator may revoke this default after the upgrade.
        if db.execute(
            "SELECT 1 FROM schema_meta WHERE key='browser_defaults_v1'"
        ).fetchone():
            return 0
        registered = (
            "SELECT u.id FROM users u WHERE NOT EXISTS ("
            "SELECT 1 FROM user_permissions p WHERE p.user_id=u.id "
            "AND p.permission IN ('browser.guest','browser.guest.isolated'))"
            " AND NOT EXISTS (SELECT 1 FROM account_invites i WHERE i.user_id=u.id "
            "AND i.purpose='account' AND i.note='Guest device registration')"
        )
        # Guest identities are owned by the bridge. Its table may not exist
        # when a fresh API database is initialized before the first bridge run.
        if db.execute(
            "SELECT 1 FROM sqlite_master WHERE type='table' AND name='browser_guests'"
        ).fetchone():
            registered += (
                " AND NOT EXISTS (SELECT 1 FROM browser_guests g WHERE g.user_id=u.id)"
            )
        now = int(time.time())
        granted = db.execute(
            "INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) "
            "SELECT id,'browser.use',? FROM (" + registered + ")",
            (now,),
        ).rowcount
        self._audit(
            db, "account.browser_defaults_migrated", actor_user_id, remote_ip,
            f"permission=browser.use;granted={granted}",
        )
        db.execute(
            "INSERT INTO schema_meta(key,value) VALUES('browser_defaults_v1','1')"
        )
        return granted

    def get_lichess_account(self, user_id: int, include_token: bool = False) -> dict | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT lichess_user_id,lichess_username,token_ciphertext,scopes,"
                "connected_at,updated_at FROM lichess_accounts WHERE user_id=?",
                (user_id,),
            ).fetchone()
        if not row:
            return None
        result = dict(row)
        result["scopes"] = result["scopes"].split()
        if not include_token:
            result.pop("token_ciphertext", None)
        return result

    def set_lichess_account(
        self,
        user_id: int,
        lichess_user_id: str,
        lichess_username: str,
        token: str,
        scopes: list[str],
        encryption_secret: str,
    ) -> None:
        now = int(time.time())
        encrypted = encrypt_token(token, encryption_secret)
        with self.connect() as db:
            db.execute(
                "INSERT INTO lichess_accounts("
                "user_id,lichess_user_id,lichess_username,token_ciphertext,scopes,"
                "connected_at,updated_at) VALUES(?,?,?,?,?,?,?) "
                "ON CONFLICT(user_id) DO UPDATE SET "
                "lichess_user_id=excluded.lichess_user_id,"
                "lichess_username=excluded.lichess_username,"
                "token_ciphertext=excluded.token_ciphertext,"
                "scopes=excluded.scopes,updated_at=excluded.updated_at",
                (
                    user_id,
                    lichess_user_id,
                    lichess_username,
                    encrypted,
                    " ".join(sorted(set(scopes))),
                    now,
                    now,
                ),
            )

    def delete_lichess_account(self, user_id: int) -> bool:
        with self.connect() as db:
            cursor = db.execute(
                "DELETE FROM lichess_accounts WHERE user_id=?", (user_id,)
            )
            return cursor.rowcount > 0

    def get_default_lichess_account(self, include_token: bool = False) -> dict | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT lichess_user_id,lichess_username,token_ciphertext,scopes,"
                "connected_at,updated_at FROM lichess_default_account WHERE id=1"
            ).fetchone()
        if not row:
            return None
        result = dict(row)
        result["scopes"] = result["scopes"].split()
        if not include_token:
            result.pop("token_ciphertext", None)
        return result

    def set_default_lichess_account(
        self,
        lichess_user_id: str,
        lichess_username: str,
        token: str,
        scopes: list[str],
        encryption_secret: str,
    ) -> None:
        now = int(time.time())
        encrypted = encrypt_token(token, encryption_secret)
        with self.connect() as db:
            db.execute(
                "INSERT INTO lichess_default_account("
                "id,lichess_user_id,lichess_username,token_ciphertext,scopes,"
                "connected_at,updated_at) VALUES(1,?,?,?,?,?,?) "
                "ON CONFLICT(id) DO UPDATE SET "
                "lichess_user_id=excluded.lichess_user_id,"
                "lichess_username=excluded.lichess_username,"
                "token_ciphertext=excluded.token_ciphertext,"
                "scopes=excluded.scopes,updated_at=excluded.updated_at",
                (
                    lichess_user_id,
                    lichess_username,
                    encrypted,
                    " ".join(sorted(set(scopes))),
                    now,
                    now,
                ),
            )

    def delete_default_lichess_account(self) -> bool:
        with self.connect() as db:
            cursor = db.execute("DELETE FROM lichess_default_account WHERE id=1")
            return cursor.rowcount > 0

    @staticmethod
    def _validate_sip_host(host: str) -> str:
        cleaned = str(host or "").strip().lower()
        if not cleaned or ".." in cleaned or not SIP_HOST_RE.fullmatch(cleaned):
            raise ValidationError("Enter a valid SIP server hostname or IPv4 address.")
        return cleaned

    @staticmethod
    def _validate_public_sip_host(host: str) -> str:
        cleaned = AccountStore._validate_sip_host(host)
        refusal = "Your SIP server must be a public internet host, not a local or private address."
        if cleaned == "localhost" or cleaned.endswith(_LOCAL_HOST_SUFFIXES):
            raise ValidationError(refusal)
        try:
            # inet_aton reads every numeric form the resolver does ("127.1",
            # "2130706433", "0x7f.1"), so none of them slips past as a "name".
            packed = socket.inet_aton(cleaned)
        except OSError:
            return cleaned  # a DNS name: the gateway checks where it resolves at dial time
        if not ipaddress.IPv4Address(packed).is_global:
            raise ValidationError(refusal)
        return cleaned

    @staticmethod
    def _validate_sip_port(port: object) -> int:
        try:
            value = int(port)
        except (TypeError, ValueError) as exc:
            raise ValidationError("SIP port must be between 1 and 65535.") from exc
        if value < 1 or value > 65535:
            raise ValidationError("SIP port must be between 1 and 65535.")
        return value

    @staticmethod
    def _validate_sip_username(username: str) -> str:
        cleaned = str(username or "").strip()
        if not cleaned or not SIP_USER_RE.fullmatch(cleaned):
            raise ValidationError("Enter a valid SIP username (1–64 characters, no spaces or @/:;).")
        return cleaned

    @staticmethod
    def _validate_sip_password(password: str) -> str:
        raw = str(password or "")
        if not raw or len(raw) > 128 or any(ch in raw for ch in ("\r", "\n", "\x00")):
            raise ValidationError("Enter a valid SIP password (1–128 characters).")
        return raw

    @staticmethod
    def _validate_caller_id(caller_id: str) -> str:
        cleaned = str(caller_id or "").strip()
        if len(cleaned) > 32 or not SIP_CID_RE.fullmatch(cleaned):
            raise ValidationError("Caller ID may contain up to 32 letters, digits, spaces, +, -, ., (, ).")
        return cleaned

    @staticmethod
    def _validate_provider_label(label: str, default: str = "") -> str:
        cleaned = str(label or "").strip() or default
        if len(cleaned) > 40 or any(ord(c) < 32 or ord(c) == 127 for c in cleaned):
            raise ValidationError("Provider label must be 40 printable characters or fewer.")
        return cleaned

    @staticmethod
    def _validate_prefix_csv(raw: str) -> str:
        parts: list[str] = []
        seen: set[str] = set()
        for item in str(raw or "").split(","):
            token = item.strip().lstrip("+")
            if not token:
                continue
            if not SIP_PREFIX_RE.fullmatch(token):
                raise ValidationError(f"Invalid numeric prefix: {token!r}.")
            if token not in seen:
                seen.add(token)
                parts.append(token)
        if len(parts) > 64:
            raise ValidationError("At most 64 prefixes may be configured.")
        return ",".join(parts)

    @staticmethod
    def _utc_today() -> str:
        return time.strftime("%Y-%m-%d", time.gmtime())

    def is_guest_user(self, user_id: int) -> bool:
        with self.connect() as db:
            if db.execute(
                "SELECT 1 FROM user_permissions WHERE user_id=? "
                "AND permission IN ('browser.guest','browser.guest.isolated')",
                (user_id,),
            ).fetchone():
                return True
            if db.execute(
                "SELECT 1 FROM account_invites WHERE user_id=? "
                "AND purpose='account' AND note='Guest device registration'",
                (user_id,),
            ).fetchone():
                return True
            if db.execute(
                "SELECT 1 FROM sqlite_master WHERE type='table' AND name='browser_guests'"
            ).fetchone():
                if db.execute(
                    "SELECT 1 FROM browser_guests WHERE user_id=?", (user_id,)
                ).fetchone():
                    return True
        return False

    def get_phone_sip_account(self, user_id: int, include_password: bool = False) -> dict | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT provider_label,sip_host,sip_port,sip_username,"
                "password_ciphertext,caller_id,created_at,updated_at "
                "FROM phone_sip_accounts WHERE user_id=?",
                (user_id,),
            ).fetchone()
        if not row:
            return None
        result = dict(row)
        result["has_password"] = bool(result.get("password_ciphertext"))
        if not include_password:
            result.pop("password_ciphertext", None)
        return result

    def set_phone_sip_account(
        self,
        user_id: int,
        sip_host: str,
        sip_port: int,
        sip_username: str,
        sip_password: str | None,
        caller_id: str,
        provider_label: str,
        encryption_secret: str,
        *,
        allow_private_host: bool = False,
    ) -> dict:
        # allow_private_host is for local tests only; the API never passes it.
        host = (
            self._validate_sip_host(sip_host)
            if allow_private_host
            else self._validate_public_sip_host(sip_host)
        )
        port = self._validate_sip_port(sip_port)
        username = self._validate_sip_username(sip_username)
        cid = self._validate_caller_id(caller_id)
        label = self._validate_provider_label(provider_label, default=host[:40])
        now = int(time.time())
        with self.connect() as db:
            existing = db.execute(
                "SELECT password_ciphertext FROM phone_sip_accounts WHERE user_id=?",
                (user_id,),
            ).fetchone()
            if sip_password:
                encrypted = encrypt_phone_secret(
                    self._validate_sip_password(sip_password), encryption_secret
                )
            elif existing and existing["password_ciphertext"]:
                encrypted = str(existing["password_ciphertext"])
            else:
                raise ValidationError("Enter a SIP password.")
            db.execute(
                "INSERT INTO phone_sip_accounts("
                "user_id,provider_label,sip_host,sip_port,sip_username,"
                "password_ciphertext,caller_id,created_at,updated_at) "
                "VALUES(?,?,?,?,?,?,?,?,?) "
                "ON CONFLICT(user_id) DO UPDATE SET "
                "provider_label=excluded.provider_label,"
                "sip_host=excluded.sip_host,"
                "sip_port=excluded.sip_port,"
                "sip_username=excluded.sip_username,"
                "password_ciphertext=excluded.password_ciphertext,"
                "caller_id=excluded.caller_id,"
                "updated_at=excluded.updated_at",
                (user_id, label, host, port, username, encrypted, cid, now, now),
            )
        return self.get_phone_sip_account(user_id) or {}

    def delete_phone_sip_account(self, user_id: int) -> bool:
        with self.connect() as db:
            cursor = db.execute(
                "DELETE FROM phone_sip_accounts WHERE user_id=?", (user_id,)
            )
            return cursor.rowcount > 0

    def get_phone_shared_trunk(self, include_password: bool = False) -> dict:
        with self.connect() as db:
            row = db.execute(
                "SELECT enabled,provider_label,sip_host,sip_port,sip_username,"
                "password_ciphertext,caller_id,daily_limit_sec,max_call_sec,"
                "max_concurrent,allowed_prefixes,blocked_prefixes,updated_at "
                "FROM phone_shared_trunk WHERE id=1"
            ).fetchone()
        if not row:
            result = {
                "enabled": False,
                "configured": False,
                "provider_label": "VoIP.ms",
                "sip_host": "",
                "sip_port": 5060,
                "sip_username": "",
                "has_password": False,
                "caller_id": "",
                "daily_limit_sec": 300,
                "max_call_sec": 180,
                "max_concurrent": 2,
                "allowed_prefixes": "1",
                "blocked_prefixes": DEFAULT_PHONE_BLOCKED_PREFIXES,
                "updated_at": 0,
            }
            if include_password:
                result["password_ciphertext"] = ""
            return result
        result = dict(row)
        result["enabled"] = bool(result["enabled"])
        has_pw = bool(result.get("password_ciphertext"))
        result["has_password"] = has_pw
        result["configured"] = bool(
            result["sip_host"] and result["sip_username"] and has_pw
        )
        if not include_password:
            result.pop("password_ciphertext", None)
        return result

    def set_phone_shared_trunk(
        self,
        *,
        enabled: bool,
        provider_label: str,
        sip_host: str,
        sip_port: int,
        sip_username: str,
        sip_password: str | None,
        clear_password: bool,
        caller_id: str,
        daily_limit_sec: int,
        max_call_sec: int,
        max_concurrent: int,
        allowed_prefixes: str,
        blocked_prefixes: str,
        encryption_secret: str,
    ) -> dict:
        label = self._validate_provider_label(provider_label, default="VoIP.ms")
        host_raw = str(sip_host or "").strip()
        host = self._validate_sip_host(host_raw) if host_raw else ""
        port = self._validate_sip_port(sip_port)
        user_raw = str(sip_username or "").strip()
        username = self._validate_sip_username(user_raw) if user_raw else ""
        cid = self._validate_caller_id(caller_id)
        try:
            daily_sec = int(daily_limit_sec)
            max_sec = int(max_call_sec)
            conc = int(max_concurrent)
        except (TypeError, ValueError) as exc:
            raise ValidationError("Quota and concurrency limits must be integers.") from exc
        if daily_sec < 0 or daily_sec > 86400:
            raise ValidationError("Daily limit must be between 0 and 86400 seconds.")
        if max_sec < 15 or max_sec > 3600:
            raise ValidationError("Max call length must be between 15 and 3600 seconds.")
        if conc < 1 or conc > 32:
            raise ValidationError("Max concurrent calls must be between 1 and 32.")
        # An empty allow list is stored as the safe default (NANP only), which is
        # also what the gateway enforces for it; it never means "any number".
        allowed = self._validate_prefix_csv(allowed_prefixes) or "1"
        blocked = self._validate_prefix_csv(blocked_prefixes)
        now = int(time.time())
        with self.connect() as db:
            existing = db.execute(
                "SELECT password_ciphertext FROM phone_shared_trunk WHERE id=1"
            ).fetchone()
            if clear_password:
                encrypted = ""
            elif sip_password:
                encrypted = encrypt_phone_secret(
                    self._validate_sip_password(sip_password), encryption_secret
                )
            elif existing:
                encrypted = str(existing["password_ciphertext"] or "")
            else:
                encrypted = ""
            if enabled and not (host and username and encrypted):
                raise ValidationError(
                    "SIP server, username, and password are required before enabling the shared trunk."
                )
            db.execute(
                "INSERT INTO phone_shared_trunk("
                "id,enabled,provider_label,sip_host,sip_port,sip_username,"
                "password_ciphertext,caller_id,daily_limit_sec,max_call_sec,"
                "max_concurrent,allowed_prefixes,blocked_prefixes,updated_at) "
                "VALUES(1,?,?,?,?,?,?,?,?,?,?,?,?,?) "
                "ON CONFLICT(id) DO UPDATE SET "
                "enabled=excluded.enabled,"
                "provider_label=excluded.provider_label,"
                "sip_host=excluded.sip_host,"
                "sip_port=excluded.sip_port,"
                "sip_username=excluded.sip_username,"
                "password_ciphertext=excluded.password_ciphertext,"
                "caller_id=excluded.caller_id,"
                "daily_limit_sec=excluded.daily_limit_sec,"
                "max_call_sec=excluded.max_call_sec,"
                "max_concurrent=excluded.max_concurrent,"
                "allowed_prefixes=excluded.allowed_prefixes,"
                "blocked_prefixes=excluded.blocked_prefixes,"
                "updated_at=excluded.updated_at",
                (
                    1 if enabled else 0,
                    label,
                    host,
                    port,
                    username,
                    encrypted,
                    cid,
                    daily_sec,
                    max_sec,
                    conc,
                    allowed,
                    blocked,
                    now,
                ),
            )
        return self.get_phone_shared_trunk()

    def get_phone_usage_today(self, user_id: int, usage_date: str | None = None) -> dict:
        day = usage_date or self._utc_today()
        with self.connect() as db:
            row = db.execute(
                "SELECT used_seconds,call_count,last_call_at "
                "FROM phone_daily_usage WHERE user_id=? AND usage_date=?",
                (user_id, day),
            ).fetchone()
        if not row:
            return {"usage_date": day, "used_seconds": 0, "call_count": 0, "last_call_at": 0}
        return {
            "usage_date": day,
            "used_seconds": int(row["used_seconds"]),
            "call_count": int(row["call_count"]),
            "last_call_at": int(row["last_call_at"]),
        }

    def get_phone_admin_summary(self, usage_date: str | None = None) -> dict:
        day = usage_date or self._utc_today()
        with self.connect() as db:
            agg = db.execute(
                "SELECT COUNT(*) AS users_today,"
                "COALESCE(SUM(used_seconds),0) AS total_seconds,"
                "COALESCE(SUM(call_count),0) AS total_calls "
                "FROM phone_daily_usage WHERE usage_date=?",
                (day,),
            ).fetchone()
            personal_count = db.execute(
                "SELECT COUNT(*) FROM phone_sip_accounts"
            ).fetchone()[0]
            recent = db.execute(
                "SELECT l.id,u.display_name,l.trunk_kind,l.dialed_masked,"
                "l.status,l.duration_sec,l.started_at,l.ended_at "
                "FROM phone_call_log l JOIN users u ON u.id=l.user_id "
                "ORDER BY l.started_at DESC, l.id DESC LIMIT 20"
            ).fetchall()
        return {
            "usage_date": day,
            "users_today": int(agg["users_today"]),
            "total_seconds_today": int(agg["total_seconds"]),
            "total_calls_today": int(agg["total_calls"]),
            "personal_sip_users": int(personal_count),
            "recent_calls": [dict(r) for r in recent],
        }

    def audit(
        self,
        user_id: int | None,
        event: str,
        remote_ip: str,
        detail: str | None = None,
    ) -> None:
        with self.connect() as db:
            self._audit(db, event, user_id, remote_ip, detail)

    @staticmethod
    def validate_name(display_name: str) -> str:
        name = display_name.strip()
        if not NAME_RE.fullmatch(name):
            raise ValidationError(
                "Display name must be 3–13 characters using letters, numbers, _ or -."
            )
        return name

    @staticmethod
    def validate_name_alias(value: str | None, max_len: int, fallback: str) -> str:
        alias = (value or "").strip()
        if not alias:
            alias = fallback[:max_len]
        if len(alias) > max_len or not NAME_ALIAS_RE.fullmatch(alias):
            raise ValidationError(
                f"{max_len}-character game name must use 1–{max_len} letters, numbers, _ or -."
            )
        return alias

    def validate_name_set(
        self, display_name: str, name10: str | None = None,
        name7: str | None = None, name4: str | None = None
    ) -> tuple[str, str, str, str]:
        full = self.validate_name(display_name)
        return (
            full,
            self.validate_name_alias(name10, 10, full),
            self.validate_name_alias(name7, 7, full),
            self.validate_name_alias(name4, 4, full),
        )

    def device_digest(self, code: str) -> str:
        return hmac.new(
            self.device_pepper,
            code.encode("ascii"),
            hashlib.sha256,
        ).hexdigest()

    def recovery_digest(self, code: str) -> str:
        normalized = code.replace("-", "").strip().upper()
        return hmac.new(
            self.device_pepper,
            b"recovery:" + normalized.encode("ascii", "ignore"),
            hashlib.sha256,
        ).hexdigest()

    @staticmethod
    def new_recovery_code() -> str:
        raw = "".join(secrets.choice(RECOVERY_ALPHABET) for _ in range(24))
        return "-".join(raw[index : index + 4] for index in range(0, 24, 4))

    @staticmethod
    def normalize_invite_code(code: str) -> str:
        normalized = str(code or "").replace("-", "").replace(" ", "").strip().upper()
        if len(normalized) != 4 + INVITE_RANDOM_CHARS or not normalized.startswith("UZEN"):
            raise AuthenticationError("Invalid enrollment invitation.")
        if any(ch not in INVITE_ALPHABET for ch in normalized[4:]):
            raise AuthenticationError("Invalid enrollment invitation.")
        return normalized

    def invite_digest(self, code: str) -> str:
        normalized = self.normalize_invite_code(code)
        return hmac.new(
            self.device_pepper,
            b"invite:" + normalized.encode("ascii"),
            hashlib.sha256,
        ).hexdigest()

    @staticmethod
    def new_invite_code() -> str:
        raw = "".join(secrets.choice(INVITE_ALPHABET) for _ in range(INVITE_RANDOM_CHARS))
        return "UZEN-" + "-".join(raw[index:index + 4] for index in range(0, len(raw), 4))

    def create_invite(
        self, display_name: str, *, expires_seconds: int = 7 * 86400,
        created_by: int | None = None, note: str = "", remote_ip: str | None = None
    ) -> tuple[dict, str]:
        display_name = self.validate_name(display_name)
        if expires_seconds < 300 or expires_seconds > 90 * 86400:
            raise ValidationError("Invite lifetime must be between 5 minutes and 90 days.")
        note = str(note or "").strip()
        if len(note) > 160 or any(ord(ch) < 32 and ch not in "\t" for ch in note):
            raise ValidationError("Invite note is too long or contains invalid characters.")
        now = int(time.time())
        expires_at = now + int(expires_seconds)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            if db.execute("SELECT 1 FROM users WHERE display_name=?", (display_name,)).fetchone():
                raise ConflictError("That display name is already in use.")
            db.execute(
                "UPDATE account_invites SET state='expired' "
                "WHERE state='new' AND expires_at<?", (now,)
            )
            if db.execute(
                "SELECT 1 FROM account_invites WHERE display_name=? "
                "AND state IN ('new','enrolling')", (display_name,)
            ).fetchone():
                raise ConflictError("That display name already has a live invitation.")
            for _ in range(100):
                code = self.new_invite_code()
                try:
                    cursor = db.execute(
                        "INSERT INTO account_invites(token_hash,display_name,purpose,state,created_by,note,created_at,expires_at) "
                        "VALUES(?,?,'account','new',?,?,?,?)",
                        (self.invite_digest(code), display_name, created_by, note, now, expires_at),
                    )
                    invite_id = int(cursor.lastrowid)
                    break
                except sqlite3.IntegrityError:
                    continue
            else:
                raise AccountError("Unable to allocate an enrollment invitation.")
            self._audit(db, "account.invite_created", created_by, remote_ip, f"invite={invite_id};display={display_name}")
        return ({"id": invite_id, "display_name": display_name, "state": "new", "created_at": now, "expires_at": expires_at, "note": note}, code)

    def create_device_invite(
        self, user_id: int, *, expires_seconds: int = 7 * 86400,
        created_by: int | None = None, note: str = "", remote_ip: str | None = None
    ) -> tuple[dict, str]:
        if expires_seconds < 300 or expires_seconds > 90 * 86400:
            raise ValidationError("Invite lifetime must be between 5 minutes and 90 days.")
        note = str(note or "").strip()
        if len(note) > 160 or any(ord(ch) < 32 and ch not in "\t" for ch in note):
            raise ValidationError("Invite note is too long or contains invalid characters.")
        now = int(time.time()); expires_at = now + int(expires_seconds)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            user = db.execute(
                "SELECT id,display_name,status FROM users WHERE id=?", (int(user_id),)
            ).fetchone()
            if not user or user["status"] != "active":
                raise ValidationError("Active user not found.")
            db.execute(
                "UPDATE account_invites SET state='expired' WHERE state='new' AND expires_at<?",
                (now,),
            )
            active_devices = int(db.execute(
                "SELECT COUNT(*) FROM device_codes WHERE user_id=? AND revoked_at IS NULL "
                "AND id NOT IN (SELECT device_id FROM development_certificates)",
                (int(user_id),),
            ).fetchone()[0])
            pending_devices = int(db.execute(
                "SELECT COUNT(*) FROM account_invites WHERE user_id=? AND purpose='device' "
                "AND state IN ('new','enrolling')", (int(user_id),),
            ).fetchone()[0])
            if active_devices + pending_devices >= 10:
                raise ValidationError("A user may have at most 10 active or pending devices.")
            if pending_devices:
                raise ConflictError("That account already has a live device invitation.")
            display_name = str(user["display_name"])
            for _ in range(100):
                code = self.new_invite_code()
                try:
                    cursor = db.execute(
                        "INSERT INTO account_invites(token_hash,display_name,purpose,state,user_id,created_by,note,created_at,expires_at) "
                        "VALUES(?,?,'device','new',?,?,?, ?,?)",
                        (self.invite_digest(code), display_name, int(user_id), created_by, note, now, expires_at),
                    )
                    invite_id = int(cursor.lastrowid); break
                except sqlite3.IntegrityError:
                    continue
            else:
                raise AccountError("Unable to allocate a device enrollment invitation.")
            self._audit(
                db, "device.invite_created", created_by, remote_ip,
                f"invite={invite_id};target_user={int(user_id)}",
            )
        return ({"id":invite_id,"display_name":display_name,"purpose":"device","state":"new",
                 "user_id":int(user_id),"created_at":now,"expires_at":expires_at,"note":note}, code)

    def create_replacement_invite(
        self, user_id: int, device_id: int, *, expires_seconds: int = 7 * 86400,
        created_by: int | None = None, note: str = "", remote_ip: str | None = None
    ) -> tuple[dict, str]:
        """Issue a transactional replacement/renewal invitation for one device.

        The old device remains valid until the replacement certificate proves
        possession.  The new candidate device is revoked automatically if the
        invitation is revoked or expires before proof.
        """
        if expires_seconds < 300 or expires_seconds > 90 * 86400:
            raise ValidationError("Invite lifetime must be between 5 minutes and 90 days.")
        note = str(note or "").strip()
        if len(note) > 160 or any(ord(ch) < 32 and ch not in "\t" for ch in note):
            raise ValidationError("Invite note is too long or contains invalid characters.")
        now = int(time.time()); expires_at = now + int(expires_seconds)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            user = db.execute(
                "SELECT id,display_name,status FROM users WHERE id=?", (int(user_id),)
            ).fetchone()
            if not user or user["status"] != "active":
                raise ValidationError("Active user not found.")
            old = db.execute(
                "SELECT d.id,d.label FROM device_codes d "
                "JOIN device_certificates c ON c.device_code_id=d.id "
                "WHERE d.id=? AND d.user_id=? AND d.revoked_at IS NULL "
                "AND NOT EXISTS(SELECT 1 FROM account_invites source "
                "WHERE source.device_code_id=d.id AND source.state!='active')",
                (int(device_id), int(user_id)),
            ).fetchone()
            if not old:
                raise ValidationError("Active certificate device not found.")
            db.execute(
                "UPDATE account_invites SET state='expired' "
                "WHERE state='new' AND expires_at<?", (now,),
            )
            if db.execute(
                "SELECT 1 FROM account_invites WHERE replaces_device_code_id=? "
                "AND state IN ('new','enrolling')", (int(device_id),),
            ).fetchone():
                raise ConflictError("That device already has a live replacement invitation.")
            display_name = str(user["display_name"])
            for _ in range(100):
                code = self.new_invite_code()
                try:
                    cursor = db.execute(
                        "INSERT INTO account_invites("
                        "token_hash,display_name,purpose,state,user_id,replaces_device_code_id,"
                        "created_by,note,created_at,expires_at) "
                        "VALUES(?,?,'device','new',?,?,?,?,?,?)",
                        (self.invite_digest(code), display_name, int(user_id), int(device_id),
                         created_by, note, now, expires_at),
                    )
                    invite_id = int(cursor.lastrowid); break
                except sqlite3.IntegrityError:
                    continue
            else:
                raise AccountError("Unable to allocate a replacement invitation.")
            self._audit(
                db, "device.replacement_invite_created", created_by, remote_ip,
                f"invite={invite_id};target_user={int(user_id)};old_device={int(device_id)}",
            )
        return ({
            "id": invite_id, "display_name": display_name, "purpose": "device",
            "state": "new", "user_id": int(user_id),
            "replaces_device_code_id": int(device_id), "replaces_device_label": str(old["label"]),
            "created_at": now, "expires_at": expires_at, "note": note,
        }, code)

    def list_invites(self, include_terminal: bool = False, user_id: int | None = None) -> list[dict]:
        now = int(time.time())
        with self.connect() as db:
            db.execute(
                "UPDATE account_invites SET state='expired' "
                "WHERE state='new' AND expires_at<?", (now,)
            )
            where = "" if include_terminal else "WHERE i.state IN ('new','enrolling')"
            params = ()
            if user_id is not None:
                where += (" AND " if where else "WHERE ") + "i.user_id=? AND i.purpose='device'"
                params = (int(user_id),)
            return [
                dict(row) for row in db.execute(
                    "SELECT i.id,i.display_name,i.purpose,i.state,i.user_id,i.device_code_id,"
                    "i.replaces_device_code_id,i.note,i.created_at,i.expires_at,i.started_at,"
                    "i.activated_at,i.revoked_at,u.display_name AS account_name,"
                    "rd.label AS replaces_device_label FROM account_invites i "
                    "LEFT JOIN users u ON u.id=i.user_id "
                    "LEFT JOIN device_codes rd ON rd.id=i.replaces_device_code_id "
                    + where + " ORDER BY i.id DESC", params
                )
            ]

    def expire_invites(self, now: int | None = None) -> list[tuple[int, str]]:
        cutoff = int(time.time()) if now is None else int(now)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            rows = db.execute(
                "SELECT id,user_id,device_code_id,bundle_file_name FROM account_invites "
                "WHERE state IN ('new','enrolling') AND expires_at<?", (cutoff,)
            ).fetchall()
            for row in rows:
                db.execute(
                    "UPDATE account_invites SET state='expired' WHERE id=?",
                    (int(row["id"]),),
                )
                if row["device_code_id"] is not None:
                    db.execute(
                        "UPDATE device_codes SET revoked_at=? WHERE id=? AND revoked_at IS NULL",
                        (cutoff, int(row["device_code_id"])),
                    )
                if row["user_id"] is not None:
                    db.execute(
                        "UPDATE users SET status='suspended',updated_at=? "
                        "WHERE id=? AND status='pending'",
                        (cutoff, int(row["user_id"])),
                    )
            return [
                (int(row["id"]), str(row["bundle_file_name"]))
                for row in rows if row["bundle_file_name"]
            ]

    def terminal_invite_bundles(self) -> list[tuple[int, str]]:
        with self.connect() as db:
            return [
                (int(row["id"]), str(row["bundle_file_name"]))
                for row in db.execute(
                    "SELECT id,bundle_file_name FROM account_invites "
                    "WHERE bundle_file_name IS NOT NULL AND state IN ('active','revoked','expired')"
                )
            ]

    def clear_invite_bundle(self, invite_id: int, file_name: str) -> None:
        with self.connect() as db:
            db.execute(
                "UPDATE account_invites SET bundle_file_name=NULL WHERE id=? AND bundle_file_name=?",
                (int(invite_id), file_name),
            )

    def revoke_invite(
        self, invite_id: int, *, actor_user_id: int | None = None,
        remote_ip: str | None = None, owner_user_id: int | None = None
    ) -> bool:
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute(
                "SELECT user_id,device_code_id,state,purpose FROM account_invites WHERE id=?", (int(invite_id),)
            ).fetchone()
            if owner_user_id is not None and (not row or row["user_id"] != int(owner_user_id) or row["purpose"] != "device"):
                return False
            if not row or row["state"] in {"active", "revoked", "expired"}:
                return False
            cursor = db.execute(
                "UPDATE account_invites SET state='revoked',revoked_at=? WHERE id=?",
                (now, int(invite_id)),
            )
            # A started-but-unactivated candidate certificate must stop authenticating.
            # Pending account invitations also suspend their not-yet-activated account.
            if row["device_code_id"] is not None:
                db.execute(
                    "UPDATE device_codes SET revoked_at=? WHERE id=? AND revoked_at IS NULL",
                    (now, int(row["device_code_id"])),
                )
            if row["user_id"] is not None:
                db.execute(
                    "UPDATE users SET status='suspended',updated_at=? "
                    "WHERE id=? AND status='pending'", (now, int(row["user_id"]))
                )
            self._audit(
                db, "account.invite_revoked", actor_user_id, remote_ip,
                f"invite={int(invite_id)};target_user={row['user_id'] if row['user_id'] is not None else ''}",
            )
            return cursor.rowcount > 0

    @staticmethod
    def validate_device_label(label: str) -> str:
        label = label.strip()
        if not label or len(label) > 40 or any(ord(ch) < 32 or ord(ch) == 127 for ch in label):
            raise ValidationError("Device name must be 1-40 printable characters.")
        return label

    def redeem_invite(self, code: str, credential_factory, remote_ip: str | None = None) -> dict:
        """Start or resume exactly one pending certificate enrollment.

        credential_factory(display_name, recovery_code) returns either
        (bundle_file_name, pubkey_sha256_bytes) or that pair plus exact X.509
        not-before, not-after, and serial metadata. The clear recovery code and
        private key live only in that mode-0600 temporary bundle.
        """
        return self._redeem_invite_hash(self.invite_digest(code), credential_factory, remote_ip)

    def redeem_pair_invite(self, token: str, credential_factory, remote_ip=None) -> dict:
        from device_pairing import PairingStore
        digest = PairingStore(self)._digest(token)
        with self.connect() as db:
            row = db.execute(
                "SELECT i.token_hash FROM device_pairing p JOIN account_invites i ON i.id=p.invite_id "
                "LEFT JOIN users u ON u.id=i.user_id "
                "WHERE p.token_hash=? AND p.state='approved' AND p.expires_at>? "
                "AND (i.user_id IS NULL OR u.status IN ('active','pending'))",
                (digest, int(time.time()))).fetchone()
        if not row:
            raise AuthenticationError("Invalid pairing session.")
        return self._redeem_invite_hash(row["token_hash"], credential_factory, remote_ip)

    def _redeem_invite_hash(self, token_hash, credential_factory, remote_ip):
        now = int(time.time())
        with self.connect() as db:
            row = db.execute(
                "SELECT * FROM account_invites WHERE token_hash=?", (token_hash,)
            ).fetchone()
        if not row:
            raise AuthenticationError("Invalid enrollment invitation.")
        if row["state"] == "enrolling":
            if int(row["expires_at"]) < now:
                raise ValidationError("Enrollment invitation has expired.")
            return dict(row)
        if row["state"] == "active":
            raise ConflictError("Enrollment invitation has already been completed.")
        if row["state"] == "revoked":
            raise AuthenticationError("Invalid enrollment invitation.")
        if row["state"] == "expired" or int(row["expires_at"]) < now:
            with self.connect() as db:
                db.execute(
                    "UPDATE account_invites SET state='expired' WHERE id=? AND state='new'",
                    (int(row["id"]),),
                )
            raise ValidationError("Enrollment invitation has expired.")

        purpose = str(row["purpose"] or "account")
        if purpose == "account":
            from signup_terms import invitation_pending
            with self.connect() as db:invitation_pending(db, row)
        recovery_code = self.new_recovery_code() if purpose == "account" else ""
        # Console-created accounts intentionally have no user-known password.
        password_hash = (
            hash_password(secrets.token_urlsafe(32), self.scrypt_n)
            if purpose == "account" else None
        )
        credential = credential_factory(str(row["display_name"]), recovery_code)
        if len(credential) == 2:
            bundle_file_name, pubkey_sha256 = credential
            cert_not_before = cert_not_after = None
            cert_serial = None
        elif len(credential) == 5:
            bundle_file_name, pubkey_sha256, cert_not_before, cert_not_after, cert_serial = credential
        else:
            raise ValueError("credential factory returned invalid enrollment data")
        if (not bundle_file_name or bundle_file_name != Path(bundle_file_name).name
                or len(bundle_file_name) > 128 or len(pubkey_sha256) != 32):
            raise ValueError("credential factory returned invalid enrollment data")
        if cert_not_before is not None:
            cert_not_before = int(cert_not_before); cert_not_after = int(cert_not_after)
            cert_serial = str(cert_serial or "").upper()
            if cert_not_after <= cert_not_before or not cert_serial or any(
                ch not in "0123456789ABCDEF" for ch in cert_serial
            ):
                raise ValueError("credential factory returned invalid certificate metadata")

        candidate_is_used = False
        try:
            with self.connect() as db:
                db.execute("BEGIN IMMEDIATE")
                current = db.execute(
                    "SELECT * FROM account_invites WHERE token_hash=?", (token_hash,)
                ).fetchone()
                if not current:
                    raise AuthenticationError("Invalid enrollment invitation.")
                if current["state"] == "enrolling":
                    return dict(current)
                if current["state"] != "new":
                    raise ConflictError("Enrollment invitation is no longer available.")
                if int(current["expires_at"]) < now:
                    db.execute(
                        "UPDATE account_invites SET state='expired' WHERE id=?",
                        (int(current["id"]),),
                    )
                    raise ValidationError("Enrollment invitation has expired.")
                display_name = str(current["display_name"])
                purpose = str(current["purpose"] or "account")
                replaces_device_id = int(current["replaces_device_code_id"] or 0)
                device_label = "Uzebox enrollment"
                if purpose == "account":
                    if db.execute(
                        "SELECT 1 FROM users WHERE display_name=?", (display_name,)
                    ).fetchone():
                        raise ConflictError("That display name is already in use.")
                    invitation_pending(db, current)
                    legacy_email = f"invite-{secrets.token_hex(16)}@invalid"
                    cursor = db.execute(
                        "INSERT INTO users(email,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,email_verified_at,created_at,updated_at) "
                        "VALUES(?,?,?,?,?,?,'pending',NULL,?,?)",
                        (legacy_email, display_name, display_name[:10], display_name[:7], display_name[:4], password_hash, now, now),
                    )
                    user_id = int(cursor.lastrowid)
                    from signup_terms import transfer as transfer_agreement
                    transfer_agreement(db, user_id, "invitation", current["token_hash"])
                    db.executemany(
                        "INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",
                        ((user_id, permission, now) for permission in DEFAULT_PERMISSIONS
                         if permission != "browser.use" or current["note"] != "Guest device registration"),
                    )
                    db.execute(
                        "INSERT INTO account_recovery_codes(user_id,code_hash,created_at) VALUES(?,?,?)",
                        (user_id, self.recovery_digest(recovery_code), now),
                    )
                elif purpose == "device":
                    user_id = int(current["user_id"] or 0)
                    target = db.execute(
                        "SELECT display_name,status FROM users WHERE id=?", (user_id,)
                    ).fetchone()
                    if not target or target["status"] != "active" or str(target["display_name"]).casefold() != display_name.casefold():
                        raise ConflictError("Target account is unavailable.")
                    if replaces_device_id:
                        old_device = db.execute(
                            "SELECT d.label FROM device_codes d "
                            "JOIN device_certificates c ON c.device_code_id=d.id "
                            "WHERE d.id=? AND d.user_id=? AND d.revoked_at IS NULL",
                            (replaces_device_id, user_id),
                        ).fetchone()
                        if not old_device:
                            raise ConflictError("The device being replaced is no longer active.")
                        device_label = str(old_device["label"])
                    else:
                        active = int(db.execute(
                            "SELECT COUNT(*) FROM device_codes WHERE user_id=? AND revoked_at IS NULL "
                            "AND id NOT IN (SELECT device_id FROM development_certificates)",
                            (user_id,),
                        ).fetchone()[0])
                        if active >= 10:
                            raise ValidationError("That account already has 10 active devices.")
                        device_label = "Additional Uzebox"
                else:
                    raise ValidationError("Invalid invitation purpose.")
                if current["device_label"]:
                    device_label = self.validate_device_label(str(current["device_label"]))
                for _ in range(100):
                    hidden_code = f"{secrets.randbelow(100_000_000):08d}"
                    if hidden_code == "00000000":
                        continue
                    try:
                        cursor = db.execute(
                            "INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                            (user_id, device_label, self.device_digest(hidden_code), hidden_code[-4:], now),
                        )
                        device_id = int(cursor.lastrowid)
                        break
                    except sqlite3.IntegrityError:
                        continue
                else:
                    raise AccountError("Unable to allocate an enrollment device.")
                db.execute(
                    "INSERT INTO device_certificates("
                    "device_code_id,pubkey_sha256,certificate_serial,not_before_at,not_after_at,created_at"
                    ") VALUES(?,?,?,?,?,?)",
                    (device_id, bytes(pubkey_sha256), cert_serial, cert_not_before, cert_not_after, now),
                )
                db.execute(
                    "UPDATE account_invites SET state='enrolling',user_id=?,device_code_id=?,"
                    "bundle_file_name=?,started_at=? WHERE id=?",
                    (user_id, device_id, bundle_file_name, now, int(current["id"])),
                )
                enrollment_event = (
                    "device.replacement_enrollment_started" if replaces_device_id else
                    "device.invite_enrollment_started" if purpose == "device" else
                    "account.invite_enrollment_started"
                )
                detail = f"invite={int(current['id'])};device={device_id}"
                if replaces_device_id:
                    detail += f";old_device={replaces_device_id}"
                self._audit(db, enrollment_event, user_id, remote_ip, detail)
                candidate_is_used = True
                return dict(db.execute(
                    "SELECT * FROM account_invites WHERE id=?", (int(current["id"]),)
                ).fetchone())
        finally:
            if not candidate_is_used:
                # The caller may have lost an enrollment race.  It owns candidate cleanup.
                try:
                    cleanup = getattr(credential_factory, "cleanup", None)
                    if cleanup:
                        cleanup(bundle_file_name)
                except Exception:
                    pass

    def check_rate(
        self, scope: str, identity_key: str, limit: int, window_seconds: int
    ) -> bool:
        now = int(time.time())
        window = now - (now % window_seconds)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute(
                "SELECT window_start,attempt_count FROM rate_limits "
                "WHERE scope=? AND identity_key=?",
                (scope, identity_key),
            ).fetchone()
            if row is None or row["window_start"] != window:
                db.execute(
                    "INSERT INTO rate_limits(scope,identity_key,window_start,attempt_count) "
                    "VALUES(?,?,?,1) ON CONFLICT(scope,identity_key) DO UPDATE SET "
                    "window_start=excluded.window_start,attempt_count=1",
                    (scope, identity_key, window),
                )
                return True
            if row["attempt_count"] >= limit:
                return False
            db.execute(
                "UPDATE rate_limits SET attempt_count=attempt_count+1 "
                "WHERE scope=? AND identity_key=?",
                (scope, identity_key),
            )
            return True

    def _audit(
        self,
        db: sqlite3.Connection,
        event: str,
        user_id: int | None,
        remote_ip: str | None,
        detail: str | None = None,
    ) -> None:
        # Export metadata independently of the account row's lifetime. Never
        # include detail: some account operations carry sensitive values there.
        import audit_client
        audit_client.emit('account.audit_attempt.'+event,
                          component='account',user_id=user_id,ip=remote_ip)
        geo = None
        if remote_ip:
            geo = db.execute(
                "SELECT status,country_code,country,region,city,latitude,longitude,"
                "timezone,asn,organization,checked_at FROM geoip_cache "
                "WHERE remote_ip=? AND (status='private' OR checked_at>=?)",
                (remote_ip, int(time.time()) - GEOIP_FRESH_SECONDS),
            ).fetchone()
        db.execute(
            "INSERT INTO audit_log("
            "user_id,event,remote_ip,detail,geo_status,country_code,country,region,"
            "city,latitude,longitude,timezone,asn,organization,geo_checked_at,created_at"
            ") VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
            (
                user_id,
                event,
                remote_ip,
                detail,
                geo["status"] if geo else None,
                geo["country_code"] if geo else None,
                geo["country"] if geo else None,
                geo["region"] if geo else None,
                geo["city"] if geo else None,
                geo["latitude"] if geo else None,
                geo["longitude"] if geo else None,
                geo["timezone"] if geo else None,
                geo["asn"] if geo else None,
                geo["organization"] if geo else None,
                geo["checked_at"] if geo else None,
                int(time.time()),
            ),
        )

    def pending_geoip_addresses(
        self,
        limit: int,
        retry_after: int = GEOIP_FRESH_SECONDS,
        refresh_after: int = GEOIP_FRESH_SECONDS,
    ) -> list[str]:
        now = int(time.time())
        with self.connect() as db:
            return [
                str(row["remote_ip"])
                for row in db.execute(
                    "SELECT a.remote_ip FROM audit_log a "
                    "LEFT JOIN geoip_cache g ON g.remote_ip=a.remote_ip "
                    "WHERE a.remote_ip IS NOT NULL AND a.remote_ip<>'' "
                    "AND a.geo_status IS NULL "
                    "AND (g.remote_ip IS NULL OR "
                    "(g.status='error' AND g.checked_at<=?) OR "
                    "(g.status='ok' AND g.checked_at<=?)) "
                    "GROUP BY a.remote_ip ORDER BY MIN(a.created_at),a.remote_ip "
                    "LIMIT ?",
                    (
                        now - retry_after,
                        now - refresh_after,
                        max(1, min(int(limit), 1000)),
                    ),
                )
            ]

    def backfill_cached_geoip(
        self, fresh_seconds: int = GEOIP_FRESH_SECONDS
    ) -> int:
        cutoff = int(time.time()) - fresh_seconds
        with self.connect() as db:
            cached = [
                dict(row)
                for row in db.execute(
                    "SELECT g.* FROM geoip_cache g "
                    "WHERE (g.status='private' OR "
                    "(g.status='ok' AND g.checked_at>=?)) AND EXISTS("
                    "SELECT 1 FROM audit_log a WHERE a.remote_ip=g.remote_ip "
                    "AND a.geo_status IS NULL)",
                    (cutoff,),
                )
            ]
        for result in cached:
            remote_ip = str(result.pop("remote_ip"))
            self.cache_geoip(remote_ip, result)
        return len(cached)

    def cache_geoip(self, remote_ip: str, result: dict) -> None:
        checked_at = int(result.get("checked_at") or time.time())
        status = str(result.get("status") or "error")
        if status not in {"ok", "private", "error"}:
            raise ValueError("invalid GeoIP status")

        values = (
            remote_ip,
            status,
            result.get("country_code"),
            result.get("country"),
            result.get("region"),
            result.get("city"),
            result.get("latitude"),
            result.get("longitude"),
            result.get("timezone"),
            result.get("asn"),
            result.get("organization"),
            checked_at,
            str(result.get("error") or "")[:240] or None,
        )
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            db.execute(
                "INSERT INTO geoip_cache("
                "remote_ip,status,country_code,country,region,city,latitude,longitude,"
                "timezone,asn,organization,checked_at,error"
                ") VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?) "
                "ON CONFLICT(remote_ip) DO UPDATE SET "
                "status=excluded.status,country_code=excluded.country_code,"
                "country=excluded.country,region=excluded.region,city=excluded.city,"
                "latitude=excluded.latitude,longitude=excluded.longitude,"
                "timezone=excluded.timezone,asn=excluded.asn,"
                "organization=excluded.organization,checked_at=excluded.checked_at,"
                "error=excluded.error",
                values,
            )
            if status in {"ok", "private"}:
                db.execute(
                    "UPDATE audit_log SET "
                    "geo_status=?,country_code=?,country=?,region=?,city=?,"
                    "latitude=?,longitude=?,timezone=?,asn=?,organization=?,"
                    "geo_checked_at=? "
                    "WHERE remote_ip=? AND geo_status IS NULL",
                    (
                        status,
                        result.get("country_code"),
                        result.get("country"),
                        result.get("region"),
                        result.get("city"),
                        result.get("latitude"),
                        result.get("longitude"),
                        result.get("timezone"),
                        result.get("asn"),
                        result.get("organization"),
                        checked_at,
                        remote_ip,
                    ),
                )

    def register(
        self, display_name: str, password: str, remote_ip: str | None,
        display_name_10: str | None = None, display_name_7: str | None = None,
        display_name_4: str | None = None,
        *, email_token: str | None = None,
        terms_accepted: bool = False, terms_version: str | None = None,
        terms_source: str = "website", terms_authorization: tuple | None = None,
    ) -> tuple[int, str]:
        if terms_version is not None or terms_accepted:
            from signup_terms import require_acceptance
            require_acceptance(terms_accepted, terms_version)
        display_name, display_name_10, display_name_7, display_name_4 = self.validate_name_set(
            display_name, display_name_10, display_name_7, display_name_4
        )
        password_hash = hash_password(password, self.scrypt_n)
        now = int(time.time())

        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            if terms_authorization is not None:
                from signup_terms import pending as pending_agreement
                pending_agreement(db, *terms_authorization)
            if db.execute(
                "SELECT 1 FROM users WHERE display_name=?", (display_name,)
            ).fetchone():
                raise ConflictError("That display name is already in use.")

            # Consume verification atomically with account creation. Rollback keeps
            # the link usable if a name conflict or another write fails.
            legacy_email = f"local-{secrets.token_hex(16)}@invalid"
            verified_at = None
            if email_token is not None:
                from signup_email import token_digest
                digest = token_digest(email_token)
                row = db.execute(
                    "SELECT email FROM signup_email_tokens WHERE token_hash=? AND expires_at>?",
                    (digest, now),
                ).fetchone()
                if not row:
                    raise ValidationError("Signup link is invalid or expired. Request a new email.")
                legacy_email = row["email"]
                if db.execute("SELECT 1 FROM users WHERE email=?", (legacy_email,)).fetchone():
                    raise ValidationError("Signup link is invalid or expired. Try signing in instead.")
                verified_at = now
                db.execute("DELETE FROM signup_email_tokens WHERE email=?", (legacy_email,))
            cursor = db.execute(
                "INSERT INTO users(email,display_name,display_name_10,display_name_7,display_name_4,password_hash,status,"
                "email_verified_at,created_at,updated_at) "
                "VALUES(?,?,?,?,?,?,'active',?,?,?)",
                (legacy_email, display_name, display_name_10, display_name_7, display_name_4, password_hash, verified_at, now, now),
            )
            user_id = int(cursor.lastrowid)
            db.executemany(
                "INSERT INTO user_permissions(user_id,permission,granted_at) "
                "VALUES(?,?,?)",
                ((user_id, permission, now) for permission in DEFAULT_PERMISSIONS),
            )
            for _ in range(100):
                recovery_code = self.new_recovery_code()
                try:
                    db.execute(
                        "INSERT INTO account_recovery_codes"
                        "(user_id,code_hash,created_at) VALUES(?,?,?)",
                        (user_id, self.recovery_digest(recovery_code), now),
                    )
                    break
                except sqlite3.IntegrityError:
                    continue
            else:
                raise AccountError("Unable to allocate an account recovery code.")
            if terms_authorization is not None:
                from signup_terms import transfer as transfer_agreement
                transfer_agreement(db, user_id, *terms_authorization)
            elif terms_version is not None:
                from signup_terms import record as record_agreement
                record_agreement(db, user_id, terms_version, now, remote_ip, terms_source)
            self._audit(db, "account.registered", user_id, remote_ip)
        return user_id, recovery_code

    def authenticate(
        self, display_name: str, password: str, remote_ip: str | None
    ) -> int:
        display_name = self.validate_name(display_name)
        with self.connect() as db:
            row = db.execute(
                "SELECT id,password_hash FROM users "
                "WHERE display_name=? AND status='active'",
                (display_name,),
            ).fetchone()
            valid = bool(row and verify_password(password, row["password_hash"]))
            self._audit(
                db,
                "account.login_succeeded" if valid else "account.login_failed",
                int(row["id"]) if row else None,
                remote_ip,
                display_name,
            )
        if not valid:
            raise AuthenticationError("Display name or password is incorrect.")
        return int(row["id"])

    @staticmethod
    def _user_view(db: sqlite3.Connection, row: sqlite3.Row) -> dict:
        user_id = int(row["id"])
        founder = bool(
            db.execute(
                "SELECT 1 FROM account_founders WHERE user_id=?", (user_id,)
            ).fetchone()
        )
        if founder:
            permissions = list(KNOWN_PERMISSIONS)
        else:
            permissions = [
                item["permission"]
                for item in db.execute(
                    "SELECT permission FROM user_permissions WHERE user_id=? "
                    "ORDER BY permission",
                    (user_id,),
                )
            ]
        result = dict(row)
        result["permissions"] = permissions
        result["is_founder"] = founder
        result["is_admin"] = founder or "admin.access" in permissions
        result["role"] = (
            "founder" if founder else "admin" if result["is_admin"] else "user"
        )
        return result

    def get_user(self, user_id: int) -> dict | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT id,display_name,display_name_10,display_name_7,display_name_4,fujinet_name,status,created_at FROM users WHERE id=?",
                (user_id,),
            ).fetchone()
            if not row:
                return None
            return self._user_view(db, row)

    def update_name_aliases(
        self, user_id: int, display_name_10: str | None,
        display_name_7: str | None, display_name_4: str | None,
        remote_ip: str | None = None, fujinet_name: str | None = None,
    ) -> dict:
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute(
                "SELECT display_name,fujinet_name FROM users WHERE id=? AND status='active'", (int(user_id),)
            ).fetchone()
            if not row:
                raise AuthenticationError("Account is unavailable.")
            full = str(row["display_name"])
            n10 = self.validate_name_alias(display_name_10, 10, full)
            n7 = self.validate_name_alias(display_name_7, 7, full)
            n4 = self.validate_name_alias(display_name_4, 4, full)
            fn = row["fujinet_name"] if fujinet_name is None else fujinet_name.strip()
            if fn:
                fn = self.validate_name_alias(fn, 8, "")
                if fn.upper().startswith("UZE_"):
                    raise ValidationError("UZE_ is reserved for automatic FujiNet names.")
                if db.execute("SELECT 1 FROM users WHERE fujinet_name=? COLLATE NOCASE AND id<>?", (fn, user_id)).fetchone():
                    raise ValidationError("That FujiNet name is already in use.")
            now = int(time.time())
            db.execute(
                "UPDATE users SET display_name_10=?,display_name_7=?,display_name_4=?,fujinet_name=?,updated_at=? WHERE id=?",
                (n10, n7, n4, fn, now, int(user_id)),
            )
            self._audit(db, "account.names_updated", int(user_id), remote_ip)
        return {"display_name": full, "display_name_10": n10, "display_name_7": n7, "display_name_4": n4, "fujinet_name": fn}

    def list_admin_users(self, renew_before_days: int = 180) -> list[dict]:
        if not 1 <= int(renew_before_days) <= 3650:
            raise ValueError("renew-before policy must be between 1 and 3650 days")
        now = int(time.time())
        with self.connect() as db:
            rows = db.execute(
                "SELECT id,display_name,status,created_at FROM users "
                "ORDER BY display_name COLLATE NOCASE,id"
            ).fetchall()
            result = []
            for row in rows:
                user = self._user_view(db, row)
                user_id = int(row["id"])
                device = db.execute(
                    "SELECT "
                    "COUNT(*) AS active_devices,"
                    "SUM(CASE WHEN c.device_code_id IS NOT NULL THEN 1 ELSE 0 END) AS ssl_devices,"
                    "MAX(d.last_used_at) AS last_device_at "
                    "FROM device_codes d "
                    "LEFT JOIN device_certificates c ON c.device_code_id=d.id "
                    "WHERE d.user_id=? AND d.revoked_at IS NULL",
                    (user_id,),
                ).fetchone()
                login = db.execute(
                    "SELECT MAX(created_at) AS last_login_at FROM audit_log "
                    "WHERE user_id=? AND event='account.login_succeeded'",
                    (user_id,),
                ).fetchone()
                user["active_devices"] = int(device["active_devices"] or 0)
                user["ssl_devices"] = int(device["ssl_devices"] or 0)
                user["last_device_at"] = device["last_device_at"]
                user["last_login_at"] = login["last_login_at"]
                user["devices"] = []
                for item in db.execute(
                        "SELECT d.id,d.label,d.created_at,d.last_used_at,"
                        "c.certificate_serial,c.not_before_at,c.not_after_at,"
                        "CASE WHEN c.device_code_id IS NULL THEN 0 ELSE 1 END AS ssl_associated,"
                        "(SELECT i.state FROM account_invites i WHERE i.device_code_id=d.id "
                        "ORDER BY i.id DESC LIMIT 1) AS invite_state,"
                        "EXISTS(SELECT 1 FROM account_invites r "
                        "WHERE r.replaces_device_code_id=d.id "
                        "AND r.state IN ('new','enrolling')) AS replacement_pending "
                        "FROM device_codes d "
                        "LEFT JOIN device_certificates c ON c.device_code_id=d.id "
                        "WHERE d.user_id=? AND d.revoked_at IS NULL "
                        "ORDER BY d.created_at DESC,d.id DESC",
                        (user_id,),
                    ):
                    device_item = dict(item)
                    device_item["ssl_associated"] = bool(device_item["ssl_associated"])
                    device_item["replacement_pending"] = bool(device_item["replacement_pending"])
                    device_item.update(self._certificate_renewal_fields(
                        device_item.get("not_after_at"), now, int(renew_before_days)
                    ))
                    user["devices"].append(device_item)
                result.append(user)
            return result

    def set_user_permission(
        self,
        actor_user_id: int,
        target_user_id: int,
        permission: str,
        enabled: bool,
        remote_ip: str | None,
    ) -> dict:
        if permission not in KNOWN_PERMISSIONS:
            raise ValidationError("Unknown permission.")
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            target = db.execute(
                "SELECT id,display_name,status,created_at FROM users WHERE id=?",
                (target_user_id,),
            ).fetchone()
            if not target:
                raise ValidationError("User not found.")
            if db.execute(
                "SELECT 1 FROM account_founders WHERE user_id=?",
                (target_user_id,),
            ).fetchone():
                raise AuthorizationError("Founder permissions cannot be modified.")
            if enabled:
                db.execute(
                    "INSERT OR IGNORE INTO user_permissions"
                    "(user_id,permission,granted_at) VALUES(?,?,?)",
                    (target_user_id, permission, now),
                )
                event = "admin.permission_granted"
            else:
                db.execute(
                    "DELETE FROM user_permissions WHERE user_id=? AND permission=?",
                    (target_user_id, permission),
                )
                event = "admin.permission_revoked"
            self._audit(
                db,
                event,
                actor_user_id,
                remote_ip,
                f"target={target_user_id};permission={permission}",
            )
            return self._user_view(db, target)

    def make_founder(self, user_id: int, remote_ip: str | None = None) -> None:
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            if not db.execute("SELECT 1 FROM users WHERE id=?", (user_id,)).fetchone():
                raise ValidationError("User not found.")
            db.execute(
                "INSERT OR IGNORE INTO account_founders(user_id,granted_at) VALUES(?,?)",
                (user_id, now),
            )
            self._audit(db, "account.founder_granted", user_id, remote_ip)

    def rotate_recovery_code(
        self, user_id: int, remote_ip: str | None
    ) -> str:
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            for _ in range(100):
                code = self.new_recovery_code()
                try:
                    db.execute(
                        "INSERT INTO account_recovery_codes"
                        "(user_id,code_hash,created_at) VALUES(?,?,?) "
                        "ON CONFLICT(user_id) DO UPDATE SET "
                        "code_hash=excluded.code_hash,created_at=excluded.created_at",
                        (user_id, self.recovery_digest(code), now),
                    )
                    self._audit(db, "account.recovery_rotated", user_id, remote_ip)
                    return code
                except sqlite3.IntegrityError:
                    continue
        raise AccountError("Unable to allocate an account recovery code.")

    def recover_account(
        self,
        display_name: str,
        recovery_code: str,
        password: str,
        remote_ip: str | None,
    ) -> tuple[int, str]:
        display_name = self.validate_name(display_name)
        supplied_digest = self.recovery_digest(recovery_code)
        with self.connect() as db:
            row = db.execute(
                "SELECT u.id,r.code_hash FROM users u "
                "JOIN account_recovery_codes r ON r.user_id=u.id "
                "WHERE u.display_name=? AND u.status='active'",
                (display_name,),
            ).fetchone()
        if not row or not hmac.compare_digest(row["code_hash"], supplied_digest):
            raise AuthenticationError("Display name or recovery code is incorrect.")

        password_hash = hash_password(password, self.scrypt_n)
        user_id = int(row["id"])
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            current = db.execute(
                "SELECT code_hash FROM account_recovery_codes WHERE user_id=?",
                (user_id,),
            ).fetchone()
            if not current or not hmac.compare_digest(
                current["code_hash"], supplied_digest
            ):
                raise AuthenticationError(
                    "Display name or recovery code is incorrect."
                )
            for _ in range(100):
                new_code = self.new_recovery_code()
                try:
                    db.execute(
                        "UPDATE account_recovery_codes SET code_hash=?,created_at=? "
                        "WHERE user_id=?",
                        (self.recovery_digest(new_code), now, user_id),
                    )
                    break
                except sqlite3.IntegrityError:
                    continue
            else:
                raise AccountError("Unable to rotate the account recovery code.")
            db.execute(
                "UPDATE users SET password_hash=?,updated_at=? WHERE id=?",
                (password_hash, now, user_id),
            )
            self._audit(db, "account.recovered", user_id, remote_ip)
        return user_id, new_code

    def create_device_code(
        self,
        user_id: int,
        label: str,
        remote_ip: str | None,
        certificate_download: tuple[bytes, str, int] | None = None,
    ) -> tuple[dict, str]:
        label = label.strip() or "Uzebox"
        if len(label) > 40 or any(ord(character) < 32 for character in label):
            raise ValidationError(
                "Device label must be at most 40 printable characters."
            )
        if certificate_download is not None:
            token_hash, file_name, expires_at = certificate_download
            if len(token_hash) != 32:
                raise ValueError("certificate download token hash must be 32 bytes")
            if (
                not file_name
                or file_name != Path(file_name).name
                or len(file_name) > 128
            ):
                raise ValueError("invalid certificate download file name")
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            active = db.execute(
                "SELECT COUNT(*) FROM device_codes "
                "WHERE user_id=? AND revoked_at IS NULL "
                "AND id NOT IN (SELECT device_id FROM development_certificates)",
                (user_id,),
            ).fetchone()[0]
            if active >= 10:
                raise ValidationError("A user may have at most 10 active device codes.")
            for _ in range(100):
                code = f"{secrets.randbelow(100_000_000):08d}"
                if code == "00000000":
                    continue
                try:
                    cursor = db.execute(
                        "INSERT INTO device_codes"
                        "(user_id,label,code_hash,code_last4,created_at) "
                        "VALUES(?,?,?,?,?)",
                        (user_id, label, self.device_digest(code), code[-4:], now),
                    )
                except sqlite3.IntegrityError:
                    continue

                device_id = int(cursor.lastrowid)
                if certificate_download is not None:
                    token_hash, file_name, expires_at = certificate_download
                    db.execute(
                        "INSERT INTO device_certificate_downloads("
                        "device_code_id,token_hash,file_name,created_at,expires_at) "
                        "VALUES(?,?,?,?,?)",
                        (device_id, token_hash, file_name, now, int(expires_at)),
                    )
                    self._audit(
                        db,
                        "device.certificate_issued",
                        user_id,
                        remote_ip,
                        str(device_id),
                    )
                self._audit(db, "device.created", user_id, remote_ip, label)
                return (
                    {
                        "id": device_id,
                        "label": label,
                        "code_last4": code[-4:],
                        "created_at": now,
                        "last_used_at": None,
                        "ssl_associated": False,
                        "certificate_issued": certificate_download is not None,
                        "certificate_downloaded_at": None,
                        "certificate_expires_at": (
                            int(certificate_download[2]) if certificate_download else None
                        ),
                        "certificate_status": (
                            "ready_to_download" if certificate_download else "legacy_code_only"
                        ),
                    },
                    code,
                )
        raise AccountError("Unable to allocate a unique device code.")

    @staticmethod
    def _certificate_renewal_fields(not_after_at, now: int, renew_before_days: int) -> dict:
        if not_after_at is None:
            return {"renewal_state": "unknown", "days_remaining": None}
        expires = int(not_after_at)
        remaining = expires - int(now)
        days_remaining = remaining // 86400 if remaining >= 0 else -((-remaining + 86399) // 86400)
        if remaining <= 0:
            state = "expired"
        elif remaining <= int(renew_before_days) * 86400:
            state = "renew_now"
        else:
            state = "ok"
        return {"renewal_state": state, "days_remaining": int(days_remaining)}

    def rename_device(self, user_id: int, device_id: int, label: str, remote_ip=None) -> None:
        label = self.validate_device_label(label)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            changed = db.execute("UPDATE device_codes SET label=? WHERE id=? AND user_id=? AND revoked_at IS NULL",
                                 (label, int(device_id), int(user_id)))
            if changed.rowcount != 1:
                raise ValidationError("Device not found.")
            db.execute("UPDATE account_invites SET device_label=? WHERE user_id=? "
                       "AND state IN ('new','enrolling') AND (device_code_id=? OR replaces_device_code_id=?)",
                       (label, int(user_id), int(device_id), int(device_id)))
            db.execute("UPDATE device_codes SET label=? WHERE user_id=? AND id IN "
                       "(SELECT device_code_id FROM account_invites WHERE replaces_device_code_id=? "
                       "AND state='enrolling') AND revoked_at IS NULL", (label, int(user_id), int(device_id)))
            self._audit(db, "device.renamed", int(user_id), remote_ip, "device=%s;label=%s" % (device_id, label))

    def list_device_codes(self, user_id: int, renew_before_days: int = 180) -> list[dict]:
        if not 1 <= int(renew_before_days) <= 3650:
            raise ValueError("renew-before policy must be between 1 and 3650 days")
        now = int(time.time())
        with self.connect() as db:
            rows = db.execute(
                "SELECT d.id,d.label,d.code_last4,d.created_at,d.last_used_at,"
                "c.certificate_serial,c.not_before_at,c.not_after_at,"
                "(SELECT i.state FROM account_invites i WHERE i.device_code_id=d.id "
                "ORDER BY i.id DESC LIMIT 1) AS invite_state,"
                "(SELECT i.replaces_device_code_id FROM account_invites i WHERE i.device_code_id=d.id "
                "ORDER BY i.id DESC LIMIT 1) AS replaces_device_code_id,"
                "CASE WHEN EXISTS(SELECT 1 FROM account_invites r "
                "WHERE r.replaces_device_code_id=d.id AND r.state IN ('new','enrolling')) "
                "THEN 1 ELSE 0 END AS replacement_pending,"
                "CASE WHEN c.device_code_id IS NULL THEN 0 ELSE 1 END AS ssl_associated,"
                "CASE WHEN dl.device_code_id IS NULL THEN 0 ELSE 1 END AS certificate_issued,"
                "dl.downloaded_at AS certificate_downloaded_at,"
                "dl.expires_at AS certificate_expires_at,"
                "CASE WHEN dl.token_hash IS NOT NULL AND dl.file_name IS NOT NULL THEN 1 ELSE 0 END "
                "AS certificate_download_pending "
                "FROM device_codes d "
                "LEFT JOIN device_certificates c ON c.device_code_id=d.id "
                "LEFT JOIN device_certificate_downloads dl ON dl.device_code_id=d.id "
                "WHERE d.user_id=? AND d.revoked_at IS NULL "
                "ORDER BY d.created_at DESC,d.id DESC",
                (user_id,),
            ).fetchall()
        result = []
        for row in rows:
            item = dict(row)
            item["ssl_associated"] = bool(item["ssl_associated"])
            item["replacement_pending"] = bool(item["replacement_pending"])
            item["certificate_issued"] = bool(item["certificate_issued"])
            download_pending = bool(item.pop("certificate_download_pending"))
            expires_at = item.get("certificate_expires_at")
            if item["ssl_associated"]:
                status = "ssl_associated"
            elif item.get("certificate_downloaded_at") is not None:
                status = "awaiting_association"
            elif download_pending and expires_at is not None and int(expires_at) >= now:
                status = "ready_to_download"
            elif item["certificate_issued"]:
                status = "download_expired"
            else:
                status = "legacy_code_only"
            item["certificate_status"] = status
            item.update(self._certificate_renewal_fields(
                item.get("not_after_at"), now, int(renew_before_days)
            ))
            result.append(item)
        return result

    def certificate_lifecycle_summary(self, within_days: int = 180) -> dict:
        if not 1 <= int(within_days) <= 3650:
            raise ValidationError("Expiry window must be between 1 and 3650 days.")
        now = int(time.time())
        cutoff = now + int(within_days) * 86400
        with self.connect() as db:
            row = db.execute(
                "SELECT COUNT(*) AS total,"
                "SUM(CASE WHEN c.not_after_at IS NULL THEN 1 ELSE 0 END) AS unknown,"
                "SUM(CASE WHEN c.not_after_at IS NOT NULL AND c.not_after_at<=? THEN 1 ELSE 0 END) AS expired,"
                "SUM(CASE WHEN c.not_after_at>? AND c.not_after_at<=? THEN 1 ELSE 0 END) AS renew_now,"
                "MIN(CASE WHEN c.not_after_at>? THEN c.not_after_at END) AS next_expiry_at "
                "FROM device_certificates c "
                "JOIN device_codes d ON d.id=c.device_code_id "
                "JOIN users u ON u.id=d.user_id "
                "WHERE d.revoked_at IS NULL AND u.status='active'",
                (now, now, cutoff, now),
            ).fetchone()
        total = int(row["total"] or 0)
        expired = int(row["expired"] or 0)
        renew_now = int(row["renew_now"] or 0)
        unknown = int(row["unknown"] or 0)
        return {
            "renew_before_days": int(within_days),
            "total": total, "expired": expired, "renew_now": renew_now,
            "unknown": unknown, "ok": max(0, total - expired - renew_now - unknown),
            "next_expiry_at": int(row["next_expiry_at"]) if row["next_expiry_at"] is not None else None,
        }

    def list_expiring_certificates(self, within_days: int = 180) -> list[dict]:
        if not 1 <= int(within_days) <= 3650:
            raise ValidationError("Expiry window must be between 1 and 3650 days.")
        now = int(time.time())
        cutoff = now + int(within_days) * 86400
        with self.connect() as db:
            rows = db.execute(
                "SELECT u.id AS user_id,u.display_name,d.id AS device_id,d.label,"
                "c.certificate_serial,c.not_before_at,c.not_after_at,d.last_used_at "
                "FROM device_certificates c "
                "JOIN device_codes d ON d.id=c.device_code_id "
                "JOIN users u ON u.id=d.user_id "
                "WHERE d.revoked_at IS NULL AND u.status='active' "
                "AND c.not_after_at IS NOT NULL AND c.not_after_at<=? "
                "ORDER BY c.not_after_at,u.display_name COLLATE NOCASE,d.id",
                (cutoff,),
            ).fetchall()
        result=[]
        for row in rows:
            item=dict(row)
            item.update(self._certificate_renewal_fields(
                item.get("not_after_at"), now, int(within_days)
            ))
            result.append(item)
        return result

    def get_certificate_download(
        self, user_id: int, device_id: int, token_hash: bytes
    ) -> str | None:
        if len(token_hash) != 32:
            return None
        now = int(time.time())
        with self.connect() as db:
            row = db.execute(
                "SELECT dl.file_name FROM device_certificate_downloads dl "
                "JOIN device_codes d ON d.id=dl.device_code_id "
                "WHERE dl.device_code_id=? AND d.user_id=? "
                "AND d.revoked_at IS NULL AND dl.downloaded_at IS NULL "
                "AND dl.expires_at>=? AND dl.token_hash=? AND dl.file_name IS NOT NULL",
                (device_id, user_id, now, token_hash),
            ).fetchone()
        return str(row["file_name"]) if row else None

    def consume_certificate_download(
        self,
        user_id: int,
        device_id: int,
        token_hash: bytes,
        remote_ip: str | None,
    ) -> bool:
        if len(token_hash) != 32:
            return False
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            cursor = db.execute(
                "UPDATE device_certificate_downloads SET "
                "downloaded_at=?,token_hash=NULL "
                "WHERE device_code_id=? AND downloaded_at IS NULL "
                "AND expires_at>=? AND token_hash=? "
                "AND EXISTS(SELECT 1 FROM device_codes d "
                "WHERE d.id=device_certificate_downloads.device_code_id "
                "AND d.user_id=? AND d.revoked_at IS NULL)",
                (now, device_id, now, token_hash, user_id),
            )
            if cursor.rowcount:
                self._audit(
                    db,
                    "device.certificate_downloaded",
                    user_id,
                    remote_ip,
                    str(device_id),
                )
            return bool(cursor.rowcount)

    def expire_certificate_downloads(
        self, now: int | None = None
    ) -> list[tuple[int, str]]:
        cutoff = int(time.time()) if now is None else int(now)
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            db.execute(
                "UPDATE device_certificate_downloads SET token_hash=NULL "
                "WHERE downloaded_at IS NULL AND expires_at<?",
                (cutoff,),
            )
            rows = db.execute(
                "SELECT device_code_id,file_name FROM device_certificate_downloads "
                "WHERE file_name IS NOT NULL "
                "AND (downloaded_at IS NOT NULL OR expires_at<?)",
                (cutoff,),
            ).fetchall()
        return [(int(row["device_code_id"]), str(row["file_name"])) for row in rows]

    def clear_certificate_download_file(
        self, device_id: int, file_name: str
    ) -> None:
        with self.connect() as db:
            db.execute(
                "UPDATE device_certificate_downloads SET file_name=NULL "
                "WHERE device_code_id=? AND file_name=?",
                (device_id, file_name),
            )

    def certificate_download_file_for_device(
        self, user_id: int, device_id: int
    ) -> str | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT dl.file_name FROM device_certificate_downloads dl "
                "JOIN device_codes d ON d.id=dl.device_code_id "
                "WHERE dl.device_code_id=? AND d.user_id=? AND d.revoked_at IS NULL",
                (device_id, user_id),
            ).fetchone()
        return str(row["file_name"]) if row and row["file_name"] else None

    def revoke_device_code(
        self, user_id: int, device_id: int, remote_ip: str | None
    ) -> bool:
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            target = db.execute(
                "SELECT id FROM device_codes WHERE id=? AND user_id=? AND revoked_at IS NULL",
                (int(device_id), int(user_id)),
            ).fetchone()
            if not target:
                return False
            # If this device is the old side of an in-progress replacement,
            # abandoning it must also abandon/revoke the unproven candidate.
            replacements = db.execute(
                "SELECT id,device_code_id FROM account_invites "
                "WHERE user_id=? AND replaces_device_code_id=? "
                "AND state IN ('new','enrolling')",
                (int(user_id), int(device_id)),
            ).fetchall()
            db.execute(
                "UPDATE device_codes SET revoked_at=? WHERE id=? AND user_id=? AND revoked_at IS NULL",
                (now, int(device_id), int(user_id)),
            )
            db.execute(
                "UPDATE device_certificate_downloads SET token_hash=NULL,expires_at=? "
                "WHERE device_code_id=?", (now - 1, int(device_id)),
            )
            # If the revoked device itself is an unproven invite candidate,
            # terminate that invite so replay cannot keep returning its bundle.
            db.execute(
                "UPDATE account_invites SET state='revoked',revoked_at=? "
                "WHERE device_code_id=? AND state IN ('new','enrolling')",
                (now, int(device_id)),
            )
            for replacement in replacements:
                candidate = replacement["device_code_id"]
                db.execute(
                    "UPDATE account_invites SET state='revoked',revoked_at=? "
                    "WHERE id=? AND state IN ('new','enrolling')",
                    (now, int(replacement["id"])),
                )
                if candidate is not None:
                    db.execute(
                        "UPDATE device_codes SET revoked_at=? WHERE id=? AND revoked_at IS NULL",
                        (now, int(candidate)),
                    )
            self._audit(db, "device.revoked", user_id, remote_ip, str(device_id))
            return True

    def revoke_all_device_codes(self, user_id: int, remote_ip: str | None) -> list[tuple[int, str | None]]:
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            rows = db.execute(
                "SELECT d.id,dl.file_name FROM device_codes d "
                "LEFT JOIN device_certificate_downloads dl ON dl.device_code_id=d.id "
                "WHERE d.user_id=? AND d.revoked_at IS NULL",
                (user_id,),
            ).fetchall()
            if not rows:
                # Still cancel an unredeemed DEVICE invite if the user has no
                # current certificate rows left.
                db.execute(
                    "UPDATE account_invites SET state='revoked',revoked_at=? "
                    "WHERE user_id=? AND purpose='device' AND state IN ('new','enrolling')",
                    (now, int(user_id)),
                )
                return []
            db.execute(
                "UPDATE device_codes SET revoked_at=? WHERE user_id=? AND revoked_at IS NULL",
                (now, user_id),
            )
            db.execute(
                "UPDATE device_certificate_downloads SET token_hash=NULL,expires_at=? "
                "WHERE device_code_id IN (SELECT id FROM device_codes WHERE user_id=?)",
                (now - 1, user_id),
            )
            db.execute(
                "UPDATE account_invites SET state='revoked',revoked_at=? "
                "WHERE user_id=? AND purpose='device' AND state IN ('new','enrolling')",
                (now, int(user_id)),
            )
            self._audit(db, "device.revoked_all", user_id, remote_ip, f"count={len(rows)}")
            return [(int(row["id"]), str(row["file_name"]) if row["file_name"] else None) for row in rows]

    @staticmethod
    def _rom_view(row: sqlite3.Row) -> dict:
        result = dict(row)
        room_id = str(result["room_rom_id"])
        result["room_rom_id_hex"] = room_id.encode("ascii").hex().upper()
        result["published"] = bool(result.get("published", 1))
        result["channel"] = str(result.get("channel") or "official")
        result["category"] = str(result.get("category") or "games")
        return result

    def list_official_roms(self, include_unpublished: bool = False) -> list[dict]:
        # stored_name lets the API read each file's header (rom_crc);
        # _public_rom() leaves it out of what clients see.
        with self.connect() as db:
            where = "" if include_unpublished else "WHERE published=1 "
            rows = db.execute(
                "SELECT id,room_rom_id,build,title,version,description,release_notes,file_name,stored_name,"
                "file_size,sha256,published,channel,category,created_at,updated_at FROM official_roms " + where +
                "ORDER BY title COLLATE NOCASE,room_rom_id,id"
            ).fetchall()
        return [self._rom_view(row) for row in rows]

    def get_official_rom(self, rom_id: int, include_unpublished: bool = True) -> dict | None:
        with self.connect() as db:
            suffix = "" if include_unpublished else " AND published=1"
            row = db.execute(
                "SELECT id,room_rom_id,build,title,version,description,release_notes,file_name,stored_name,"
                "file_size,sha256,published,channel,category,created_at,updated_at FROM official_roms WHERE id=?" + suffix,
                (rom_id,),
            ).fetchone()
        return self._rom_view(row) if row else None

    def get_official_rom_by_room_id(self, room_rom_id: str, include_unpublished: bool = False) -> dict | None:
        with self.connect() as db:
            suffix = "" if include_unpublished else " AND published=1"
            row = db.execute(
                "SELECT id,room_rom_id,build,title,version,description,release_notes,file_name,stored_name,"
                "file_size,sha256,published,channel,category,created_at,updated_at FROM official_roms "
                "WHERE room_rom_id=?" + suffix,
                (room_rom_id,),
            ).fetchone()
        return self._rom_view(row) if row else None

    def find_official_rom_release_by_sha256(self, sha256: str) -> dict | None:
        with self.connect() as db:
            row = db.execute(
                "SELECT r.id,r.rom_id,r.room_rom_id,r.build,r.version,r.file_name,r.stored_name,"
                "r.file_size,r.sha256,r.created_at,o.title FROM official_rom_releases r "
                "JOIN official_roms o ON o.id=r.rom_id WHERE r.sha256=? ORDER BY r.id LIMIT 1",
                (sha256,),
            ).fetchone()
        return dict(row) if row else None

    def list_official_rom_releases(self, rom_id: int) -> list[dict]:
        with self.connect() as db:
            rows = db.execute(
                "SELECT id,rom_id,room_rom_id,build,version,release_notes,file_name,stored_name,"
                "file_size,sha256,uploaded_by,created_at FROM official_rom_releases "
                "WHERE rom_id=? ORDER BY build DESC,id DESC",
                (rom_id,),
            ).fetchall()
        result = []
        for row in rows:
            item = dict(row)
            item["room_rom_id_hex"] = str(item["room_rom_id"]).encode("ascii").hex().upper()
            result.append(item)
        return result

    def create_official_rom(
        self,
        actor_user_id: int,
        room_rom_id: str,
        build: int,
        title: str,
        version: str,
        description: str,
        release_notes: str,
        file_name: str,
        stored_name: str,
        file_size: int,
        sha256: str,
        remote_ip: str | None,
        channel: str = "experimental",
        category: str = "games",
    ) -> dict:
        now = int(time.time())
        try:
            with self.connect() as db:
                db.execute("BEGIN IMMEDIATE")
                cursor = db.execute(
                    "INSERT INTO official_roms("
                    "room_rom_id,build,title,version,description,release_notes,file_name,stored_name,"
                    "file_size,sha256,uploaded_by,published,channel,category,created_at,updated_at) "
                    "VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
                    (room_rom_id, build, title, version, description, release_notes, file_name,
                     stored_name, file_size, sha256, actor_user_id, 1, channel, category, now, now),
                )
                rom_id = int(cursor.lastrowid)
                db.execute(
                    "INSERT INTO official_rom_releases("
                    "rom_id,room_rom_id,build,version,release_notes,file_name,stored_name,file_size,"
                    "sha256,uploaded_by,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)",
                    (rom_id, room_rom_id, build, version, release_notes, file_name, stored_name,
                     file_size, sha256, actor_user_id, now),
                )
                self._audit(db, "admin.rom_added", actor_user_id, remote_ip,
                            f"rom={rom_id};room_rom_id={room_rom_id};build={build};sha256={sha256}")
        except sqlite3.IntegrityError as exc:
            raise ConflictError("That Room ROM ID, build, or filename is already in the official set.") from exc
        result = self.get_official_rom(rom_id)
        assert result is not None
        return result

    def update_official_rom(
        self,
        actor_user_id: int,
        rom_id: int,
        room_rom_id: str,
        build: int,
        title: str,
        version: str,
        description: str,
        release_notes: str,
        file_name: str | None,
        stored_name: str | None,
        file_size: int | None,
        sha256: str | None,
        remote_ip: str | None,
        channel: str | None = None,
        category: str | None = None,
    ) -> dict:
        now = int(time.time())
        try:
            with self.connect() as db:
                db.execute("BEGIN IMMEDIATE")
                old = db.execute(
                    "SELECT room_rom_id,stored_name,file_name,file_size,sha256,build,published,channel,category "
                    "FROM official_roms WHERE id=?", (rom_id,)
                ).fetchone()
                if not old:
                    raise ValidationError("ROM entry not found.")
                old_build = int(old["build"])
                max_release_build = int(db.execute(
                    "SELECT COALESCE(MAX(build),0) FROM official_rom_releases WHERE rom_id=?",
                    (rom_id,),
                ).fetchone()[0])
                if build < old_build:
                    raise ValidationError("Official ROM build numbers cannot move backward except through explicit release rollback.")
                next_file_name = file_name if file_name is not None else str(old["file_name"])
                next_stored_name = stored_name if stored_name is not None else str(old["stored_name"])
                next_file_size = file_size if file_size is not None else int(old["file_size"])
                next_sha256 = sha256 if sha256 is not None else str(old["sha256"])
                if stored_name is not None:
                    if next_sha256 == str(old["sha256"]):
                        raise ValidationError("The replacement ROM is byte-for-byte identical to the current release.")
                    if build <= max_release_build:
                        raise ValidationError(
                            f"Replacing a ROM file requires a build above retained release {max_release_build}."
                        )
                elif build != old_build:
                    raise ValidationError("Changing a ROM build number requires replacing the ROM file.")
                next_channel = channel if channel is not None else str(old["channel"] or "official")
                next_category = category if category is not None else str(old["category"] or "games")
                db.execute(
                    "UPDATE official_roms SET room_rom_id=?,build=?,title=?,version=?,description=?,"
                    "release_notes=?,file_name=?,stored_name=?,file_size=?,sha256=?,uploaded_by=?,"
                    "channel=?,category=?,updated_at=? "
                    "WHERE id=?",
                    (room_rom_id, build, title, version, description, release_notes, next_file_name,
                     next_stored_name, next_file_size, next_sha256, actor_user_id,
                     next_channel, next_category, now, rom_id),
                )
                if stored_name is None:
                    # Release metadata may be corrected without changing the verified
                    # binary. Keep the selected history row synchronized.
                    db.execute(
                        "UPDATE official_rom_releases SET room_rom_id=?,version=?,release_notes=?,file_name=? "
                        "WHERE rom_id=? AND stored_name=?",
                        (room_rom_id, version, release_notes, next_file_name, rom_id, next_stored_name),
                    )
                else:
                    db.execute(
                        "INSERT INTO official_rom_releases("
                        "rom_id,room_rom_id,build,version,release_notes,file_name,stored_name,file_size,"
                        "sha256,uploaded_by,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)",
                        (rom_id, room_rom_id, build, version, release_notes, next_file_name,
                         next_stored_name, next_file_size, next_sha256, actor_user_id, now),
                    )
                self._audit(db, "admin.rom_updated", actor_user_id, remote_ip,
                            f"rom={rom_id};room_rom_id={room_rom_id};build={build};sha256={next_sha256}")
        except sqlite3.IntegrityError as exc:
            raise ConflictError("That Room ROM ID, build, or filename conflicts with another official release.") from exc
        result = self.get_official_rom(rom_id)
        assert result is not None
        return result

    def set_official_rom_published(
        self, actor_user_id: int, rom_id: int, published: bool, remote_ip: str | None
    ) -> dict:
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute("SELECT room_rom_id FROM official_roms WHERE id=?", (rom_id,)).fetchone()
            if not row:
                raise ValidationError("ROM entry not found.")
            db.execute("UPDATE official_roms SET published=?,updated_at=? WHERE id=?",
                       (1 if published else 0, now, rom_id))
            self._audit(db, "admin.rom_published" if published else "admin.rom_unpublished",
                        actor_user_id, remote_ip, f"rom={rom_id};room_rom_id={row['room_rom_id']}")
        result = self.get_official_rom(rom_id)
        assert result is not None
        return result

    def select_official_rom_release(
        self, actor_user_id: int, rom_id: int, release_id: int, remote_ip: str | None
    ) -> dict:
        now = int(time.time())
        try:
            with self.connect() as db:
                db.execute("BEGIN IMMEDIATE")
                current = db.execute("SELECT id,title,description FROM official_roms WHERE id=?", (rom_id,)).fetchone()
                release = db.execute(
                    "SELECT room_rom_id,build,version,release_notes,file_name,stored_name,file_size,sha256 "
                    "FROM official_rom_releases WHERE id=? AND rom_id=?", (release_id, rom_id)
                ).fetchone()
                if not current or not release:
                    raise ValidationError("ROM release not found.")
                db.execute(
                    "UPDATE official_roms SET room_rom_id=?,build=?,version=?,release_notes=?,file_name=?,"
                    "stored_name=?,file_size=?,sha256=?,uploaded_by=?,updated_at=? WHERE id=?",
                    (release["room_rom_id"], release["build"], release["version"], release["release_notes"],
                     release["file_name"], release["stored_name"], release["file_size"], release["sha256"],
                     actor_user_id, now, rom_id),
                )
                self._audit(db, "admin.rom_release_selected", actor_user_id, remote_ip,
                            f"rom={rom_id};release={release_id};room_rom_id={release['room_rom_id']};build={release['build']}")
        except sqlite3.IntegrityError as exc:
            raise ConflictError("That historical release filename conflicts with another current ROM.") from exc
        result = self.get_official_rom(rom_id)
        assert result is not None
        return result

    def delete_official_rom_release(
        self, actor_user_id: int, rom_id: int, release_id: int, remote_ip: str | None
    ) -> str:
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            current = db.execute("SELECT stored_name FROM official_roms WHERE id=?", (rom_id,)).fetchone()
            release = db.execute(
                "SELECT stored_name,build,room_rom_id FROM official_rom_releases WHERE id=? AND rom_id=?",
                (release_id, rom_id),
            ).fetchone()
            if not current or not release:
                raise ValidationError("ROM release not found.")
            if str(current["stored_name"]) == str(release["stored_name"]):
                raise ValidationError("The current official release cannot be deleted. Select another release first.")
            db.execute("DELETE FROM official_rom_releases WHERE id=?", (release_id,))
            self._audit(
                db, "admin.rom_release_deleted", actor_user_id, remote_ip,
                f"rom={rom_id};release={release_id};room_rom_id={release['room_rom_id']};build={release['build']}",
            )
            return str(release["stored_name"])

    def delete_official_rom(
        self, actor_user_id: int, rom_id: int, remote_ip: str | None
    ) -> list[str] | None:
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            row = db.execute("SELECT room_rom_id,sha256 FROM official_roms WHERE id=?", (rom_id,)).fetchone()
            if not row:
                return None
            stored = [str(item[0]) for item in db.execute(
                "SELECT stored_name FROM official_rom_releases WHERE rom_id=?", (rom_id,)
            ).fetchall()]
            db.execute("DELETE FROM official_roms WHERE id=?", (rom_id,))
            self._audit(db, "admin.rom_removed", actor_user_id, remote_ip,
                        f"rom={rom_id};room_rom_id={row['room_rom_id']};sha256={row['sha256']}")
            return stored

    # ----------------------------
    # Per-game Elo ratings
    # ----------------------------

    @staticmethod
    def _elo_rom_id(value: str) -> str:
        value = str(value)
        if len(value) != 8 or any(ord(ch) < 32 or ord(ch) > 126 for ch in value):
            raise ValidationError("Room ROM ID must be exactly eight printable ASCII characters.")
        return value

    def list_elo_games(self, top_n: int = 3) -> list[dict]:
        top_n = max(1, min(20, int(top_n)))
        with self.connect() as db:
            configs = db.execute(
                "SELECT c.room_rom_id,c.enabled,c.initial_rating,c.k_factor,c.created_at,c.updated_at,"
                "COALESCE(o.title,c.room_rom_id) AS title,"
                "COUNT(r.user_id) AS players,COALESCE(MAX(r.updated_at),c.updated_at) AS rating_updated_at "
                "FROM elo_game_config c LEFT JOIN official_roms o ON o.room_rom_id=c.room_rom_id "
                "LEFT JOIN elo_ratings r ON r.room_rom_id=c.room_rom_id "
                "GROUP BY c.room_rom_id,c.enabled,c.initial_rating,c.k_factor,c.created_at,c.updated_at,o.title "
                "ORDER BY rating_updated_at DESC,c.room_rom_id"
            ).fetchall()
            result = []
            for row in configs:
                item = dict(row)
                top = db.execute(
                    "SELECT r.user_id,u.display_name AS name,r.rating AS score,r.rating,r.games,r.wins,r.losses,r.draws "
                    "FROM elo_ratings r JOIN users u ON u.id=r.user_id "
                    "WHERE r.room_rom_id=? ORDER BY r.rating DESC,r.games DESC,r.user_id LIMIT ?",
                    (row["room_rom_id"], top_n),
                ).fetchall()
                item["name"] = item.pop("title")
                item["top"] = [dict(entry) for entry in top]
                item["live_matches"] = 0
                result.append(item)
            return result

    def get_elo_game(self, room_rom_id: str, top_n: int = 50) -> dict | None:
        room_rom_id = self._elo_rom_id(room_rom_id)
        top_n = max(1, min(100, int(top_n)))
        with self.connect() as db:
            cfg = db.execute(
                "SELECT c.room_rom_id,c.enabled,c.initial_rating,c.k_factor,c.created_at,c.updated_at,"
                "COALESCE(o.title,c.room_rom_id) AS name "
                "FROM elo_game_config c LEFT JOIN official_roms o ON o.room_rom_id=c.room_rom_id "
                "WHERE c.room_rom_id=?", (room_rom_id,)
            ).fetchone()
            if not cfg:
                return None
            result = dict(cfg)
            rows = db.execute(
                "SELECT r.user_id,u.display_name AS name,r.rating,r.peak_rating,r.games,r.wins,r.losses,r.draws,r.updated_at "
                "FROM elo_ratings r JOIN users u ON u.id=r.user_id WHERE r.room_rom_id=? "
                "ORDER BY r.rating DESC,r.games DESC,r.user_id LIMIT ?",
                (room_rom_id, top_n),
            ).fetchall()
            result["ratings"] = [dict(row) for row in rows]
            result["players"] = len(rows) if len(rows) < top_n else int(db.execute(
                "SELECT COUNT(*) FROM elo_ratings WHERE room_rom_id=?", (room_rom_id,)
            ).fetchone()[0])
            result["matches"] = int(db.execute(
                "SELECT COUNT(*) FROM elo_matches WHERE room_rom_id=?", (room_rom_id,)
            ).fetchone()[0])
            return result

    def list_user_elo(self, user_id: int) -> list[dict]:
        with self.connect() as db:
            rows = db.execute(
                "SELECT r.room_rom_id,COALESCE(o.title,r.room_rom_id) AS name,r.rating,r.peak_rating,"
                "r.games,r.wins,r.losses,r.draws,r.updated_at,c.initial_rating,c.k_factor "
                "FROM elo_ratings r JOIN elo_game_config c ON c.room_rom_id=r.room_rom_id "
                "LEFT JOIN official_roms o ON o.room_rom_id=r.room_rom_id "
                "WHERE r.user_id=? ORDER BY r.updated_at DESC,r.room_rom_id", (int(user_id),)
            ).fetchall()
            return [dict(row) for row in rows]

    def configure_elo_game(
        self, actor_user_id: int, room_rom_id: str, enabled: bool,
        initial_rating: int, k_factor: int, remote_ip: str | None,
    ) -> dict:
        room_rom_id = self._elo_rom_id(room_rom_id)
        initial_rating = int(initial_rating)
        k_factor = int(k_factor)
        if not 100 <= initial_rating <= 10000:
            raise ValidationError("Starting Elo must be between 100 and 10000.")
        if not 1 <= k_factor <= 128:
            raise ValidationError("Elo K factor must be between 1 and 128.")
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            db.execute(
                "INSERT INTO elo_game_config(room_rom_id,enabled,initial_rating,k_factor,created_at,updated_at) "
                "VALUES(?,?,?,?,?,?) ON CONFLICT(room_rom_id) DO UPDATE SET "
                "enabled=excluded.enabled,initial_rating=excluded.initial_rating,k_factor=excluded.k_factor,updated_at=excluded.updated_at",
                (room_rom_id, 1 if enabled else 0, initial_rating, k_factor, now, now),
            )
            self._audit(
                db, "admin.elo_config", actor_user_id, remote_ip,
                f"room_rom_id={room_rom_id};enabled={1 if enabled else 0};initial={initial_rating};k={k_factor}",
            )
        result = self.get_elo_game(room_rom_id, 10)
        assert result is not None
        return result

    def list_elo_matches(self, room_rom_id: str, limit: int = 50) -> list[dict]:
        room_rom_id = self._elo_rom_id(room_rom_id)
        limit = max(1, min(200, int(limit)))
        with self.connect() as db:
            rows = db.execute(
                "SELECT m.id,m.room_rom_id,m.player1_user_id,u1.display_name AS player1_name,"
                "m.player2_user_id,u2.display_name AS player2_name,m.player1_result,"
                "m.player1_before,m.player2_before,m.player1_after,m.player2_after,"
                "m.player1_delta,m.player2_delta,m.k_factor,m.created_at "
                "FROM elo_matches m JOIN users u1 ON u1.id=m.player1_user_id "
                "JOIN users u2 ON u2.id=m.player2_user_id WHERE m.room_rom_id=? "
                "ORDER BY m.id DESC LIMIT ?", (room_rom_id, limit)
            ).fetchall()
            return [dict(row) for row in rows]

    # ----------------------------
    # Per-game high-score boards
    # ----------------------------

    @staticmethod
    def _score_board_id(value: int) -> int:
        try:
            value = int(value)
        except (TypeError, ValueError) as exc:
            raise ValidationError("High-score board ID must be a whole number from 0 to 255.") from exc
        if not 0 <= value <= 255:
            raise ValidationError("High-score board ID must be from 0 to 255.")
        return value

    def list_highscore_boards(self, top_n: int = 3) -> list[dict]:
        top_n = max(1, min(20, int(top_n)))
        with self.connect() as db:
            boards = db.execute(
                "SELECT b.room_rom_id,b.board_id,b.enabled,b.sort_order,b.name,b.unit,b.created_at,b.updated_at,"
                "COALESCE(o.title,b.room_rom_id) AS game_name,COUNT(s.id) AS submissions,"
                "COUNT(DISTINCT s.user_id) AS players,COALESCE(MAX(s.created_at),b.updated_at) AS score_updated_at "
                "FROM highscore_boards b LEFT JOIN official_roms o ON o.room_rom_id=b.room_rom_id "
                "LEFT JOIN highscores s ON s.room_rom_id=b.room_rom_id AND s.board_id=b.board_id "
                "GROUP BY b.room_rom_id,b.board_id,b.enabled,b.sort_order,b.name,b.unit,b.created_at,b.updated_at,o.title "
                "ORDER BY score_updated_at DESC,b.room_rom_id,b.board_id"
            ).fetchall()
            result = []
            for row in boards:
                item = dict(row)
                direction = "DESC" if row["sort_order"] == "high" else "ASC"
                top = db.execute(
                    "SELECT s.id,s.user_id,u.display_name AS name,s.score,s.created_at "
                    "FROM highscores s JOIN users u ON u.id=s.user_id "
                    "WHERE s.room_rom_id=? AND s.board_id=? "
                    f"ORDER BY s.score {direction},s.created_at ASC,s.id ASC LIMIT ?",
                    (row["room_rom_id"], row["board_id"], top_n),
                ).fetchall()
                item["top"] = self._rank_highscore_rows(top)
                result.append(item)
            return result

    @staticmethod
    def _rank_highscore_rows(rows) -> list[dict]:
        result = []
        previous_score = None
        previous_rank = 0
        for index, row in enumerate(rows, start=1):
            item = dict(row)
            score = int(item["score"])
            rank = previous_rank if previous_score == score else index
            item["rank"] = rank
            result.append(item)
            previous_score = score
            previous_rank = rank
        return result

    def get_highscore_board(self, room_rom_id: str, board_id: int, top_n: int = 100) -> dict | None:
        room_rom_id = self._elo_rom_id(room_rom_id)
        board_id = self._score_board_id(board_id)
        top_n = max(1, min(100, int(top_n)))
        with self.connect() as db:
            board = db.execute(
                "SELECT b.room_rom_id,b.board_id,b.enabled,b.sort_order,b.name,b.unit,b.created_at,b.updated_at,"
                "COALESCE(o.title,b.room_rom_id) AS game_name "
                "FROM highscore_boards b LEFT JOIN official_roms o ON o.room_rom_id=b.room_rom_id "
                "WHERE b.room_rom_id=? AND b.board_id=?", (room_rom_id, board_id)
            ).fetchone()
            if not board:
                return None
            result = dict(board)
            direction = "DESC" if board["sort_order"] == "high" else "ASC"
            rows = db.execute(
                "SELECT s.id,s.user_id,u.display_name AS name,s.score,s.created_at "
                "FROM highscores s JOIN users u ON u.id=s.user_id "
                "WHERE s.room_rom_id=? AND s.board_id=? "
                f"ORDER BY s.score {direction},s.created_at ASC,s.id ASC LIMIT ?",
                (room_rom_id, board_id, top_n),
            ).fetchall()
            result["scores"] = self._rank_highscore_rows(rows)
            result["submissions"] = int(db.execute(
                "SELECT COUNT(*) FROM highscores WHERE room_rom_id=? AND board_id=?",
                (room_rom_id, board_id),
            ).fetchone()[0])
            result["players"] = int(db.execute(
                "SELECT COUNT(DISTINCT user_id) FROM highscores WHERE room_rom_id=? AND board_id=?",
                (room_rom_id, board_id),
            ).fetchone()[0])
            return result

    def list_user_highscores(self, user_id: int) -> list[dict]:
        with self.connect() as db:
            boards = db.execute(
                "SELECT b.room_rom_id,b.board_id,b.name,b.unit,b.sort_order,COALESCE(o.title,b.room_rom_id) AS game_name,"
                "COUNT(s.id) AS submissions,MIN(s.score) AS min_score,MAX(s.score) AS max_score,MAX(s.created_at) AS updated_at "
                "FROM highscore_boards b JOIN highscores s ON s.room_rom_id=b.room_rom_id AND s.board_id=b.board_id "
                "LEFT JOIN official_roms o ON o.room_rom_id=b.room_rom_id WHERE s.user_id=? "
                "GROUP BY b.room_rom_id,b.board_id,b.name,b.unit,b.sort_order,o.title ORDER BY updated_at DESC",
                (int(user_id),),
            ).fetchall()
            result = []
            for row in boards:
                item = dict(row)
                item["best_score"] = int(row["max_score"] if row["sort_order"] == "high" else row["min_score"])
                item.pop("min_score", None)
                item.pop("max_score", None)
                result.append(item)
            return result

    def configure_highscore_board(
        self, actor_user_id: int, room_rom_id: str, board_id: int, enabled: bool,
        sort_order: str, name: str, unit: str, remote_ip: str | None,
    ) -> dict:
        room_rom_id = self._elo_rom_id(room_rom_id)
        board_id = self._score_board_id(board_id)
        sort_order = str(sort_order).lower()
        if sort_order not in ("high", "low"):
            raise ValidationError("High-score sort order must be 'high' or 'low'.")
        name = str(name).strip()
        unit = str(unit).strip()
        if not name or len(name) > 32:
            raise ValidationError("High-score board name must contain 1 to 32 characters.")
        if len(unit) > 16:
            raise ValidationError("High-score unit must contain at most 16 characters.")
        now = int(time.time())
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            db.execute(
                "INSERT INTO highscore_boards(room_rom_id,board_id,enabled,sort_order,name,unit,created_at,updated_at) "
                "VALUES(?,?,?,?,?,?,?,?) ON CONFLICT(room_rom_id,board_id) DO UPDATE SET "
                "enabled=excluded.enabled,sort_order=excluded.sort_order,name=excluded.name,unit=excluded.unit,updated_at=excluded.updated_at",
                (room_rom_id, board_id, 1 if enabled else 0, sort_order, name, unit, now, now),
            )
            self._audit(
                db, "admin.highscore_config", actor_user_id, remote_ip,
                f"room_rom_id={room_rom_id};board={board_id};enabled={1 if enabled else 0};sort={sort_order};name={name};unit={unit}",
            )
        result = self.get_highscore_board(room_rom_id, board_id, 10)
        assert result is not None
        return result

    def list_highscore_entries(self, room_rom_id: str, board_id: int, limit: int = 100) -> list[dict]:
        room_rom_id = self._elo_rom_id(room_rom_id)
        board_id = self._score_board_id(board_id)
        limit = max(1, min(500, int(limit)))
        with self.connect() as db:
            rows = db.execute(
                "SELECT s.id,s.room_rom_id,s.board_id,s.user_id,u.display_name AS name,s.score,s.created_at "
                "FROM highscores s JOIN users u ON u.id=s.user_id WHERE s.room_rom_id=? AND s.board_id=? "
                "ORDER BY s.created_at DESC,s.id DESC LIMIT ?", (room_rom_id, board_id, limit)
            ).fetchall()
            return [dict(row) for row in rows]

from __future__ import annotations

import base64
import binascii
import hashlib
import hmac
import html
import io
import json
import os
from pathlib import Path
import secrets
import socket
import sqlite3
import time
import re
import zipfile
from http import HTTPStatus
from urllib import parse, request
from urllib.error import HTTPError, URLError

from signup_email import SignupEmail
import signup_terms
from device_pairing import PairingStore
from esp_cert import CertificateError, generate_esp_certificate
from enrollment_ca import lifecycle_snapshot as enrollment_lifecycle_snapshot

from updater_downloads import serve_updater
from replays import ReplayError, ReplayFull, ReplayStore
from rom_identity import RomIdentityError, validate_uze_identity
from development_certificates import DevelopmentCertificates
from server_directory import ServerDirectory
from admin_messages import AdminMessages
from remote_help import RemoteHelp
from account_timezone import AccountTimezones
from account_presence import AccountPresence
import audit_client as audit
from account_store import (
    AccountError,
    AccountStore,
    AuthenticationError,
    AuthorizationError,
    ConflictError,
    KNOWN_PERMISSIONS,
    NotFoundError,
    ValidationError,
)


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).rstrip(b"=").decode("ascii")


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


class UzeNetApplication:
    def __init__(self, config: dict | None = None):
        audit.install_network_hook('api')
        supplied = config or {}
        get = lambda key, default="": supplied.get(key, os.environ.get(key, default))
        self.database_path = get("UZENET_DB_PATH", "/var/lib/uzenet/accounts.db")
        self.timezones = AccountTimezones(get("UZENET_PREFERENCES_ROOT", "/var/lib/uzenet/preferences"))
        self.device_pepper = get("UZENET_DEVICE_PEPPER")
        self.session_secret = get("UZENET_SESSION_SECRET")
        if len(self.device_pepper) < 32 or len(self.session_secret) < 32:
            raise RuntimeError(
                "UZENET_DEVICE_PEPPER and UZENET_SESSION_SECRET must each "
                "contain at least 32 characters"
            )
        self.turnstile_sitekey = get("UZENET_TURNSTILE_SITEKEY")
        self.turnstile_secret = get("UZENET_TURNSTILE_SECRET")
        self.turnstile_hostname = get("UZENET_TURNSTILE_HOSTNAME")
        self.registration_mode = str(get("UZENET_REGISTRATION_MODE", "open")).strip().lower()
        if self.registration_mode not in {"open", "invite", "closed"}:
            raise RuntimeError("UZENET_REGISTRATION_MODE must be open, invite, or closed")
        self.cookie_secure = str(get("UZENET_COOKIE_SECURE", "1")) == "1"
        self.scrypt_n = int(get("UZENET_SCRYPT_N", "131072"))
        self.turnstile_verifier = supplied.get("TURNSTILE_VERIFIER")
        self.lichess_base_url = get("UZENET_LICHESS_BASE_URL", "https://lichess.org").rstrip("/")
        self.lichess_http = supplied.get("LICHESS_HTTP")
        self.certificate_download_dir = Path(
            get("UZENET_CERT_DOWNLOAD_DIR", "/var/lib/uzenet/cert-downloads")
        )
        self.certificate_download_ttl = int(
            get("UZENET_CERT_DOWNLOAD_TTL_SECONDS", "1800")
        )
        self.cert_renew_before_days = int(get("UZENET_CERT_RENEW_BEFORE_DAYS", "180"))
        if not 1 <= self.cert_renew_before_days <= 3650:
            raise RuntimeError("UZENET_CERT_RENEW_BEFORE_DAYS must be between 1 and 3650")
        self.enrollment_base = Path(get("UZENET_ENROLLMENT_BASE", "/etc/uzenet"))
        self.enroll_leaf_warn_days = int(get("UZENET_ENROLL_LEAF_WARN_DAYS", "60"))
        self.enroll_ca_warn_days = int(get("UZENET_ENROLL_CA_WARN_DAYS", "365"))
        if not 1 <= self.enroll_leaf_warn_days <= 3650:
            raise RuntimeError("UZENET_ENROLL_LEAF_WARN_DAYS must be between 1 and 3650")
        if not 1 <= self.enroll_ca_warn_days <= 36500:
            raise RuntimeError("UZENET_ENROLL_CA_WARN_DAYS must be between 1 and 36500")
        if not 60 <= self.certificate_download_ttl <= 3600:
            raise RuntimeError(
                "UZENET_CERT_DOWNLOAD_TTL_SECONDS must be between 60 and 3600"
            )
        self.certificate_generator = supplied.get(
            "CERTIFICATE_GENERATOR", generate_esp_certificate
        )
        self.rom_dir = Path(get("UZENET_ROM_DIR", "/var/lib/uzenet/roms"))
        self._rom_crc_cache: dict[str, str] = {}
        self._rom_sha_cache: dict[str, tuple[int, int, int, int, str]] = {}
        self.rom_updater_dir = Path(get("UZENET_ROM_UPDATER_DIR", "/var/lib/uzenet/rom-updater"))
        self.room_status_path = Path(get("UZENET_ROOM_STATUS_PATH", "/run/uzenet/room-status.json"))
        self.radio_status_path = Path(get("UZENET_RADIO_STATUS_PATH", "/run/uzenet/radio-status.json"))
        self.roms_status_path = Path(get("UZENET_ROMS_STATUS_PATH", "/run/uzenet/roms-status.json"))
        self.radio_control_path = Path(get("UZENET_RADIO_CONTROL_PATH", "/run/uzenet/radio-control.sock"))
        self.radio_control = supplied.get("RADIO_CONTROL")
        self.radio_health_path = Path(get("UZENET_RADIO_HEALTH_PATH", "/var/lib/uzenet-radio/station-health.tsv"))
        self.replays = ReplayStore(
            get("UZENET_REPLAY_DIR", "/var/lib/uzenet/replays"),
            max_bytes=int(get("UZENET_REPLAY_MAX_BYTES", str(4 * 1024 * 1024))),
            max_total_bytes=int(get("UZENET_REPLAY_MAX_TOTAL_BYTES", str(1024 * 1024 * 1024))),
            ttl_days=int(get("UZENET_REPLAY_TTL_DAYS", "90")),
        )
        self.replay_uploads_per_hour = int(get("UZENET_REPLAY_UPLOADS_PER_HOUR", "20"))
        self.rom_max_bytes = int(get("UZENET_ROM_MAX_BYTES", str(256 * 1024 * 1024)))
        if not 65536 <= self.rom_max_bytes <= 256 * 1024 * 1024:
            raise RuntimeError("UZENET_ROM_MAX_BYTES must be between 65536 and 268435456")
        self.store = AccountStore(
            self.database_path, self.device_pepper, scrypt_n=self.scrypt_n
        )
        self.store.initialize()
        self.presence = AccountPresence(self.store)
        self.admin_messages = AdminMessages(self.store)
        self.remote_help = RemoteHelp(get("UZENET_SUPPORT_DB", self.database_path + ".support"))
        self.directory = ServerDirectory(self.store, lambda service: self._runtime_status(
            {'room': self.room_status_path, 'radio': self.radio_status_path, 'roms': self.roms_status_path}[service], service),
            enrollment_base=self.enrollment_base, enrollment_port=get('UZENET_ENROLL_PORT', '34568'))
        self.development_certificates = DevelopmentCertificates(self.store, self.session_secret,
            supplied.get('DEVELOPMENT_CERTIFICATE_GENERATOR', generate_esp_certificate),
            get('UZENET_DEVELOPMENT_CA_CERT', '/etc/uzenet/runtime/runtime-ca.crt'))
        self.signup_email = SignupEmail(self.store, get, supplied.get("SIGNUP_EMAIL_SENDER"))
        self._prepare_certificate_download_dir()
        self._prepare_rom_dir()
        self._prune_certificate_downloads()

    @property
    def turnstile_available(self) -> bool:
        return bool(
            self.turnstile_sitekey
            and (self.turnstile_verifier or self.turnstile_secret)
        )

    @property
    def registration_available(self) -> bool:
        return (self.registration_mode == "open" and self.turnstile_available
                and (not self.signup_email.required or self.signup_email.available))

    @property
    def recovery_available(self) -> bool:
        return self.turnstile_available

    @staticmethod
    def _remote_ip(environ: dict) -> str:
        return audit.peer_ip(environ.get('REMOTE_ADDR',''),environ.get('HTTP_X_FORWARDED_FOR',''))

    @staticmethod
    def _read_json(environ: dict, max_length: int = 16384) -> dict:
        try:
            length = int(environ.get("CONTENT_LENGTH") or "0")
        except ValueError as exc:
            raise ValidationError("Invalid request length.") from exc
        if length <= 0 or length > max_length:
            raise ValidationError("Invalid request body.")
        if "application/json" not in environ.get("CONTENT_TYPE", ""):
            raise ValidationError("JSON request required.")
        try:
            value = json.loads(environ["wsgi.input"].read(length))
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise ValidationError("Invalid JSON request.") from exc
        if not isinstance(value, dict):
            raise ValidationError("JSON object required.")
        return value

    @staticmethod
    def _json(start_response, status: int, value: dict, headers=None):
        body = json.dumps(value, separators=(",", ":")).encode("utf-8")
        response_headers = [
            ("Content-Type", "application/json; charset=utf-8"),
            ("Content-Length", str(len(body))),
            ("Cache-Control", "no-store"),
            ("X-Content-Type-Options", "nosniff"),
        ]
        response_headers.extend(headers or [])
        start_response(f"{status} {HTTPStatus(status).phrase}", response_headers)
        return [body]

    @staticmethod
    def _binary_download(start_response, data: bytes, filename: str):
        headers = [
            ("Content-Type", "application/octet-stream"),
            ("Content-Length", str(len(data))),
            ("Content-Disposition", f'attachment; filename="{filename}"'),
            ("Cache-Control", "no-store"),
            ("Pragma", "no-cache"),
            ("X-Content-Type-Options", "nosniff"),
        ]
        start_response("200 OK", headers)
        return [data]

    @staticmethod
    def _binary_range_response(environ: dict, start_response, data: bytes):
        size = len(data)
        begin, end, status = 0, max(0, size - 1), "200 OK"
        requested = environ.get("HTTP_RANGE", "")
        if requested:
            match = re.fullmatch(r"bytes=([0-9]{0,20})-([0-9]{0,20})", requested)
            if not match or not any(match.groups()) or size == 0:
                start_response(
                    "416 Range Not Satisfiable",
                    [("Content-Length", "0"), ("Content-Range", f"bytes */{size}"), ("Cache-Control", "no-store")],
                )
                return []
            left, right = match.groups()
            if left:
                begin = int(left)
                end = min(int(right), size - 1) if right else size - 1
            else:
                begin = max(0, size - int(right))
                end = size - 1
            if begin > end or begin >= size:
                start_response(
                    "416 Range Not Satisfiable",
                    [("Content-Length", "0"), ("Content-Range", f"bytes */{size}"), ("Cache-Control", "no-store")],
                )
                return []
            status = "206 Partial Content"
        body = data[begin : end + 1] if size else b""
        headers = [
            ("Content-Type", "application/octet-stream"),
            ("Content-Length", str(len(body))),
            ("Accept-Ranges", "bytes"),
            ("Cache-Control", "no-store"),
            ("Pragma", "no-cache"),
            ("X-Content-Type-Options", "nosniff"),
        ]
        if requested:
            headers.append(("Content-Range", f"bytes {begin}-{end}/{size}"))
        start_response(status, headers)
        if environ.get("REQUEST_METHOD") == "HEAD":
            return []
        return [body]

    def _stream_rom_download(
        self,
        environ: dict,
        start_response,
        stored_name: str,
        filename: str,
        expected_size: int,
        expected_sha256: str,
        integrity_error: str = "Stored ROM failed integrity check",
    ):
        rom_path = self._rom_path(stored_name)
        st = rom_path.stat()
        size = int(st.st_size)
        if size != expected_size or size < 1:
            raise OSError(integrity_error)
        cache_key = (st.st_ino, size, st.st_mtime_ns, st.st_ctime_ns, expected_sha256)
        if self._rom_sha_cache.get(stored_name) != cache_key:
            digest = hashlib.sha256()
            hashed = 0
            with rom_path.open("rb") as verify_f:
                while True:
                    chunk = verify_f.read(65536)
                    if not chunk:
                        break
                    hashed += len(chunk)
                    digest.update(chunk)
            if hashed != expected_size or digest.hexdigest() != expected_sha256:
                raise OSError(integrity_error)
            self._rom_sha_cache[stored_name] = cache_key

        begin, end, status = 0, size - 1, "200 OK"
        requested = environ.get("HTTP_RANGE", "")
        if requested:
            match = re.fullmatch(r"bytes=([0-9]{0,20})-([0-9]{0,20})", requested)
            if not match or not any(match.groups()):
                start_response(
                    "416 Range Not Satisfiable",
                    [
                        ("Content-Length", "0"),
                        ("Content-Range", f"bytes */{size}"),
                        ("Accept-Ranges", "bytes"),
                        ("Cache-Control", "no-store"),
                    ],
                )
                return []
            left, right = match.groups()
            if left:
                begin = int(left)
                end = min(int(right), size - 1) if right else size - 1
            else:
                suffix = int(right)
                if suffix <= 0:
                    start_response(
                        "416 Range Not Satisfiable",
                        [
                            ("Content-Length", "0"),
                            ("Content-Range", f"bytes */{size}"),
                            ("Accept-Ranges", "bytes"),
                            ("Cache-Control", "no-store"),
                        ],
                    )
                    return []
                begin = max(0, size - suffix)
                end = size - 1
            if begin > end or begin >= size:
                start_response(
                    "416 Range Not Satisfiable",
                    [
                        ("Content-Length", "0"),
                        ("Content-Range", f"bytes */{size}"),
                        ("Accept-Ranges", "bytes"),
                        ("Cache-Control", "no-store"),
                    ],
                )
                return []
            status = "206 Partial Content"

        length = end - begin + 1
        headers = [
            ("Content-Type", "application/octet-stream"),
            ("Content-Length", str(length)),
            ("Accept-Ranges", "bytes"),
            ("Content-Disposition", f'attachment; filename="{filename}"'),
            ("Cache-Control", "no-store"),
            ("Pragma", "no-cache"),
            ("X-Content-Type-Options", "nosniff"),
        ]
        if requested:
            headers.append(("Content-Range", f"bytes {begin}-{end}/{size}"))
        if environ.get("REQUEST_METHOD") == "HEAD":
            start_response(status, headers)
            return []

        handle = rom_path.open("rb")
        try:
            handle.seek(begin)
        except Exception:
            handle.close()
            raise
        start_response(status, headers)

        def chunks():
            remaining = length
            try:
                while remaining:
                    block = handle.read(min(65536, remaining))
                    if not block:
                        raise OSError("Stored ROM changed during download")
                    remaining -= len(block)
                    yield block
            finally:
                handle.close()

        return chunks()

    @staticmethod
    def _runtime_status(path: Path, service: str) -> dict:
        result = {
            "available": False,
            "stale": True,
            "age_seconds": None,
            "service": service,
        }
        try:
            if path.stat().st_size > 512 * 1024:
                return result
            value = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, UnicodeDecodeError, json.JSONDecodeError):
            return result
        if not isinstance(value, dict) or value.get("schema") != 1 or value.get("service") != service:
            return result
        try:
            generated = int(value.get("generated_at", 0))
        except (TypeError, ValueError):
            return result
        age = max(0, int(time.time()) - generated) if generated > 0 else None
        value["available"] = True
        value["age_seconds"] = age
        value["stale"] = age is None or age > 5
        return value

    def _radio_health_summary(self) -> dict:
        result = {
            "available": False,
            "generated_at": None,
            "age_seconds": None,
            "stale": True,
            "healthy": 0,
            "unhealthy": 0,
            "total": 0,
        }
        try:
            lines = self.radio_health_path.read_text(encoding="utf-8").splitlines()
        except (OSError, UnicodeDecodeError):
            return result
        generated = 0
        healthy = unhealthy = total = 0
        for line in lines:
            if line.startswith("# generated_unix="):
                try:
                    generated = int(line.split("=", 1)[1])
                except ValueError:
                    generated = 0
                continue
            if not line or line.startswith("#"):
                continue
            fields = line.split("\t")
            if len(fields) < 6:
                continue
            total += 1
            if fields[0].strip() == "1":
                healthy += 1
            else:
                unhealthy += 1
        age = max(0, int(time.time()) - generated) if generated > 0 else None
        result.update({
            "available": True,
            "generated_at": generated or None,
            "age_seconds": age,
            "stale": age is None or age > 18 * 60 * 60,
            "healthy": healthy,
            "unhealthy": unhealthy,
            "total": total,
        })
        return result

    def _restart_radio_session(self, uid: int) -> None:
        if not 1 <= uid <= 65534:
            raise ValidationError("Invalid Radio user ID.")
        if self.radio_control is not None:
            result = self.radio_control(uid)
            if result not in (None, True, "OK"):
                raise ConflictError(str(result))
            return
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as control:
            control.settimeout(1.5)
            control.connect(str(self.radio_control_path))
            control.sendall(f"RESTART {uid}\n".encode("ascii"))
            response = control.recv(128).decode("ascii", "replace").strip()
        if response != "OK":
            if response.startswith("ERROR "):
                raise ConflictError(response[6:].replace("_", " ").title())
            raise OSError("Invalid Radio control response")

    @staticmethod
    def _build_result(client_build: int, official_build: int | None) -> str:
        if official_build is None:
            return "missing"
        if client_build == official_build:
            return "current"
        if client_build < official_build:
            return "update"
        return "local_newer"

    def _operations_snapshot(self) -> dict:
        room = self._runtime_status(self.room_status_path, "room")
        radio = self._runtime_status(self.radio_status_path, "radio")
        roms = self._runtime_status(self.roms_status_path, "roms")
        radio["station_health"] = self._radio_health_summary()

        catalog = {item["room_rom_id"]: item for item in self.store.list_official_roms()}
        checks = []
        check_map = {}
        if roms.get("available") and isinstance(roms.get("checks"), list):
            for raw in roms["checks"]:
                if not isinstance(raw, dict):
                    continue
                try:
                    uid = int(raw.get("uid", 0))
                    room_rom_id = str(raw.get("room_rom_id", ""))
                    client_build = int(raw.get("client_build", 0))
                except (TypeError, ValueError):
                    continue
                if uid <= 0 or len(room_rom_id) != 8 or client_build < 0:
                    continue
                official = catalog.get(room_rom_id)
                current_build = int(official["build"]) if official is not None else None
                item = dict(raw)
                item["catalog_build"] = current_build
                item["catalog_result"] = self._build_result(client_build, current_build)
                checks.append(item)
                check_map[(uid, room_rom_id)] = item
            roms["checks"] = checks

        if room.get("available") and isinstance(room.get("clients"), list):
            for client in room["clients"]:
                if not isinstance(client, dict):
                    continue
                try:
                    key = (int(client.get("uid", 0)), str(client.get("rom_id", "")))
                except (TypeError, ValueError):
                    continue
                build = check_map.get(key)
                if build is not None:
                    client["rom_build"] = build

        room_roms_by_uid = {}
        if room.get("available") and isinstance(room.get("clients"), list):
            for client in room["clients"]:
                if not isinstance(client, dict):
                    continue
                try:
                    uid = int(client.get("uid", 0))
                except (TypeError, ValueError):
                    continue
                room_id = str(client.get("rom_id", ""))
                if uid > 0 and len(room_id) == 8:
                    room_roms_by_uid.setdefault(uid, []).append(room_id)

        if radio.get("available") and isinstance(radio.get("sessions"), list):
            for session in radio["sessions"]:
                if not isinstance(session, dict):
                    continue
                try:
                    uid = int(session.get("uid", 0))
                except (TypeError, ValueError):
                    continue
                candidates = [check_map.get((uid, rom_id)) for rom_id in room_roms_by_uid.get(uid, [])]
                candidates = [item for item in candidates if item is not None]
                if candidates:
                    session["rom_build"] = max(candidates, key=lambda item: int(item.get("checked_at", 0)))

        return {"room": room, "radio": radio, "roms": roms}

    def _enrollment_lifecycle_snapshot(self) -> dict:
        snapshot = enrollment_lifecycle_snapshot(
            self.enrollment_base, leaf_warn_days=self.enroll_leaf_warn_days,
            ca_warn_days=self.enroll_ca_warn_days,
        )
        snapshot["client_certificates"] = self.store.certificate_lifecycle_summary(
            self.cert_renew_before_days
        )
        return snapshot

    def _prepare_certificate_download_dir(self) -> None:
        self.certificate_download_dir.mkdir(parents=True, exist_ok=True)
        try:
            self.certificate_download_dir.chmod(0o700)
        except OSError:
            pass

    def _prepare_rom_dir(self) -> None:
        self.rom_dir.mkdir(parents=True, exist_ok=True)
        try:
            self.rom_dir.chmod(0o750)
        except OSError:
            pass

    def _rom_path(self, stored_name: str) -> Path:
        if not stored_name or stored_name != Path(stored_name).name:
            raise OSError("Invalid ROM storage file name")
        return self.rom_dir / stored_name

    @staticmethod
    def _validate_room_rom_id(value) -> str:
        text = str(value)
        try:
            encoded = text.encode("ascii")
        except UnicodeEncodeError as exc:
            raise ValidationError("Room ROM ID must be exactly 8 printable ASCII bytes.") from exc
        if len(encoded) != 8 or any(byte < 0x20 or byte > 0x7e for byte in encoded):
            raise ValidationError("Room ROM ID must be exactly 8 printable ASCII bytes.")
        return text

    @staticmethod
    def _validate_rom_build(value) -> int:
        try:
            build = int(value)
        except (TypeError, ValueError) as exc:
            raise ValidationError("ROM build must be an integer from 1 through 4294967295.") from exc
        if build < 1 or build > 0xFFFFFFFF:
            raise ValidationError("ROM build must be an integer from 1 through 4294967295.")
        return build

    @staticmethod
    def _validate_rom_text(value, label: str, limit: int, required: bool = False) -> str:
        text = str(value or "").strip()
        if required and not text:
            raise ValidationError(f"{label} is required.")
        if len(text) > limit or any(ord(ch) < 0x20 and ch not in "\t" for ch in text):
            raise ValidationError(f"{label} is too long or contains invalid characters.")
        return text

    @staticmethod
    def _validate_rom_file_name(value) -> str:
        name = str(value or "").strip()
        if (not name or len(name) > 120 or name != Path(name).name or
                any(ord(ch) < 0x20 or ch in '"\\/' for ch in name)):
            raise ValidationError("ROM filename is invalid.")
        suffix = Path(name).suffix.lower()
        if suffix not in {".uze", ".hex", ".bin"}:
            raise ValidationError("Official ROM files must use .uze, .hex, or .bin.")
        return name

    @staticmethod
    def _validate_uze_blob(data: bytes) -> None:
        # packrom fixes dependency byte zero at 512 + 61440.  A normal UZE may
        # be short and is padded by the updater; a dependency-bearing UZE must
        # include the complete 60 KiB program region followed by exactly the
        # dependency length declared in the header at 0x195.
        UZE_BASE = 512 + 61440
        DEPENDENCY_LEN_OFFSET = 0x195
        if len(data) < 512 or data[:6] != b"UZEBOX":
            raise ValidationError("The .uze file is not a valid Uzebox ROM image.")
        program_size = int.from_bytes(data[8:12], "little")
        if program_size < 1 or program_size > 61440:
            raise ValidationError("The .uze file has an invalid program size.")
        required = 512 + program_size
        if len(data) < required:
            raise ValidationError("The .uze file is shorter than its declared program size.")
        dependency_len = int.from_bytes(data[DEPENDENCY_LEN_OFFSET:DEPENDENCY_LEN_OFFSET + 4], "little")
        if dependency_len:
            expected = UZE_BASE + dependency_len
            if len(data) != expected:
                raise ValidationError("The .uze dependency length does not match the file size.")
            if any(value != 0xFF for value in data[required:UZE_BASE]):
                raise ValidationError("The .uze program slot is not FF-padded before its dependency.")
        else:
            if len(data) > UZE_BASE:
                raise ValidationError("The .uze file has undeclared data after the program slot.")
            if any(value != 0xFF for value in data[required:]):
                raise ValidationError("The .uze file contains non-FF data after its program payload.")

    @staticmethod
    def _validate_uzenet_release_identity(data: bytes, room_rom_id: str, build: int) -> bool:
        try:
            return validate_uze_identity(data, room_rom_id, build)
        except RomIdentityError as exc:
            raise ValidationError(str(exc)) from exc

    def _decode_rom_upload(self, value) -> bytes:
        text = str(value or "")
        if not text:
            raise ValidationError("ROM file data is required.")
        try:
            data = base64.b64decode(text, validate=True)
        except (binascii.Error, ValueError) as exc:
            raise ValidationError("ROM file data is invalid.") from exc
        if not data or len(data) > self.rom_max_bytes:
            raise ValidationError(f"ROM file must be between 1 and {self.rom_max_bytes} bytes.")
        return data

    def _write_rom_file(self, data: bytes, file_name: str) -> str:
        suffix = Path(file_name).suffix.lower()
        for _ in range(20):
            stored_name = f"rom-{secrets.token_hex(20)}{suffix}"
            path = self._rom_path(stored_name)
            flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
            if hasattr(os, "O_NOFOLLOW"):
                flags |= os.O_NOFOLLOW
            try:
                fd = os.open(path, flags, 0o640)
            except FileExistsError:
                continue
            with os.fdopen(fd, "wb") as output:
                output.write(data)
                output.flush()
                os.fsync(output.fileno())
            return stored_name
        raise OSError("Unable to allocate ROM storage file")

    def _remove_rom_file(self, stored_name: str | None) -> None:
        if not stored_name:
            return
        self._rom_path(stored_name).unlink(missing_ok=True)

    def _rom_crc(self, rom: dict) -> str:
        """The program CRC-32 in a .uze header (bytes 334-337), as 8 hex digits.

        Emulators identify a game in netplay and in the emulator lobby by this
        CRC, so listing it lets them find the exact build a match needs before
        downloading. Empty when the file is not a .uze or its header has none.
        Cached by SHA-256, which changes whenever the stored file does."""
        sha = str(rom.get("sha256") or "")
        cached = self._rom_crc_cache.get(sha)
        if cached is not None:
            return cached
        crc = ""
        try:
            with self._rom_path(str(rom.get("stored_name") or "")).open("rb") as handle:
                header = handle.read(512)
            if len(header) == 512 and header[:6] == b"UZEBOX":
                value = int.from_bytes(header[334:338], "little")
                crc = f"{value:08X}" if value else ""
        except OSError:
            return ""
        if sha:
            self._rom_crc_cache[sha] = crc
        return crc

    def _public_rom(self, rom: dict) -> dict:
        result = {key: value for key, value in rom.items() if key != "stored_name"}
        result["download_url"] = f"/api/roms/{int(result['id'])}/download"
        result["lookup_url"] = f"/api/roms/by-id/{result['room_rom_id_hex']}"
        result["updater_compatible"] = Path(str(result["file_name"])).suffix.lower() == ".uze"
        result["rom_crc"] = self._rom_crc(rom)
        return result

    @staticmethod
    def _validate_rom_channel(value: object, default: str = "official") -> str:
        if value in (None, ""):
            return default
        text = str(value).strip().lower()
        if text not in ("official", "experimental"):
            raise ValidationError("Channel must be official or experimental.")
        return text

    @staticmethod
    def _validate_rom_category(value: object, default: str = "games") -> str:
        if value in (None, ""):
            return default
        text = str(value).strip().lower()
        if text not in ("games", "apps", "emulators"):
            raise ValidationError("Category must be games, apps, or emulators.")
        return text

    @staticmethod
    def _public_rom_release(release: dict) -> dict:
        result = {key: value for key, value in release.items() if key != "stored_name"}
        result["download_url"] = (
            f"/api/admin/roms/{int(result['rom_id'])}/releases/{int(result['id'])}/download"
        )
        return result

    def _require_rom_access(self, environ: dict) -> tuple[dict, dict] | None:
        if self.store.public_rom_downloads():
            return None
        session, user = self._require_active_user(environ)
        permissions = set(user.get("permissions", []))
        if not user.get("is_admin") and not ({"roms.download", "updater.use"} & permissions):
            raise AuthorizationError("ROM download permission required.")
        return session, user

    def _certificate_path(self, file_name: str) -> Path:
        if not file_name or file_name != Path(file_name).name:
            raise OSError("Invalid certificate download file name")
        return self.certificate_download_dir / file_name

    def _write_certificate_bundle(self, data: bytes) -> str:
        for _ in range(20):
            file_name = f"cert-{secrets.token_hex(20)}.bin"
            path = self._certificate_path(file_name)
            flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
            if hasattr(os, "O_NOFOLLOW"):
                flags |= os.O_NOFOLLOW
            try:
                fd = os.open(path, flags, 0o600)
            except FileExistsError:
                continue
            with os.fdopen(fd, "wb") as output:
                output.write(data)
                output.flush()
                os.fsync(output.fileno())
            return file_name
        raise OSError("Unable to allocate certificate download file")

    def _remove_certificate_file(self, file_name: str | None) -> bool:
        if not file_name:
            return True
        try:
            self._certificate_path(file_name).unlink(missing_ok=True)
            return True
        except OSError:
            return False

    def _prune_certificate_downloads(self) -> None:
        for device_id, file_name in self.store.expire_certificate_downloads():
            if self._remove_certificate_file(file_name):
                self.store.clear_certificate_download_file(device_id, file_name)

    def _session_cookie(self, user_id: int) -> tuple[str, str]:
        payload = {
            "uid": user_id,
            "csrf": secrets.token_urlsafe(24),
            "exp": int(time.time()) + 12 * 3600,
        }
        self.presence.touch(payload)
        encoded = _b64(json.dumps(payload, separators=(",", ":")).encode("utf-8"))
        signature = hmac.new(
            self.session_secret.encode("utf-8"),
            encoded.encode("ascii"),
            hashlib.sha256,
        ).digest()
        value = f"{encoded}.{_b64(signature)}"
        attributes = [
            f"uzenet_session={value}",
            "Path=/",
            "HttpOnly",
            "SameSite=Lax",
            "Max-Age=43200",
        ]
        if self.cookie_secure:
            attributes.append("Secure")
        return "Set-Cookie", "; ".join(attributes)

    def _clear_session_cookie(self) -> tuple[str, str]:
        attributes = [
            "uzenet_session=",
            "Path=/",
            "HttpOnly",
            "SameSite=Lax",
            "Max-Age=0",
        ]
        if self.cookie_secure:
            attributes.append("Secure")
        return "Set-Cookie", "; ".join(attributes)

    def _guest_pass_cookie(self, gp: dict) -> tuple[str, str]:
        now = int(time.time())
        max_age = 30 * 86400
        if gp.get("expires_at"):
            max_age = max(60, min(365 * 86400, int(gp["expires_at"]) - now))
        payload = {"gpid": int(gp["id"]), "exp": now + max_age}
        encoded = _b64(json.dumps(payload, separators=(",", ":")).encode("utf-8"))
        signature = hmac.new(
            self.session_secret.encode("utf-8"),
            b"gp:" + encoded.encode("ascii"),
            hashlib.sha256,
        ).digest()
        value = f"{encoded}.{_b64(signature)}"
        attributes = [
            f"uzenet_guest_pass={value}",
            "Path=/",
            "HttpOnly",
            "SameSite=Lax",
            f"Max-Age={max_age}",
        ]
        if self.cookie_secure:
            attributes.append("Secure")
        return "Set-Cookie", "; ".join(attributes)

    def _clear_guest_pass_cookie(self) -> tuple[str, str]:
        attributes = [
            "uzenet_guest_pass=",
            "Path=/",
            "HttpOnly",
            "SameSite=Lax",
            "Max-Age=0",
        ]
        if self.cookie_secure:
            attributes.append("Secure")
        return "Set-Cookie", "; ".join(attributes)

    def _guest_pass_from_cookie(self, environ: dict) -> dict | None:
        cookies = {}
        for item in environ.get("HTTP_COOKIE", "").split(";"):
            if "=" in item:
                key, value = item.strip().split("=", 1)
                cookies[key] = value
        token = cookies.get("uzenet_guest_pass", "")
        if "." not in token:
            return None
        encoded, signature = token.rsplit(".", 1)
        expected = hmac.new(
            self.session_secret.encode("utf-8"),
            b"gp:" + encoded.encode("ascii"),
            hashlib.sha256,
        ).digest()
        try:
            if not hmac.compare_digest(expected, _unb64(signature)):
                return None
            payload = json.loads(_unb64(encoded))
            if int(payload.get("exp", 0)) < int(time.time()):
                return None
            gpid = int(payload["gpid"])
        except Exception:
            return None
        return self.store.get_active_guest_pass(gpid)

    @staticmethod
    def _guest_pass_html(gp: dict | None) -> bytes:
        if not gp:
            body = (
                "<h1>Guest Pass Invalid or Expired</h1>"
                "<p>This zero-registration guest pass link is invalid, expired, or has been revoked by the administrator.</p>"
                "<p><a class='btn' href='/'>Return to UzeNet</a></p>"
            )
            title = "Guest Pass Invalid — UzeNet"
        else:
            lbl = html.escape(str(gp["label"]))
            perms = gp.get("permissions") or []
            pills = "".join(f"<span class='pill'>{html.escape(p)}</span>" for p in perms) or "<span class='pill'>Basic guest play</span>"
            exp_txt = "No expiration" if not gp.get("expires_at") else time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime(int(gp["expires_at"])))
            has_files = "unos.files" in perms
            files_btn = "<a class='btn' href='/unos-files'>Open H:/ Cloud Drive</a>" if has_files else ""
            body = (
                f"<h1>Welcome, {lbl}!</h1>"
                "<p>Your <strong>zero-registration UzeNet Guest Pass</strong> is now active in this browser — no account, email, or password required.</p>"
                f"<div class='pills'>{pills}</div>"
                f"<p class='hint'>Status: Active · Expires: {html.escape(exp_txt)}</p>"
                "<div class='acts'>"
                "<a class='btn pri' href='/try/?rom=60'>Launch UNOS (Web Emulator)</a>"
                f"{files_btn}"
                "<a class='btn' href='/print/'>Web Print Bridge</a>"
                "<button class='btn del' id='clearBtn' type='button'>Deactivate Pass</button>"
                "</div>"
                "<p class='hint' style='margin-top:14px;'>Using real Uzebox hardware? Type <code>login YOUR-PASS-CODE</code> in UNOS Cmd Shell or enter it in UNOS Network Menu.</p>"
                "<script>document.getElementById('clearBtn').onclick=async()=>{"
                "await fetch('/api/guest-pass/clear',{method:'POST',credentials:'same-origin'});"
                "location.href='/';};</script>"
            )
            title = f"Guest Pass Active ({lbl}) — UzeNet"
        return (
            "<!DOCTYPE html><html lang='en'><head><meta charset='utf-8'/>"
            "<meta name='viewport' content='width=device-width,initial-scale=1'/>"
            f"<title>{title}</title><link rel='stylesheet' href='/app.css'/>"
            "<style>.gp-card{max-width:660px;margin:48px auto;padding:24px;background:#141a26;border:1px solid #263248;border-radius:14px;color:#e2e8f0;}"
            ".pills{display:flex;flex-wrap:wrap;gap:6px;margin:14px 0;}.pill{padding:4px 10px;border-radius:999px;background:#1e3a8a;color:#bfdbfe;font-size:13px;}"
            ".acts{display:flex;flex-wrap:wrap;gap:10px;margin-top:18px;}.btn{padding:9px 14px;border-radius:8px;border:1px solid #334155;background:#1e293b;color:#e2e8f0;text-decoration:none;cursor:pointer;font-weight:600;}"
            ".btn.pri{background:#2563eb;border-color:#3b82f6;color:#fff;}.btn.del{border-color:#7f1d1d;color:#fecaca;}</style>"
            "</head><body><div class='gp-card'>" + body + "</div></body></html>"
        ).encode("utf-8")

    def _session(self, environ: dict) -> dict | None:
        cookies = {}
        for item in environ.get("HTTP_COOKIE", "").split(";"):
            if "=" in item:
                key, value = item.strip().split("=", 1)
                cookies[key] = value
        token = cookies.get("uzenet_session", "")
        if "." not in token:
            return None
        encoded, signature = token.rsplit(".", 1)
        expected = hmac.new(
            self.session_secret.encode("utf-8"),
            encoded.encode("ascii"),
            hashlib.sha256,
        ).digest()
        try:
            if not hmac.compare_digest(expected, _unb64(signature)):
                return None
            payload = json.loads(_unb64(encoded))
            if int(payload["exp"]) < int(time.time()):
                return None
            return payload
        except (ValueError, KeyError, json.JSONDecodeError):
            return None

    def _require_session(self, environ: dict, csrf: bool = False) -> dict:
        session = self._session(environ)
        if not session:
            raise AuthenticationError("Sign in required.")
        if csrf and not hmac.compare_digest(
            str(session.get("csrf", "")), environ.get("HTTP_X_CSRF_TOKEN", "")
        ):
            raise AuthenticationError("Invalid CSRF token.")
        return session

    def _require_active_user(self, environ: dict, csrf: bool = False) -> tuple[dict, dict]:
        session = self._require_session(environ, csrf=csrf)
        user = self.store.get_user(int(session["uid"]))
        if not user or user["status"] != "active":
            raise AuthenticationError("Sign in required.")
        audit.bind(user_id=int(session['uid']))
        return session, user

    def _require_admin(self, environ: dict, csrf: bool = False) -> tuple[dict, dict]:
        session, user = self._require_active_user(environ, csrf=csrf)
        if not user.get("is_admin"):
            raise AuthorizationError("Administrator access required.")
        return session, user

    def _verify_turnstile(self, token: str, remote_ip: str, action: str) -> bool:
        if self.turnstile_verifier:
            return bool(self.turnstile_verifier(token, remote_ip))
        if not self.turnstile_secret or not token:
            return False
        encoded = parse.urlencode(
            {
                "secret": self.turnstile_secret,
                "response": token,
                "remoteip": remote_ip,
            }
        ).encode("ascii")
        try:
            with request.urlopen(
                "https://challenges.cloudflare.com/turnstile/v0/siteverify",
                data=encoded,
                timeout=8,
            ) as response:
                result = json.load(response)
        except Exception:
            return False
        if not result.get("success"):
            return False
        if self.turnstile_hostname and result.get("hostname") != self.turnstile_hostname:
            return False
        return result.get("action") == action

    def _lichess_request(
        self, method: str, path: str, data: dict | None = None, token: str = ""
    ) -> tuple[int, dict]:
        url = f"{self.lichess_base_url}{path}"
        if self.lichess_http:
            return self.lichess_http(method, url, data, token)
        encoded = parse.urlencode(data).encode("utf-8") if data is not None else None
        headers = {"Accept": "application/json"}
        if token:
            headers["Authorization"] = f"Bearer {token}"
        req = request.Request(url, data=encoded, headers=headers, method=method)
        try:
            with request.urlopen(req, timeout=12) as response:
                body = response.read()
                return response.status, json.loads(body or b"{}")
        except HTTPError as exc:
            try:
                body = json.loads(exc.read() or b"{}")
            except json.JSONDecodeError:
                body = {}
            return exc.code, body
        except (URLError, TimeoutError, json.JSONDecodeError) as exc:
            raise AccountError("Lichess is temporarily unavailable.") from exc

    def _lichess_token_scopes(self, token: str) -> list[str]:
        url = f"{self.lichess_base_url}/api/token/test"
        if self.lichess_http:
            status, result = self.lichess_http("TEST", url, {"token": token}, "")
        else:
            req = request.Request(
                url,
                data=token.encode("ascii"),
                headers={
                    "Accept": "application/json",
                    "Content-Type": "text/plain",
                },
                method="POST",
            )
            try:
                with request.urlopen(req, timeout=12) as response:
                    status, result = response.status, json.load(response)
            except (HTTPError, URLError, TimeoutError, json.JSONDecodeError) as exc:
                raise AccountError("Lichess is temporarily unavailable.") from exc
        token_info = result.get(token) if status == 200 and isinstance(result, dict) else None
        if not isinstance(token_info, dict):
            raise AuthenticationError("That Lichess token is invalid.")
        return [
            scope.strip()
            for scope in str(token_info.get("scopes", "")).split(",")
            if scope.strip()
        ]

    def _latest_rom_zip(self) -> bytes:
        roms = self.store.list_official_roms()
        manifest_roms = []
        output = io.BytesIO()
        with zipfile.ZipFile(output, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for summary in roms:
                rom = self.store.get_official_rom(int(summary["id"]), include_unpublished=False)
                if not rom:
                    continue
                data = self._rom_path(str(rom["stored_name"])).read_bytes()
                if len(data) != int(rom["file_size"]) or hashlib.sha256(data).hexdigest() != rom["sha256"]:
                    raise OSError("Stored ROM failed integrity check")
                archive.writestr(str(rom["file_name"]), data)
                public = self._public_rom(rom)
                manifest_roms.append({
                    key: public[key]
                    for key in (
                        "id", "room_rom_id", "room_rom_id_hex", "build", "title", "version",
                        "description", "release_notes", "file_name", "file_size", "sha256", "updated_at"
                    )
                })
            manifest = {
                "format": "UZENET-OFFICIAL-ROM-SET",
                "format_version": 3,
                "generated_at": int(time.time()),
                "roms": manifest_roms,
            }
            archive.writestr(
                "MANIFEST.JSON",
                json.dumps(manifest, indent=2, sort_keys=True).encode("utf-8") + b"\n",
            )
        return output.getvalue()

    @audit.http_audit
    def __call__(self, environ: dict, start_response):
        path = environ.get("PATH_INFO", "")
        method = environ.get("REQUEST_METHOD", "GET").upper()
        remote_ip = self._remote_ip(environ)
        try:
            if path == '/api/browser/events' and method == 'POST':
                # Client telemetry is explicitly untrusted; peer IP is server-derived.
                if environ.get('HTTP_SEC_FETCH_SITE') not in ('same-origin', 'none'):
                    raise AuthorizationError('Same-origin browser request required.')
                data = self._read_json(environ, max_length=512)
                if data.get('event') not in ('emulator_started', 'rom_load_requested'):
                    raise ValidationError('Invalid browser event.')
                instance = data.get('browser_instance', '')
                if not isinstance(instance,str) or not re.fullmatch(r'[a-f0-9]{32}',instance):
                    raise ValidationError('Invalid browser instance.')
                session = self._session(environ)
                audit.emit('browser.'+data['event'], component='browser', client_reported=True,
                           browser_instance=instance, user_id=int(session['uid']) if session else None)
                return self._json(start_response, 200, {'ok':True})

            if path == '/api/admin/audit-health' and method == 'GET':
                self._require_admin(environ)
                try:
                    health=json.loads(Path(os.environ.get('UZENET_AUDIT_STATUS','/run/uzenet-audit/status.json')).read_text())
                    health['stale']=time.time_ns()-health.get('time_ns',0)>10_000_000_000
                except (OSError,ValueError):health={'stale':True,'error':'Audit collector status unavailable'}
                return self._json(start_response, 200, health)

            if path == "/api/console-agreement" and method == "GET":
                with self.store.connect() as db:
                    enabled = bool(db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='console_signup'").fetchone())
                return self._json(start_response, 200, {"console_email_available": enabled})

            if path == "/api/console-agreement" and method == "POST":
                data = self._read_json(environ)
                return self._json(start_response, 200, signup_terms.approve_invitation(self.store, data, remote_ip))

            if path == "/api/console-email-agreement" and method == "POST":
                data = self._read_json(environ)
                return self._json(start_response, 200, signup_terms.approve_console_email(self.store, data, remote_ip))

            if path == "/api/service-agreement" and method == "GET":
                return self._json(start_response, 200, signup_terms.public_agreement())

            if path == "/api/config" and method == "GET":
                return self._json(
                    start_response,
                    200,
                    {
                        **self.store.browser_guest_settings(),
                        "registration_available": self.registration_available,
                        "registration_mode": self.registration_mode,
                        "email_verification_required": self.signup_email.required,
                        "recovery_available": self.recovery_available,
                        "turnstile_sitekey": self.turnstile_sitekey,
                    },
                )

            if path == '/api/admin/support' and method == 'GET':
                self._require_admin(environ)
                return self._json(start_response, 200, self.remote_help.listing())

            if path.startswith('/api/admin/support/') and method in ('GET', 'POST'):
                session, _ = self._require_admin(environ, csrf=method == 'POST')
                code = path[len('/api/admin/support/'):]
                self.remote_help.validate_code(code)
                if method == 'POST':
                    data = self._read_json(environ)
                    if set(data) != {'action'}:
                        raise ValidationError('Supply only action.')
                    self.remote_help.action(code, data['action'], int(session['uid']))
                query = parse.parse_qs(environ.get('QUERY_STRING', ''))
                cursor = query.get('after', ['0'])
                if len(cursor) != 1 or not re.fullmatch('[0-9]{1,3}', cursor[0]):
                    raise ValidationError('Invalid trace cursor.')
                return self._json(start_response, 200, self.remote_help.listing(code, int(cursor[0])))

            if path == '/api/admin/messages' and method == 'GET':
                session, _ = self._require_admin(environ)
                return self._json(start_response, 200, self.admin_messages.listing(int(session['uid'])))

            if path.startswith('/api/admin/messages/') and method == 'POST':
                session, _ = self._require_admin(environ, csrf=True)
                suffix = path[len('/api/admin/messages/'):]
                if not suffix.isascii() or not suffix.isdigit() or len(suffix) > 12:
                    raise ValidationError('Invalid message ID.')
                data = self._read_json(environ)
                if set(data) != {'action'}:
                    raise ValidationError('Supply only action.')
                self.admin_messages.action(int(suffix), data['action'], int(session['uid']), remote_ip)
                return self._json(start_response, 200, self.admin_messages.listing(int(session['uid'])))

            if path == "/api/replays" and method == "POST":
                # A CUzeboxEX match replay, as the raw file. Only this content
                # type is taken: browsers must ask first (CORS) to send it from
                # another site, which this API never allows.
                if environ.get("CONTENT_TYPE", "").split(";", 1)[0].strip() != "application/octet-stream":
                    raise ValidationError("Send the replay file as application/octet-stream.")
                try:
                    length = int(environ.get("CONTENT_LENGTH") or "0")
                except ValueError as exc:
                    raise ValidationError("Invalid request length.") from exc
                if length <= 0:
                    raise ValidationError("Send the replay file.")
                if length > self.replays.max_bytes:
                    return self._json(start_response, 413, {
                        "error": f"A match replay may be at most {self.replays.max_bytes // 1024} KB."})
                if not self.store.check_rate("replay.upload", remote_ip, self.replay_uploads_per_hour, 3600):
                    return self._json(start_response, 429, {"error": "Too many replays shared; try again in an hour."})
                blob = environ["wsgi.input"].read(length)
                session = self._session(environ)
                try:
                    meta = self.replays.save(blob, int(session["uid"]) if session else None)
                except ReplayError as exc:
                    raise ValidationError(str(exc)) from exc
                except ReplayFull as exc:
                    return self._json(start_response, 507, {"error": str(exc)})
                audit.emit("replay.shared", component="api", replay_id=meta["id"], size=meta["size"],
                           user_id=int(session["uid"]) if session else None)
                return self._json(start_response, 201, dict(meta, url=f"/emu_lobby/?replay={meta['id']}"))

            if path.startswith("/api/replays/") and method == "GET":
                parts = path[len("/api/replays/"):].split("/")
                meta = self.replays.get(parts[0]) if len(parts) in (1, 2) else None
                if meta is None or (len(parts) == 2 and parts[1] != "file"):
                    return self._json(start_response, 404, {"error": "No such replay: it may have expired."})
                if len(parts) == 1:
                    return self._json(start_response, 200, dict(meta, url=f"/emu_lobby/?replay={meta['id']}"))
                blob = self.replays.read(meta["id"])
                if blob is None:
                    return self._json(start_response, 404, {"error": "No such replay: it may have expired."})
                return self._binary_download(start_response, blob, f"{meta['id']}.cmr")

            if path == "/api/health" and method == "GET":
                return self._json(start_response, 200, self.directory.health())

            if path == '/api/server-info' and method == 'GET':
                manifest = self.directory.manifest()
                return self._json(start_response, 200 if manifest else 404, manifest or {'error': 'Not publishing'})

            if path == '/api/servers' and method == 'GET':
                return self._json(start_response, 200, self.directory.listing())

            if path == '/api/admin/directory' and method in ('GET', 'PUT', 'POST', 'DELETE'):
                session, _ = self._require_admin(environ, csrf=method != 'GET')
                if method == 'PUT':
                    self.directory.configure(self._read_json(environ), int(session['uid']), remote_ip)
                elif method in ('POST', 'DELETE'):
                    data = self._read_json(environ)
                    if set(data) != {'origin'}:
                        raise ValidationError('Supply only the server origin.')
                    action = self.directory.add if method == 'POST' else self.directory.remove
                    action(data['origin'], int(session['uid']), remote_ip)
                return self._json(start_response, 200, {'settings': self.directory.settings(), **self.directory.listing(admin=True)})

            if path == "/api/scores" and method == "GET":
                games = self.store.list_elo_games(top_n=3)
                boards = self.store.list_highscore_boards(top_n=5)
                latest_elo = max((int(game.get("rating_updated_at") or 0) for game in games), default=0)
                latest_score = max((int(board.get("score_updated_at") or 0) for board in boards), default=0)
                latest = max(latest_elo, latest_score)
                updated = (time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime(latest))
                           if latest else "No scores yet")
                # `games` remains the Elo summary for compatibility with the first
                # scoreboard UI; new clients should use the explicit keys.
                return self._json(start_response, 200, {
                    "updated_at": updated, "games": games, "elo_games": games,
                    "highscore_boards": boards,
                })

            if path.startswith("/api/highscores/") and method == "GET":
                parts = path.split("/")
                if len(parts) != 5:
                    raise ValidationError("High-score URL must include ROM ID and board ID.")
                room_rom_id = self._validate_room_rom_id(parts[3])
                try:
                    board_id = int(parts[4])
                except ValueError as exc:
                    raise ValidationError("Invalid high-score board ID.") from exc
                board = self.store.get_highscore_board(room_rom_id, board_id, top_n=100)
                if board is None:
                    return self._json(start_response, 404, {"error": "No high-score board exists for that game/category."})
                return self._json(start_response, 200, {"board": board})

            if path.startswith("/api/elo/") and method == "GET":
                room_rom_id = self._validate_room_rom_id(path.rsplit("/", 1)[1])
                game = self.store.get_elo_game(room_rom_id, top_n=100)
                if game is None:
                    return self._json(start_response, 404, {"error": "No Elo ratings exist for that game."})
                return self._json(start_response, 200, {"game": game})

            if path == "/api/signup-email" and method == "POST":
                if not self.registration_available or not self.signup_email.required:
                    return self._json(start_response, 503, {"error": "Registration is not configured."})
                data = self._read_json(environ)
                if not self.store.check_rate("signup-email.ip", remote_ip, 5, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                if not self._verify_turnstile(str(data.get("turnstile_token", "")), remote_ip, "register"):
                    raise ValidationError("Human verification failed.")
                self.signup_email.send(str(data.get("email", "")))
                return self._json(start_response, 202, {
                    "ok": True,
                    "message": "If this address can be used, a signup link will arrive shortly. Check spam too. Otherwise, sign in or recover your existing account.",
                })

            if path == "/api/register" and method == "POST":
                if not self.registration_available:
                    return self._json(
                        start_response, 503, {"error": "Registration is not configured."}
                    )
                data = self._read_json(environ)
                signup_terms.require_acceptance(data.get("terms_accepted"), data.get("terms_version"))
                display_name = str(data.get("display_name", ""))
                name_key = hashlib.sha256(display_name.casefold().encode()).hexdigest()
                if not self.store.check_rate("register.ip", remote_ip, 5, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                if not self.store.check_rate("register.name", name_key, 3, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                if not self._verify_turnstile(
                    str(data.get("turnstile_token", "")), remote_ip, "register"
                ):
                    return self._json(
                        start_response, 400, {"error": "Human verification failed."}
                    )
                user_id, recovery_code = self.store.register(
                    display_name,
                    str(data.get("password", "")),
                    remote_ip,
                    str(data.get("display_name_10", "")),
                    str(data.get("display_name_7", "")),
                    str(data.get("display_name_4", "")),
                    email_token=str(data.get("email_token", "")) if self.signup_email.required else None,
                    terms_accepted=data["terms_accepted"], terms_version=data["terms_version"],
                )
                return self._json(
                    start_response,
                    201,
                    {
                        "ok": True,
                        "recovery_code": recovery_code,
                        "message": "Save the recovery code; it will not be shown again.",
                    },
                    [self._session_cookie(user_id)],
                )

            if path == "/api/recover-account" and method == "POST":
                if not self.recovery_available:
                    return self._json(
                        start_response, 503, {"error": "Account recovery is unavailable."}
                    )
                data = self._read_json(environ)
                display_name = str(data.get("display_name", ""))
                name_key = hashlib.sha256(display_name.casefold().encode()).hexdigest()
                if not self.store.check_rate("recovery.ip", remote_ip, 5, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                if not self.store.check_rate("recovery.name", name_key, 5, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                if not self._verify_turnstile(
                    str(data.get("turnstile_token", "")),
                    remote_ip,
                    "account_recovery",
                ):
                    return self._json(
                        start_response, 400, {"error": "Human verification failed."}
                    )
                user_id, new_code = self.store.recover_account(
                    display_name,
                    str(data.get("recovery_code", "")),
                    str(data.get("password", "")),
                    remote_ip,
                )
                return self._json(
                    start_response,
                    200,
                    {
                        "ok": True,
                        "recovery_code": new_code,
                        "message": "Password updated. Save the new recovery code.",
                    },
                    [self._session_cookie(user_id)],
                )

            if path == "/api/device-pairing/approve" and method == "POST":
                session, _ = self._require_active_user(environ, csrf=True)
                data = self._read_json(environ)
                if data.get("confirm") is not True:
                    raise ValidationError("Confirm the code matches the console you are setting up.")
                PairingStore(self.store).approve(str(data.get("code", "")), int(session["uid"]), remote_ip, deny=data.get("deny") is True)
                return self._json(start_response, 200, {"ok": True})

            if path == "/api/login" and method == "POST":
                data = self._read_json(environ)
                if "hide_online_status" in data and type(data["hide_online_status"]) is not bool:
                    raise ValidationError("hide_online_status must be true or false.")
                display_name = str(data.get("display_name", ""))
                identity = hashlib.sha256(
                    f"{remote_ip}|{display_name.casefold()}".encode()
                ).hexdigest()
                if not self.store.check_rate("login", identity, 10, 900):
                    return self._json(start_response, 429, {"error": "Try again later."})
                user_id = self.store.authenticate(
                    display_name, str(data.get("password", "")), remote_ip
                )
                if "hide_online_status" in data:
                    self.presence.set_hidden(user_id, data["hide_online_status"])
                user = self.store.get_user(user_id)
                return self._json(
                    start_response,
                    200,
                    {"ok": True, "display_name": user["display_name"]},
                    [self._session_cookie(user_id)],
                )

            if path == "/api/logout" and method == "POST":
                session = self._require_session(environ, csrf=True)
                self.presence.leave(session)
                return self._json(
                    start_response, 200, {"ok": True}, [self._clear_session_cookie()]
                )

            if path == "/api/me" and method == "GET":
                session, user = self._require_active_user(environ)
                user["csrf_token"] = session["csrf"]
                user["hide_online_status"] = self.presence.hidden(int(session["uid"]))
                return self._json(start_response, 200, user)

            if path == "/api/presence" and method == "GET":
                room = self._runtime_status(self.room_status_path, "room")
                return self._json(start_response, 200, self.presence.public(room))

            if path in ("/api/roms/updater/live.bin", "/api/presence.bin") and method in {"GET", "HEAD"}:
                room = self._runtime_status(self.room_status_path, "room")
                return self._binary_range_response(
                    environ, start_response, self.presence.live_binary(room)
                )

            if path == "/api/presence" and method == "POST":
                session, _ = self._require_active_user(environ, csrf=True)
                self.presence.touch(session)
                return self._json(start_response, 200, {"ok": True})

            if path == "/api/account/presence" and method == "PUT":
                session, _ = self._require_active_user(environ, csrf=True)
                data = self._read_json(environ)
                if set(data) != {"hide_online_status"} or type(data["hide_online_status"]) is not bool:
                    raise ValidationError("Provide hide_online_status as true or false.")
                self.presence.set_hidden(int(session["uid"]), data["hide_online_status"])
                return self._json(start_response, 200, {"hide_online_status": data["hide_online_status"]})

            if path == "/api/account/timezone" and method in ("GET", "PUT"):
                session, _ = self._require_active_user(environ, csrf=method == "PUT")
                uid = int(session["uid"])
                if method == "PUT":
                    data = self._read_json(environ)
                    if set(data) != {"timezone"}:
                        raise ValidationError("Provide only the timezone setting.")
                    try:
                        self.timezones.set(uid, data["timezone"])
                    except ValueError as exc:
                        raise ValidationError(str(exc)) from exc
                    self.store.audit(uid, "account.timezone_changed", remote_ip, data["timezone"])
                return self._json(start_response, 200, {
                    "timezone": self.timezones.get(uid), "timezones": self.timezones.zones,
                })

            if path == "/api/account/names" and method == "PUT":
                session, _ = self._require_active_user(environ, csrf=True)
                data = self._read_json(environ)
                names = self.store.update_name_aliases(
                    int(session["uid"]),
                    str(data.get("display_name_10", "")),
                    str(data.get("display_name_7", "")),
                    str(data.get("display_name_4", "")),
                    remote_ip,
                    fujinet_name=str(data["fujinet_name"]) if "fujinet_name" in data else None,
                )
                return self._json(start_response, 200, {"ok": True, **names})

            if path == "/api/account/elo" and method == "GET":
                session, _ = self._require_active_user(environ)
                return self._json(
                    start_response, 200,
                    {"ratings": self.store.list_user_elo(int(session["uid"]))},
                )

            if path == "/api/account/highscores" and method == "GET":
                session, _ = self._require_active_user(environ)
                return self._json(
                    start_response, 200,
                    {"boards": self.store.list_user_highscores(int(session["uid"]))},
                )

            if path == "/api/admin/operations" and method == "GET":
                self._require_admin(environ)
                return self._json(start_response, 200, self._operations_snapshot())

            if path == "/api/admin/lifecycle" and method == "GET":
                self._require_admin(environ)
                return self._json(start_response, 200, self._enrollment_lifecycle_snapshot())

            if path == "/api/admin/elo" and method == "GET":
                self._require_admin(environ)
                return self._json(start_response, 200, {"games": self.store.list_elo_games(top_n=10)})

            if path.startswith("/api/admin/elo-history/") and method == "GET":
                self._require_admin(environ)
                room_rom_id = self._validate_room_rom_id(path.rsplit("/", 1)[1])
                return self._json(
                    start_response, 200,
                    {"room_rom_id": room_rom_id, "matches": self.store.list_elo_matches(room_rom_id, 50)},
                )

            if path == "/api/admin/elo" and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ)
                room_rom_id = self._validate_room_rom_id(data.get("room_rom_id", ""))
                enabled = data.get("enabled", True)
                if not isinstance(enabled, bool):
                    raise ValidationError("enabled must be true or false.")
                try:
                    initial_rating = int(data.get("initial_rating", 1200))
                    k_factor = int(data.get("k_factor", 32))
                except (TypeError, ValueError) as exc:
                    raise ValidationError("Starting Elo and K factor must be whole numbers.") from exc
                game = self.store.configure_elo_game(
                    int(session["uid"]), room_rom_id, enabled, initial_rating, k_factor, remote_ip
                )
                return self._json(start_response, 200, {"game": game})

            if path == "/api/admin/highscores" and method == "GET":
                self._require_admin(environ)
                return self._json(start_response, 200, {"boards": self.store.list_highscore_boards(top_n=10)})

            if path == "/api/admin/highscores" and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ)
                room_rom_id = self._validate_room_rom_id(data.get("room_rom_id", ""))
                enabled = data.get("enabled", True)
                if not isinstance(enabled, bool):
                    raise ValidationError("enabled must be true or false.")
                board = self.store.configure_highscore_board(
                    int(session["uid"]), room_rom_id, data.get("board_id", 0), enabled,
                    str(data.get("sort_order", "high")), str(data.get("name", "High Scores")),
                    str(data.get("unit", "")), remote_ip,
                )
                return self._json(start_response, 200, {"board": board})

            if path.startswith("/api/admin/highscore-history/") and method == "GET":
                self._require_admin(environ)
                parts = path.split("/")
                if len(parts) != 6:
                    raise ValidationError("High-score history URL must include ROM ID and board ID.")
                room_rom_id = self._validate_room_rom_id(parts[4])
                try:
                    board_id = int(parts[5])
                except ValueError as exc:
                    raise ValidationError("Invalid high-score board ID.") from exc
                return self._json(start_response, 200, {
                    "room_rom_id": room_rom_id, "board_id": board_id,
                    "entries": self.store.list_highscore_entries(room_rom_id, board_id, 100),
                })

            if path == "/api/admin/radio/restart" and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ)
                try:
                    uid = int(data.get("uid", 0))
                except (TypeError, ValueError) as exc:
                    raise ValidationError("Invalid Radio user ID.") from exc
                self._restart_radio_session(uid)
                self.store.audit(
                    int(session["uid"]), "admin.radio_restart", remote_ip,
                    f"target_uid={uid}",
                )
                return self._json(start_response, 200, {"ok": True, "uid": uid})

            if path == "/api/admin/invites" and method == "GET":
                self._require_admin(environ)
                return self._json(
                    start_response, 200,
                    {"invites": self.store.list_invites(include_terminal=True)},
                )

            if path == "/api/admin/invites" and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ)
                try:
                    days = int(data.get("days", 7))
                except (TypeError, ValueError) as exc:
                    raise ValidationError("Invite lifetime must be a whole number of days.") from exc
                if days < 1 or days > 90:
                    raise ValidationError("Invite lifetime must be between 1 and 90 days.")
                target_user_id = data.get("user_id")
                replace_device_id = data.get("replace_device_id")
                if target_user_id is not None:
                    try:
                        target_user_id = int(target_user_id)
                    except (TypeError, ValueError) as exc:
                        raise ValidationError("Invalid target user ID.") from exc
                    if replace_device_id is not None:
                        try:
                            replace_device_id = int(replace_device_id)
                        except (TypeError, ValueError) as exc:
                            raise ValidationError("Invalid replacement device ID.") from exc
                        invite, code = self.store.create_replacement_invite(
                            target_user_id, replace_device_id,
                            expires_seconds=days * 86400,
                            created_by=int(session["uid"]),
                            note=str(data.get("note", "")), remote_ip=remote_ip,
                        )
                    else:
                        invite, code = self.store.create_device_invite(
                            target_user_id, expires_seconds=days * 86400,
                            created_by=int(session["uid"]),
                            note=str(data.get("note", "")), remote_ip=remote_ip,
                        )
                else:
                    if replace_device_id is not None:
                        raise ValidationError("Replacement invitations require a target user.")
                    invite, code = self.store.create_invite(
                        str(data.get("display_name", "")),
                        expires_seconds=days * 86400,
                        created_by=int(session["uid"]),
                        note=str(data.get("note", "")),
                        remote_ip=remote_ip,
                    )
                return self._json(
                    start_response, 201,
                    {"invite": invite, "invite_code": code},
                )

            if path.startswith("/api/admin/invites/") and method == "DELETE":
                session, _ = self._require_admin(environ, csrf=True)
                try:
                    invite_id = int(path.rsplit("/", 1)[1])
                except ValueError as exc:
                    raise ValidationError("Invalid invitation ID.") from exc
                if not self.store.revoke_invite(
                    invite_id, actor_user_id=int(session["uid"]), remote_ip=remote_ip
                ):
                    raise ConflictError("Invitation is already complete, expired, revoked, or missing.")
                return self._json(start_response, 200, {"ok": True, "id": invite_id})

            if path == "/api/admin/users" and method == "GET":
                self._require_admin(environ)
                return self._json(
                    start_response,
                    200,
                    {
                        "permissions": list(KNOWN_PERMISSIONS),
                        "users": self.store.list_admin_users(self.cert_renew_before_days),
                    },
                )

            if (
                path.startswith("/api/admin/users/")
                and path.endswith("/permissions")
                and method == "POST"
            ):
                session, _ = self._require_admin(environ, csrf=True)
                parts = path.strip("/").split("/")
                if len(parts) != 5 or parts[:3] != ["api", "admin", "users"]:
                    return self._json(start_response, 404, {"error": "Not found."})
                try:
                    target_user_id = int(parts[3])
                except ValueError as exc:
                    raise ValidationError("Invalid user ID.") from exc
                data = self._read_json(environ)
                permission = str(data.get("permission", ""))
                enabled = data.get("enabled")
                if not isinstance(enabled, bool):
                    raise ValidationError("enabled must be true or false.")
                updated = self.store.set_user_permission(
                    int(session["uid"]),
                    target_user_id,
                    permission,
                    enabled,
                    remote_ip,
                )
                return self._json(start_response, 200, {"user": updated})

            if path == "/api/guest-pass/status" and method == "GET":
                gp = self._guest_pass_from_cookie(environ)
                if not gp:
                    return self._json(start_response, 200, {"active": False})
                return self._json(start_response, 200, {
                    "active": True,
                    "id": gp["id"],
                    "label": gp["label"],
                    "permissions": gp["permissions"],
                    "expires_at": gp["expires_at"],
                })

            if path == "/api/guest-pass/clear" and method == "POST":
                return self._json(start_response, 200, {"ok": True}, headers=[self._clear_guest_pass_cookie()])

            if path.startswith("/api/guest-pass/activate/") and method == "GET":
                raw_code = parse.unquote(path[len("/api/guest-pass/activate/"):]).strip().strip("/")
                gp = self.store.verify_guest_pass_code(raw_code)
                if not gp:
                    body = self._guest_pass_html(None)
                    start_response("404 Not Found", [("Content-Type", "text/html; charset=utf-8"), ("Content-Length", str(len(body))), ("Cache-Control", "no-store")])
                    return [body]
                body = self._guest_pass_html(gp)
                start_response(
                    "200 OK",
                    [
                        ("Content-Type", "text/html; charset=utf-8"),
                        ("Content-Length", str(len(body))),
                        ("Cache-Control", "no-store"),
                        self._guest_pass_cookie(gp),
                    ],
                )
                return [body]

            if path == "/api/admin/guest-passes" and method == "GET":
                self._require_admin(environ)
                return self._json(start_response, 200, {
                    "passes": self.store.list_guest_passes(),
                    "grantable_permissions": self.store.browser_guest_settings()["guest_grantable_permissions"],
                })

            if path == "/api/admin/guest-passes" and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ)
                exp_days = data.get("expires_days", 0)
                if exp_days in ("", None):
                    exp_days = 0
                elif isinstance(exp_days, str) and exp_days.isdigit():
                    exp_days = int(exp_days)
                created = self.store.create_guest_pass(
                    int(session["uid"]),
                    str(data.get("label", "")),
                    data.get("permissions", []),
                    exp_days,
                    str(data.get("note", "")),
                    self._remote_ip(environ),
                )
                return self._json(start_response, 201, {
                    **created,
                    "activate_path": "/guest/" + created["code"],
                    "activate_api_path": "/api/guest-pass/activate/" + created["code"],
                })

            if path.startswith("/api/admin/guest-passes/"):
                parts = path.strip("/").split("/")
                if len(parts) == 5 and parts[4] == "revoke" and method == "POST":
                    session, _ = self._require_admin(environ, csrf=True)
                    try:
                        pid = int(parts[3])
                    except ValueError as exc:
                        raise ValidationError("Invalid guest pass ID.") from exc
                    updated = self.store.revoke_guest_pass(int(session["uid"]), pid, self._remote_ip(environ))
                    return self._json(start_response, 200, {"pass": updated})
                if len(parts) == 4 and method == "PUT":
                    session, _ = self._require_admin(environ, csrf=True)
                    try:
                        pid = int(parts[3])
                    except ValueError as exc:
                        raise ValidationError("Invalid guest pass ID.") from exc
                    data = self._read_json(environ)
                    updated = self.store.update_guest_pass(int(session["uid"]), pid, data.get("permissions", []), self._remote_ip(environ))
                    return self._json(start_response, 200, {"pass": updated})
                if len(parts) == 4 and method == "DELETE":
                    session, _ = self._require_admin(environ, csrf=True)
                    try:
                        pid = int(parts[3])
                    except ValueError as exc:
                        raise ValidationError("Invalid guest pass ID.") from exc
                    self.store.delete_guest_pass(int(session["uid"]), pid, self._remote_ip(environ))
                    return self._json(start_response, 200, {"ok": True})

            if path == "/api/admin/settings" and method in ("GET", "PUT"):
                session, _ = self._require_admin(environ, csrf=method == "PUT")
                if method == "PUT":
                    data = self._read_json(environ)
                    for key in ("public_rom_downloads", "browser_guests", "browser_guests_registered"):
                        if key in data and type(data[key]) is not bool:
                            raise ValidationError(key + " must be a boolean.")
                    if "browser_guest_hourly_limit" in data and (type(data["browser_guest_hourly_limit"]) is not int or not 1 <= data["browser_guest_hourly_limit"] <= 1000):
                        raise ValidationError("browser_guest_hourly_limit must be an integer from 1 to 1000.")
                    if "public_rom_downloads" in data:
                        self.store.set_public_rom_downloads(data["public_rom_downloads"], int(session["uid"]), self._remote_ip(environ))
                    self.store.set_browser_guest_settings(data, int(session["uid"]), self._remote_ip(environ))
                return self._json(start_response, 200, {"public_rom_downloads": self.store.public_rom_downloads(), **self.store.browser_guest_settings()})

            if path == "/api/admin/roms" and method == "GET":
                self._require_admin(environ)
                return self._json(
                    start_response,
                    200,
                    {"roms": [
                        {**self._public_rom(item), "releases": [
                            self._public_rom_release(release)
                            for release in self.store.list_official_rom_releases(int(item["id"]))
                        ]}
                        for item in self.store.list_official_roms(include_unpublished=True)
                    ]},
                )

            if path == "/api/admin/roms" and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ, max_length=2 * self.rom_max_bytes + 65536)
                room_rom_id = self._validate_room_rom_id(data.get("room_rom_id", ""))
                build = self._validate_rom_build(data.get("build"))
                title = self._validate_rom_text(data.get("title"), "Title", 80, required=True)
                version = self._validate_rom_text(data.get("version"), "Version", 32)
                description = self._validate_rom_text(data.get("description"), "Description", 240)
                release_notes = self._validate_rom_text(data.get("release_notes"), "Release notes", 1000)
                channel = self._validate_rom_channel(data.get("channel"), "experimental")
                category = self._validate_rom_category(data.get("category"), "games")
                file_name = self._validate_rom_file_name(data.get("file_name"))
                blob = self._decode_rom_upload(data.get("file_base64"))
                if self.store.get_official_rom_by_room_id(room_rom_id, include_unpublished=True):
                    raise ConflictError("That Room ROM ID is already in the official set.")
                if Path(file_name).suffix.lower() == ".uze":
                    self._validate_uze_blob(blob)
                    self._validate_uzenet_release_identity(blob, room_rom_id, build)
                sha256 = hashlib.sha256(blob).hexdigest()
                duplicate = self.store.find_official_rom_release_by_sha256(sha256)
                if duplicate:
                    raise ConflictError(
                        f"Identical ROM bytes are already retained as {duplicate['title']} build {duplicate['build']}."
                    )
                stored_name = self._write_rom_file(blob, file_name)
                try:
                    rom = self.store.create_official_rom(
                        int(session["uid"]), room_rom_id, build, title, version, description, release_notes,
                        file_name, stored_name, len(blob), sha256, remote_ip,
                        channel=channel, category=category,
                    )
                except Exception:
                    self._remove_rom_file(stored_name)
                    raise
                return self._json(start_response, 201, {"rom": {
                    **self._public_rom(rom), "releases": [
                        self._public_rom_release(release)
                        for release in self.store.list_official_rom_releases(int(rom["id"]))
                    ]
                }})

            if path.startswith("/api/admin/roms/") and method == "PUT":
                session, _ = self._require_admin(environ, csrf=True)
                try:
                    rom_id = int(path.rsplit("/", 1)[1])
                except ValueError as exc:
                    raise ValidationError("Invalid ROM entry ID.") from exc
                existing = self.store.get_official_rom(rom_id)
                if not existing:
                    return self._json(start_response, 404, {"error": "ROM entry not found."})
                data = self._read_json(environ, max_length=2 * self.rom_max_bytes + 65536)
                room_rom_id = self._validate_room_rom_id(data.get("room_rom_id", existing["room_rom_id"]))
                build = self._validate_rom_build(data.get("build", existing["build"]))
                title = self._validate_rom_text(data.get("title", existing["title"]), "Title", 80, required=True)
                version = self._validate_rom_text(data.get("version", existing["version"]), "Version", 32)
                description = self._validate_rom_text(data.get("description", existing["description"]), "Description", 240)
                release_notes = self._validate_rom_text(data.get("release_notes", existing.get("release_notes", "")), "Release notes", 1000)
                channel = self._validate_rom_channel(data.get("channel"), str(existing.get("channel") or "official"))
                category = self._validate_rom_category(data.get("category"), str(existing.get("category") or "games"))
                file_name = self._validate_rom_file_name(data.get("file_name", existing["file_name"]))
                replacement = None
                stored_name = None
                file_size = None
                sha256 = None
                if data.get("file_base64") not in (None, ""):
                    replacement = self._decode_rom_upload(data.get("file_base64"))
                    if Path(file_name).suffix.lower() == ".uze":
                        self._validate_uze_blob(replacement)
                        self._validate_uzenet_release_identity(replacement, room_rom_id, build)
                    sha256 = hashlib.sha256(replacement).hexdigest()
                    if sha256 == existing["sha256"]:
                        raise ValidationError("The replacement ROM is byte-for-byte identical to the current release.")
                    duplicate = self.store.find_official_rom_release_by_sha256(sha256)
                    if duplicate:
                        raise ConflictError(
                            f"Identical ROM bytes are already retained as {duplicate['title']} build {duplicate['build']}."
                        )
                    stored_name = self._write_rom_file(replacement, file_name)
                    file_size = len(replacement)
                else:
                    if room_rom_id != existing["room_rom_id"] and Path(str(existing["file_name"])).suffix.lower() == ".uze":
                        current_blob = self._rom_path(str(existing["stored_name"])).read_bytes()
                        self._validate_uzenet_release_identity(current_blob, room_rom_id, build)
                    if Path(file_name).suffix.lower() != Path(str(existing["file_name"])).suffix.lower():
                        raise ValidationError("Changing a ROM filename extension requires replacing the file.")
                try:
                    rom = self.store.update_official_rom(
                        int(session["uid"]), rom_id, room_rom_id, build, title, version,
                        description, release_notes, file_name, stored_name, file_size, sha256, remote_ip,
                        channel=channel, category=category,
                    )
                except Exception:
                    if stored_name:
                        self._remove_rom_file(stored_name)
                    raise
                return self._json(start_response, 200, {
                    "rom": {**self._public_rom(rom), "releases": [
                        self._public_rom_release(release)
                        for release in self.store.list_official_rom_releases(rom_id)
                    ]}
                })

            if path.startswith("/api/admin/roms/") and path.endswith("/publish") and method == "POST":
                session, _ = self._require_admin(environ, csrf=True)
                parts = path.strip("/").split("/")
                if len(parts) != 5:
                    return self._json(start_response, 404, {"error": "Not found."})
                try:
                    rom_id = int(parts[3])
                except ValueError as exc:
                    raise ValidationError("Invalid ROM entry ID.") from exc
                data = self._read_json(environ)
                if not isinstance(data.get("published"), bool):
                    raise ValidationError("published must be true or false.")
                published = data["published"]
                rom = self.store.set_official_rom_published(
                    int(session["uid"]), rom_id, published, remote_ip
                )
                return self._json(start_response, 200, {"rom": {
                    **self._public_rom(rom), "releases": [
                        self._public_rom_release(release)
                        for release in self.store.list_official_rom_releases(rom_id)
                    ]
                }})

            if path.startswith("/api/admin/roms/") and "/releases/" in path:
                session, _ = self._require_admin(environ, csrf=(method in {"POST", "DELETE"}))
                parts = path.strip("/").split("/")
                if len(parts) not in (6, 7) or parts[:3] != ["api", "admin", "roms"] or parts[4] != "releases":
                    return self._json(start_response, 404, {"error": "Not found."})
                try:
                    rom_id = int(parts[3]); release_id = int(parts[5])
                except ValueError as exc:
                    raise ValidationError("Invalid ROM release ID.") from exc
                releases = self.store.list_official_rom_releases(rom_id)
                release = next((item for item in releases if int(item["id"]) == release_id), None)
                if not release:
                    return self._json(start_response, 404, {"error": "ROM release not found."})
                if len(parts) == 6 and method == "DELETE":
                    stored_name = self.store.delete_official_rom_release(
                        int(session["uid"]), rom_id, release_id, remote_ip
                    )
                    self._remove_rom_file(stored_name)
                    rom = self.store.get_official_rom(rom_id)
                    assert rom is not None
                    return self._json(start_response, 200, {"rom": {
                        **self._public_rom(rom), "releases": [
                            self._public_rom_release(item)
                            for item in self.store.list_official_rom_releases(rom_id)
                        ]
                    }})
                if len(parts) == 7 and parts[6] == "download" and method in {"GET", "HEAD"}:
                    return self._stream_rom_download(
                        environ,
                        start_response,
                        str(release["stored_name"]),
                        str(release["file_name"]),
                        int(release["file_size"]),
                        str(release["sha256"]),
                        integrity_error="Stored ROM release failed integrity check",
                    )
                if len(parts) == 7 and parts[6] == "select" and method == "POST":
                    rom = self.store.select_official_rom_release(
                        int(session["uid"]), rom_id, release_id, remote_ip
                    )
                    return self._json(start_response, 200, {"rom": {
                        **self._public_rom(rom), "releases": [
                            self._public_rom_release(item)
                            for item in self.store.list_official_rom_releases(rom_id)
                        ]
                    }})
                return self._json(start_response, 404, {"error": "Not found."})

            if path.startswith("/api/admin/roms/") and method == "DELETE":
                session, _ = self._require_admin(environ, csrf=True)
                try:
                    rom_id = int(path.rsplit("/", 1)[1])
                except ValueError as exc:
                    raise ValidationError("Invalid ROM entry ID.") from exc
                stored_names = self.store.delete_official_rom(int(session["uid"]), rom_id, remote_ip)
                if stored_names is None:
                    return self._json(start_response, 404, {"error": "ROM entry not found."})
                for stored_name in set(stored_names):
                    self._remove_rom_file(stored_name)
                return self._json(start_response, 200, {"ok": True})

            if path.startswith("/api/roms/updater/") and method in {"GET", "HEAD"}:
                self._require_rom_access(environ)
                rel_name = path[len("/api/roms/updater/"):]
                meta_map = None
                if rel_name == "catalog.rum":
                    cat_map = {"games": 0, "apps": 1, "emulators": 2}
                    meta_map = {}
                    for item in self.store.list_official_roms():
                        ch = 1 if str(item.get("channel") or "official").lower() == "experimental" else 0
                        cat = cat_map.get(str(item.get("category") or "games").lower(), 0)
                        val = 0x80 | ch | (cat << 1)
                        rid = str(item.get("room_rom_id") or "").strip().upper()
                        fn = str(item.get("file_name") or "").strip().upper()
                        if rid:
                            meta_map[rid] = val
                        if fn:
                            meta_map[fn] = val
                return serve_updater(self.rom_updater_dir, rel_name, environ, start_response, meta_map=meta_map)

            if path == "/api/roms" and method == "GET":
                self._require_rom_access(environ)
                query = parse.parse_qs(environ.get("QUERY_STRING", ""), keep_blank_values=False)
                q_channel = (query.get("channel") or [""])[0].strip().lower()
                q_category = (query.get("category") or [""])[0].strip().lower()
                items = self.store.list_official_roms()
                if q_channel in ("official", "experimental"):
                    items = [item for item in items if item.get("channel", "official") == q_channel]
                if q_category in ("games", "apps", "emulators"):
                    items = [item for item in items if item.get("category", "games") == q_category]
                return self._json(
                    start_response,
                    200,
                    {
                        "format": "UZENET-OFFICIAL-ROM-SET",
                        "format_version": 3,
                        "roms": [self._public_rom(item) for item in items],
                    },
                )

            if path == "/api/roms/latest.zip" and method == "GET":
                self._require_rom_access(environ)
                return self._binary_download(start_response, self._latest_rom_zip(), "UzeNet-Latest-ROMs.zip")

            if path.startswith("/api/roms/by-id/") and method == "GET":
                self._require_rom_access(environ)
                room_hex = path.rsplit("/", 1)[1]
                if len(room_hex) != 16:
                    raise ValidationError("Room ROM ID must be 16 hexadecimal digits.")
                try:
                    room_rom_id = bytes.fromhex(room_hex).decode("ascii")
                except (ValueError, UnicodeDecodeError) as exc:
                    raise ValidationError("Room ROM ID must be 16 hexadecimal digits.") from exc
                room_rom_id = self._validate_room_rom_id(room_rom_id)
                rom = self.store.get_official_rom_by_room_id(room_rom_id)
                if not rom:
                    return self._json(start_response, 404, {"error": "Official ROM not found."})
                return self._json(start_response, 200, {"rom": self._public_rom(rom)})

            if path.startswith("/api/roms/") and path.endswith("/download") and method in {"GET", "HEAD"}:
                self._require_rom_access(environ)
                parts = path.strip("/").split("/")
                if len(parts) != 4 or parts[:2] != ["api", "roms"] or parts[3] != "download":
                    return self._json(start_response, 404, {"error": "Not found."})
                try:
                    rom_id = int(parts[2])
                except ValueError as exc:
                    raise ValidationError("Invalid ROM entry ID.") from exc
                rom = self.store.get_official_rom(rom_id, include_unpublished=False)
                if not rom:
                    return self._json(start_response, 404, {"error": "Official ROM not found."})
                return self._stream_rom_download(
                    environ,
                    start_response,
                    str(rom["stored_name"]),
                    str(rom["file_name"]),
                    int(rom["file_size"]),
                    str(rom["sha256"]),
                )

            if path == "/api/lichess" and method == "GET":
                session, _ = self._require_active_user(environ)
                account = self.store.get_lichess_account(int(session["uid"]))
                default_account = self.store.get_default_lichess_account()
                return self._json(
                    start_response,
                    200,
                    {
                        "connected": bool(account),
                        "account": account,
                        "default_available": bool(default_account),
                        "default_username": (
                            default_account["lichess_username"]
                            if default_account
                            else None
                        ),
                    },
                )

            if path == "/api/lichess" and method == "POST":
                session, user = self._require_active_user(environ, csrf=True)
                if "lichess.use" not in user["permissions"]:
                    return self._json(start_response, 403, {"error": "Lichess permission required."})
                rate_key = hashlib.sha256(
                    f"{remote_ip}|{session['uid']}".encode()
                ).hexdigest()
                if not self.store.check_rate("lichess.connect", rate_key, 10, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                data = self._read_json(environ)
                token = str(data.get("token", "")).strip()
                if not token or len(token) > 4096 or not token.replace("_", "").isalnum():
                    self.store.audit(
                        int(session["uid"]), "lichess.connect_failed", remote_ip, "format"
                    )
                    raise ValidationError("Enter a valid Lichess token.")
                try:
                    scopes = self._lichess_token_scopes(token)
                except AccountError:
                    self.store.audit(
                        int(session["uid"]), "lichess.connect_failed", remote_ip, "validation"
                    )
                    raise
                if "board:play" not in scopes:
                    self.store.audit(
                        int(session["uid"]), "lichess.connect_failed", remote_ip, "scope"
                    )
                    raise ValidationError("The Lichess token must include board:play.")
                status, profile = self._lichess_request("GET", "/api/account", token=token)
                if status != 200 or not profile.get("id"):
                    raise AuthenticationError("That Lichess token is invalid.")
                self.store.set_lichess_account(
                    int(session["uid"]),
                    str(profile["id"]),
                    str(profile.get("username") or profile["id"]),
                    token,
                    scopes,
                    self.session_secret,
                )
                self.store.audit(
                    int(session["uid"]), "lichess.connected", remote_ip, str(profile["id"])[:200]
                )
                return self._json(
                    start_response,
                    201,
                    {
                        "connected": True,
                        "account": self.store.get_lichess_account(int(session["uid"])),
                    },
                )

            if path == "/api/lichess" and method == "DELETE":
                session, _ = self._require_active_user(environ, csrf=True)
                removed = self.store.delete_lichess_account(int(session["uid"]))
                if removed:
                    self.store.audit(
                        int(session["uid"]), "lichess.disconnected", remote_ip
                    )
                return self._json(start_response, 200, {"ok": True})

            if path == "/api/phone" and method == "GET":
                session, user = self._require_active_user(environ)
                uid = int(session["uid"])
                is_guest = self.store.is_guest_user(uid)
                permitted = (not is_guest) and ("phone.use" in user["permissions"])
                personal = None if is_guest else self.store.get_phone_sip_account(uid)
                shared = self.store.get_phone_shared_trunk()
                usage = self.store.get_phone_usage_today(uid)
                daily_limit = int(shared["daily_limit_sec"])
                used_today = int(usage["used_seconds"])
                remaining_today = max(0, daily_limit - used_today)
                shared_available = bool(
                    permitted and shared["enabled"] and shared["configured"]
                )
                return self._json(
                    start_response,
                    200,
                    {
                        "allowed": permitted,
                        "is_guest": is_guest,
                        "connected": bool(personal),
                        "personal_sip": personal,
                        "shared_available": shared_available,
                        "shared_provider": shared["provider_label"] if shared_available else None,
                        "daily_limit_sec": daily_limit,
                        "used_today_sec": used_today,
                        "remaining_today_sec": remaining_today,
                        "max_call_sec": int(shared["max_call_sec"]),
                        "usage_date": usage["usage_date"],
                    },
                )

            if path == "/api/phone/sip" and method == "POST":
                session, user = self._require_active_user(environ, csrf=True)
                uid = int(session["uid"])
                if self.store.is_guest_user(uid):
                    return self._json(
                        start_response,
                        403,
                        {"error": "Guest accounts cannot configure PSTN phone calling."},
                    )
                if "phone.use" not in user["permissions"]:
                    return self._json(
                        start_response, 403, {"error": "Phone permission required."}
                    )
                rate_key = hashlib.sha256(f"{remote_ip}|{uid}".encode()).hexdigest()
                if not self.store.check_rate("phone.sip_save", rate_key, 20, 3600):
                    return self._json(start_response, 429, {"error": "Try again later."})
                data = self._read_json(environ)
                saved = self.store.set_phone_sip_account(
                    uid,
                    str(data.get("sip_host", "")),
                    data.get("sip_port", 5060),
                    str(data.get("sip_username", "")),
                    str(data.get("sip_password", "")) or None,
                    str(data.get("caller_id", "")),
                    str(data.get("provider_label", "")),
                    self.session_secret,
                )
                self.store.audit(
                    uid, "phone.sip_saved", remote_ip, f"host={saved['sip_host']}"[:200]
                )
                return self._json(
                    start_response,
                    201,
                    {"ok": True, "connected": True, "personal_sip": saved},
                )

            if path == "/api/phone/sip" and method == "DELETE":
                session, _ = self._require_active_user(environ, csrf=True)
                uid = int(session["uid"])
                removed = self.store.delete_phone_sip_account(uid)
                if removed:
                    self.store.audit(uid, "phone.sip_removed", remote_ip)
                return self._json(start_response, 200, {"ok": True})

            if path == "/api/admin/phone" and method == "GET":
                self._require_admin(environ)
                return self._json(
                    start_response,
                    200,
                    {
                        "trunk": self.store.get_phone_shared_trunk(),
                        "summary": self.store.get_phone_admin_summary(),
                    },
                )

            if path == "/api/admin/phone" and method == "PUT":
                session, _ = self._require_admin(environ, csrf=True)
                data = self._read_json(environ)
                # A request that leaves out a dial-policy field keeps the stored
                # value; it must never silently clear the toll-fraud lists.
                current_trunk = self.store.get_phone_shared_trunk()
                trunk = self.store.set_phone_shared_trunk(
                    enabled=bool(data.get("enabled", False)),
                    provider_label=str(data.get("provider_label", "VoIP.ms")),
                    sip_host=str(data.get("sip_host", "")),
                    sip_port=data.get("sip_port", 5060),
                    sip_username=str(data.get("sip_username", "")),
                    sip_password=str(data.get("sip_password", "")) or None,
                    clear_password=bool(data.get("clear_password", False)),
                    caller_id=str(data.get("caller_id", "")),
                    daily_limit_sec=data.get("daily_limit_sec", 300),
                    max_call_sec=data.get("max_call_sec", 180),
                    max_concurrent=data.get("max_concurrent", 2),
                    allowed_prefixes=str(data.get("allowed_prefixes", current_trunk["allowed_prefixes"])),
                    blocked_prefixes=str(data.get("blocked_prefixes", current_trunk["blocked_prefixes"])),
                    encryption_secret=self.session_secret,
                )
                self.store.audit(
                    int(session["uid"]),
                    "admin.phone_trunk_updated",
                    remote_ip,
                    f"enabled={int(trunk['enabled'])};host={trunk['sip_host']};daily={trunk['daily_limit_sec']}"[:200],
                )
                return self._json(
                    start_response,
                    200,
                    {
                        "ok": True,
                        "trunk": trunk,
                        "summary": self.store.get_phone_admin_summary(),
                    },
                )

            if path == "/api/recovery-code" and method == "POST":
                session, _ = self._require_active_user(environ, csrf=True)
                code = self.store.rotate_recovery_code(
                    int(session["uid"]), remote_ip
                )
                return self._json(
                    start_response,
                    201,
                    {
                        "ok": True,
                        "recovery_code": code,
                        "message": "Save this recovery code; the previous one is invalid.",
                    },
                )

            if path == "/api/account/enrollment-invites" and method in {"GET", "POST", "DELETE"}:
                session, _ = self._require_active_user(environ, csrf=method != "GET")
                uid = int(session["uid"])
                if method == "GET":
                    invites = self.store.list_invites(user_id=uid)
                    return self._json(start_response, 200, {"invites": [
                        {key: invite[key] for key in ("id", "state", "expires_at")}
                        for invite in invites
                    ]})
                data = self._read_json(environ)
                if method == "DELETE":
                    try:
                        invite_id = int(data.get("id", ""))
                    except (TypeError, ValueError) as exc:
                        raise ValidationError("Invalid invitation ID.") from exc
                    if not self.store.revoke_invite(invite_id, actor_user_id=uid,
                            owner_user_id=uid, remote_ip=remote_ip):
                        raise ConflictError("Invitation is unavailable or already completed.")
                    return self._json(start_response, 200, {"ok": True})
                if data:
                    raise ValidationError("Enrollment codes are created for your own account; no options are accepted.")
                invite, code = self.store.create_device_invite(uid, expires_seconds=86400,
                    created_by=uid, note="Account page enrollment", remote_ip=remote_ip)
                return self._json(start_response, 201, {
                    "invite_code": code, "expires_at": invite["expires_at"]
                })

            if path == '/api/account/development-certificates' and method == 'GET':
                session, _ = self._require_active_user(environ)
                return self._json(start_response, 200, {'slots': self.development_certificates.list(int(session['uid']))})

            if path.startswith('/api/account/development-certificates/'):
                session, _ = self._require_active_user(environ, csrf=True)
                suffix = path.removeprefix('/api/account/development-certificates/')
                uid = int(session['uid'])
                if method == 'POST' and suffix in ('download', '1/download', '2/download', '3/download', '4/download'):
                    slots = list(range(1, 5)) if suffix == 'download' else [int(suffix[0])]
                    blob = self.development_certificates.download(uid, slots, remote_ip)
                    return self._binary_download(start_response, blob,
                        'CUEX-development.zip' if len(slots) == 4 else f'CUEX-{slots[0]}.zip')
                if method == 'DELETE' and suffix in ('1','2','3','4'):
                    self.development_certificates.revoke(uid, int(suffix), remote_ip)
                    return self._json(start_response, 200, {'ok': True})
                return self._json(start_response, 404, {'error': 'Not found.'})

            if path == "/api/device-codes" and method == "GET":
                session, _ = self._require_active_user(environ)
                self._prune_certificate_downloads()
                return self._json(
                    start_response,
                    200,
                    {"devices": self.store.list_device_codes(int(session["uid"]), self.cert_renew_before_days), "renew_before_days": self.cert_renew_before_days},
                )

            if path == "/api/device-codes" and method == "DELETE":
                session, _ = self._require_active_user(environ, csrf=True)
                revoked = self.store.revoke_all_device_codes(int(session["uid"]), remote_ip)
                for _device_id, file_name in revoked:
                    if file_name:
                        self._remove_certificate_file(file_name)
                return self._json(start_response, 200, {"ok": True, "revoked": len(revoked)})

            if path == "/api/device-codes" and method == "POST":
                session, _ = self._require_active_user(environ, csrf=True)
                if self.registration_mode != "open":
                    return self._json(
                        start_response,
                        403,
                        {"error": "Device enrollment is handled by UNTool invitation."},
                    )
                data = self._read_json(environ)
                self._prune_certificate_downloads()
                certificate_blob = self.certificate_generator()
                file_name = self._write_certificate_bundle(certificate_blob)
                download_token = secrets.token_urlsafe(32)
                token_hash = hashlib.sha256(download_token.encode("ascii")).digest()
                expires_at = int(time.time()) + self.certificate_download_ttl
                try:
                    device, code = self.store.create_device_code(
                        int(session["uid"]),
                        str(data.get("label", "")),
                        remote_ip,
                        certificate_download=(token_hash, file_name, expires_at),
                    )
                except Exception:
                    self._remove_certificate_file(file_name)
                    raise
                return self._json(
                    start_response,
                    201,
                    {
                        "id": device["id"],
                        "device": device,
                        "code": code,
                        "certificate": {
                            "filename": "UZCERT.BIN",
                            "download_token": download_token,
                            "expires_at": expires_at,
                        },
                        "message": (
                            "Save the device code and download UZCERT.BIN now; "
                            "neither can be shown again."
                        ),
                    },
                )

            if (
                path.startswith("/api/device-codes/")
                and path.endswith("/certificate")
                and method == "POST"
            ):
                session, _ = self._require_active_user(environ, csrf=True)
                if self.registration_mode != "open":
                    return self._json(
                        start_response,
                        403,
                        {"error": "Certificate enrollment is handled by UNTool invitation."},
                    )
                parts = path.strip("/").split("/")
                if len(parts) != 4 or parts[:2] != ["api", "device-codes"]:
                    return self._json(start_response, 404, {"error": "Not found."})
                try:
                    device_id = int(parts[2])
                except ValueError as exc:
                    raise ValidationError("Invalid device ID.") from exc
                data = self._read_json(environ)
                token = str(data.get("token", ""))
                if not 20 <= len(token) <= 256:
                    raise ValidationError("Invalid certificate download token.")
                token_hash = hashlib.sha256(token.encode("utf-8")).digest()
                self._prune_certificate_downloads()
                file_name = self.store.get_certificate_download(
                    int(session["uid"]), device_id, token_hash
                )
                if not file_name:
                    return self._json(
                        start_response,
                        404,
                        {"error": "Certificate download is unavailable or has expired."},
                    )
                certificate_path = self._certificate_path(file_name)
                certificate_blob = certificate_path.read_bytes()
                if not self.store.consume_certificate_download(
                    int(session["uid"]), device_id, token_hash, remote_ip
                ):
                    return self._json(
                        start_response,
                        404,
                        {"error": "Certificate download is unavailable or has expired."},
                    )
                if self._remove_certificate_file(file_name):
                    self.store.clear_certificate_download_file(device_id, file_name)
                return self._binary_download(
                    start_response, certificate_blob, "UZCERT.BIN"
                )

            if path.startswith("/api/device-codes/") and method == "PATCH":
                session, _ = self._require_active_user(environ, csrf=True)
                suffix = path.removeprefix("/api/device-codes/")
                if len(suffix)>10 or not suffix.isascii() or not suffix.isdigit() or int(suffix)<1:
                    raise ValidationError("Invalid device ID.")
                data = self._read_json(environ)
                if set(data) != {"label"} or not isinstance(data["label"], str):
                    raise ValidationError("Provide only the device label.")
                self.store.rename_device(int(session["uid"]), int(suffix), data["label"], remote_ip)
                return self._json(start_response, 200, {"ok": True})

            if path.startswith("/api/device-codes/") and method == "DELETE":
                session, _ = self._require_active_user(environ, csrf=True)
                try:
                    device_id = int(path.rsplit("/", 1)[1])
                except ValueError as exc:
                    raise ValidationError("Invalid device ID.") from exc
                certificate_file = self.store.certificate_download_file_for_device(
                    int(session["uid"]), device_id
                )
                if not self.store.revoke_device_code(
                    int(session["uid"]), device_id, remote_ip
                ):
                    return self._json(start_response, 404, {"error": "Device not found."})
                if certificate_file and self._remove_certificate_file(certificate_file):
                    self.store.clear_certificate_download_file(
                        device_id, certificate_file
                    )
                return self._json(start_response, 200, {"ok": True})

            return self._json(start_response, 404, {"error": "Not found."})
        except ConflictError as exc:
            return self._json(start_response, 409, {"error": str(exc)})
        except NotFoundError as exc:
            return self._json(start_response, 404, {"error": str(exc)})
        except ValidationError as exc:
            return self._json(start_response, 400, {"error": str(exc)})
        except AuthorizationError as exc:
            return self._json(start_response, 403, {"error": str(exc)})
        except AuthenticationError as exc:
            return self._json(start_response, 401, {"error": str(exc)})
        except (AccountError, CertificateError, sqlite3.Error, OSError):
            return self._json(
                start_response, 503, {"error": "The account service is temporarily unavailable."}
            )


class LazyApplication:
    def __init__(self):
        self._application = None

    def __call__(self, environ, start_response):
        if self._application is None:
            self._application = UzeNetApplication()
        return self._application(environ, start_response)


application = LazyApplication()
app = application

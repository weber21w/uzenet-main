#!/usr/bin/env python3
from __future__ import annotations
import signup_terms

import os
import audit_client as audit
from enroll_protocol import HEALTH_REQUEST, HEALTH_REPLY
from pathlib import Path
import socket
import socketserver
import ssl
import threading
import time

from account_store import AccountError, AccountStore, AuthenticationError, ConflictError, ValidationError
from enroll_protocol import (
    REQUEST_PREFIX, STATUS_CONFLICT, STATUS_EXPIRED, STATUS_INVALID,
    STATUS_SERVER, STATUS_UNAVAILABLE, STATUS_PAIR_PENDING, pack_error, pack_success,
)
from console_accounts import ConsoleAccounts
import public_tool_update
from device_pairing import PairingStore, start_payload
from esp_cert import generate_esp_certificate, esp_certificate_metadata

HOST = os.environ.get("UZENET_ENROLL_HOST", "0.0.0.0")
PORT = int(os.environ.get("UZENET_ENROLL_PORT", "34568"))
DB = os.environ.get("UZENET_DB_PATH", "/var/lib/uzenet/accounts.db")
PEPPER = os.environ.get("UZENET_DEVICE_PEPPER", "")
BUNDLE_DIR = Path(os.environ.get("UZENET_ENROLL_BUNDLE_DIR", "/var/lib/uzenet/enrollments"))
TLS_CERT = os.environ.get("UZENET_ENROLL_TLS_CERT", "/etc/uzenet/enrollment/enroll-server.crt")
TLS_KEY = os.environ.get("UZENET_ENROLL_TLS_KEY", "/etc/uzenet/enrollment/enroll-server.key")
SCRYPT_N = int(os.environ.get("UZENET_SCRYPT_N", "131072"))
DEVICE_CERT_VALID_DAYS = int(os.environ.get("UZENET_DEVICE_CERT_VALID_DAYS", "7305"))
MAX_REQUEST = 640


class CredentialFactory:
    def __init__(self, root: Path):
        self.root = root

    def _path(self, name: str) -> Path:
        if not name or name != Path(name).name:
            raise OSError("invalid enrollment bundle name")
        return self.root / name

    def __call__(self, display_name: str, recovery_code: str) -> tuple[str, bytes, int, int, str]:
        cert = generate_esp_certificate(
            common_name=f"UzeNet {display_name}", valid_days=DEVICE_CERT_VALID_DAYS
        )
        metadata = esp_certificate_metadata(cert)
        response = pack_success(display_name, recovery_code, cert)
        for _ in range(32):
            name = f"enroll-{os.urandom(20).hex()}.bin"
            path = self._path(name)
            flags = os.O_WRONLY | os.O_CREAT | os.O_EXCL
            if hasattr(os, "O_NOFOLLOW"):
                flags |= os.O_NOFOLLOW
            try:
                fd = os.open(path, flags, 0o600)
            except FileExistsError:
                continue
            with os.fdopen(fd, "wb") as output:
                output.write(response)
                output.flush()
                os.fsync(output.fileno())
            return (name, bytes(metadata["public_key_sha256"]),
                    int(metadata["not_before_at"]), int(metadata["not_after_at"]),
                    str(metadata["certificate_serial"]))
        raise OSError("unable to allocate enrollment bundle")

    def cleanup(self, name: str) -> None:
        self._path(name).unlink(missing_ok=True)


STORE = AccountStore(DB, PEPPER, scrypt_n=SCRYPT_N)
FACTORY = CredentialFactory(BUNDLE_DIR)
PAIR_URL = os.environ.get("UZENET_PAIR_URL", "")
GUEST_REGISTRATION = os.environ.get("UZENET_GUEST_REGISTRATION", "0") == "1"
PRUNE_LOCK = threading.Lock()


def prune() -> None:
    STORE.expire_invites()
    with STORE.connect() as db:
        db.execute("DELETE FROM pending_account_agreements WHERE expires_at<=?", (int(time.time()),))
    for invite_id, file_name in STORE.terminal_invite_bundles():
        try:
            FACTORY.cleanup(file_name)
        finally:
            STORE.clear_invite_bundle(invite_id, file_name)


def read_line(sock: socket.socket, timeout: float = 12.0) -> str:
    data = bytearray()
    deadline = time.monotonic() + timeout
    while len(data) < MAX_REQUEST:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError("request timed out")
        sock.settimeout(remaining)
        chunk = sock.recv(1)
        if not chunk:
            break
        if chunk == b"\n":
            break
        data.extend(chunk)
    if len(data) >= MAX_REQUEST:
        raise ValueError("request too long")
    return data.decode("ascii").removesuffix("\r")


# A pending pairing poll waits this long for approval before replying PENDING.
PAIR_HOLD_SECONDS = float(os.environ.get("UZENET_PAIR_HOLD_SECONDS", "20"))

def _safe_sendall(sock: socket.socket, payload: bytes) -> bool:
    try:
        sock.sendall(payload)
        return True
    except (OSError, ssl.SSLError):
        return False


# Cap concurrent enrollment/pairing handlers to prevent thread exhaustion.
MAX_CONCURRENT_HANDLERS = int(os.environ.get("UZENET_ENROLL_MAX_HANDLERS", "32"))
HANDLER_SLOTS = threading.BoundedSemaphore(max(1, MAX_CONCURRENT_HANDLERS))
TLS_HANDSHAKE_TIMEOUT = float(os.environ.get("UZENET_ENROLL_TLS_TIMEOUT", "10.0"))


class Handler(socketserver.BaseRequestHandler):
    def handle(self) -> None:
        if not HANDLER_SLOTS.acquire(blocking=False):
            audit.emit("enroll.tls_failed", component="enroll", ip=self.client_address[0], port=self.client_address[1])
            return
        token=audit.CONTEXT.set(dict(component="enroll",connection_id=audit.new_id(),ip=self.client_address[0]))
        try:
            self.request.settimeout(TLS_HANDSHAKE_TIMEOUT)
            try:
                self.request.do_handshake()
            except Exception:
                audit.emit("enroll.tls_failed", component="enroll", ip=self.client_address[0], port=self.client_address[1])
                return
            audit.emit("enroll.connected")
            try:self._handle()
            finally:
                audit.emit("enroll.disconnected")
        finally:
            audit.CONTEXT.reset(token)
            HANDLER_SLOTS.release()

    def _handle(self) -> None:
        remote_ip = str(self.client_address[0])[:64]
        with PRUNE_LOCK:
            prune()
        self.request.settimeout(12.0)
        try:
            line = read_line(self.request)
            if not line:
                audit.emit("enroll.outcome", status="eof")
                return
            if line == HEALTH_REQUEST:
                _safe_sendall(self.request, HEALTH_REPLY)
                audit.emit("enroll.health_checked", status="ok")
                return
            if line.startswith(public_tool_update.VERSION_PREFIX):
                public_tool_update.serve_version(self.request, line, DB,
                    Path(os.environ.get("UZENET_ROM_DIR", "/var/lib/uzenet/roms")))
                return
            if line.startswith(public_tool_update.PREFIX):
                public_tool_update.serve(self.request, line, DB,
                    Path(os.environ.get("UZENET_ROM_DIR", "/var/lib/uzenet/roms")))
                return
            line, agreement_version = signup_terms.console_request(line)
            if not STORE.check_rate("enroll-ip", remote_ip, 900, 3600):
                audit.emit("enroll.outcome", status="rate_limited")
                _safe_sendall(self.request, pack_error(STATUS_UNAVAILABLE, "TOO MANY ATTEMPTS"))
                return
            if line.startswith("UZACCOUNT2 "):
                try:
                    response = ConsoleAccounts(STORE, os.environ.get).handle(line, remote_ip, terms_version=agreement_version)
                except (AuthenticationError, ValidationError, ConflictError) as exc:
                    response = pack_error(9, str(exc))
                _safe_sendall(self.request, response)
                return
            if line == "UZPAIR2 GUEST":
                if not GUEST_REGISTRATION:
                    _safe_sendall(self.request, pack_error(STATUS_UNAVAILABLE,"GUEST REGISTRATION DISABLED")); return
                token = PairingStore(STORE).start_guest(remote_ip)
                response = bytearray(pack_success("GUEST___", "", token.encode("ascii")))
                response[5] = 6  # Same private polling token as browser pairing; no QR.
                _safe_sendall(self.request, bytes(response)); return
            if line == "UZPAIR2 START":
                if not PAIR_URL:
                    _safe_sendall(self.request, pack_error(STATUS_UNAVAILABLE,"PAIRING NOT CONFIGURED")); return
                token, code = PairingStore(STORE).start(remote_ip)
                _safe_sendall(self.request, start_payload(token,code,PAIR_URL)); return
            if line.startswith("UZPAIR2 "):
                # Held open until approval (or PAIR_HOLD_SECONDS): UN_TOOL
                # waits 30 s for a reply, so it learns of approval at once.
                code = PairingStore(STORE).poll(line[8:].strip(), PAIR_HOLD_SECONDS)
                if code is None:
                    _safe_sendall(self.request, pack_error(STATUS_PAIR_PENDING,"PENDING")); return
            elif not line.startswith(REQUEST_PREFIX):
                audit.emit("enroll.outcome", status="invalid_prefix")
                _safe_sendall(self.request, pack_error(STATUS_INVALID, "INVALID INVITE"))
                return
            else:
                if not STORE.check_rate("invite-ip", remote_ip, 24, 3600):
                    audit.emit("enroll.outcome", status="invite_rate_limited")
                    _safe_sendall(self.request, pack_error(STATUS_UNAVAILABLE,"TOO MANY ATTEMPTS")); return
                code = line[len(REQUEST_PREFIX):].strip()
            if agreement_version is not None:
                signup_terms.accept_enrollment(STORE, code, remote_ip, agreement_version)
            invite = (STORE.redeem_pair_invite(line[8:].strip(), FACTORY, remote_ip)
                      if line.startswith("UZPAIR2 ") else STORE.redeem_invite(code, FACTORY, remote_ip))
            name = invite.get("bundle_file_name")
            if not name:
                audit.emit("enroll.outcome", status="no_bundle")
                _safe_sendall(self.request, pack_error(STATUS_SERVER, "ENROLLMENT UNAVAILABLE"))
                return
            data = FACTORY._path(str(name)).read_bytes()
            if len(data) > 4600:
                raise OSError("invalid staged enrollment bundle")
            sent = _safe_sendall(self.request, data)
            audit.emit("enroll.outcome", status="sent" if sent else "send_eof", bytes=len(data))
        except AuthenticationError:
            audit.emit("enroll.outcome", status="auth_error")
            _safe_sendall(self.request, pack_error(STATUS_INVALID, "INVALID INVITE"))
        except ValidationError as exc:
            status = STATUS_EXPIRED if "expired" in str(exc).lower() else STATUS_INVALID
            audit.emit("enroll.outcome", status="validation_error", detail=str(exc)[:80])
            _safe_sendall(self.request, pack_error(status, str(exc).upper()))
        except ConflictError as exc:
            audit.emit("enroll.outcome", status="conflict", detail=str(exc)[:80])
            _safe_sendall(self.request, pack_error(STATUS_CONFLICT, str(exc).upper()))
        except (ssl.SSLError, TimeoutError, BrokenPipeError, ConnectionResetError):
            audit.emit("enroll.outcome", status="client_disconnect")
        except (AccountError, OSError, ValueError) as exc:
            audit.emit("enroll.outcome", status="server_error", detail=type(exc).__name__)
            _safe_sendall(self.request, pack_error(STATUS_SERVER, "ENROLLMENT UNAVAILABLE"))


class TLSServer(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True

    def __init__(self, address, handler, context: ssl.SSLContext):
        self.context = context
        self._last_prune = 0.0
        super().__init__(address, handler)

    def service_actions(self) -> None:
        # Keep staged private-key bundles short-lived even when nobody makes a
        # subsequent enrollment request after activation/expiry. This runs in
        # the server loop rather than worker threads, avoiding concurrent prune.
        now = time.monotonic()
        if now - self._last_prune >= 60.0:
            with PRUNE_LOCK:
                prune()
            self._last_prune = now

    def get_request(self):
        raw, addr = super().get_request()
        audit.emit("enroll.tls_attempt",component="enroll",ip=addr[0],port=addr[1])
        try:
            raw.settimeout(TLS_HANDSHAKE_TIMEOUT)
            return self.context.wrap_socket(raw, server_side=True, do_handshake_on_connect=False), addr
        except Exception:
            audit.emit("enroll.tls_failed",component="enroll",ip=addr[0],port=addr[1])
            raw.close()
            raise


def main() -> int:
    audit.install_network_hook("enroll")
    if len(PEPPER) < 32:
        raise SystemExit("UZENET_DEVICE_PEPPER is missing or too short")
    if not (30 <= DEVICE_CERT_VALID_DAYS <= 36525):
        raise SystemExit("UZENET_DEVICE_CERT_VALID_DAYS must be between 30 and 36525")
    BUNDLE_DIR.mkdir(parents=True, exist_ok=True)
    os.chmod(BUNDLE_DIR, 0o700)
    STORE.initialize()
    prune()
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(TLS_CERT, TLS_KEY)
    # No client certificate exists yet by definition. The ESP authenticates this
    # endpoint with the dedicated UzeNet enrollment CA flashed by UNTool.
    context.verify_mode = ssl.CERT_NONE
    with TLSServer((HOST, PORT), Handler, context) as server:
        server.serve_forever(poll_interval=0.5)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

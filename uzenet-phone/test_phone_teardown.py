#!/usr/bin/env python3
"""uzenet-phone must keep ending a call until the carrier confirms it.

A single lost BYE or CANCEL, or a carrier that challenges BYE for credentials,
used to leave the call (and its billing) running. Scenarios:
  1. BYE dropped twice, then challenged with 401: retransmit, then authenticate.
  2. CANCEL dropped once while ringing: retransmit, then ACK the 487.
  3. Carrier answers (200 OK) just as the call is cancelled: ACK it, then BYE.
"""
from __future__ import annotations

import hashlib
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time

PHONE_DIR = Path(__file__).resolve().parent
REPO = PHONE_DIR.parent
sys.path.insert(0, str(REPO / "uzenet-api"))
sys.path.insert(0, str(PHONE_DIR))

from account_store import AccountStore  # noqa: E402
from test_phone_gateway import (  # noqa: E402
    PHN_CL_DIAL,
    PHN_CL_HANGUP,
    PHN_CL_HELLO,
    PHN_CS_ACTIVE,
    PHN_CS_ENDED,
    PHN_CS_RINGING,
    PHN_SV_INFO,
    PHN_SV_STATE,
    send_room_frame,
    wait_for_op,
)

NUMBER = b"13125550199"
SDP = (
    "v=0\r\no=mock 1 1 IN IP4 127.0.0.1\r\ns=Mock\r\nc=IN IP4 127.0.0.1\r\nt=0 0\r\n"
    "m=audio 9 RTP/AVP 0\r\na=rtpmap:0 PCMU/8000\r\n"
)


def hdr(msg: str, name: str) -> str:
    m = re.search(rf"(?im)^{re.escape(name)}:\s*(.+?)\r\n", msg)
    return m.group(1).strip() if m else ""


class TeardownMock:
    """SIP carrier stand-in whose teardown behaviour is configurable."""

    def __init__(self, user: str, password: str, *, answer: bool,
                 drop_byes: int = 0, challenge_bye: bool = False,
                 drop_cancels: int = 0, answer_on_cancel: bool = False):
        self.user, self.password = user, password
        self.answer = answer
        self.drop_byes, self.challenge_bye = drop_byes, challenge_bye
        self.drop_cancels, self.answer_on_cancel = drop_cancels, answer_on_cancel
        self.realm, self.nonce = "mock.voip.ms", "c0ffee0123456789"
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.settimeout(0.05)
        self.port = self.sock.getsockname()[1]
        self.byes = 0
        self.authed_byes = 0
        self.bye_confirmed = False
        self.cancels = 0
        self.acks: list[str] = []          # CSeq of each ACK received
        self.invite: tuple[str, tuple[str, int]] | None = None
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def close(self) -> None:
        self.stop.set()
        self.thread.join(timeout=2)
        self.sock.close()

    def _reply(self, req: str, addr, status: str, to_tag: str = "srv1",
               extra: str = "", body: str = "", cseq: str | None = None) -> None:
        to = hdr(req, "To")
        if to_tag and ";tag=" not in to:
            to += f";tag={to_tag}"
        ctype = "Content-Type: application/sdp\r\n" if body else ""
        msg = (f"SIP/2.0 {status}\r\nVia: {hdr(req, 'Via')}\r\nFrom: {hdr(req, 'From')}\r\n"
               f"To: {to}\r\nCall-ID: {hdr(req, 'Call-ID')}\r\nCSeq: {cseq or hdr(req, 'CSeq')}\r\n"
               f"{extra}{ctype}Content-Length: {len(body)}\r\n\r\n{body}")
        self.sock.sendto(msg.encode(), addr)

    def _digest_ok(self, line: str, method: str) -> bool:
        vals = {k: (a or b) for k, a, b in re.findall(r'(\w+)=(?:"([^"]*)"|([^,\s]+))', line)}
        ha1 = hashlib.md5(f"{self.user}:{self.realm}:{self.password}".encode()).hexdigest()
        ha2 = hashlib.md5(f"{method}:{vals.get('uri', '')}".encode()).hexdigest()
        if vals.get("qop") == "auth":
            want = hashlib.md5(f"{ha1}:{self.nonce}:{vals.get('nc', '')}:{vals.get('cnonce', '')}:auth:{ha2}".encode()).hexdigest()
        else:
            want = hashlib.md5(f"{ha1}:{self.nonce}:{ha2}".encode()).hexdigest()
        return vals.get("username") == self.user and vals.get("response") == want

    def _run(self) -> None:
        while not self.stop.is_set():
            try:
                data, addr = self.sock.recvfrom(4096)
            except socket.timeout:
                continue
            except OSError:
                return
            msg = data.decode("utf-8", errors="replace")
            first = msg.split("\r\n", 1)[0]
            if first.startswith("INVITE "):
                self.invite = (msg, addr)
                self._reply(msg, addr, "180 Ringing")
                if self.answer:
                    self._reply(msg, addr, "200 OK", body=SDP)
            elif first.startswith("ACK "):
                self.acks.append(hdr(msg, "CSeq"))
            elif first.startswith("BYE "):
                self.byes += 1
                if self.byes <= self.drop_byes:
                    continue
                auth = hdr(msg, "Authorization")
                if self.challenge_bye and not auth:
                    self._reply(msg, addr, "401 Unauthorized", to_tag="",
                                extra=f'WWW-Authenticate: Digest realm="{self.realm}", '
                                      f'nonce="{self.nonce}", qop="auth", algorithm=MD5\r\n')
                    continue
                if self.challenge_bye:
                    if not self._digest_ok(auth, "BYE"):
                        self._reply(msg, addr, "403 Forbidden", to_tag="")
                        continue
                    self.authed_byes += 1
                self.bye_confirmed = True
                self._reply(msg, addr, "200 OK", to_tag="")
            elif first.startswith("CANCEL "):
                self.cancels += 1
                assert ";tag=" not in hdr(msg, "To"), "CANCEL must not carry a To tag"
                if self.cancels <= self.drop_cancels or self.invite is None:
                    continue
                invite, iaddr = self.invite
                if self.answer_on_cancel:
                    # The callee picked up as the CANCEL arrived: the answer wins.
                    self._reply(invite, iaddr, "200 OK", body=SDP)
                    self._reply(msg, addr, "481 Call/Transaction Does Not Exist", to_tag="")
                else:
                    self._reply(msg, addr, "200 OK", to_tag="")
                    self._reply(invite, iaddr, "487 Request Terminated")


def wait_state(conn, uid: int, want: int, timeout: float) -> bytes:
    deadline = time.monotonic() + timeout
    while True:
        st = wait_for_op(conn, uid, PHN_SV_STATE, timeout=max(0.1, deadline - time.monotonic()))
        if st[1] == want:
            return st


def wait_until(pred, timeout: float, what: str) -> None:
    deadline = time.monotonic() + timeout
    while not pred():
        if time.monotonic() > deadline:
            raise AssertionError(f"timed out waiting for {what}")
        time.sleep(0.02)


def main() -> None:
    secret = "test-phone-teardown-secret-0123456789abcdef"
    with tempfile.TemporaryDirectory(prefix="uzenet-phone-teardown-") as tmp:
        db_path = Path(tmp) / "accounts.db"
        store = AccountStore(str(db_path), "pepper-0123456789abcdef0123456789abcdef", scrypt_n=1024)
        store.initialize()

        mocks = {
            "bye": TeardownMock("300003_bye", "bye-pw", answer=True, drop_byes=2, challenge_bye=True),
            "cancel": TeardownMock("300004_cancel", "cancel-pw", answer=False, drop_cancels=1),
            "race": TeardownMock("300005_race", "race-pw", answer=False, answer_on_cancel=True),
        }
        users = {}
        for name, mock in mocks.items():
            uid, _ = store.register(f"Tear_{name}", f"{name}-password-1234", None)
            store.set_phone_sip_account(uid, "127.0.0.1", mock.port, mock.user, mock.password,
                                        "14045550100", f"Teardown {name}", secret,
                                        allow_private_host=True)
            users[name] = uid

        room_srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        room_srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        room_srv.bind(("127.0.0.1", 0))
        room_srv.listen(1)
        env = os.environ.copy()
        env.update({
            "UZENET_DB_PATH": str(db_path),
            "UZENET_SESSION_SECRET": secret,
            "UZENET_ROOM_TCP_PORT": str(room_srv.getsockname()[1]),
            "UZENET_PHONE_UDP_PORT": "0",
            "UZENET_PHONE_COOLDOWN_SEC": "0",
            "UZENET_PHONE_PUBLIC_IP": "127.0.0.1",
            "UZENET_PHONE_ALLOW_PRIVATE_BYO": "1",
        })
        proc = subprocess.Popen([str(PHONE_DIR / "uzenet-phone-server")], env=env)
        try:
            room_srv.settimeout(5.0)
            conn, _ = room_srv.accept()
            for uid in users.values():
                send_room_frame(conn, uid, bytes([PHN_CL_HELLO, 1]))
                wait_for_op(conn, uid, PHN_SV_INFO)

            # 1. Active call; carrier drops two BYEs, then demands credentials.
            uid, mock = users["bye"], mocks["bye"]
            send_room_frame(conn, uid, bytes([PHN_CL_DIAL, 0, len(NUMBER)]) + NUMBER)
            wait_state(conn, uid, PHN_CS_ACTIVE, 4.0)
            hung_up = time.monotonic()
            send_room_frame(conn, uid, bytes([PHN_CL_HANGUP]))
            wait_state(conn, uid, PHN_CS_ENDED, 2.0)
            assert time.monotonic() - hung_up < 1.0, "console waited on SIP teardown"
            wait_until(lambda: mock.bye_confirmed, 8.0, "authenticated BYE")
            assert mock.byes >= 4 and mock.authed_byes == 1, (mock.byes, mock.authed_byes)

            # 2. Ringing call hung up; the first CANCEL is lost.
            uid, mock = users["cancel"], mocks["cancel"]
            send_room_frame(conn, uid, bytes([PHN_CL_DIAL, 0, len(NUMBER)]) + NUMBER)
            wait_state(conn, uid, PHN_CS_RINGING, 4.0)
            send_room_frame(conn, uid, bytes([PHN_CL_HANGUP]))
            wait_state(conn, uid, PHN_CS_ENDED, 2.0)
            wait_until(lambda: any(a.endswith("ACK") for a in mock.acks), 6.0, "ACK of 487")
            assert mock.cancels >= 2, mock.cancels
            assert mock.byes == 0, mock.byes

            # 3. The carrier answers just as the call is cancelled: ACK, then BYE.
            uid, mock = users["race"], mocks["race"]
            send_room_frame(conn, uid, bytes([PHN_CL_DIAL, 0, len(NUMBER)]) + NUMBER)
            wait_state(conn, uid, PHN_CS_RINGING, 4.0)
            send_room_frame(conn, uid, bytes([PHN_CL_HANGUP]))
            wait_state(conn, uid, PHN_CS_ENDED, 2.0)
            wait_until(lambda: mock.bye_confirmed, 6.0, "BYE after a 200 OK that raced the CANCEL")
            assert mock.acks, "the late 200 OK was never ACKed"

            conn.close()
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
            room_srv.close()
            for mock in mocks.values():
                mock.close()

    print("PASS: uzenet-phone retransmits BYE/CANCEL, answers BYE challenges, and hangs up raced answers")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""uzenet-phone accepts SIP, RTP and UV voice only from the parties of the call.

Everything runs on loopback. The carrier and the console are on 127.0.0.1;
the "attacker" sends from 127.0.0.2 (another host as far as the gateway can
tell) and, where it matters, from another port on 127.0.0.1. In the field the
gateway's per-call ports are found by spraying the ephemeral range, and the UV
token can be read off the console's Wi-Fi.

Also covered: a call that only ever gets "100 Trying" times out, re-INVITEs
are answered, keypad digits are not lost, usage is written while the call is
up (and survives a crash), a revoked user is cut off mid-call, a personal
trunk whose password cannot be decrypted is refused rather than replaced by
the shared trunk, and a personal trunk on a private address is refused.

PHONE_SERVER_BIN picks the gateway binary (default: ./uzenet-phone-server).
"""
from __future__ import annotations

import os
from pathlib import Path
import re
import signal
import socket
import sqlite3
import struct
import subprocess
import sys
import tempfile
import threading
import time

PHONE_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(PHONE_DIR.parent / "uzenet-api"))
sys.path.insert(0, str(PHONE_DIR))

from account_store import AccountStore  # noqa: E402
from test_phone_gateway import (  # noqa: E402
    PHN_CL_DIAL, PHN_CL_DTMF, PHN_CL_HANGUP, PHN_CL_HELLO, PHN_SV_INFO, PHN_SV_MEDIA_READY,
    PHN_SV_STATE, PHN_CS_ACTIVE, PHN_CS_ENDED, PHN_CS_ERROR, PHN_CS_RINGING,
    send_room_frame, recv_room_frame, wait_for_op,
)

SERVER_BIN = Path(os.environ.get("PHONE_SERVER_BIN", str(PHONE_DIR / "uzenet-phone-server")))
NUMBER = b"13125550199"
RSN_NO_PERMISSION = 2
RSN_NO_TRUNK = 5
RSN_BUSY = 6
RSN_NO_ANSWER = 7
RSN_REMOTE_BYE = 13
ATTACKER_IP = "127.0.0.2"


def hdr(msg: str, name: str) -> str:
    m = re.search(rf"(?im)^{re.escape(name)}:\s*(.+?)\r\n", msg)
    return m.group(1).strip() if m else ""


def sdp(port: int) -> str:
    return ("v=0\r\no=x 1 1 IN IP4 127.0.0.1\r\ns=x\r\nc=IN IP4 127.0.0.1\r\nt=0 0\r\n"
            f"m=audio {port} RTP/AVP 0 101\r\na=rtpmap:0 PCMU/8000\r\n"
            "a=rtpmap:101 telephone-event/8000\r\n")


def udp(ip: str = "127.0.0.1") -> socket.socket:
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.bind((ip, 0))
    s.settimeout(0.05)
    return s


class Carrier:
    """Honest carrier. Modes: 'ring' (180 only), 'answer' (180 + 200 with SDP),
    'trying' (100 only). CANCEL gets 200 and then 487 for the INVITE, as RFC 3261 says."""

    def __init__(self, mode: str):
        self.mode = mode
        self.sock = udp()
        self.port = self.sock.getsockname()[1]
        self.rtp = udp()
        self.rtp2 = udp()   # a second media port, for the re-INVITE scenario
        self.invite: tuple[str, tuple[str, int]] | None = None
        self.invites = 0
        self.cancels = 0
        self.byes = 0
        self.responses: list[str] = []
        self.rtp_pcmu = {1: 0, 2: 0}
        self.dtmf_events: list[int] = []
        self.stop = threading.Event()
        for target in (self._run, self._rtp_run):
            threading.Thread(target=target, daemon=True).start()

    def _reply(self, req: str, addr, status: str, body: str = "") -> None:
        to = hdr(req, "To")
        if ";tag=" not in to:
            to += ";tag=carrier1"
        ct = "Content-Type: application/sdp\r\n" if body else ""
        self.sock.sendto((f"SIP/2.0 {status}\r\nVia: {hdr(req, 'Via')}\r\nFrom: {hdr(req, 'From')}\r\n"
                          f"To: {to}\r\nCall-ID: {hdr(req, 'Call-ID')}\r\nCSeq: {hdr(req, 'CSeq')}\r\n"
                          f"{ct}Content-Length: {len(body)}\r\n\r\n{body}").encode(), addr)

    def _run(self) -> None:
        while not self.stop.is_set():
            try:
                data, addr = self.sock.recvfrom(4096)
            except (socket.timeout, OSError):
                continue
            msg = data.decode(errors="replace")
            first = msg.split("\r\n", 1)[0]
            if first.startswith("SIP/2.0 "):
                self.responses.append(msg)
            elif first.startswith("INVITE "):
                self.invites += 1
                self.invite = (msg, addr)
                if self.mode == "trying":
                    self._reply(msg, addr, "100 Trying")
                    continue
                self._reply(msg, addr, "180 Ringing")
                if self.mode == "answer":
                    self._reply(msg, addr, "200 OK", body=sdp(self.rtp.getsockname()[1]))
            elif first.startswith("CANCEL "):
                self.cancels += 1
                self._reply(msg, addr, "200 OK")
                if self.invite:
                    self._reply(self.invite[0], self.invite[1], "487 Request Terminated")
            elif first.startswith("BYE "):
                self.byes += 1
                self._reply(msg, addr, "200 OK")

    def _rtp_run(self) -> None:
        while not self.stop.is_set():
            for idx, s in ((1, self.rtp), (2, self.rtp2)):
                try:
                    pkt, _ = s.recvfrom(2048)
                except (socket.timeout, OSError):
                    continue
                pt = pkt[1] & 0x7F
                if pt == 0:
                    self.rtp_pcmu[idx] += 1
                elif pt == 101 and len(pkt) >= 16 and (pkt[1] & 0x80):
                    self.dtmf_events.append(pkt[12])   # marker bit: start of a new event

    def gateway_sip(self) -> tuple[str, int]:
        return self.invite[1]

    def gateway_rtp_port(self) -> int:
        return int(re.search(r"m=audio (\d+)", self.invite[0]).group(1))

    def in_dialog_request(self, method: str, cseq: int, body: str = "") -> str:
        """A request from the carrier's side of the dialog (From/To swapped)."""
        inv, gw = self.invite
        ct = "Content-Type: application/sdp\r\n" if body else ""
        return (f"{method} sip:gw@{gw[0]}:{gw[1]} SIP/2.0\r\n"
                f"Via: SIP/2.0/UDP 127.0.0.1:{self.port};branch=z9hG4bKcar{cseq}{method}\r\n"
                f"From: {hdr(inv, 'To')};tag=carrier1\r\nTo: {hdr(inv, 'From')}\r\n"
                f"Call-ID: {hdr(inv, 'Call-ID')}\r\nCSeq: {cseq} {method}\r\n"
                f"{ct}Content-Length: {len(body)}\r\n\r\n{body}")

    def close(self) -> None:
        self.stop.set()
        time.sleep(0.1)
        for s in (self.sock, self.rtp, self.rtp2):
            s.close()


class Console:
    """Collects every Room frame; sends and receives UV voice."""

    def __init__(self, conn: socket.socket):
        self.conn = conn
        self.frames: list[tuple[int, bytes]] = []
        self.lock = threading.Lock()
        self.uv = udp()
        self.uv_rx = 0
        self.stop = threading.Event()
        threading.Thread(target=self._room_run, daemon=True).start()
        threading.Thread(target=self._uv_run, daemon=True).start()

    def _room_run(self) -> None:
        while not self.stop.is_set():
            try:
                uid, _tid, pay = recv_room_frame(self.conn, 0.2)
            except (socket.timeout, TimeoutError):
                continue
            except (EOFError, OSError):
                return
            with self.lock:
                self.frames.append((uid, pay))

    def _uv_run(self) -> None:
        while not self.stop.is_set():
            try:
                pkt, _ = self.uv.recvfrom(2048)
            except (socket.timeout, OSError):
                continue
            if pkt[:2] == b"UV":
                self.uv_rx += 1

    def states(self, uid: int) -> list[tuple[int, int]]:
        with self.lock:
            return [(p[1], p[2]) for u, p in self.frames if u == uid and p[0] == PHN_SV_STATE]

    def token(self, uid: int) -> int | None:
        with self.lock:
            for u, p in reversed(self.frames):
                if u == uid and p[0] == PHN_SV_MEDIA_READY:
                    return struct.unpack("!I", p[1:5])[0]
        return None

    def wait_state(self, uid: int, want: int, timeout: float, since: int = 0) -> bool:
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if any(s == want for s, _ in self.states(uid)[since:]):
                return True
            time.sleep(0.02)
        return False

    def reasons(self, uid: int, state: int) -> list[int]:
        return [r for s, r in self.states(uid) if s == state]


def uv_packet(token: int, seq: int, n: int = 160) -> bytes:
    meta = 3 | (2 << 3)  # ULAW8 at 7867 Hz
    return struct.pack("<2sIBBHHBB", b"UV", token, 0, meta, seq, 0, 0, n) + bytes([0x7F] * n)


def rtp_packet(seq: int) -> bytes:
    return struct.pack("!BBHII", 0x80, 0, seq, seq * 160, 0xBADC0DE) + bytes([0x55] * 160)


def drain(sock: socket.socket, magic: bytes = b"") -> int:
    n = 0
    while True:
        try:
            pkt, _ = sock.recvfrom(2048)
        except (socket.timeout, OSError):
            return n
        if not magic or pkt[:len(magic)] == magic:
            n += 1


class Gateway:
    def __init__(self, env: dict[str, str]):
        self.room = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.room.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.room.bind(("127.0.0.1", 0))
        self.room.listen(1)
        full = dict(os.environ, **env, UZENET_ROOM_TCP_PORT=str(self.room.getsockname()[1]))
        self.proc = subprocess.Popen([str(SERVER_BIN)], env=full)
        self.room.settimeout(5)
        self.conn, _ = self.room.accept()

    def start_console(self, hello_uid: int) -> tuple[Console, int]:
        send_room_frame(self.conn, hello_uid, bytes([PHN_CL_HELLO, 1]))
        info = wait_for_op(self.conn, hello_uid, PHN_SV_INFO)
        return Console(self.conn), struct.unpack("!H", info[9:11])[0]

    def stop(self, sig: int = signal.SIGTERM) -> None:
        if self.proc.poll() is None:
            self.proc.send_signal(sig)
            try:
                self.proc.wait(timeout=40)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
        self.conn.close()
        self.room.close()


def main() -> int:
    secret = "phone-spoof-test-secret-0123456789abcdef"
    failures: list[str] = []
    passes: list[str] = []

    def check(name: str, ok: bool, detail: str) -> None:
        (passes if ok else failures).append(f"{name}: {detail}")
        print(f"[{'ok' if ok else 'FAIL'}] {name}\n      {detail}", flush=True)

    with tempfile.TemporaryDirectory(prefix="phone-spoof-") as tmp:
        db_path = Path(tmp) / "accounts.db"
        store = AccountStore(str(db_path), "pepper-0123456789abcdef0123456789abcdef", scrypt_n=1024)
        store.initialize()
        modes = {"forge200": "ring", "bye": "answer", "rtp": "answer", "uv": "answer",
                 "stuck": "trying", "reinv": "answer", "dtmf": "answer", "revoke": "answer",
                 "badpw": "answer", "private": "answer"}
        carriers = {name: Carrier(mode) for name, mode in modes.items()}
        shared = Carrier("answer")
        uids: dict[str, int] = {}
        for name, car in carriers.items():
            uid, _ = store.register(f"Sp_{name}", f"{name}-password-1234", None)
            cid = "+1 (404) 555-0100" if name == "forge200" else "14045550100"
            store.set_phone_sip_account(uid, "127.0.0.1", car.port, f"u_{name}", "pw", cid, name,
                                        secret, allow_private_host=True)
            uids[name] = uid
        uid, _ = store.register("Sp_shared", "shared-password-1234", None)
        uids["shared"] = uid
        store.set_phone_shared_trunk(
            enabled=True, provider_label="Shared", sip_host="127.0.0.1", sip_port=shared.port,
            sip_username="u_shared", sip_password="pw", clear_password=False, caller_id="13125550100",
            daily_limit_sec=600, max_call_sec=300, max_concurrent=4, allowed_prefixes="1",
            blocked_prefixes="1900", encryption_secret=secret,
        )
        with sqlite3.connect(db_path) as db:
            for u in uids.values():
                db.execute("INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) "
                           "VALUES(?,?,?)", (u, "phone.use", int(time.time())))

        env = {"UZENET_DB_PATH": str(db_path), "UZENET_SESSION_SECRET": secret,
               "UZENET_PHONE_UDP_PORT": "0", "UZENET_PHONE_COOLDOWN_SEC": "0",
               "UZENET_PHONE_PUBLIC_IP": "127.0.0.1", "UZENET_PHONE_ALLOW_PRIVATE_BYO": "1",
               "UZENET_PHONE_RING_TIMEOUT_SEC": "3", "UZENET_PHONE_CHECKPOINT_SEC": "1"}
        gw = Gateway(env)
        attacker = udp(ATTACKER_IP)
        attacker_local = udp()     # same host as carrier and console, another port
        atk_rtp = udp(ATTACKER_IP)
        try:
            con, uv_port = gw.start_console(uids["forge200"])

            def dial(name: str) -> int:
                send_room_frame(gw.conn, uids[name], bytes([PHN_CL_DIAL, 0, len(NUMBER)]) + NUMBER)
                return uids[name]

            def hang_up(uid: int) -> None:
                send_room_frame(gw.conn, uid, bytes([PHN_CL_HANGUP]))
                con.wait_state(uid, PHN_CS_ENDED, 3)

            def talk(seconds: float, sock: socket.socket | None = None, token: int = 0) -> None:
                end, seq = time.monotonic() + seconds, 0
                while time.monotonic() < end:
                    (sock or con.uv).sendto(uv_packet(token, seq), ("127.0.0.1", uv_port))
                    seq += 1
                    time.sleep(0.02)

            # A. Forged 200 OKs while the real call only rings.
            uid, car = dial("forge200"), carriers["forge200"]
            assert con.wait_state(uid, PHN_CS_RINGING, 4), "no RINGING"
            gw_sip = car.gateway_sip()
            inv = car.invite[0]
            forged_sdp = sdp(atk_rtp.getsockname()[1])
            forgeries = {
                "stranger, wrong Call-ID": (attacker, "not-this-call@evil", "<sip:a@b>"),
                "carrier host but another port, right dialog": (attacker_local, hdr(inv, "Call-ID"), hdr(inv, "From")),
                "carrier's own socket, wrong Call-ID": (car.sock, "not-this-call@evil", hdr(inv, "From")),
            }
            for sender, cid, frm in forgeries.values():
                sender.sendto((f"SIP/2.0 200 OK\r\nVia: {hdr(inv, 'Via')}\r\nFrom: {frm}\r\n"
                               f"To: {hdr(inv, 'To')};tag=evil\r\nCall-ID: {cid}\r\nCSeq: 1 INVITE\r\n"
                               f"Content-Type: application/sdp\r\nContent-Length: {len(forged_sdp)}\r\n\r\n"
                               f"{forged_sdp}").encode(), gw_sip)
            went_active = con.wait_state(uid, PHN_CS_ACTIVE, 1.5)
            talk(0.5, token=con.token(uid))
            mic_at_attacker = drain(atk_rtp)
            check("A forged 200 OK cannot answer the call or take the console's mic audio",
                  not went_active and mic_at_attacker == 0,
                  f"ACTIVE={went_active}, mic RTP at attacker={mic_at_attacker} "
                  f"(forgeries: {', '.join(forgeries)})")
            from_hdr = hdr(inv, "From")
            check("A' caller ID '+1 (404) 555-0100' goes into the From URI as +14045550100",
                  "sip:+14045550100@" in from_hdr, f"From: {from_hdr}")
            hang_up(uid)
            time.sleep(0.2)
            check("A'' hanging up a ringing call sends CANCEL", car.cancels >= 1, f"CANCELs={car.cancels}")

            # B. Forged BYEs do not end an active call; the carrier's real one does.
            uid, car = dial("bye"), carriers["bye"]
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE"
            gw_sip = car.gateway_sip()
            attacker.sendto(car.in_dialog_request("BYE", 9).encode(), gw_sip)
            attacker_local.sendto(b"BYE sip:x@evil SIP/2.0\r\nCall-ID: junk\r\nCSeq: 9 BYE\r\n\r\n", gw_sip)
            car.sock.sendto(car.in_dialog_request("BYE", 9).replace(hdr(car.invite[0], "Call-ID"), "junk")
                            .encode(), gw_sip)
            ended_early = con.wait_state(uid, PHN_CS_ENDED, 1.5)
            car.sock.sendto(car.in_dialog_request("BYE", 10).encode(), gw_sip)
            ended = con.wait_state(uid, PHN_CS_ENDED, 2)
            check("B forged BYEs (stranger; carrier host with junk Call-ID) leave the call up; the real BYE ends it",
                  not ended_early and ended and RSN_REMOTE_BYE in con.reasons(uid, PHN_CS_ENDED),
                  f"ended by forgery={ended_early}, ended by carrier BYE={ended}, "
                  f"reasons={con.reasons(uid, PHN_CS_ENDED)}")

            # C. RTP from a stranger is not played to the console; the carrier's is.
            uid, car = dial("rtp"), carriers["rtp"]
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE"
            tok = con.token(uid)
            talk(0.1, token=tok)
            rtp_port = car.gateway_rtp_port()
            time.sleep(0.1)
            before = con.uv_rx
            for s in range(40):
                attacker.sendto(rtp_packet(s), ("127.0.0.1", rtp_port))
                time.sleep(0.01)
            time.sleep(0.3)
            injected = con.uv_rx - before
            for s in range(40):
                car.rtp.sendto(rtp_packet(100 + s), ("127.0.0.1", rtp_port))
                time.sleep(0.01)
            time.sleep(0.3)
            real = con.uv_rx - before - injected
            check("C RTP from a stranger is dropped; the carrier's media still plays",
                  injected == 0 and real > 0, f"UV to console from forged RTP={injected}, from carrier RTP={real}")
            hang_up(uid)

            # D. The token alone does not re-point the downlink; a NAT port change does.
            uid, car = dial("uv"), carriers["uv"]
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE"
            tok = con.token(uid)
            rtp_port = car.gateway_rtp_port()
            con.uv.sendto(uv_packet(tok, 0), ("127.0.0.1", uv_port))
            time.sleep(0.05)
            attacker.sendto(uv_packet(tok, 1), ("127.0.0.1", uv_port))
            attacker_local.sendto(uv_packet(tok, 2), ("127.0.0.1", uv_port))
            time.sleep(0.05)
            con_before = con.uv_rx
            stolen = 0
            for s in range(30):
                car.rtp.sendto(rtp_packet(s), ("127.0.0.1", rtp_port))
                time.sleep(0.01)
                stolen += drain(attacker, b"UV") + drain(attacker_local, b"UV")
            to_console = con.uv_rx - con_before
            check("D a UV packet carrying the token from another address does not steal the downlink",
                  stolen == 0 and to_console > 0, f"downlink to attackers={stolen}, to console={to_console}")
            time.sleep(2.3)   # console goes quiet, then its NAT mapping changes port
            rebound = udp()
            rebound.sendto(uv_packet(tok, 3), ("127.0.0.1", uv_port))
            time.sleep(0.05)
            for s in range(20):
                car.rtp.sendto(rtp_packet(100 + s), ("127.0.0.1", rtp_port))
                time.sleep(0.01)
            time.sleep(0.1)
            followed = drain(rebound, b"UV")
            rebound.close()
            check("D' after the console has been quiet, a new port on its address takes over (NAT rebinding)",
                  followed > 0, f"downlink to the console's new port={followed}")
            hang_up(uid)

            # E. 100 Trying and then silence: the call gives up and the user can dial again.
            uid, car = dial("stuck"), carriers["stuck"]
            mark = len(con.states(uid))
            t0 = time.monotonic()
            gave_up = (con.wait_state(uid, PHN_CS_ERROR, 7, since=mark) or
                       con.wait_state(uid, PHN_CS_ENDED, 0.1, since=mark))
            waited = time.monotonic() - t0
            time.sleep(0.5)
            n_states = len(con.states(uid))
            dial("stuck")
            time.sleep(0.5)
            busy = any(s == PHN_CS_ERROR and r == RSN_BUSY for s, r in con.states(uid)[n_states:])
            check("E a call that only gets '100 Trying' times out, is cancelled, and frees the user",
                  gave_up and RSN_NO_ANSWER in [r for _, r in con.states(uid)[mark:]] and car.cancels >= 1
                  and not busy,
                  f"gave up={gave_up} after {waited:.1f}s, CANCELs={car.cancels}, next DIAL busy={busy}")
            hang_up(uid)

            # F. A re-INVITE (session refresh / media move) is answered and followed.
            uid, car = dial("reinv"), carriers["reinv"]
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE"
            tok = con.token(uid)
            gw_sip = car.gateway_sip()
            car.responses.clear()
            car.sock.sendto(car.in_dialog_request("INVITE", 1, sdp(car.rtp2.getsockname()[1])).encode(), gw_sip)
            time.sleep(0.3)
            ok200 = [r for r in car.responses if r.startswith("SIP/2.0 200") and "1 INVITE" in hdr(r, "CSeq")]
            answer_port = re.search(r"m=audio (\d+)", ok200[0]).group(1) if ok200 else None
            car.sock.sendto(car.in_dialog_request("ACK", 1).encode(), gw_sip)
            talk(0.6, token=tok)
            time.sleep(0.2)
            check("F a re-INVITE gets 200 OK with our SDP, and uplink audio moves to the new media port",
                  bool(ok200) and answer_port == str(car.gateway_rtp_port()) and car.rtp_pcmu[2] > 0,
                  f"200 OK={bool(ok200)}, answered port={answer_port} (ours {car.gateway_rtp_port()}), "
                  f"RTP at new port={car.rtp_pcmu[2]}")
            hang_up(uid)

            # G. Keypad digits pressed quickly all reach the far end, in order.
            uid, car = dial("dtmf"), carriers["dtmf"]
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE"
            for d in b"123#":
                send_room_frame(gw.conn, uid, bytes([PHN_CL_DTMF, d]))
            time.sleep(1.2)
            check("G four digits sent back to back all arrive, in order",
                  car.dtmf_events == [1, 2, 3, 11], f"events at carrier={car.dtmf_events}")
            hang_up(uid)

            # H. A user suspended mid-call is cut off at the next checkpoint.
            uid, car = dial("revoke"), carriers["revoke"]
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE"
            with sqlite3.connect(db_path) as db:
                db.execute("UPDATE users SET status='suspended' WHERE id=?", (uid,))
            cut = con.wait_state(uid, PHN_CS_ERROR, 3) or con.wait_state(uid, PHN_CS_ENDED, 0.1)
            time.sleep(0.3)
            check("H a suspended user's call ends within a few seconds, with a BYE to the carrier",
                  cut and car.byes >= 1 and RSN_NO_PERMISSION in [r for _, r in con.states(uid)],
                  f"ended={cut}, reasons={[r for _, r in con.states(uid)]}, BYEs={car.byes}")

            # I. A personal trunk whose password cannot be decrypted is refused, not swapped for the shared one.
            uid, car = uids["badpw"], carriers["badpw"]
            with sqlite3.connect(db_path) as db:
                db.execute("UPDATE phone_sip_accounts SET password_ciphertext='v1:garbage' WHERE user_id=?", (uid,))
            shared_before = shared.invites
            dial("badpw")
            refused = con.wait_state(uid, PHN_CS_ERROR, 3)
            time.sleep(0.3)
            check("I an undecryptable personal trunk fails the call and never touches the shared trunk",
                  refused and RSN_NO_TRUNK in con.reasons(uid, PHN_CS_ERROR) and shared.invites == shared_before
                  and car.invites == 0,
                  f"ERROR reasons={con.reasons(uid, PHN_CS_ERROR)}, shared INVITEs={shared.invites - shared_before}")

            # J. Usage is written while a shared-trunk call is up, and survives the gateway being killed.
            uid = dial("shared")
            assert con.wait_state(uid, PHN_CS_ACTIVE, 4), "no ACTIVE (shared)"
            # Talk through several 1 s checkpoints: audio arriving while a
            # checkpoint writes must not look like an idle console.
            talk(4.2, token=con.token(uid))
            still_up = not any(st in (PHN_CS_ENDED, PHN_CS_ERROR) for st, _ in con.states(uid))
            with sqlite3.connect(db_path) as db:
                live = db.execute("SELECT status,duration_sec FROM phone_call_log WHERE user_id=?", (uid,)).fetchall()
                used = db.execute("SELECT COALESCE(SUM(used_seconds),0),COALESCE(SUM(call_count),0) "
                                  "FROM phone_daily_usage WHERE user_id=?", (uid,)).fetchone()
            check("J usage is recorded during the call, and checkpoints do not end a talking call",
                  still_up and len(live) == 1 and live[0][0] == "active" and live[0][1] >= 3
                  and used[0] >= 3 and used[1] == 1,
                  f"still up={still_up}, call log={live}, daily used/calls={tuple(used)}")
            con.stop.set()
            gw.stop(signal.SIGKILL)
        except Exception:
            gw.stop(signal.SIGKILL)
            raise

        # K. After a crash, the next start marks the half-written call; and a
        #    gateway without the local-test switch refuses a private personal trunk.
        env2 = dict(env)
        del env2["UZENET_PHONE_ALLOW_PRIVATE_BYO"]
        gw = Gateway(env2)
        try:
            con, _ = gw.start_console(uids["private"])
            with sqlite3.connect(db_path) as db:
                after = db.execute("SELECT status,duration_sec FROM phone_call_log WHERE user_id=?",
                                   (uids["shared"],)).fetchall()
                used_after = db.execute("SELECT COALESCE(SUM(used_seconds),0) FROM phone_daily_usage "
                                        "WHERE user_id=?", (uids["shared"],)).fetchone()[0]
            check("K a call cut off by a crash is marked 'interrupted' and stays billed",
                  len(after) == 1 and after[0][0] == "interrupted" and used_after >= 3,
                  f"call log={after}, daily used={used_after}")
            send_room_frame(gw.conn, uids["private"], bytes([PHN_CL_DIAL, 0, len(NUMBER)]) + NUMBER)
            refused = con.wait_state(uids["private"], PHN_CS_ERROR, 3)
            time.sleep(0.3)
            check("K' a personal trunk on a private address (127.0.0.1) is refused",
                  refused and carriers["private"].invites == 0,
                  f"ERROR reasons={con.reasons(uids['private'], PHN_CS_ERROR)}, "
                  f"INVITEs sent={carriers['private'].invites}")
            con.stop.set()
        finally:
            gw.stop()
            for c in list(carriers.values()) + [shared]:
                c.close()
            for s in (attacker, attacker_local, atk_rtp):
                s.close()

    if failures:
        print(f"FAIL: {len(failures)} of {len(failures) + len(passes)} phone spoofing/robustness checks failed")
        return 1
    print(f"PASS: uzenet-phone only trusts its carrier and console ({len(passes)} checks): "
          "forged SIP/RTP/UV dropped, setup timeout, re-INVITE, DTMF queue, live billing, "
          "mid-call revoke, no BYO->shared fallback, no private BYO hosts")
    return 0


if __name__ == "__main__":
    sys.exit(main())

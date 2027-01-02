#!/usr/bin/env python3
"""End-to-end test for uzenet-phone-server:
  - Room sidecar Tunnel 12 framing
  - Encrypted SQLite BYO SIP & shared VoIP.ms credentials
  - Guest denial & toll-fraud/911 prefix blocking
  - SIP INVITE + 401 MD5 & 407 SHA-256 Digest auth + 180 Ringing + 200 OK + BYE
  - Bidirectional UzeNet 'U','V' (7867 Hz) <-> RTP PCMU (8000 Hz) audio bridge
  - RFC 4733 DTMF (PT 101)
  - Daily quota accounting, exhaustion rejection, and live mid-call time cutoff
"""
from __future__ import annotations

import hashlib
import math
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

PHONE_DIR = Path(__file__).resolve().parent
REPO = PHONE_DIR.parent
sys.path.insert(0, str(REPO / "uzenet-api"))

from account_store import AccountStore  # noqa: E402

TUNNEL_PHONE = 12
PHN_CL_HELLO = 0x01
PHN_CL_DIAL = 0x02
PHN_CL_HANGUP = 0x03
PHN_CL_DTMF = 0x04
PHN_CL_PING = 0x06

PHN_SV_INFO = 0x81
PHN_SV_MEDIA_READY = 0x82
PHN_SV_STATE = 0x83
PHN_SV_PONG = 0x86

PHN_TRUNK_SHARED = 1
PHN_TRUNK_PERSONAL = 2

PHN_CS_DIALING = 1
PHN_CS_RINGING = 2
PHN_CS_ACTIVE = 3
PHN_CS_ENDED = 4
PHN_CS_ERROR = 5

PHN_RSN_OK = 0
PHN_RSN_GUEST_DENIED = 1
PHN_RSN_QUOTA_EXCEEDED = 3
PHN_RSN_NUMBER_BLOCKED = 4
PHN_RSN_TIME_LIMIT = 12


def ulaw_encode_sample(s: int) -> int:
    sign = 0x80 if s < 0 else 0x00
    mag = -s if s < 0 else s
    if mag > 32635:
        mag = 32635
    mag += 0x84
    exp = 7
    mask = 0x4000
    while (mag & mask) == 0 and exp > 0:
        exp -= 1
        mask >>= 1
    mant = (mag >> (exp + 3)) & 0x0F
    return (~(sign | (exp << 4) | mant)) & 0xFF


def ulaw_decode_sample(u: int) -> int:
    u = (~u) & 0xFF
    sign = u & 0x80
    exp = (u >> 4) & 0x07
    mant = u & 0x0F
    mag = (((mant << 3) + 0x84) << exp) - 0x84
    return -mag if sign else mag


class MockSipProvider:
    """Minimal SIP UAS + RTP PCMU endpoint verifying Digest auth, audio, DTMF, and BYE."""

    def __init__(self, username: str, password: str, *, use_proxy_auth: bool = False, algo: str = "MD5"):
        self.username = username
        self.password = password
        self.use_proxy_auth = use_proxy_auth
        self.algo = algo
        self.realm = "mock.voip.ms"
        self.nonce = "deadbeef01234567"
        self.sip_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sip_sock.bind(("127.0.0.1", 0))
        self.sip_sock.settimeout(0.05)
        self.sip_port = self.sip_sock.getsockname()[1]

        self.rtp_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.rtp_sock.bind(("127.0.0.1", 0))
        self.rtp_sock.settimeout(0.05)
        self.rtp_port = self.rtp_sock.getsockname()[1]

        self.stop_ev = threading.Event()
        self.invites_seen = 0
        self.authed_invites = 0
        self.last_dialed_uri = ""
        self.byes_seen = 0
        self.rtp_pcmu_pkts: list[bytes] = []
        self.dtmf_events: list[tuple[int, bool]] = []
        self.client_rtp_addr: tuple[str, int] | None = None
        self.thr = threading.Thread(target=self._run, daemon=True)
        self.thr.start()

    def close(self) -> None:
        self.stop_ev.set()
        self.thr.join(timeout=2)
        self.sip_sock.close()
        self.rtp_sock.close()

    def _verify_digest(self, auth_line: str, method: str) -> bool:
        vals = {k: (v1 or v2) for k, v1, v2 in re.findall(r'(\w+)=(?:"([^"]*)"|([^,\s]+))', auth_line)}
        if vals.get("username") != self.username or vals.get("realm") != self.realm:
            return False
        uri = vals.get("uri", "")
        hfn = hashlib.sha256 if "SHA-256" in self.algo.upper() else hashlib.md5
        ha1 = hfn(f"{self.username}:{self.realm}:{self.password}".encode()).hexdigest()
        ha2 = hfn(f"{method}:{uri}".encode()).hexdigest()
        if vals.get("qop") == "auth":
            exp = hfn(f"{ha1}:{self.nonce}:{vals.get('nc','')}:{vals.get('cnonce','')}:auth:{ha2}".encode()).hexdigest()
        else:
            exp = hfn(f"{ha1}:{self.nonce}:{ha2}".encode()).hexdigest()
        return vals.get("response", "").lower() == exp.lower()

    @staticmethod
    def _hdr(msg: str, name: str) -> str:
        m = re.search(rf"(?im)^{re.escape(name)}:\s*(.+?)\r\n", msg)
        return m.group(1).strip() if m else ""

    def _run(self) -> None:
        rtp_seq = 100
        rtp_ts = 0
        last_rtp_tx = 0.0
        while not self.stop_ev.is_set():
            # Receive SIP
            try:
                data, addr = self.sip_sock.recvfrom(4096)
                msg = data.decode("utf-8", errors="replace")
                first = msg.split("\r\n", 1)[0]
                via = self._hdr(msg, "Via")
                frm = self._hdr(msg, "From")
                to = self._hdr(msg, "To")
                cid = self._hdr(msg, "Call-ID")
                cseq = self._hdr(msg, "CSeq")
                if first.startswith("INVITE "):
                    self.invites_seen += 1
                    self.last_dialed_uri = first.split()[1]
                    auth_h = self._hdr(msg, "Proxy-Authorization" if self.use_proxy_auth else "Authorization")
                    if not auth_h or not self._verify_digest(auth_h, "INVITE"):
                        code = "407 Proxy Authentication Required" if self.use_proxy_auth else "401 Unauthorized"
                        chal_name = "Proxy-Authenticate" if self.use_proxy_auth else "WWW-Authenticate"
                        reply = (
                            f"SIP/2.0 {code}\r\n"
                            f"Via: {via}\r\nFrom: {frm}\r\nTo: {to};tag=srvtag1\r\n"
                            f"Call-ID: {cid}\r\nCSeq: {cseq}\r\n"
                            f'{chal_name}: Digest realm="{self.realm}", nonce="{self.nonce}", qop="auth", algorithm={self.algo}\r\n'
                            f"Content-Length: 0\r\n\r\n"
                        )
                        self.sip_sock.sendto(reply.encode(), addr)
                    else:
                        self.authed_invites += 1
                        m_port = re.search(r"m=audio (\d+)", msg)
                        if m_port:
                            self.client_rtp_addr = ("127.0.0.1", int(m_port.group(1)))
                        ring = (
                            f"SIP/2.0 180 Ringing\r\n"
                            f"Via: {via}\r\nFrom: {frm}\r\nTo: {to};tag=srvtag2\r\n"
                            f"Call-ID: {cid}\r\nCSeq: {cseq}\r\nContent-Length: 0\r\n\r\n"
                        )
                        self.sip_sock.sendto(ring.encode(), addr)
                        time.sleep(0.03)
                        sdp = (
                            "v=0\r\no=mock 1 1 IN IP4 127.0.0.1\r\ns=Mock\r\n"
                            "c=IN IP4 127.0.0.1\r\nt=0 0\r\n"
                            f"m=audio {self.rtp_port} RTP/AVP 0 101\r\n"
                            "a=rtpmap:0 PCMU/8000\r\na=rtpmap:101 telephone-event/8000\r\n"
                        )
                        ok = (
                            f"SIP/2.0 200 OK\r\n"
                            f"Via: {via}\r\nFrom: {frm}\r\nTo: {to};tag=srvtag2\r\n"
                            f"Call-ID: {cid}\r\nCSeq: {cseq}\r\n"
                            f"Content-Type: application/sdp\r\nContent-Length: {len(sdp)}\r\n\r\n{sdp}"
                        )
                        self.sip_sock.sendto(ok.encode(), addr)
                elif first.startswith("BYE ") or first.startswith("CANCEL "):
                    if first.startswith("BYE "):
                        self.byes_seen += 1
                    ok = (
                        f"SIP/2.0 200 OK\r\nVia: {via}\r\nFrom: {frm}\r\nTo: {to}\r\n"
                        f"Call-ID: {cid}\r\nCSeq: {cseq}\r\nContent-Length: 0\r\n\r\n"
                    )
                    self.sip_sock.sendto(ok.encode(), addr)
                    self.client_rtp_addr = None
            except socket.timeout:
                pass

            # Receive RTP (PCMU or RFC 4733 DTMF)
            try:
                rtp, raddr = self.rtp_sock.recvfrom(2048)
                if len(rtp) >= 12:
                    pt = rtp[1] & 0x7F
                    if pt == 0:
                        self.rtp_pcmu_pkts.append(rtp[12:])
                        self.client_rtp_addr = raddr
                    elif pt == 101 and len(rtp) >= 16:
                        ev = rtp[12]
                        end = bool(rtp[13] & 0x80)
                        self.dtmf_events.append((ev, end))
            except socket.timeout:
                pass

            # Send 600 Hz PCMU RTP tone back to gateway while call active
            now = time.monotonic()
            if self.client_rtp_addr and now - last_rtp_tx >= 0.02:
                last_rtp_tx = now
                pay = bytes(
                    ulaw_encode_sample(int(14000 * math.sin(2 * math.pi * 600 * (rtp_ts + i) / 8000.0)))
                    for i in range(160)
                )
                hdr = struct.pack("!BBHII", 0x80, 0, rtp_seq & 0xFFFF, rtp_ts & 0xFFFFFFFF, 0x11223344)
                rtp_seq += 1
                rtp_ts += 160
                self.rtp_sock.sendto(hdr + pay, self.client_rtp_addr)


def send_room_frame(sock: socket.socket, uid: int, payload: bytes) -> None:
    hdr = struct.pack("!HBH", uid, TUNNEL_PHONE, len(payload))
    sock.sendall(hdr + payload)


def recv_room_frame(sock: socket.socket, timeout: float = 3.0) -> tuple[int, int, bytes]:
    sock.settimeout(timeout)

    def _exact(n: int) -> bytes:
        buf = bytearray()
        while len(buf) < n:
            chunk = sock.recv(n - len(buf))
            if not chunk:
                raise EOFError("room socket closed")
            buf.extend(chunk)
        return bytes(buf)

    hdr = _exact(5)
    uid, tid, ln = struct.unpack("!HBH", hdr)
    pay = _exact(ln) if ln else b""
    return uid, tid, pay


def wait_for_op(sock: socket.socket, expect_uid: int, expect_op: int, timeout: float = 3.0) -> bytes:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        uid, tid, pay = recv_room_frame(sock, max(0.1, deadline - time.monotonic()))
        if uid == expect_uid and tid == TUNNEL_PHONE and pay and pay[0] == expect_op:
            return pay
    raise TimeoutError(f"timed out waiting for op 0x{expect_op:02x}")


def main() -> None:
    secret = "test-phone-gateway-secret-0123456789abcdef"
    with tempfile.TemporaryDirectory(prefix="uzenet-phone-gw-") as tmp:
        root = Path(tmp)
        db_path = root / "accounts.db"
        store = AccountStore(str(db_path), "pepper-0123456789abcdef0123456789abcdef", scrypt_n=1024)
        store.initialize()

        alice_id, _ = store.register("AlicePhone", "alice-password-1234", None)
        bob_id, _ = store.register("BobPhone", "bob-password-1234", None)
        guest_id, _ = store.register("GuestPhone", "guest-password-1234", None)
        with store.connect() as db:
            db.execute(
                "INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",
                (guest_id, "browser.guest", int(time.time())),
            )
            db.execute("DELETE FROM user_permissions WHERE user_id=? AND permission='phone.use'", (guest_id,))

        shared_sip = MockSipProvider("100001_shared", "voipms-shared-pw", use_proxy_auth=False, algo="MD5")
        personal_sip = MockSipProvider("200002_bob", "bob-personal-pw", use_proxy_auth=True, algo="SHA-256")

        store.set_phone_shared_trunk(
            enabled=True,
            provider_label="VoIP.ms Shared",
            sip_host="127.0.0.1",
            sip_port=shared_sip.sip_port,
            sip_username="100001_shared",
            sip_password="voipms-shared-pw",
            clear_password=False,
            caller_id="13125550100",
            daily_limit_sec=60,
            max_call_sec=30,
            max_concurrent=2,
            allowed_prefixes="1",
            blocked_prefixes="911,1911,1900,1976",
            encryption_secret=secret,
        )
        store.set_phone_sip_account(
            bob_id,
            "127.0.0.1",
            personal_sip.sip_port,
            "200002_bob",
            "bob-personal-pw",
            "14045550199",
            "Bob BYO SIP",
            secret,
            allow_private_host=True,
        )

        # Mock room sidecar listener on localhost TCP
        room_srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        room_srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        room_srv.bind(("127.0.0.1", 0))
        room_srv.listen(1)
        room_port = room_srv.getsockname()[1]

        env = os.environ.copy()
        env["UZENET_DB_PATH"] = str(db_path)
        env["UZENET_SESSION_SECRET"] = secret
        env["UZENET_ROOM_TCP_PORT"] = str(room_port)
        env["UZENET_PHONE_UDP_PORT"] = "0"
        env["UZENET_PHONE_COOLDOWN_SEC"] = "0"
        env["UZENET_PHONE_PUBLIC_IP"] = "127.0.0.1"
        env["UZENET_PHONE_ALLOW_PRIVATE_BYO"] = "1"

        proc = subprocess.Popen([str(PHONE_DIR / "uzenet-phone-server")], env=env)
        try:
            room_srv.settimeout(5.0)
            conn, _ = room_srv.accept()

            # 1. Ping/Pong
            send_room_frame(conn, alice_id, bytes([PHN_CL_PING]))
            wait_for_op(conn, alice_id, PHN_SV_PONG)

            # 2. Hello for Alice (shared trunk)
            send_room_frame(conn, alice_id, bytes([PHN_CL_HELLO, 1]))
            info = wait_for_op(conn, alice_id, PHN_SV_INFO)
            _, caps, trunk_kind, dlim, used, mcall, udp_port = struct.unpack("!BBBHHHH", info)
            assert trunk_kind == PHN_TRUNK_SHARED and dlim == 60 and used == 0 and mcall == 30 and udp_port > 0, info

            # 3. Guest denied strictly
            send_room_frame(conn, guest_id, bytes([PHN_CL_DIAL, 0, 10]) + b"3125550199")
            st = wait_for_op(conn, guest_id, PHN_SV_STATE)
            assert st[1] == PHN_CS_ERROR and st[2] == PHN_RSN_GUEST_DENIED, st

            # 4. Global emergency numbers & toll-fraud / international blocked on shared trunk
            for bad_num in (
                b"911", b"1911", b"933", b"988", b"112", b"999", b"000", b"111",
                b"01144999", b"00112", b"49112", b"61000", b"19115551212", b"13129111234",
                b"19005551212", b"442079460000",
            ):
                send_room_frame(conn, alice_id, bytes([PHN_CL_DIAL, 0, len(bad_num)]) + bad_num)
                st = wait_for_op(conn, alice_id, PHN_SV_STATE)
                assert st[1] == PHN_CS_ERROR and st[2] == PHN_RSN_NUMBER_BLOCKED, (bad_num, st)
            assert shared_sip.invites_seen == 0

            # 5. Alice places real call over shared VoIP.ms trunk (10-digit NANP auto-normalized -> 13125550199)
            send_room_frame(conn, alice_id, bytes([PHN_CL_DIAL, 0, 10]) + b"3125550199")
            media = wait_for_op(conn, alice_id, PHN_SV_MEDIA_READY)
            _, token, gw_port, codec, rem_sec, tk = struct.unpack("!BIHBHB", media)
            assert token != 0 and gw_port == udp_port and codec == 3 and rem_sec == 30 and tk == PHN_TRUNK_SHARED

            # Wait for RINGING and ACTIVE
            saw_ring = False
            saw_active = False
            deadline = time.monotonic() + 4.0
            while not saw_active and time.monotonic() < deadline:
                st = wait_for_op(conn, alice_id, PHN_SV_STATE, timeout=2.0)
                if st[1] == PHN_CS_RINGING:
                    saw_ring = True
                elif st[1] == PHN_CS_ACTIVE:
                    saw_active = True
            assert saw_ring and saw_active
            assert shared_sip.authed_invites == 1
            assert "sip:13125550199@" in shared_sip.last_dialed_uri

            # 6. Bidirectional UzeNet 'U','V' UDP <-> RTP PCMU audio + RFC 4733 DTMF
            uv_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            uv_sock.bind(("127.0.0.1", 0))
            uv_sock.settimeout(0.2)
            for seq in range(6):
                pay = bytes(
                    ulaw_encode_sample(int(12000 * math.sin(2 * math.pi * 400 * (seq * 160 + i) / 7867.0)))
                    for i in range(160)
                )
                meta = 3 | (2 << 3)  # ULAW8 + div2 (7867 Hz)
                uv_pkt = struct.pack("<2sIBBHHBB", b"UV", token, 0, meta, seq, 0, 0, len(pay)) + pay
                uv_sock.sendto(uv_pkt, ("127.0.0.1", gw_port))
                time.sleep(0.02)

            # Receive downlink 'U','V' UDP audio originating from Mock VoIP.ms RTP
            got_dl_audio = False
            dl_deadline = time.monotonic() + 2.0
            while time.monotonic() < dl_deadline:
                try:
                    pkt, _ = uv_sock.recvfrom(1024)
                    if len(pkt) > 14 and pkt[:2] == b"UV":
                        rtok = struct.unpack("<I", pkt[2:6])[0]
                        if rtok == token:
                            samples = [ulaw_decode_sample(b) for b in pkt[14:14 + pkt[13]]]
                            if max(abs(s) for s in samples) > 3000:
                                got_dl_audio = True
                                break
                except socket.timeout:
                    pass
            uv_sock.close()
            assert got_dl_audio, "did not receive downlink 'U','V' audio from SIP RTP"
            assert len(shared_sip.rtp_pcmu_pkts) >= 2, f"expected uplink RTP PCMU, got {len(shared_sip.rtp_pcmu_pkts)}"
            uplink_peak = max(abs(ulaw_decode_sample(b)) for p in shared_sip.rtp_pcmu_pkts for b in p)
            assert uplink_peak > 3000, f"uplink RTP PCMU was silent (peak={uplink_peak})"

            # Send DTMF '5' -> verify RFC 4733 PT 101 event=5 + end bit
            send_room_frame(conn, alice_id, bytes([PHN_CL_DTMF, ord("5")]))
            dtmf_deadline = time.monotonic() + 1.5
            while time.monotonic() < dtmf_deadline and not any(ev == 5 and end for ev, end in shared_sip.dtmf_events):
                time.sleep(0.02)
            assert any(ev == 5 and end for ev, end in shared_sip.dtmf_events), shared_sip.dtmf_events

            # Hangup -> SIP BYE + daily usage recorded + privacy-masked call log
            send_room_frame(conn, alice_id, bytes([PHN_CL_HANGUP]))
            st = wait_for_op(conn, alice_id, PHN_SV_STATE)
            assert st[1] == PHN_CS_ENDED, st
            time.sleep(0.1)
            assert shared_sip.byes_seen >= 1

            usage = store.get_phone_usage_today(alice_id)
            assert usage["used_seconds"] >= 1 and usage["call_count"] == 1, usage
            summary = store.get_phone_admin_summary()
            assert summary["recent_calls"][0]["dialed_masked"] == "***0199", summary["recent_calls"]

            # 7. Exhaust Alice's daily quota -> blocked with QUOTA_EXCEEDED
            with store.connect() as db:
                db.execute(
                    "UPDATE phone_daily_usage SET used_seconds=60 WHERE user_id=?",
                    (alice_id,),
                )
            send_room_frame(conn, alice_id, bytes([PHN_CL_DIAL, 0, 10]) + b"3125550199")
            st = wait_for_op(conn, alice_id, PHN_SV_STATE)
            assert st[1] == PHN_CS_ERROR and st[2] == PHN_RSN_QUOTA_EXCEEDED, st

            # 8. Bob uses his personal BYO SIP: global emergency numbers STILL blocked,
            #    while normal international numbers (442079460000) work via 407 SHA-256 Digest
            send_room_frame(conn, bob_id, bytes([PHN_CL_HELLO, 1]))
            binfo = wait_for_op(conn, bob_id, PHN_SV_INFO)
            assert binfo[2] == PHN_TRUNK_PERSONAL
            for emerg in (b"911", b"1911", b"933", b"112", b"999", b"000", b"111", b"01144999", b"00112", b"49112", b"81110", b"2710111"):
                send_room_frame(conn, bob_id, bytes([PHN_CL_DIAL, 0, len(emerg)]) + emerg)
                est = wait_for_op(conn, bob_id, PHN_SV_STATE)
                assert est[1] == PHN_CS_ERROR and est[2] == PHN_RSN_NUMBER_BLOCKED, (emerg, est)
            assert personal_sip.invites_seen == 0
            send_room_frame(conn, bob_id, bytes([PHN_CL_DIAL, 0, 12]) + b"442079460000")
            bmedia = wait_for_op(conn, bob_id, PHN_SV_MEDIA_READY)
            assert bmedia[10] == PHN_TRUNK_PERSONAL
            saw_active = False
            deadline = time.monotonic() + 3.0
            while not saw_active and time.monotonic() < deadline:
                st = wait_for_op(conn, bob_id, PHN_SV_STATE, timeout=2.0)
                if st[1] == PHN_CS_ACTIVE:
                    saw_active = True
            assert saw_active and personal_sip.authed_invites == 1
            send_room_frame(conn, bob_id, bytes([PHN_CL_HANGUP]))
            st = wait_for_op(conn, bob_id, PHN_SV_STATE)
            assert st[1] == PHN_CS_ENDED

            # 9. Live mid-call time-limit cutoff (2 seconds remaining on shared trunk)
            with store.connect() as db:
                db.execute(
                    "UPDATE phone_daily_usage SET used_seconds=58 WHERE user_id=?",
                    (alice_id,),
                )
            send_room_frame(conn, alice_id, bytes([PHN_CL_DIAL, 0, 10]) + b"3125550199")
            m2 = wait_for_op(conn, alice_id, PHN_SV_MEDIA_READY)
            _, _, _, _, rem2, _ = struct.unpack("!BIHBHB", m2)
            assert rem2 == 2, rem2
            ended_reason = None
            deadline = time.monotonic() + 5.0
            while time.monotonic() < deadline:
                st = wait_for_op(conn, alice_id, PHN_SV_STATE, timeout=3.0)
                if st[1] == PHN_CS_ENDED:
                    ended_reason = st[2]
                    break
            assert ended_reason == PHN_RSN_TIME_LIMIT, ended_reason

            conn.close()
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
            room_srv.close()
            shared_sip.close()
            personal_sip.close()

    print("PASS: uzenet-phone SIP/VoIP.ms MD5+SHA256 Digest, RTP<->UV audio, RFC4733 DTMF, BYO SIP, quotas, time cutoff, and guest denial")


if __name__ == "__main__":
    main()

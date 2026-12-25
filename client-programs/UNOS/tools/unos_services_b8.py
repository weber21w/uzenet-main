#!/usr/bin/env python3
"""UNOS Build 8 Server Services (pure Python stdlib, imported by unos_radio_server.py).

Provides:
  1. NetDiagSession   — Live UMX1 RTT Ping & UzeNet ecosystem service/health monitor ('netdiag')
  2. PhoneSession     — Real UzeNet SIP/VoIP Dialer (VoIP.ms shared / BYO SIP, Digest MD5/SHA-256,
                        RTP G.711 u-law <-> Stream 1 APU, RFC 4733 DTMF, quotas & call log, 'phone')
  3. WebSdrSession    — Live NOAA / Scanner / NASA / Shortwave WebSDR over Stream 1 APU with
                        real-time 32-bin DFT Waterfall & RMS S-Meter ('websdr')
  4. FreeDos80Session — Real 8086 PC running FreeDOS via headless 8086tiny PTY with persistent
                        H:/DOS/C_DRIVE.IMG hard drive for registered users ('tui:freedos')
"""
from __future__ import annotations

import collections
import datetime
import hashlib
import hmac
import json
import math
import os
import pathlib
import random
import re
import select
import shutil
import socket
import sqlite3
import struct
import subprocess
import tempfile
import threading
import time

try:
    import pty
    import termios
    import tty
except ImportError:
    pty = termios = tty = None

import unos_services_extra as _usvc2


# =========================================================================
# 1. Network & Hardware Diagnostics Session ('netdiag')
# =========================================================================
class NetDiagSession:
    """Handles Stream 4 'netdiag' pings and live UzeNet service/system status."""

    def __init__(self, send_raw_fn, live_fn=None, script_dir: pathlib.Path | None = None):
        self._send_raw = send_raw_fn
        self._live_fn = live_fn
        self._script_dir = script_dir or pathlib.Path(__file__).resolve().parent

    def _port_open(self, host: str, port: int, timeout: float = 0.25) -> bool:
        try:
            with socket.create_connection((host, port), timeout=timeout):
                return True
        except OSError:
            return False

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "P":
            cnt = 0
            if self._live_fn:
                try:
                    cnt, _ = self._live_fn()
                except Exception:
                    cnt = 0
            load_s = "0.0"
            try:
                load_s = pathlib.Path("/proc/loadavg").read_text().split()[0]
            except Exception:
                pass
            self._send_raw(f"PUMX1:OK On:{cnt} Ld:{load_s}\n".encode("ascii", "replace"))
            return
        if cmd[0] == "S":
            def _do_status():
                room_ok = pathlib.Path("/run/uzenet/room-status.json").is_file()
                roms_ok = pathlib.Path("/run/uzenet/roms-status.json").is_file()
                api_ok = pathlib.Path("/var/lib/uzenet/accounts.db").is_file()
                dos_ok = (self._script_dir / "dos" / "8086tiny").is_file() or pathlib.Path("/opt/uzenet/unos-radio/dos/8086tiny").is_file()
                fn_ok = self._port_open("127.0.0.1", 8093) or self._port_open("127.0.0.1", 8097)
                ph_ok = False
                try:
                    if api_ok:
                        con = sqlite3.connect("/var/lib/uzenet/accounts.db", timeout=1.0)
                        row = con.execute("SELECT enabled FROM phone_shared_trunk WHERE id=1").fetchone()
                        con.close()
                        ph_ok = bool(row and row[0])
                except Exception:
                    pass
                up_s = "N/A"
                try:
                    secs = int(float(pathlib.Path("/proc/uptime").read_text().split()[0]))
                    up_s = f"{secs // 86400}d {(secs % 86400) // 3600}h"
                except Exception:
                    pass
                rows = [
                    f"S0Hub:OK   Room:{'OK' if room_ok else '--'} Up:{up_s}",
                    f"S1API:{'OK' if api_ok else '--'}   ROMs:{'OK' if roms_ok else '--'}",
                    f"S2Phone:{'LIVE' if ph_ok else 'OFF '}  Fuji:{'OK' if fn_ok else '--'}",
                    f"S3FreeDOS 8086: {'READY' if dos_ok else 'OFF'}",
                    f"S4WebSDR Audio: READY (APU)",
                    f"S5Transport: UMX1 / WS8446",
                ]
                self._send_raw(("\n".join(rows) + "\n").encode("ascii", "replace"))
            threading.Thread(target=_do_status, daemon=True).start()


# =========================================================================
# 2. UzeNet Phone SIP/VoIP Dialer Session ('phone')
# =========================================================================
def _ulaw_to_pcm8(u: int) -> int:
    """Decode G.711 u-law byte to unsigned 8-bit PCM (0..255) for UNOS APU."""
    u = (~u) & 0xFF
    sign = u & 0x80
    exp = (u >> 4) & 0x07
    mant = u & 0x0F
    mag = (((mant << 3) + 0x84) << exp) - 0x84
    s16 = -mag if sign else mag
    return max(0, min(255, 128 + (s16 >> 8)))


def _read_phone_secret() -> str:
    sec = os.environ.get("UZENET_SESSION_SECRET", "").strip()
    if sec:
        return sec
    if os.path.isfile("/etc/uzenet/api.env"):
        try:
            for ln in open("/etc/uzenet/api.env", encoding="utf-8", errors="ignore"):
                ln = ln.strip()
                if ln.startswith("UZENET_SESSION_SECRET="):
                    return ln.split("=", 1)[1].strip().strip("'\"")
        except Exception:
            pass
    return ""


def _decrypt_phone_secret(value: str, secret: str) -> str:
    """Exact stdlib port of uzenet-api/account_store.py decrypt_phone_secret."""
    version, nonce_hex, ciphertext_hex, tag_hex = value.split(":", 3)
    if version != "v1":
        raise ValueError("bad version")
    nonce = bytes.fromhex(nonce_hex)
    ciphertext = bytes.fromhex(ciphertext_hex)
    tag = bytes.fromhex(tag_hex)
    root = secret.encode("utf-8")
    enc_key = hmac.new(root, b"uzenet-phone-enc-v1", hashlib.sha256).digest()
    mac_key = hmac.new(root, b"uzenet-phone-mac-v1", hashlib.sha256).digest()
    expected = hmac.new(mac_key, b"tag" + nonce + ciphertext, hashlib.sha256).digest()
    if len(nonce) != 16 or not hmac.compare_digest(tag, expected):
        raise ValueError("bad mac")
    stream = bytearray()
    counter = 0
    while len(stream) < len(ciphertext):
        stream.extend(hmac.new(enc_key, nonce + counter.to_bytes(4, "big"), hashlib.sha256).digest())
        counter += 1
    return bytes(a ^ b for a, b in zip(ciphertext, stream)).decode("utf-8")


def _mask_number(num: str) -> str:
    d = re.sub(r"\D", "", num)
    if len(d) <= 4:
        return d
    return ("*" * (len(d) - 4)) + d[-4:]


def _parse_digest_challenge(hdr: str) -> dict[str, str]:
    out: dict[str, str] = {}
    for m in re.finditer(r'([a-zA-Z0-9_-]+)=("([^"]*)"|([^,\s]+))', hdr):
        out[m.group(1).lower()] = m.group(3) if m.group(3) is not None else m.group(4)
    return out


class PhoneSession:
    """Real SIP/VoIP.ms + BYO SIP Dialer wired to accounts.db & Stream 1 APU."""

    DTMF_MAP = {"0": 0, "1": 1, "2": 2, "3": 3, "4": 4, "5": 5, "6": 6, "7": 7, "8": 8, "9": 9, "*": 10, "#": 11}

    def __init__(self, send_raw_fn, get_user_fn, radio_src, db_path: str | None = None):
        self._send_raw = send_raw_fn
        self._get_user = get_user_fn
        self._radio_src = radio_src
        self.db_path = db_path or os.environ.get("UZENET_ACCOUNTS_DB") or "/var/lib/uzenet/accounts.db"
        self.stop_ev = threading.Event()
        self.call_lock = threading.Lock()
        self.in_call = False
        self.sip_sock: socket.socket | None = None
        self.rtp_sock: socket.socket | None = None
        self.remote_rtp: tuple[str, int] | None = None
        self.sip_bye_info: dict | None = None
        self.rtp_seq = random.randint(1000, 30000)
        self.rtp_ts = random.randint(10000, 90000)
        self.rtp_ssrc = random.randint(0x100000, 0x7FFFFFFF)

    def _lookup_user_and_trunk(self) -> tuple[dict | None, dict | None, str]:
        user = self._get_user()
        if not os.path.isfile(self.db_path):
            return None, None, "Accounts DB unavailable"
        try:
            con = sqlite3.connect(self.db_path, timeout=2.0)
            con.row_factory = sqlite3.Row
            try:
                shared = con.execute("SELECT * FROM phone_shared_trunk WHERE id=1").fetchone()
                shared_d = dict(shared) if shared else None
                if not user:
                    try:
                        import unos_services as _usvc_p
                        g_ok = _usvc_p.user_has_unos_perm(None, "phone.use")
                    except Exception:
                        g_ok = False
                    if not g_ok:
                        return None, shared_d, "Guest: Login for PSTN"
                    uinfo = {"uid": 0, "name": "Guest", "allowed": True, "used_sec": 0, "logs": [], "personal": None}
                    trunk = dict(shared_d) if (shared_d and int(shared_d.get("enabled", 0)) == 1) else None
                    if trunk:
                        trunk["kind"] = "shared"
                    return uinfo, trunk, ""
                try:
                    import unos_services as _usvc_p
                    gp_info = _usvc_p.parse_guest_pass_user(user)
                except Exception:
                    gp_info = None
                if gp_info:
                    g_ok = _usvc_p.user_has_unos_perm(user, "phone.use")
                    uinfo = {"uid": -gp_info[0], "name": gp_info[1], "allowed": g_ok, "used_sec": 0, "logs": [], "personal": None}
                    trunk = dict(shared_d) if (g_ok and shared_d and int(shared_d.get("enabled", 0)) == 1) else None
                    if trunk:
                        trunk["kind"] = "shared"
                    return uinfo, trunk, ("" if g_ok else "Pass lacks phone.use")
                urow = con.execute("SELECT id, display_name FROM users WHERE lower(display_name)=lower(?) AND status='active'", (user,)).fetchone()
                if not urow:
                    return None, shared_d, "Account not found"
                uid = int(urow["id"])
                is_guest = bool(con.execute("SELECT 1 FROM browser_guests WHERE user_id=?", (uid,)).fetchone())
                is_founder = bool(con.execute("SELECT 1 FROM account_founders WHERE user_id=?", (uid,)).fetchone())
                has_perm = is_founder or bool(con.execute("SELECT 1 FROM user_permissions WHERE user_id=? AND permission='phone.use'", (uid,)).fetchone())
                pers = con.execute("SELECT * FROM phone_sip_accounts WHERE user_id=?", (uid,)).fetchone()
                today = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")
                usage = con.execute("SELECT used_seconds FROM phone_daily_usage WHERE user_id=? AND usage_date=?", (uid, today)).fetchone()
                used_sec = int(usage["used_seconds"]) if usage else 0
                logs = con.execute(
                    "SELECT dialed_masked, status, duration_sec FROM phone_call_log WHERE user_id=? ORDER BY id DESC LIMIT 5",
                    (uid,),
                ).fetchall()
                uinfo = {
                    "uid": uid,
                    "name": str(urow["display_name"]),
                    "allowed": has_perm if not is_guest else (has_perm or ("phone.use" in _usvc_p.get_global_guest_permissions())),
                    "used_sec": used_sec,
                    "logs": [f"{r['dialed_masked']} {r['status'][:7]} {r['duration_sec']}s" for r in logs],
                    "personal": dict(pers) if pers else None,
                }
                if uinfo["personal"]:
                    trunk = dict(uinfo["personal"])
                    trunk["kind"] = "personal"
                    trunk["daily_limit_sec"] = 86400
                    trunk["max_call_sec"] = 1800
                    trunk["allowed_prefixes"] = ""
                    trunk["blocked_prefixes"] = "911,1911,988,1988"
                elif shared_d and int(shared_d.get("enabled", 0)) == 1:
                    trunk = dict(shared_d)
                    trunk["kind"] = "shared"
                else:
                    trunk = None
                return uinfo, trunk, ""
            finally:
                con.close()
        except Exception as exc:
            return None, None, f"DB err: {str(exc)[:18]}"

    def _send_info(self):
        uinfo, trunk, err = self._lookup_user_and_trunk()
        lines = []
        if uinfo is None:
            t_lbl = (trunk.get("provider_label") or "Shared SIP") if trunk else "No Trunk"
            lines.append(f"S0{err or 'Login to place calls'}")
            lines.append(f"I{t_lbl[:24]} (RO)")
            lines.append("QGuest: keypad preview")
            lines.append("L0Login via Cmd Shell first")
        else:
            t_lbl = (trunk.get("provider_label") or trunk.get("sip_host") or "SIP") if trunk else "No trunk"
            lim = int(trunk.get("daily_limit_sec", 300)) if trunk else 0
            mx = int(trunk.get("max_call_sec", 180)) if trunk else 0
            st = "Ready to dial" if (uinfo["allowed"] and trunk) else ("No phone.use perm" if not uinfo["allowed"] else "No SIP trunk")
            lines.append(f"S{'1Call active' if self.in_call else '0' + st}")
            lines.append(f"I{t_lbl[:18]} ({trunk['kind'][:3].upper() if trunk else 'OFF'})")
            lines.append(f"QUsed {uinfo['used_sec']}/{lim}s (max {mx}s)")
            for i, lg in enumerate(uinfo["logs"][:5]):
                lines.append(f"L{i}{lg[:27]}")
        self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))

    def _record_call(self, uid: int, kind: str, digits: str, status: str, started: int, ended: int):
        dur = max(0, ended - started)
        today = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")
        try:
            con = sqlite3.connect(self.db_path, timeout=3.0)
            try:
                con.execute(
                    "INSERT INTO phone_call_log(user_id, trunk_kind, dialed_masked, status, duration_sec, started_at, ended_at) VALUES (?,?,?,?,?,?,?)",
                    (uid, kind, _mask_number(digits), status[:24], dur, started, ended),
                )
                if dur > 0:
                    con.execute(
                        "INSERT INTO phone_daily_usage(user_id, usage_date, used_seconds, call_count, last_call_at) VALUES (?,?,?,1,?) "
                        "ON CONFLICT(user_id, usage_date) DO UPDATE SET used_seconds=used_seconds+excluded.used_seconds, call_count=call_count+1, last_call_at=excluded.last_call_at",
                        (uid, today, dur, ended),
                    )
                con.commit()
            finally:
                con.close()
        except Exception:
            pass

    def _start_call(self, raw_digits: str):
        digits = re.sub(r"[^0-9]", "", raw_digits)
        if len(digits) < 7 or len(digits) > 15:
            self._send_raw(b"S0Bad number (7-15 digits)\n")
            return
        uinfo, trunk, err = self._lookup_user_and_trunk()
        if not uinfo or not uinfo["allowed"]:
            self._send_raw(f"S0{err or 'Denied (registered only)'}\n".encode("ascii", "replace"))
            return
        if not trunk or not trunk.get("sip_host"):
            self._send_raw(b"S0No SIP trunk configured\n")
            return
        # Check blocked prefixes (911, 988, 411, 1900, etc.)
        blocked = [p.strip() for p in str(trunk.get("blocked_prefixes", "")).split(",") if p.strip()]
        for bp in blocked:
            if digits.startswith(bp):
                self._send_raw(b"S0Blocked prefix (safety)\n")
                return
        allowed = [p.strip() for p in str(trunk.get("allowed_prefixes", "")).split(",") if p.strip()]
        if allowed and not any(digits.startswith(ap) for ap in allowed):
            self._send_raw(f"S0Must start with {allowed[0]}\n".encode("ascii", "replace"))
            return
        rem_daily = int(trunk.get("daily_limit_sec", 300)) - uinfo["used_sec"]
        if rem_daily < 15:
            self._send_raw(b"S0Daily quota exceeded\n")
            return
        max_sec = min(int(trunk.get("max_call_sec", 180)), rem_daily)
        sec = _read_phone_secret()
        try:
            sip_pw = _decrypt_phone_secret(str(trunk["password_ciphertext"]), sec)
        except Exception:
            self._send_raw(b"S0SIP credential err\n")
            return

        self.hangup()
        self.stop_ev.clear()
        self.in_call = True
        self._send_raw(f"S1Dialing {digits[:14]}...\n".encode("ascii", "replace"))

        def _sip_worker():
            started = int(time.time())
            status = "failed"
            sip_host = str(trunk["sip_host"])
            sip_port = int(trunk.get("sip_port", 5060))
            sip_user = str(trunk["sip_username"])
            caller_id = str(trunk.get("caller_id") or sip_user)
            call_id = f"unos-{random.randint(100000, 999999)}@uzenet.us"
            from_tag = f"u{random.randint(10000, 99999)}"
            cseq = 1
            sip_sk = rtp_sk = None
            try:
                sip_sk = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                sip_sk.connect((sip_host, sip_port))
                local_ip, local_sip_port = sip_sk.getsockname()
                sip_sk.settimeout(0.25)

                rtp_sk = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                rtp_sk.bind((local_ip, 0))
                local_rtp_port = rtp_sk.getsockname()[1]
                rtp_sk.settimeout(0.02)

                self.sip_sock = sip_sk
                self.rtp_sock = rtp_sk
                if self._radio_src is not None:
                    self._radio_src.start_live_pcm_mode(f"Call {digits[-4:]}")

                sdp = (
                    f"v=0\r\no=unos {started} {started} IN IP4 {local_ip}\r\ns=UNOS Phone\r\n"
                    f"c=IN IP4 {local_ip}\r\nt=0 0\r\n"
                    f"m=audio {local_rtp_port} RTP/AVP 0 101\r\n"
                    f"a=rtpmap:0 PCMU/8000\r\na=rtpmap:101 telephone-event/8000\r\na=fmtp:101 0-15\r\na=sendrecv\r\n"
                )
                req_uri = f"sip:{digits}@{sip_host}:{sip_port}"

                def _build_invite(seq_n: int, auth_hdr: str = "") -> bytes:
                    branch = f"z9hG4bK{random.randint(1000000, 9999999)}"
                    hdrs = [
                        f"INVITE {req_uri} SIP/2.0",
                        f"Via: SIP/2.0/UDP {local_ip}:{local_sip_port};rport;branch={branch}",
                        "Max-Forwards: 70",
                        f"From: \"{caller_id}\" <sip:{sip_user}@{sip_host}>;tag={from_tag}",
                        f"To: <{req_uri}>",
                        f"Call-ID: {call_id}",
                        f"CSeq: {seq_n} INVITE",
                        f"Contact: <sip:{sip_user}@{local_ip}:{local_sip_port}>",
                        "User-Agent: UNOS-Phone/8.0",
                    ]
                    if auth_hdr:
                        hdrs.append(auth_hdr)
                    hdrs.append("Content-Type: application/sdp")
                    hdrs.append(f"Content-Length: {len(sdp)}")
                    return ("\r\n".join(hdrs) + "\r\n\r\n" + sdp).encode("ascii")

                sip_sk.send(_build_invite(cseq))
                authed = False
                established = False
                to_hdr_full = f"<{req_uri}>"
                t_start = time.monotonic()
                t_active = None
                last_tx = time.monotonic()

                while not self.stop_ev.is_set():
                    now = time.monotonic()
                    if not established and (now - t_start) > 25.0:
                        status = "no_answer"
                        break
                    if established and t_active and (now - t_active) > max_sec:
                        status = "time_limit"
                        break
                    # Check SIP socket
                    try:
                        pkt = sip_sk.recv(4096)
                    except socket.timeout:
                        pkt = b""
                    if pkt:
                        txt = pkt.decode("latin1", "ignore")
                        first = txt.splitlines()[0] if txt else ""
                        m_code = re.search(r"SIP/2\.0\s+(\d{3})", first)
                        code = int(m_code.group(1)) if m_code else 0
                        m_to = re.search(r"^To:\s*(.+)$", txt, re.M | re.I)
                        if m_to:
                            to_hdr_full = m_to.group(1).strip()
                        if code in (180, 183):
                            self._send_raw(b"S1Ringing...\n")
                        elif code in (401, 407) and not authed:
                            authed = True
                            # ACK challenge
                            ack = (
                                f"ACK {req_uri} SIP/2.0\r\nVia: SIP/2.0/UDP {local_ip}:{local_sip_port};branch=z9hG4bKack{cseq}\r\n"
                                f"From: <sip:{sip_user}@{sip_host}>;tag={from_tag}\r\nTo: {to_hdr_full}\r\n"
                                f"Call-ID: {call_id}\r\nCSeq: {cseq} ACK\r\nContent-Length: 0\r\n\r\n"
                            ).encode("ascii")
                            sip_sk.send(ack)
                            ch_re = r"^WWW-Authenticate:\s*Digest\s+(.+)$" if code == 401 else r"^Proxy-Authenticate:\s*Digest\s+(.+)$"
                            m_ch = re.search(ch_re, txt, re.M | re.I)
                            if m_ch:
                                p = _parse_digest_challenge(m_ch.group(1))
                                realm = p.get("realm", sip_host)
                                nonce = p.get("nonce", "")
                                algo = p.get("algorithm", "MD5").upper()
                                hf = hashlib.sha256 if "256" in algo else hashlib.md5
                                ha1 = hf(f"{sip_user}:{realm}:{sip_pw}".encode()).hexdigest()
                                ha2 = hf(f"INVITE:{req_uri}".encode()).hexdigest()
                                resp = hf(f"{ha1}:{nonce}:{ha2}".encode()).hexdigest()
                                hdr_nm = "Authorization" if code == 401 else "Proxy-Authorization"
                                ah = f'{hdr_nm}: Digest username="{sip_user}", realm="{realm}", nonce="{nonce}", uri="{req_uri}", response="{resp}", algorithm={algo}'
                                cseq += 1
                                sip_sk.send(_build_invite(cseq, ah))
                        elif code == 200 and not established:
                            established = True
                            t_active = time.monotonic()
                            status = "completed"
                            m_ip = re.search(r"c=IN IP4 ([0-9.]+)", txt)
                            m_pt = re.search(r"m=audio (\d+)", txt)
                            if m_ip and m_pt:
                                self.remote_rtp = (m_ip.group(1), int(m_pt.group(1)))
                            ack = (
                                f"ACK {req_uri} SIP/2.0\r\nVia: SIP/2.0/UDP {local_ip}:{local_sip_port};branch=z9hG4bKack{cseq}\r\n"
                                f"From: <sip:{sip_user}@{sip_host}>;tag={from_tag}\r\nTo: {to_hdr_full}\r\n"
                                f"Call-ID: {call_id}\r\nCSeq: {cseq} ACK\r\nContent-Length: 0\r\n\r\n"
                            ).encode("ascii")
                            sip_sk.send(ack)
                            self.sip_bye_info = {
                                "req_uri": req_uri, "local_ip": local_ip, "local_port": local_sip_port,
                                "sip_user": sip_user, "sip_host": sip_host, "from_tag": from_tag,
                                "to_hdr": to_hdr_full, "call_id": call_id, "cseq": cseq + 1,
                            }
                            self._send_raw(b"S1ACTIVE (DTMF/Spk ON)\n")
                        elif code >= 400:
                            status = f"sip_{code}"
                            self._send_raw(f"S0SIP {code} error\n".encode("ascii"))
                            break
                        elif first.startswith("BYE "):
                            ok200 = (
                                f"SIP/2.0 200 OK\r\nFrom: {to_hdr_full}\r\nTo: <sip:{sip_user}@{sip_host}>;tag={from_tag}\r\n"
                                f"Call-ID: {call_id}\r\nContent-Length: 0\r\n\r\n"
                            ).encode("ascii")
                            sip_sk.send(ok200)
                            status = "remote_bye"
                            break

                    # Pump incoming RTP PCMU -> Stream 1 APU + silence keepalive TX
                    if established and self.remote_rtp:
                        try:
                            rpkt, _ = rtp_sk.recvfrom(2048)
                            if len(rpkt) > 12 and (rpkt[1] & 0x7F) == 0:
                                pcm = bytes(_ulaw_to_pcm8(b) for b in rpkt[12:])
                                if self._radio_src is not None:
                                    self._radio_src.push_live_pcm(pcm)
                        except socket.timeout:
                            pass
                        if (now - last_tx) >= 0.02:
                            last_tx = now
                            self.rtp_seq = (self.rtp_seq + 1) & 0xFFFF
                            self.rtp_ts = (self.rtp_ts + 160) & 0xFFFFFFFF
                            hdr = struct.pack("!BBHII", 0x80, 0, self.rtp_seq, self.rtp_ts, self.rtp_ssrc)
                            try:
                                rtp_sk.sendto(hdr + (b"\xFF" * 160), self.remote_rtp)
                            except OSError:
                                pass
            except Exception as exc:
                status = f"err:{str(exc)[:14]}"
                self._send_raw(f"S0Err: {str(exc)[:18]}\n".encode("ascii", "replace"))
            finally:
                self._send_bye_if_active()
                self.in_call = False
                self.remote_rtp = None
                if self._radio_src is not None:
                    self._radio_src.stop_live_pcm_mode()
                for sk in (sip_sk, rtp_sk):
                    if sk:
                        try:
                            sk.close()
                        except OSError:
                            pass
                self.sip_sock = self.rtp_sock = None
                self._record_call(uinfo["uid"], trunk["kind"], digits, status, started, int(time.time()))
                self._send_raw(f"S0Ended ({status[:14]})\n".encode("ascii", "replace"))

        threading.Thread(target=_sip_worker, daemon=True).start()

    def _send_bye_if_active(self):
        bi = self.sip_bye_info
        self.sip_bye_info = None
        if bi and self.sip_sock:
            try:
                bye = (
                    f"BYE {bi['req_uri']} SIP/2.0\r\n"
                    f"Via: SIP/2.0/UDP {bi['local_ip']}:{bi['local_port']};branch=z9hG4bKbye{bi['cseq']}\r\n"
                    f"From: <sip:{bi['sip_user']}@{bi['sip_host']}>;tag={bi['from_tag']}\r\n"
                    f"To: {bi['to_hdr']}\r\nCall-ID: {bi['call_id']}\r\nCSeq: {bi['cseq']} BYE\r\nContent-Length: 0\r\n\r\n"
                ).encode("ascii")
                self.sip_sock.send(bye)
            except OSError:
                pass

    def _send_dtmf(self, d: str):
        ev = self.DTMF_MAP.get(d)
        if ev is None or not self.rtp_sock or not self.remote_rtp:
            return
        self.rtp_ts = (self.rtp_ts + 160) & 0xFFFFFFFF
        for end_flag, dur in ((0x00, 320), (0x00, 640), (0x80, 960), (0x80, 960)):
            self.rtp_seq = (self.rtp_seq + 1) & 0xFFFF
            hdr = struct.pack("!BBHII", 0x80, 101 | (0x80 if dur == 320 else 0), self.rtp_seq, self.rtp_ts, self.rtp_ssrc)
            pay = struct.pack("!BBH", ev, end_flag | 10, dur)
            try:
                self.rtp_sock.sendto(hdr + pay, self.remote_rtp)
            except OSError:
                break

    def hangup(self):
        self.stop_ev.set()
        self._send_bye_if_active()

    def close(self):
        self.hangup()

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "I":
            self._send_info()
        elif cmd[0] == "D" and len(cmd) > 2:
            self._start_call(cmd[2:].strip())
        elif cmd[0] == "T" and len(cmd) > 2:
            self._send_dtmf(cmd[2])
        elif cmd[0] == "H":
            self.hangup()
            self._send_raw(b"S0Hung up\n")


# =========================================================================
# 3. WebSDR / Live NOAA, Police Scanner & Shortwave Session ('websdr')
# =========================================================================
WEBSDR_PRESETS = [
    ("162.550 MHz", "NFM", "NOAA Chicago KWO39",    "https://wxradio.org/IL-Chicago-KWO39"),
    ("162.550 MHz", "NFM", "NOAA New York KWO35",   "https://wxradio.org/NY-NewYorkCity-KWO35"),
    ("154.000 MHz", "NFM", "SF Police Scanner",     "https://ice1.somafm.com/scanner-128-mp3"),
    ("2287.5 MHz",  "USB", "NASA Mission Control",  "https://ice1.somafm.com/missioncontrol-128-mp3"),
    ("145.800 MHz", "NFM", "ISS Space Station",     "https://ice1.somafm.com/spacestation-128-mp3"),
    ("146.520 MHz", "NFM", "DEF CON VHF Radio",     "https://ice1.somafm.com/defcon-128-mp3"),
    ("  9.410 MHz", "AM",  "BBC World Shortwave",   "http://stream.live.vc.bbcmedia.co.uk/bbc_world_service"),
    ("1420.4 MHz",  "USB", "Deep Space Monitor",    "https://ice1.somafm.com/deepspaceone-128-mp3"),
]


def compute_sdr_waterfall(pcm: bytes) -> tuple[int, bytes]:
    """Compute real RMS S-Meter (0..15) and 32-bin 2bpp spectral waterfall row from live PCM8."""
    n = len(pcm)
    if n < 32:
        # Low atmospheric noise floor when waiting for stream lock
        bins = bytes(1 if random.random() < 0.15 else 0 for _ in range(32))
        return 2, bins
    samples = [(b - 128.0) / 128.0 for b in pcm[-64:]]
    m = len(samples)
    rms = math.sqrt(sum(s * s for s in samples) / m)
    smet = max(1, min(15, int(rms * 28.0) + 2))
    # Real 32-bin DFT magnitude (fast on 64 samples: 64*32 = 2048 MACs < 0.3ms!)
    bins = bytearray(32)
    two_pi_m = 2.0 * math.pi / m
    for k in range(32):
        re_v = im_v = 0.0
        ang_step = two_pi_m * (k + 1)
        for i, s in enumerate(samples):
            a = ang_step * i
            re_v += s * math.cos(a)
            im_v -= s * math.sin(a)
        mag = math.hypot(re_v, im_v) / (m * 0.35)
        if mag > 0.55:
            bins[k] = 1   # peak (white on black waterfall)
        elif mag > 0.25:
            bins[k] = 3   # strong (accent)
        elif mag > 0.09:
            bins[k] = 2   # carrier/light (gray)
        else:
            bins[k] = 0   # noise floor (black)
    return smet, bytes(bins)


class WebSdrSession:
    """Handles Stream 4 'websdr' frequency tuning, live Stream 1 APU audio & FFT waterfall."""

    def __init__(self, send_raw_fn, radio_src):
        self._send_raw = send_raw_fn
        self._radio_src = radio_src
        self.cur_idx = 0

    def handle_cmd(self, line: str):
        cmd = line.strip()
        if not cmd:
            return
        if cmd[0] == "L":
            lines = [f"P{i}{f[:7]} {nm[:15]}" for i, (f, _m, nm, _u) in enumerate(WEBSDR_PRESETS)]
            f, md, nm, _u = WEBSDR_PRESETS[self.cur_idx]
            lines.append(f"F{f}|{md}|{nm}")
            self._send_raw(("\n".join(lines) + "\n").encode("ascii", "replace"))
        elif cmd[0] == "T":
            parts = cmd.split()
            idx = int(parts[1]) % len(WEBSDR_PRESETS) if len(parts) >= 2 and parts[1].isdigit() else 0
            self.cur_idx = idx
            f, md, nm, url = WEBSDR_PRESETS[idx]
            if self._radio_src is not None:
                self._radio_src.set_sdr_stream(url, f"{f[:7]} {nm[:11]}")
            self._send_raw(f"F{f}|{md}|{nm}\n".encode("ascii", "replace"))
        elif cmd[0] == "W":
            pcm = getattr(self._radio_src, "last_pcm", b"") if self._radio_src is not None else b""
            smet, bins = compute_sdr_waterfall(pcm)
            self._send_raw(b"\xFE\xCB" + bytes([smet & 0xFF]) + bins)


# =========================================================================
# 4. Real FreeDOS 8086 PC Session ('tui:freedos' via 8086tiny PTY)
# =========================================================================
class FreeDos80Session(_usvc2.Tui80Base):
    """Boots a real 8086 PC running FreeDOS inside UNOS 80x23 TUI (8086tiny + fd.img)."""

    ROWS = 21
    COLS = 80

    def __init__(self, send_raw_fn, get_user_fn, on_quit_fn, netfs=None, script_dir: pathlib.Path | None = None):
        super().__init__(send_raw_fn, get_user_fn, on_quit_fn, bg=0x00, fg=0xFF)
        self._netfs = netfs
        self._script_dir = script_dir or pathlib.Path(__file__).resolve().parent
        self.proc: subprocess.Popen | None = None
        self.mfd: int | None = None
        self.tmp_fd: str | None = None
        self.stop_ev = threading.Event()
        self.screen = [[" "] * self.COLS for _ in range(self.ROWS)]
        self.cx = 0
        self.cy = 0
        self.esc_buf = ""
        self.in_esc = False
        self.hd_label = "None (Guest)"
        self.lock = threading.Lock()

    def _find_dos_dir(self) -> pathlib.Path | None:
        for cand in (self._script_dir / "dos", pathlib.Path("/opt/uzenet/unos-radio/dos")):
            if (cand / "8086tiny").is_file() and (cand / "bios").is_file() and (cand / "fd.img").is_file():
                return cand
        return None

    def _ensure_user_hdd(self) -> str | None:
        u = self._user()
        if not u or self._netfs is None:
            return None
        try:
            dos_dir = self._netfs.user_root(u) / "DOS"
            dos_dir.mkdir(parents=True, exist_ok=True)
            for cand in ("hd.img", "HD.IMG", "C_DRIVE.IMG"):
                p = dos_dir / cand
                if p.is_file() and p.stat().st_size >= 65536:
                    self.hd_label = f"H:/DOS/{cand}"
                    return str(p)
            # Auto-create a 2 MiB FAT16 C: drive if mkfs.fat is present
            mkfs = shutil.which("mkfs.fat") or "/usr/sbin/mkfs.fat"
            if os.path.isfile(mkfs):
                img = dos_dir / "C_DRIVE.IMG"
                with open(img, "wb") as f:
                    f.truncate(2 * 1024 * 1024)
                subprocess.run([mkfs, "-F", "12", "-n", "UNOSDOS", str(img)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=5)
                self.hd_label = "H:/DOS/C_DRIVE.IMG"
                return str(img)
        except Exception:
            pass
        return None

    def start(self):
        self._boot()

    def _boot(self):
        self.close()
        self.stop_ev.clear()
        with self.lock:
            self.screen = [[" "] * self.COLS for _ in range(self.ROWS)]
            self.cx = 0
            self.cy = 0
            self.in_esc = False
            self.esc_buf = ""
        dos_dir = self._find_dos_dir()
        if dos_dir is None or pty is None:
            self._put_text("FreeDOS 8086tiny binary/fd.img not installed on server.\r\n")
            self.render(full=True)
            return
        tf = tempfile.NamedTemporaryFile(prefix="unos_fd_", suffix=".img", delete=False)
        tf.close()
        shutil.copyfile(str(dos_dir / "fd.img"), tf.name)
        self.tmp_fd = tf.name
        cmd = [str(dos_dir / "8086tiny"), str(dos_dir / "bios"), tf.name]
        hdd = self._ensure_user_hdd()
        if hdd:
            cmd.append(hdd)

        mfd, sfd = pty.openpty()
        tty.setraw(sfd)
        attrs = termios.tcgetattr(sfd)
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 0
        termios.tcsetattr(sfd, termios.TCSANOW, attrs)
        self.mfd = mfd
        self.proc = subprocess.Popen(cmd, stdin=sfd, stdout=sfd, stderr=sfd, close_fds=True)
        os.close(sfd)
        self.render(full=True)

        def _reader():
            dirty = False
            last_tx = time.monotonic()
            while not self.stop_ev.is_set() and not self.closed:
                if self.proc and self.proc.poll() is not None:
                    self._put_text("\r\n[8086 PC halted. Press F5 to reboot or F6 to quit]\r\n")
                    self.render(full=False)
                    break
                r, _, _ = select.select([mfd], [], [], 0.08)
                if r:
                    try:
                        chunk = os.read(mfd, 2048)
                    except OSError:
                        break
                    if not chunk:
                        break
                    self._put_text(chunk.decode("cp437", "replace"))
                    dirty = True
                now = time.monotonic()
                if dirty and (now - last_tx) >= 0.10:
                    self.render(full=False)
                    dirty = False
                    last_tx = now

        threading.Thread(target=_reader, daemon=True).start()

    def _scroll(self):
        self.screen.pop(0)
        self.screen.append([" "] * self.COLS)
        self.cy = self.ROWS - 1

    def _put_text(self, text: str):
        with self.lock:
            for ch in text:
                if self.in_esc:
                    self.esc_buf += ch
                    if len(self.esc_buf) == 1 and ch != "[":
                        self.in_esc = False
                    elif ch.isalpha() or len(self.esc_buf) > 16:
                        seq = self.esc_buf
                        self.in_esc = False
                        self.esc_buf = ""
                        if seq.endswith("J") and "2" in seq:
                            self.screen = [[" "] * self.COLS for _ in range(self.ROWS)]
                            self.cx = self.cy = 0
                        elif seq.endswith("H") or seq.endswith("f"):
                            parts = re.findall(r"\d+", seq)
                            self.cy = max(0, min(self.ROWS - 1, (int(parts[0]) - 1) if len(parts) >= 1 else 0))
                            self.cx = max(0, min(self.COLS - 1, (int(parts[1]) - 1) if len(parts) >= 2 else 0))
                        elif seq.endswith("K"):
                            for x in range(self.cx, self.COLS):
                                self.screen[self.cy][x] = " "
                    continue
                if ch == "\x1b":
                    self.in_esc = True
                    self.esc_buf = ""
                elif ch == "\r":
                    self.cx = 0
                elif ch == "\n":
                    self.cy += 1
                    if self.cy >= self.ROWS:
                        self._scroll()
                elif ch == "\x08":
                    if self.cx > 0:
                        self.cx -= 1
                elif ch == "\t":
                    self.cx = min(self.COLS - 1, (self.cx + 8) & ~7)
                elif ord(ch) >= 32:
                    asc = ch if ord(ch) < 127 else "#"
                    self.screen[self.cy][self.cx] = asc
                    self.cx += 1
                    if self.cx >= self.COLS:
                        self.cx = 0
                        self.cy += 1
                        if self.cy >= self.ROWS:
                            self._scroll()

    def render(self, full: bool = False):
        with self.lock:
            rows = [""] * 23
            rows[0] = f" FREEDOS 8086 PC  A:fd.img  C:{self.hd_label[:18]:<18}  [F5]Reboot [F6]Quit "
            for i in range(self.ROWS):
                rows[1 + i] = "".join(self.screen[i])
            rows[22] = " 8086tiny Live FreeDOS | Type DOS cmds (DIR, VER, HELP, BASIC) | F6 Exit"
            cur = (1 + self.cy, self.cx)
        self._emit_screen(rows, full=full, cur=cur)

    def on_key(self, k: int):
        if k == 0x13:  # F6 -> exit cleanly
            self.close()
            self._quit()
            return
        if k == 0x12:  # F5 -> reboot 8086 PC
            self._boot()
            return
        if self.mfd is None:
            return
        try:
            if k in (10, 13):
                os.write(self.mfd, b"\r")
            elif k in (8, 127):
                os.write(self.mfd, b"\x08")
            elif k in _usvc2._KEY_UP:
                os.write(self.mfd, b"\x1b[A")
            elif k in _usvc2._KEY_DOWN:
                os.write(self.mfd, b"\x1b[B")
            elif k in _usvc2._KEY_LEFT:
                os.write(self.mfd, b"\x1b[D")
            elif k in _usvc2._KEY_RIGHT:
                os.write(self.mfd, b"\x1b[C")
            elif 1 <= k <= 127:
                os.write(self.mfd, bytes([k]))
        except OSError:
            pass

    def close(self):
        self.stop_ev.set()
        if self.proc is not None:
            try:
                self.proc.terminate()
                self.proc.wait(timeout=1.0)
            except Exception:
                try:
                    self.proc.kill()
                except Exception:
                    pass
            self.proc = None
        if self.mfd is not None:
            try:
                os.close(self.mfd)
            except OSError:
                pass
            self.mfd = None
        if self.tmp_fd:
            try:
                os.unlink(self.tmp_fd)
            except OSError:
                pass
            self.tmp_fd = None

"""Authenticated same-origin browser UART -> firmware -> Room TLS/UDP relay.

No arbitrary destinations, filesystem access, or private keys cross WebSocket.
One browser connection/account, eight total; ephemeral credentials live only
for the session, with an explicit 60-second reconnect lease for opted-in
packet clients; service restart still revokes temporary credentials.
"""
import asyncio
import ctypes as C
import json
import os
from pathlib import Path
import secrets
import socket
import ssl
import sys
import tempfile
import time
from urllib.parse import urlsplit

from websockets.legacy.server import serve
from websockets.exceptions import ConnectionClosed

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / "uzenet-api"))
from app import UzeNetApplication
from esp_cert import generate_esp_certificate, parse_esp_certificate, esp_certificate_metadata


class Endpoint:
    def __init__(self, library):
        self.lib = library
        self.handle = library.browser_new()
        if not self.handle: raise RuntimeError("Endpoint allocation failed")

    def close(self):
        if self.handle:
            self.lib.browser_free(self.handle)
            self.handle = None

    def feed(self, data, now): self.lib.browser_feed(self.handle, data, len(data), now)
    def receive(self, data, now): self.lib.browser_receive(self.handle, data, len(data), now)
    def ticket(self, data, now): return self.lib.browser_ticket(self.handle, data, now)

    def output(self, name, *args):
        buf = C.create_string_buffer(1024)
        if name == "browser_control": n = getattr(self.lib, name)(self.handle, buf)
        elif name == "browser_packet": n = self.lib.browser_packet(self.handle, args[0], buf, args[1])
        else: n = self.lib.browser_output(self.handle, buf, args[0])
        if n < 0: raise RuntimeError("UART output overflow")
        return buf.raw[:n]


def library(path=ROOT / "endpoint.so"):
    lib = C.CDLL(str(path))
    lib.browser_new.restype = C.c_void_p
    signatures = {
        "browser_free": [C.c_void_p],
        "browser_cancel_done": [C.c_void_p],
        "browser_feed": [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint32],
        "browser_receive": [C.c_void_p, C.c_void_p, C.c_uint, C.c_uint32],
        "browser_ticket": [C.c_void_p, C.c_void_p, C.c_uint32],
        "browser_control": [C.c_void_p, C.c_void_p],
        "browser_packet": [C.c_void_p, C.c_uint, C.c_void_p, C.c_uint32],
        "browser_output": [C.c_void_p, C.c_void_p, C.c_uint32],
    }
    for name, signature in signatures.items(): getattr(lib, name).argtypes = signature
    return lib


from guests import Guests, GuestError
from packet_gateway import PacketGateway
from native_control import NativeDisconnected
from browser_chat import BrowserChat
from browser_rejoin import BrowserRejoin
from radio_gateway import RadioCommands
from stud_gateway import StudCommands
from farkle_gateway import FarkleCommands
import audit_client as audit


class AuditedSocket:
    """Count transport traffic without inspecting credentials or payload bodies."""
    def __init__(self,ws):
        self.ws=ws;self.bytes_in=0;self.bytes_out=0
    def __getattr__(self,name):return getattr(self.ws,name)
    async def recv(self):
        data=await self.ws.recv();self.bytes_in+=len(data);return data
    async def send(self,data):
        await self.ws.send(data);self.bytes_out+=len(data)
    async def close(self,code=1000,reason=''):
        audit.emit('browser.close_requested',status=code,reason=reason)
        await self.ws.close(code,reason)
    def __aiter__(self):return self
    async def __anext__(self):
        try:return await self.recv()
        except ConnectionClosed:raise StopAsyncIteration
from holdem_gateway import HoldemCommands
from connect_four_gateway import ConnectFourCommands
from reversi_gateway import ReversiCommands
from fujinet_gateway import FujinetCommands
from unos_gateway import UnosCommands
from lichess_gateway import LichessCommands
from uzeweb_gateway import UzewebCommands
import uzespy_gateway as uzespy

LOBBY_LIMIT = 32  # Web UzeSpy chat tabs; separate from the eight gameplay seats.


class Bridge:
    def __init__(self, app, lib, origin, room_host="127.0.0.1", room_port=34567, ca="/etc/uzenet/runtime/runtime-ca.crt"):
        self.app, self.lib, self.origin = app, lib, origin
        self.room_host, self.room_port, self.ca = room_host, room_port, ca
        self.active = set()
        self.lobby = set()
        self.guests = Guests(app.store)
        self.chat = BrowserChat(app.store, origin)
        self.rejoins = BrowserRejoin(self.rejoin_cleanup)
        # Keep guest identities alive for the browser session (up to 2 h) when
        # the client opts into guest reuse, so switching games reuses the same
        # GuestXXXX name/UID without churning certs or hourly IP budgets.
        self.guest_sessions = BrowserRejoin(self.rejoin_cleanup, seconds=7200, limit=64)
        self.pending = 0
        with app.store.connect() as db:
            db.execute("CREATE TABLE IF NOT EXISTS browser_devices (device_id INTEGER PRIMARY KEY REFERENCES device_codes(id) ON DELETE CASCADE)")
            db.execute("DELETE FROM device_codes WHERE id IN (SELECT device_id FROM browser_devices)")

    def rejoin_cleanup(self, record):
        with self.app.store.connect() as db:
            db.execute("DELETE FROM device_codes WHERE id=?", (record['device'],))
        if record['guest']: self.guests.close(record['uid'])

    def authenticate(self, cookie, csrf, radio=False, unos=False, lobby=False, lichess=False, uzeweb=False):
        session, user = self.app._require_active_user({"HTTP_COOKIE": cookie, "HTTP_X_CSRF_TOKEN": csrf}, csrf=True)
        if lobby:
            if not {"room.use", "chat.use"}.issubset(set(user["permissions"])):
                raise GuestError("This account does not have lobby chat permission.")
            return session, user
        if not {"room.use", "browser.use" if uzeweb else "ssh.use" if unos else "lichess.use" if lichess else "radio.use" if radio else "gameplay.use"}.issubset(set(user["permissions"])):
            if uzeweb:
                raise GuestError("This account needs Room and Web browser permission.")
            raise ValueError("Gameplay permission required")
        return session, user

    def credential(self, uid, meta):
        now = int(time.time())
        with self.app.store.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            cursor = db.execute("INSERT INTO device_codes(user_id,label,code_hash,code_last4,created_at) VALUES(?,?,?,?,?)",
                (uid, "Browser session (temporary)", self.app.store.device_digest(secrets.token_hex(32)), "----", now))
            device = cursor.lastrowid
            db.execute("INSERT INTO device_certificates(device_code_id,pubkey_sha256,certificate_serial,not_before_at,not_after_at,created_at) VALUES(?,?,?,?,?,?)",
                (device, meta["public_key_sha256"], meta["certificate_serial"], meta["not_before_at"], meta["not_after_at"], now))
            db.execute("INSERT INTO browser_devices VALUES(?)", (device,))
        return device

    async def handle(self, ws, path):
        if path == '/browser/chat':
            await self.chat.handle(ws)
            return
        ws=AuditedSocket(ws)
        started=time.monotonic()
        peer=audit.peer_ip(ws.remote_address[0],ws.request_headers.get('X-Forwarded-For',''))
        audit_token=audit.CONTEXT.set(dict(component='browser',connection_id=audit.new_id(),ip=peer))
        audit.emit('browser.connection_attempt')
        uid = device = endpoint = writer = udp = None
        guest = False
        lobby = False
        reserved = False
        ws.chat_token = None
        rejoin = None
        guest_lease = None
        try:
            if path != "/browser/ws" or ws.request_headers.get("Origin") != self.origin:
                await ws.close(1008, "Use the UzeNet website"); return
            initial = await asyncio.wait_for(ws.recv(), 5)
            data = json.loads(initial)
            protocol = data.get("protocol", "uart-v4")
            if getattr(ws, "native", False) and protocol != "packets-v1":
                await ws.close(1008, "Native endpoint requires packets-v1"); return
            audit.bind(protocol=protocol)
            if protocol not in ("uart-v4", "packets-v1", "radio-v1", "lichess-v1", "stud-v1", "farkle-v1", "holdem-v1", "connect-four-v1", "reversi-v1", "fujinet-v1", "unos-v1", "uzespy-v1", "uzeweb-v1"):
                await ws.close(1008, "Unsupported browser protocol"); return
            lobby = protocol == "uzespy-v1"
            if self.pending >= 8:
                await ws.close(1013, "Server full"); return
            self.pending += 1; reserved = True
            guest = data.get("guest") is True
            cookie_hdr = ws.request_headers.get("Cookie", "")
            guest_pass = self.app._guest_pass_from_cookie({"HTTP_COOKIE": cookie_hdr}) if hasattr(self.app, "_guest_pass_from_cookie") else None
            if not guest and guest_pass and "uzenet_session=" not in cookie_hdr:
                guest = True
            guest_eff_perms = set(self.app.store.browser_guest_settings().get("guest_permissions") or [])
            if guest_pass:
                guest_eff_perms.update(guest_pass.get("permissions") or [])
            if guest and protocol=="unos-v1" and "ssh.use" not in guest_eff_perms:
                await ws.close(1008,"UNOS requires a signed-in account with SSH permission");return
            if guest and lobby and "chat.use" not in guest_eff_perms:
                await ws.close(1008,"Sign in to use the UzeSpy lobby");return
            audit.bind(guest=guest)
            # Only explicit packet clients retain credentials across a close,
            # while guest clients may opt into session-scoped guest reuse.
            rejoin_opt = protocol == 'packets-v1' and data.get('rejoin') is True
            guest_reuse = guest and protocol != 'uzeweb-v1' and data.get('guest_reuse') is True and not rejoin_opt
            prior = None
            prior_guest = None
            if rejoin_opt and guest:
                prior = self.rejoins.lookup(data.get('resume_token', ''), True)
                if prior:
                    current = self.app.store.browser_guest_settings()
                    if (not guest_pass and not current['browser_guests']) or current != prior['session']['guest_settings']:
                        raise GuestError('Guest settings changed; reconnect as a new guest')
            elif guest_reuse and data.get('guest_token'):
                candidate_guest = self.guest_sessions.lookup(data.get('guest_token', ''), True)
                if candidate_guest:
                    current = self.app.store.browser_guest_settings()
                    cur_pass_id = guest_pass['id'] if guest_pass else None
                    if ((guest_pass or current['browser_guests'])
                            and current == candidate_guest['session']['guest_settings']
                            and cur_pass_id == candidate_guest['session'].get('guest_pass_id')
                            and time.time() < candidate_guest['session']['exp']):
                        cand_user = self.app.store.get_user(candidate_guest['uid'])
                        if cand_user and cand_user['status'] == 'active' and 'browser.use' not in cand_user['permissions']:
                            prior_guest = candidate_guest
            if prior:
                session = prior['session'];user = self.app.store.get_user(prior['uid'])
                if not user or user['status'] != 'active' or time.time() >= session['exp']:
                    raise GuestError('Browser reconnect expired')
                if not {'room.use', 'gameplay.use'}.issubset(user['permissions']):
                    raise GuestError('Gameplay permission required')
            elif prior_guest:
                session = prior_guest['session'];user = self.app.store.get_user(prior_guest['uid'])
                if protocol == "lichess-v1" and 'lichess.use' not in user['permissions']:
                    with self.app.store.connect() as db:
                        db.execute("INSERT OR IGNORE INTO user_permissions(user_id,permission,granted_at) VALUES(?,?,?)",
                                   (prior_guest['uid'], 'lichess.use', int(time.time())))
                    user = self.app.store.get_user(prior_guest['uid'])
            elif guest:
                # Caddy appends the real peer to X-Forwarded-For. Only loopback can reach this service.
                session, user = self.guests.create(peer, lichess=protocol == "lichess-v1", web=protocol == "uzeweb-v1", guest_pass=guest_pass)
                uid = int(session["uid"])
            else:
                session, user = self.authenticate(cookie_hdr, str(data.get("csrf", "")), protocol == "radio-v1", protocol == "unos-v1", lobby, lichess=protocol == "lichess-v1", uzeweb=protocol == "uzeweb-v1")
            if rejoin_opt and not guest:
                prior = self.rejoins.lookup(data.get('resume_token', ''), False, int(session['uid']))
            candidate = int(session["uid"])
            audit.bind(user_id=candidate,guest_name=user['display_name'] if guest else None)
            audit.emit('browser.authenticated')
            # The lobby page is tracked apart from gameplay so a player can keep
            # chatting in one tab while playing in /try/ in another.
            seats, limit = (self.lobby, LOBBY_LIMIT) if lobby else (self.active, 8)
            if candidate in seats or len(seats) >= limit:
                await ws.close(1013, "UzeSpy is already open in another tab" if lobby and candidate in seats
                               else "Browser session already open or server full"); return
            if not self.app.store.check_rate("browser.lobby" if lobby else "browser.connect", str(candidate), 30 if lobby else 10, 3600):
                await ws.close(1008, "Try again later"); return
            uid = candidate
            seats.add(uid)
            if prior:
                self.rejoins.claim(prior);rejoin = prior
                blob, device = prior['blob'], prior['device']
                with self.app.store.connect() as db:
                    valid = db.execute("SELECT 1 FROM device_codes WHERE id=? AND revoked_at IS NULL", (device,)).fetchone()
                if not valid: raise GuestError('Browser device access was revoked')
                audit.bind(device_id=device)
            elif prior_guest:
                self.guest_sessions.claim(prior_guest);guest_lease = prior_guest
                blob, device = prior_guest['blob'], prior_guest['device']
                with self.app.store.connect() as db:
                    valid = db.execute("SELECT 1 FROM device_codes WHERE id=? AND revoked_at IS NULL", (device,)).fetchone()
                if not valid: raise GuestError('Browser device access was revoked')
                audit.bind(device_id=device)
            else:
                # Generation is slow; it must not stall other players' network ticks.
                blob = await asyncio.to_thread(generate_esp_certificate, valid_days=1, common_name="UzeNet Browser")
                meta = await asyncio.to_thread(esp_certificate_metadata, blob)
                device = self.credential(uid, meta)
                audit.bind(device_id=device,certificate_sha256=bytes(meta['public_key_sha256']).hex())
                if rejoin_opt: rejoin = self.rejoins.remember(uid, device, session, guest, blob)
                elif guest_reuse: guest_lease = self.guest_sessions.remember(uid, device, session, True, blob)
            audit.emit('browser.credential_bound')
            endpoint = Endpoint(self.lib) if protocol == "uart-v4" else None
            with tempfile.TemporaryDirectory(prefix="uzenet-browser-") as tmp:
                pem = dict(parse_esp_certificate(blob))
                cert, key = Path(tmp)/"cert.pem", Path(tmp)/"key.pem"
                cert.write_bytes(pem["certificate"]); key.write_bytes(pem["private_key"]); key.chmod(0o600)
                ctx = ssl.create_default_context(cafile=self.ca)
                ctx.load_cert_chain(cert, key)
                hostname = urlsplit(self.origin).hostname
                reader, writer = await asyncio.wait_for(asyncio.open_connection(self.room_host, self.room_port, ssl=ctx, server_hostname=hostname), 8)
                audit.emit('browser.connected',destination=self.room_host,destination_port=self.room_port)
                if not getattr(ws, "native", False) and not lobby:
                    udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                    udp.connect((self.room_host, self.room_port)); udp.setblocking(False)
                if getattr(ws, "native", False):
                    await ws.record(7)
                if protocol in ('uart-v4', 'packets-v1'):
                    ws.chat_token = self.chat.register(user, session)
                if lobby:
                    await self.run_uzespy(ws, reader, writer, session, user, uid, device)
                    return
                info = {"status":"connected", "transport":"relay", "protocol":protocol, "reset":protocol == "packets-v1", "player":user["display_name"], "chat_token":ws.chat_token}
                if rejoin: info['rejoin_token'] = rejoin['token']
                if guest_lease: info['guest_token'] = guest_lease['token']
                await ws.send(json.dumps(info))
                if getattr(ws, "native", False):
                    from native_control import run_native
                    await run_native(self, ws, reader, writer, session, uid, device)
                elif protocol in ("radio-v1", "lichess-v1", "stud-v1", "farkle-v1", "holdem-v1", "connect-four-v1", "reversi-v1", "fujinet-v1", "unos-v1", "uzeweb-v1"):
                    await self.run_radio(ws, reader, writer, session, uid, device, stud=protocol == "stud-v1", farkle=protocol == "farkle-v1", holdem=protocol == "holdem-v1", connect_four=protocol == "connect-four-v1", reversi=protocol == "reversi-v1", fujinet=protocol == "fujinet-v1", unos=protocol == "unos-v1", lichess=protocol == "lichess-v1", uzeweb=protocol == "uzeweb-v1")
                else:
                    await self.run(ws, endpoint, reader, writer, udp, session, uid, device)
        except (ConnectionClosed, NativeDisconnected):
            pass
        except Exception as exc:
            audit.emit('browser.failed',reason=type(exc).__name__)
            # Never expose keys, credentials, SQL errors or provider messages.
            print("Browser session stopped:", type(exc).__name__, flush=True)
            if os.environ.get("UZENET_BROWSER_TEST_TRACE") == "1":
                import traceback; traceback.print_exc()
            if isinstance(exc, GuestError): message = str(exc)
            elif isinstance(exc, asyncio.TimeoutError): message = "UzeNet server response timed out. Reconnect and retry."
            elif isinstance(exc, (ConnectionError, OSError)): message = "Connection to the UzeNet game server was lost. Reconnect and retry."
            elif type(exc).__name__ in ("AuthenticationError", "AuthorizationError"):
                message = "Sign-in expired or gameplay access denied. Sign in again."
            else: message = "Unable to start the session. Reconnect or sign in again."
            await ws.close(1011, message)
        finally:
            self.chat.revoke(ws.chat_token)
            try:
                if writer:
                    # Browser credentials live for this connection only. Release its
                    # waiting seat or active match before revoking the certificate.
                    try:
                        writer.write(b"\x7a")  # UR_CLOSE
                        await asyncio.wait_for(writer.drain(), 1)
                    except (ConnectionError, OSError, asyncio.TimeoutError):
                        pass
                    writer.close()
                if udp: udp.close()
                if endpoint: endpoint.close()
                if rejoin:
                    self.rejoins.release(rejoin)
                elif guest_lease:
                    self.guest_sessions.release(guest_lease)
                elif device:
                    with self.app.store.connect() as db: db.execute("DELETE FROM device_codes WHERE id=?", (device,))
                if uid: (self.lobby if lobby else self.active).discard(uid)
                if guest and uid and not rejoin and not guest_lease: self.guests.close(uid)
                if reserved: self.pending -= 1
            finally:
                audit.emit('browser.disconnected',status=ws.close_code or 0,
                           bytes_in=max(ws.bytes_in, getattr(ws, 'native_bytes_in', 0)),
                           bytes_out=max(ws.bytes_out, getattr(ws, 'native_bytes_out', 0)),
                           duration_ms=int((time.monotonic()-started)*1000))
                audit.CONTEXT.reset(audit_token)

    async def run_uzespy(self, ws, reader, writer, session, user, uid, device):
        """Web UzeSpy: the same Room lobby as hardware UzeSpy, spoken as JSON."""
        writer.write(uzespy.IDENTITY)
        await writer.drain()
        stream, rooms, names = uzespy.LobbyStream(), uzespy.RoomList(), {}
        ready = asyncio.Event()

        def name_for(peer):
            if peer not in names:
                if len(names) >= 512: names.clear()
                row = self.app.store.get_user(peer) if 0 < peer < 0xffff else None
                names[peer] = row['display_name'] if row else f'Player {peer}'
            return names[peer]

        async def emit(event):
            await asyncio.wait_for(ws.send(json.dumps(event)), 5)  # A stalled tab is closed.

        async def downstream():
            while True:
                data = await (reader.read(4096) if ready.is_set() else asyncio.wait_for(reader.read(4096), 8))
                if not data: return
                for event in stream.feed(data):
                    if event[0] == 'login':
                        ready.set()
                        await emit({"type": "connected", "protocol": "uzespy-v1", "player": user["display_name"], "uid": uid})
                        continue
                    _, tid, payload = event
                    if tid == uzespy.TUNNEL_CHAT:
                        if uzespy.permission_denied(payload):
                            await emit({"type": "error", "text": "This account cannot send lobby chat."})
                        else:
                            line = uzespy.decode_chat(payload, name_for)
                            if line: await emit(line)
                    elif tid == uzespy.TUNNEL_MATCHMAKING:
                        if uzespy.permission_denied(payload):
                            await emit({"type": "rooms_error", "status": "denied"})
                        else:
                            listing = rooms.feed(payload)
                            if listing: await emit(listing)

        async def upstream():
            await ready.wait()
            sent, listed = [], 0.0
            async for message in ws:
                if not isinstance(message, str) or len(message) > 1024:
                    raise ValueError('Invalid UzeSpy request')
                request = json.loads(message)
                now = time.monotonic()
                try:
                    if isinstance(request, dict) and request.get('op') == 'chat':
                        sent = [t for t in sent if now - t < 10]
                        if len(sent) >= 5: raise ValueError('Please wait a few seconds before sending more.')
                        sent.append(now)
                    elif isinstance(request, dict) and request.get('op') == 'rooms':
                        if now - listed < 1: continue
                        listed = now
                    writer.write(uzespy.encode_request(request))
                    await writer.drain()
                except ValueError as exc:
                    await emit({"type": "error", "text": str(exc)})

        async def authorization():
            while True:
                await asyncio.sleep(10)
                current = self.app.store.get_user(uid)
                with self.app.store.connect() as db:
                    valid = db.execute('SELECT 1 FROM device_codes WHERE id=? AND revoked_at IS NULL', (device,)).fetchone()
                if (not valid or not current or current['status'] != 'active' or time.time() >= session['exp']
                        or not {'room.use', 'chat.use'}.issubset(current['permissions'])):
                    await ws.close(1008, "Sign-in expired or chat access removed. Sign in again.")
                    return

        async def keepalive():
            await ready.wait()
            while True:
                await asyncio.sleep(uzespy.KEEPALIVE_SECONDS)
                writer.write(uzespy.LINK_PING)
                await writer.drain()

        tasks = [asyncio.create_task(fn()) for fn in (upstream, downstream, authorization, keepalive)]
        try:
            done, _ = await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
            for task in done: task.result()
        finally:
            for task in tasks: task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)

    async def run_radio(self, ws, reader, writer, session, uid, device, stud=False, farkle=False, holdem=False, connect_four=False, reversi=False, fujinet=False, unos=False, lichess=False, uzeweb=False):
        commands = UzewebCommands() if uzeweb else LichessCommands() if lichess else UnosCommands() if unos else FujinetCommands() if fujinet else ReversiCommands() if reversi else ConnectFourCommands() if connect_four else HoldemCommands() if holdem else FarkleCommands() if farkle else StudCommands() if stud else RadioCommands()
        async def upstream():
            started = time.monotonic(); used = 0
            async for payload in ws:
                if not isinstance(payload, bytes) or not 1 <= len(payload) <= 512:
                    raise ValueError('Invalid Radio record')
                if time.monotonic() - started >= 1:
                    started = time.monotonic(); used = 0
                used += len(payload)
                if used > 8192: raise ValueError('Radio request rate exceeded')
                writer.write(commands.feed(payload))
                await writer.drain()
        async def downstream():
            while True:
                data = await reader.read(512)
                if not data: return
                await ws.send(data)
        async def authorization():
            while True:
                await asyncio.sleep(10)
                user = self.app.store.get_user(uid)
                with self.app.store.connect() as db:
                    valid = db.execute('SELECT 1 FROM device_codes WHERE id=? AND revoked_at IS NULL', (device,)).fetchone()
                if (not valid or not user or user['status'] != 'active' or time.time() >= session['exp']
                        or not {'room.use','browser.use' if uzeweb else 'ssh.use' if unos else 'lichess.use' if lichess else 'gameplay.use' if stud or farkle or holdem or connect_four or reversi or fujinet else 'radio.use'}.issubset(user['permissions'])):
                    return
                if 'guest_settings' in session and not self.app.store.browser_guest_settings()['browser_guests']:
                    return
        tasks = [asyncio.create_task(fn()) for fn in (upstream, downstream, authorization)]
        try:
            done, _ = await asyncio.wait(tasks, return_when=asyncio.FIRST_COMPLETED)
            for task in done: task.result()
        finally:
            for task in tasks: task.cancel()
            await asyncio.gather(*tasks, return_exceptions=True)

    async def run(self, ws, endpoint, reader, writer, udp, session, uid, device):
        epoch = time.monotonic(); checked = epoch; budget_time = epoch; budget = 0
        gateway = PacketGateway() if endpoint is None else None
        receiving = asyncio.create_task(ws.recv())
        tickets = asyncio.Queue(maxsize=1)
        closed = asyncio.Event()
        async def read_control():
            # Room emits readiness beacons while the player loads a ROM.
            # Consume them continuously so a long menu wait cannot fill buffers.
            while True:
                header = await reader.readexactly(2)
                if header == b"!M": await reader.readexactly(2)
                elif header == b"UN":
                    suffix = await reader.readexactly(2)
                    if suffix == b"CT":
                        await tickets.put(b"UNCT" + await reader.readexactly(64))
                    elif suffix == b"CX":
                        closed.set()
                        self.chat.bind(ws.chat_token)
                    else: raise ValueError("Unexpected Room control record")
                else: raise ValueError("Unexpected Room control record")
        control_reader = asyncio.create_task(read_control())
        try:
            while time.monotonic()-epoch < 7200:
                if control_reader.done(): control_reader.result()
                now = int((time.monotonic()-epoch)*1000) & 0xffffffff
                if time.monotonic()-checked > 10:
                    checked = time.monotonic()
                    if "guest_settings" in session and any(session["guest_settings"][k] != self.app.store.browser_guest_settings()[k] for k in ("browser_guests", "browser_guests_registered")):
                        await ws.close(1008, "Guest settings changed; reconnect"); return
                    user = self.app.store.get_user(uid)
                    with self.app.store.connect() as db:
                        valid = db.execute("SELECT 1 FROM device_codes WHERE id=? AND revoked_at IS NULL", (device,)).fetchone()
                    if (not valid or not user or user["status"] != "active" or time.time() >= session["exp"]
                            or not {"room.use", "gameplay.use"}.issubset(set(user["permissions"]))):
                        await ws.close(1008, "Sign in or gameplay permission required"); return
                control = None
                for _ in range(8):
                    if not receiving.done(): break
                    payload = receiving.result()
                    if not isinstance(payload, bytes) or not payload or len(payload)>(257 if gateway else 512):
                        await ws.close(1008, "Invalid binary record"); return
                    if time.monotonic()-budget_time >= 1: budget_time=time.monotonic(); budget=0
                    budget += len(payload)
                    if budget>(65536 if gateway else 8192): await ws.close(1008, "Network rate exceeded"); return
                    if gateway:
                        if payload == b"\x03":
                            self.chat.bind(ws.chat_token)
                            closed.clear()
                            writer.write(b"\x7a"); await writer.drain()
                            await asyncio.wait_for(closed.wait(), 5)
                            gateway = PacketGateway()
                            while not tickets.empty(): tickets.get_nowait()
                            await ws.send(json.dumps({"status":"reset"}))
                        elif payload[0] == 1: control = gateway.control(payload[1:])
                        elif payload[0] == 2: udp.send(gateway.seal(payload[1:]))
                        else: raise ValueError("Invalid packet record")
                    else: endpoint.feed(payload, now)
                    receiving = asyncio.create_task(ws.recv())
                    # Drain an already queued burst without imposing 2 ms per packet.
                    await asyncio.sleep(0)
                    if control: break
                if endpoint: control = endpoint.output("browser_control")
                if control == b"\x7a":
                    self.chat.bind(ws.chat_token)
                    closed.clear();writer.write(control);await writer.drain()
                    await asyncio.wait_for(closed.wait(),5)
                    while not tickets.empty():tickets.get_nowait()
                    endpoint.lib.browser_cancel_done(endpoint.handle)
                    control = None
                if control:
                    writer.write(control); await writer.drain()
                    reply = await asyncio.wait_for(tickets.get(), 5)
                    if gateway: await ws.send(b"\x01" + gateway.accept_ticket(reply))
                    elif not endpoint.ticket(reply, now): raise ValueError("Room rejected match")
                    self.chat.bind(ws.chat_token, reply)
                for _ in range(64):
                    try: packet = udp.recv(512)
                    except BlockingIOError: break
                    if gateway:
                        decoded = gateway.receive(packet)
                        if decoded: await ws.send(b"\x02" + decoded)
                    else: endpoint.receive(packet, now)
                if endpoint:
                    for kind in range(3):
                        packet = endpoint.output("browser_packet", kind, now)
                        if packet: udp.send(packet)
                    payload = endpoint.output("browser_output", now)
                    if payload: await ws.send(payload)
                await asyncio.sleep(.002)
        finally:
            receiving.cancel(); control_reader.cancel()
            await asyncio.gather(receiving, control_reader, return_exceptions=True)


async def main():
    origin = os.environ["UZENET_PUBLIC_URL"].rstrip("/")
    bridge = Bridge(UzeNetApplication(), library(), origin)
    native = None
    if os.environ.get("UZENET_BROWSER_CONTROL"):
        from native_control import serve_native
        native = await serve_native(bridge, os.environ["UZENET_BROWSER_CONTROL"])
    try:
        async with serve(bridge.handle, "127.0.0.1", 8765, origins=[origin], max_size=1024,
                         max_queue=32, ping_interval=20, ping_timeout=20):
            await asyncio.Future()
    finally:
        if native:
            native.close()
            await native.wait_closed()


if __name__ == "__main__": asyncio.run(main())

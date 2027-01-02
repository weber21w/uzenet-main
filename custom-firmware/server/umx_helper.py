#!/usr/bin/env python3
"""Minimal server-side UMX1 reliable multiplexed UDP helper.

Allows ESP8266 clients to close mbedTLS after initial login (~24-32 KiB heap
reclaimed) while keeping up to 16 concurrent authenticated streams over 1 UDP
socket:
  - UMX_SVC_RPC   (0x04): echo / "PING" -> "PONG" RPC service
  - UMX_SVC_SWAP  (0x03): remote virtual-disk / swap page store (R/W 128B pages)
  - UMX_SVC_TCP   (0x01): real outbound non-blocking TCP relay (target="host:port")
  - UMX_SVC_AUDIO (0x05): unreliable audio sink/echo test
"""
import argparse
import hashlib
import hmac
import select
import socket
import struct
import time

HDR_FMT = "<4sIII BBBB H"
HDR_SIZE = 22
TAG_SIZE = 16
MAX_PAYLOAD = 256
INIT_CREDITS = 4

UMX_HELLO = 0x01
UMX_OPEN = 0x02
UMX_DATA = 0x03
UMX_ACK = 0x04
UMX_CLOSE = 0x05
UMX_RST = 0x06
UMX_PING = 0x07
UMX_HELLO_OK = 0x81
UMX_OPEN_OK = 0x82
UMX_PONG = 0x87

UMX_FLAG_UNRELIABLE = 1 << 0
UMX_FLAG_ACK_REQ = 1 << 1

UMX_SVC_TCP = 0x01
UMX_SVC_HTTP = 0x02
UMX_SVC_SWAP = 0x03
UMX_SVC_RPC = 0x04
UMX_SVC_AUDIO = 0x05

UMX_ERR_REFUSED = 1


def ur_mac(key: bytes, domain: int, body: bytes) -> bytes:
    return hmac.new(key, bytes([domain]) + body, hashlib.sha256).digest()[:16]


class UmxSession:
    def __init__(self, session_id: int, key: bytes):
        self.session_id = session_id
        self.key = key
        self.addr = None
        self.tx_seq = 0
        self.rx_contig = 0
        self.replay_high = 0
        self.replay_bits = 0
        self.streams = {}  # stream_id -> dict(svc, sock, buf)
        self.swap_pages = {}  # page_id -> bytes

    def _replay_ok(self, seq: int) -> bool:
        if seq == 0:
            return False
        if seq > self.replay_high:
            diff = seq - self.replay_high
            self.replay_bits = ((self.replay_bits << diff) | 1) & ((1 << 64) - 1) if diff < 64 else 1
            self.replay_high = seq
            return True
        diff = self.replay_high - seq
        if diff >= 64:
            return False
        mask = 1 << diff
        if self.replay_bits & mask:
            return False
        self.replay_bits |= mask
        return True

    def seal(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b"") -> bytes:
        self.tx_seq += 1
        hdr = struct.pack(
            HDR_FMT, b"UMX1", self.session_id, self.tx_seq, self.rx_contig,
            ptype, stream_id, flags, ext, len(payload),
        )
        body = hdr + payload
        return body + ur_mac(self.key, 1, body)

    def send(self, sock: socket.socket, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b""):
        if self.addr is None:
            return
        sock.sendto(self.seal(ptype, stream_id, flags, ext, payload), self.addr)

    def handle_packet(self, sock: socket.socket, data: bytes, addr):
        if len(data) < HDR_SIZE + TAG_SIZE or data[:4] != b"UMX1":
            return False
        _, sid, pkt_seq, _ack_seq, ptype, stream_id, flags, ext, plen = struct.unpack(HDR_FMT, data[:HDR_SIZE])
        if sid != self.session_id or plen > MAX_PAYLOAD or HDR_SIZE + plen + TAG_SIZE != len(data):
            return False
        body = data[:HDR_SIZE + plen]
        tag = data[HDR_SIZE + plen:]
        if not hmac.compare_digest(ur_mac(self.key, 0, body), tag):
            return False
        self.addr = addr
        if not self._replay_ok(pkt_seq):
            if (flags & UMX_FLAG_ACK_REQ) or not (flags & UMX_FLAG_UNRELIABLE):
                self.send(sock, UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 0)
            return True
        # Advance cumulative contiguous ACK strictly through the received replay
        # bitmap so missing reliable packets are never silently retired early.
        while self.replay_high > self.rx_contig:
            nxt = self.rx_contig + 1
            diff = self.replay_high - nxt
            if diff < 64 and (self.replay_bits & (1 << diff)):
                self.rx_contig = nxt
            else:
                break
        payload = data[HDR_SIZE:HDR_SIZE + plen]

        if ptype == UMX_HELLO:
            self.send(sock, UMX_HELLO_OK, 0, UMX_FLAG_UNRELIABLE, 0)
        elif ptype == UMX_PING:
            self.send(sock, UMX_PONG, 0, UMX_FLAG_UNRELIABLE, 0, payload)
        elif ptype == UMX_OPEN and plen >= 1:
            svc = payload[0]
            target = payload[1:].decode("ascii", "ignore")
            tcp_sock = None
            if svc == UMX_SVC_TCP:
                try:
                    host, port_s = target.rsplit(":", 1)
                    tcp_sock = socket.create_connection((host, int(port_s)), timeout=1.0)
                    tcp_sock.setblocking(False)
                except OSError:
                    self.send(sock, UMX_RST, stream_id, UMX_FLAG_UNRELIABLE, UMX_ERR_REFUSED)
                    return True
            self.streams[stream_id] = {"svc": svc, "sock": tcp_sock}
            self.send(sock, UMX_OPEN_OK, stream_id, UMX_FLAG_UNRELIABLE, INIT_CREDITS)
        elif ptype == UMX_DATA:
            st = self.streams.get(stream_id)
            if not st:
                self.send(sock, UMX_RST, stream_id, UMX_FLAG_UNRELIABLE, UMX_ERR_REFUSED)
                return True
            if flags & UMX_FLAG_ACK_REQ:
                self.send(sock, UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 1)
            svc = st["svc"]
            if svc == UMX_SVC_RPC:
                reply = b"PONG" if payload == b"PING" else (b"ECHO:" + payload)[:MAX_PAYLOAD]
                self.send(sock, UMX_DATA, stream_id, UMX_FLAG_UNRELIABLE, 0, reply)
            elif svc == UMX_SVC_SWAP and plen >= 3:
                # Minimal remote page store: ['W', pg_hi, pg_lo, data...] / ['R', pg_hi, pg_lo]
                op = payload[0]
                pg = (payload[1] << 8) | payload[2]
                if op == ord("W"):
                    self.swap_pages[pg] = payload[3:]
                    self.send(sock, UMX_DATA, stream_id, UMX_FLAG_UNRELIABLE, 0, b"OK")
                elif op == ord("R"):
                    blob = self.swap_pages.get(pg, b"")[:MAX_PAYLOAD]
                    self.send(sock, UMX_DATA, stream_id, UMX_FLAG_UNRELIABLE, 0, blob)
            elif svc == UMX_SVC_TCP and st["sock"] is not None:
                try:
                    st["sock"].sendall(payload)
                except OSError:
                    self._close_stream(stream_id)
                    self.send(sock, UMX_RST, stream_id, UMX_FLAG_UNRELIABLE, UMX_ERR_REFUSED)
            elif svc == UMX_SVC_AUDIO:
                pass  # sink (or pipe to audio encoder)
        elif ptype in (UMX_CLOSE, UMX_RST):
            self._close_stream(stream_id)
            if ptype == UMX_CLOSE:
                self.send(sock, UMX_ACK, stream_id, UMX_FLAG_UNRELIABLE, 0)
        return True

    def _close_stream(self, stream_id: int):
        st = self.streams.pop(stream_id, None)
        if st and st.get("sock") is not None:
            try:
                st["sock"].close()
            except OSError:
                pass

    def poll_tcp(self, udp_sock: socket.socket):
        for sid, st in list(self.streams.items()):
            ts = st.get("sock")
            if ts is None:
                continue
            try:
                chunk = ts.recv(MAX_PAYLOAD)
                if chunk:
                    self.send(udp_sock, UMX_DATA, sid, UMX_FLAG_UNRELIABLE, 0, chunk)
                else:
                    self._close_stream(sid)
                    self.send(udp_sock, UMX_CLOSE, sid, UMX_FLAG_ACK_REQ, 0)
            except BlockingIOError:
                pass
            except OSError:
                self._close_stream(sid)
                self.send(udp_sock, UMX_RST, sid, UMX_FLAG_UNRELIABLE, UMX_ERR_REFUSED)


def run_server(host: str, port: int, session_id: int, key: bytes):
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    sock.bind((host, port))
    sock.setblocking(False)
    sess = UmxSession(session_id, key)
    print(f"UMX1 helper listening on {host}:{port} sid={session_id:08X}", flush=True)
    while True:
        rlist = [sock] + [st["sock"] for st in sess.streams.values() if st.get("sock")]
        ready, _, _ = select.select(rlist, [], [], 0.05)
        if sock in ready:
            while True:
                try:
                    data, addr = sock.recvfrom(2048)
                except BlockingIOError:
                    break
                sess.handle_packet(sock, data, addr)
        sess.poll_tcp(sock)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=43820)
    ap.add_argument("--sid", default="CAFEBABE")
    ap.add_argument("--key", default="404142434445464748494a4b4c4d4e4f505152535455565758595a5b5c5d5e5f")
    args = ap.parse_args()
    run_server(args.host, args.port, int(args.sid, 16), bytes.fromhex(args.key))


if __name__ == "__main__":
    main()

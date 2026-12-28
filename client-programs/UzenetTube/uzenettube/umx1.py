"""Native UMX1 (UzeNet Multiplexed Reliable UDP Tunnel) wire codec.

100% wire-compatible with cuzebox-ex / third_party/uzenet/src/un_mux_core.c
and un_relay.c (HMAC-SHA256 truncated to 16 bytes, domain 0=C->S, 1=S->C).
"""

from __future__ import annotations

import hashlib
import hmac
import struct
from dataclasses import dataclass

UMX_MAGIC = b"UMX1"
UMX_HDR_FMT = "<4sIIIBBBBH"
UMX_HDR_SIZE = struct.calcsize(UMX_HDR_FMT)  # 22 B
UMX_TAG_SIZE = 16
UMX_OVERHEAD = UMX_HDR_SIZE + UMX_TAG_SIZE   # 38 B
UMX_MAX_PAYLOAD = 256
UMX_INIT_CREDITS = 4

# Packet types (matches un_mux_core.h)
UMX_HELLO    = 0x01
UMX_OPEN     = 0x02
UMX_DATA     = 0x03
UMX_ACK      = 0x04
UMX_CLOSE    = 0x05
UMX_RST      = 0x06
UMX_PING     = 0x07
UMX_HELLO_OK = 0x81
UMX_OPEN_OK  = 0x82
UMX_PONG     = 0x87

# Packet flags
UMX_FLAG_UNRELIABLE = 1 << 0
UMX_FLAG_ACK_REQ    = 1 << 1
UMX_FLAG_FIN        = 1 << 2

# Service types
UMX_SVC_TCP   = 0x01
UMX_SVC_HTTP  = 0x02
UMX_SVC_SWAP  = 0x03
UMX_SVC_RPC   = 0x04
UMX_SVC_AUDIO = 0x05

# UzenetTube credit-pull opcode on Stream 0 (client -> server: [0x20, chunk_count])
UMX_CTRL_CREDIT = 0x20


def ur_mac(key: bytes, domain: int, body: bytes) -> bytes:
    """Exact match to cu_esp_uzenet_net.inc ur_mac(): HMAC-SHA256(key, domain||body)[:16]."""
    assert len(key) == 32
    return hmac.new(key, bytes([domain & 0xFF]) + body, hashlib.sha256).digest()[:16]


@dataclass
class UmxPacket:
    session_id: int
    pkt_seq: int
    ack_seq: int
    pkt_type: int
    stream_id: int
    flags: int
    ext: int
    payload: bytes


class UmxPeer:
    """Server-side (is_server=True) or client-side UMX1 session state."""

    def __init__(self, session_id: int, key: bytes, is_server: bool = True) -> None:
        assert len(key) == 32
        self.session_id = session_id & 0xFFFFFFFF
        self.key = key
        self.tx_domain = 1 if is_server else 0
        self.rx_domain = 0 if is_server else 1
        self.tx_seq = 0
        self.rx_contig = 0
        self.replay_high = 0
        self.replay_bits = 0
        self.connected = False

    def seal(
        self,
        pkt_type: int,
        stream_id: int,
        flags: int,
        ext: int,
        payload: bytes = b"",
    ) -> bytes:
        if len(payload) > UMX_MAX_PAYLOAD:
            raise ValueError(f"UMX1 payload {len(payload)} > {UMX_MAX_PAYLOAD}")
        self.tx_seq = (self.tx_seq + 1) & 0xFFFFFFFF
        if self.tx_seq == 0:
            self.tx_seq = 1
        hdr = struct.pack(
            UMX_HDR_FMT,
            UMX_MAGIC,
            self.session_id,
            self.tx_seq,
            self.rx_contig,
            pkt_type,
            stream_id,
            flags,
            ext,
            len(payload),
        )
        body = hdr + payload
        tag = ur_mac(self.key, self.tx_domain, body)
        return body + tag

    def _check_replay(self, seq: int) -> bool:
        if seq == 0:
            return False
        if seq > self.replay_high:
            delta = seq - self.replay_high
            self.replay_bits = 1 if delta >= 64 else (((self.replay_bits << delta) | 1) & ((1 << 64) - 1))
            self.replay_high = seq
            return True
        delta = self.replay_high - seq
        if delta >= 64 or (self.replay_bits & (1 << delta)):
            return False
        self.replay_bits |= (1 << delta)
        return True

    def open_wire(self, wire: bytes) -> UmxPacket | None:
        if len(wire) < UMX_OVERHEAD or len(wire) > UMX_OVERHEAD + UMX_MAX_PAYLOAD:
            return None
        magic, sid, seq, ack, ptype, stid, flags, ext, plen = struct.unpack_from(UMX_HDR_FMT, wire, 0)
        if magic != UMX_MAGIC or sid != self.session_id:
            return None
        if UMX_OVERHEAD + plen != len(wire):
            return None

        expected = ur_mac(self.key, self.rx_domain, wire[: UMX_HDR_SIZE + plen])
        if not hmac.compare_digest(expected, wire[UMX_HDR_SIZE + plen :]):
            return None

        # An authenticated UMX_HELLO starts a fresh session epoch (e.g. Uzebox reboot/reconnect).
        if ptype == UMX_HELLO:
            self.tx_seq = 0
            self.rx_contig = 0
            self.replay_high = 0
            self.replay_bits = 0

        if not self._check_replay(seq):
            return None

        if not (flags & UMX_FLAG_UNRELIABLE):
            if seq == self.rx_contig + 1 or seq > self.rx_contig:
                self.rx_contig = seq

        return UmxPacket(
            session_id=sid,
            pkt_seq=seq,
            ack_seq=ack,
            pkt_type=ptype,
            stream_id=stid,
            flags=flags,
            ext=ext,
            payload=wire[UMX_HDR_SIZE : UMX_HDR_SIZE + plen],
        )

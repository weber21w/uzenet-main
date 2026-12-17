#!/usr/bin/env python3
"""Oregon Trail presence/phrase sidecar for Uzenet Room's authenticated service bus.

No credentials, Internet listener, matchmaking room or game clock is owned here.
Room supplies the authenticated UID in its five-byte service header. Run this on
that trusted host; it connects to Room's existing local sidecar socket.
"""
import argparse
from dataclasses import dataclass
import logging
import socket
import struct
import time
from oregon_trades import TradeStore, TERMS

TAG = b'OT\x01'
TUNNEL = 2
HEADER = struct.Struct('!HBH')
PRESENCE = struct.Struct('<BBBHHB10s')
TTL = 15
MAX_PLAYERS = 128


@dataclass(frozen=True)
class Traveler:
    route: int
    landmark: int
    next_landmark: int
    miles: int
    remaining: int
    phase: int
    name: bytes
    seen: float


def nearby(a, b):
    if a.phase != 0 or b.phase != 0:
        return False
    if a.remaining == b.remaining == 0:
        return a.landmark == b.landmark
    return (a.remaining > 0 and b.remaining > 0 and a.route == b.route != 255
            and a.landmark == b.landmark and a.next_landmark == b.next_landmark
            and abs(a.remaining-b.remaining) <= 10)


class OregonService:
    def __init__(self, clock=time.monotonic, trades=None):
        self.trades = trades
        self.clock = clock
        self.players = {}
        self.chat_at = {}

    def expire(self):
        now = self.clock()
        for uid in list(self.players):
            if now-self.players[uid].seen >= TTL:
                del self.players[uid]
                self.chat_at.pop(uid, None)

    def handle(self, uid, tid, packet):
        self.expire()
        if not 0 < uid < 65535 or tid != TUNNEL:
            return []
        if packet.startswith(b'OT\x02') and self.trades:
            return self.trade(uid,packet[3:])
        if not packet.startswith(TAG):
            return []
        p = packet[len(TAG):]
        if p == b'\0':
            return [(uid, TAG+b'\x80')]
        if len(p) == 19 and p[0] == 1:
            route, landmark, dest, miles, remaining, phase, name = PRESENCE.unpack(p[1:])
            if (route not in range(19) and route != 255) or landmark > 17 or dest > 17:
                return []
            # Reject impossible positions and control characters before publishing.
            if miles > 4096 or remaining > 250 or phase not in (0, 1) or not name[0] or name[-1]:
                return []
            if any(c < 32 or c > 126 for c in name.split(b'\0', 1)[0]):
                return []
            name = name.split(b'\0', 1)[0].ljust(10, b'\0')
            if uid not in self.players and len(self.players) >= MAX_PLAYERS:
                return []
            a = Traveler(route, landmark, dest, miles, remaining, phase, name, self.clock())
            self.players[uid] = a
            peers = [(abs(a.remaining-b.remaining), other) for other, b in self.players.items()
                     if other != uid and nearby(a, b)]
            peer = min(peers)[1] if peers else 0
            return [(uid, TAG+b'\x81'+struct.pack('<H', peer)
                     +(self.players[peer].name if peer else bytes(10)))]
        if len(p) == 4 and p[0] == 2 and p[3] < 4:
            peer = int.from_bytes(p[1:3], 'little')
            a, b = self.players.get(uid), self.players.get(peer)
            if (uid == peer or not a or not b or not nearby(a, b)
                    or self.clock()-self.chat_at.get(uid, -1e9) < 1):
                return []
            self.chat_at[uid] = self.clock()
            return [(peer, TAG+b'\x82'+struct.pack('<H', uid)+p[3:4])]
        # No inventory-changing messages are accepted by this protocol version.
        return []

    def trade(self, uid, p):
        def live(a,b):
            return a in self.players and b in self.players and nearby(self.players[a],self.players[b])
        self.trades.expire(live)
        if not p:return []
        op=p[0];r=None
        if op==3 and len(p)==9:
            peer=int.from_bytes(p[1:3],'little')
            if not live(uid,peer):return []
            tid=self.trades.propose(uid,peer,p[3:])
            if tid:r=self.trades.get(uid,tid)
        elif op in (4,5,6,7) and len(p)==(11 if op==4 else 5):
            tid=int.from_bytes(p[1:5],'little')
            if op==4:r=self.trades.confirm(uid,tid,p[5:])
            elif op==5:r=self.trades.get(uid,tid)
            elif op==6:r=self.trades.cancel(uid,tid)
            else:r=self.trades.acknowledge(uid,tid)
        elif op==8 and len(p)==1:
            current=self.trades.busy(uid)
            if current:r=self.trades.get(uid,current[0])
        if not r:return []
        recipients=(uid,) if op in (5,7,8) else (r['a'],r['b'])
        return [(target,b'OT\x02\x83'+self.trades.view(target,r)) for target in recipients]


def exact(sock, size):
    result = bytearray()
    while len(result) < size:
        part = sock.recv(size-len(result))
        if not part:
            raise EOFError
        result.extend(part)
    return bytes(result)


def serve(sock, service):
    while True:
        uid, tid, size = HEADER.unpack(exact(sock, HEADER.size))
        if size > 255:
            raise ValueError('Oversized Room service frame')
        for target, packet in service.handle(uid, tid, exact(sock, size)):
            sock.sendall(HEADER.pack(target, TUNNEL, len(packet))+packet)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--room-socket', default='/run/uzenet/room.sock')
    parser.add_argument('--room-port', type=int, help='Use the test Room TCP service bus on localhost')
    parser.add_argument('--trade-db', help='Persistent SQLite decision journal for protocol-2 trading')
    a = parser.parse_args()
    trades=TradeStore(a.trade_db) if a.trade_db else None
    service=OregonService(trades=trades)
    while True:
        try:
            with socket.socket(socket.AF_INET if a.room_port else socket.AF_UNIX) as sock:
                sock.connect(('127.0.0.1', a.room_port) if a.room_port else a.room_socket)
                serve(sock, service)
        except (OSError, EOFError, ValueError) as error:
            logging.warning('Room connection ended: %s', type(error).__name__)
            time.sleep(2)


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""Moderate the emulator lobby chat of a uzenet-relay, and see how matches connect.

    uzenet-relay-admin list                 newest messages, with ids and senders
    uzenet-relay-admin hide ID              stop showing message ID
    uzenet-relay-admin block ID [MINUTES]   refuse posts from ID's sender (default 60
                                            minutes) and hide everything they said
    uzenet-relay-admin unblock              lift every block
    uzenet-relay-admin stats                how matches connected (direct or
                                            relayed) today, in 7 and in 30 days

The relay must run with --admin-token-file; this reads the same file (default
/etc/uzenet-relay/admin-token, so run it with sudo on the server). Players
who already have a hidden message on screen keep seeing it until they reload.
Standard library only.
"""
import argparse
import socket
import struct
import sys

MAGIC = 0x555A524C
CHAT_ADMIN_REQ, CHAT_ADMIN, ERROR = 0x19, 0x3A, 0x3F
OPS = {"list": 1, "hide": 2, "block": 3, "unblock": 4, "stats": 5}


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument("op", choices=sorted(OPS))
    ap.add_argument("id", nargs="?", type=int, default=0)
    ap.add_argument("minutes", nargs="?", type=int, default=0)
    ap.add_argument("--relay", default="127.0.0.1:43810", help="HOST:PORT (default %(default)s)")
    ap.add_argument("--token-file", default="/etc/uzenet-relay/admin-token")
    a = ap.parse_args()
    if a.op in ("hide", "block") and not a.id:
        ap.error(a.op + " needs a message id (see list)")
    try:
        token = open(a.token_file).read().strip().encode()
    except OSError as e:
        sys.exit("cannot read the admin token: %s" % e)
    host, _, port = a.relay.rpartition(":")
    payload = struct.pack("!64sB3xII", token, OPS[a.op], a.id, a.minutes)
    pkt = struct.pack("!IBBBBIIIHH", MAGIC, 1, CHAT_ADMIN_REQ, 0, 24, 0, 0, 0, len(payload), 0) + payload
    s = socket.socket(socket.AF_INET6 if ":" in host else socket.AF_INET, socket.SOCK_DGRAM)
    s.settimeout(3)
    s.sendto(pkt, (host, int(port)))
    try:
        data = s.recv(2048)
    except socket.timeout:
        sys.exit("no answer from the relay at " + a.relay)
    ptype, plen = data[5], struct.unpack_from("!H", data, 20)[0]
    body = data[24:24 + plen]
    if ptype == ERROR:
        if len(body) >= 2 and struct.unpack_from("!H", body)[0] == 2:
            sys.exit("this relay has no chat moderation (too old)")
        sys.exit("refused: wrong token, or the relay runs without --admin-token-file")
    if ptype != CHAT_ADMIN:
        sys.exit("unexpected answer (type 0x%02x); is the relay up to date?" % ptype)
    sys.stdout.write(body.decode("latin-1"))


if __name__ == "__main__":
    main()

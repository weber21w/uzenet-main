"""Short, stable FujiNet names; account overrides come from the identity daemon."""
import re
import socket


def default_name(uid, seat, width=8):
    if not 0 <= uid <= 65535 or not 0 <= seat <= 3 or width < 8:
        raise ValueError('Invalid player identity or name width')
    value = uid * 4 + seat
    suffix = ''
    while value:
        value, digit = divmod(value, 36)
        suffix = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ'[digit] + suffix
    prefix = 'UZENET_' if width >= 11 else 'UZE_'
    return prefix + suffix.zfill(width - len(prefix))


def player_name(uid, seat):
    fallback = default_name(uid, seat)
    if seat:
        return fallback
    try:
        with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as client:
            client.settimeout(.25)
            client.connect('/run/uzenet/identity.sock')
            client.sendall(b'UZFNAM01' + uid.to_bytes(2, 'big'))
            reply = bytearray()
            while len(reply) < 9:
                part = client.recv(9 - len(reply))
                if not part:
                    return fallback
                reply.extend(part)
        name = bytes(reply[1:1 + reply[0]]).decode('ascii')
        if 1 <= reply[0] <= 8 and re.fullmatch(r'[A-Za-z0-9_-]{1,8}', name) and not name.upper().startswith('UZE_'):
            return name
    except (OSError, UnicodeError, AttributeError):
        pass
    return fallback

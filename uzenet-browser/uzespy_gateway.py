"""Translate the web UzeSpy lobby between page JSON and Room frames.

The bridge logs in to Room as UZESPY00, exactly like the hardware UzeSpy, and
then exposes only two things to the page: lobby chat (tunnel 0, relayed by
uzenet-uzespy) and the read-only matchmaking room list (tunnel 3). The page
never writes raw Room bytes, so it cannot open other tunnels or send Room
commands. Display names are added on the server from authenticated user ids.
The room list covers both classic RSVP rooms (hardware TCP games) and relay
matches (custom ESP firmware and the /try/ browser emulator).
"""

IDENTITY = b'\x20UZESPY00\x26\x00\x00\x35\x00'
RSVP_RESULT = 0x36
# Room drops a non-gameplay connection after 30 s without input; hardware
# UzeSpy stays alive through Radio traffic. Room answers this with one byte.
LINK_PING = b'\x37'
KEEPALIVE_SECONDS = 15
TUNNEL_CHAT = 0
TUNNEL_MATCHMAKING = 3
CHAT_SEND, CHAT_LINE = 0x01, 0x81
MM_LIST, MM_R_LIST, MM_ST_DENIED = 0x01, 0x81, 4
# Relay (UART-v4 / browser emulator) matches have their own public list on the
# same tunnel: custom-firmware/include/un_browser.h.
UB_LIST, UB_LIST_REPLY, UB_VERSION, UB_RECORD = 0x20, 0xA0, 1, 20
UB_DENIED = 1
CHAT_TEXT_MAX = 240
CHANNELS = 8
STATES = ('open', 'armed', 'running')
RELAY_STATES = ('waiting', 'joinable', 'playing', 'full', 'starting')
ROOM_FLAGS = {0x01: 'start_on_min', 0x08: 'late_join', 0x10: 'public'}


class LoginError(ValueError):
    pass


class LobbyStream:
    """Incremental parser for the Room stream of a probe-only UzeSpy login."""

    def __init__(self):
        self.pending = bytearray()
        self.logged_in = False

    def feed(self, data):
        """Return Room events: ('login', rsvp_id) and ('frame', tid, payload)."""
        self.pending.extend(data)
        events = []
        while self.pending:
            tag = self.pending[0]
            if tag == ord('!') and (len(self.pending) < 2 or self.pending[1] == ord('M')):
                # "!M" seat beacons: certificate logins may see them before the probe lands.
                if len(self.pending) < 4: break
                del self.pending[:4]
                continue
            if not self.logged_in:
                if tag != RSVP_RESULT: raise LoginError('Room refused the UzeSpy login')
                if len(self.pending) < 10: break
                events.append(('login', self.pending[1]))
                del self.pending[:10]
                self.logged_in = True
                continue
            if tag in (0xFE, 0xFF):
                del self.pending[:1]  # HOLD/RESUME flow control is for UART clients.
                continue
            if tag & 0xF0 == 0xF0:
                if len(self.pending) < 2 or len(self.pending) < 2 + self.pending[1]: break
                size = self.pending[1]
                events.append(('frame', tag & 0x0F, bytes(self.pending[2:2 + size])))
                del self.pending[:2 + size]
                continue
            del self.pending[:1]  # Single-byte Room events (pong, notices) are not lobby data.
        return events


def frame(tid, payload):
    if not 1 <= len(payload) <= 255: raise ValueError('Invalid tunnel payload')
    return bytes((0xF0 | tid, len(payload))) + payload


def clean_text(text):
    if not isinstance(text, str): raise ValueError('Chat text must be a string')
    text = text.strip()
    if not text: raise ValueError('Type a message first.')
    if len(text) > CHAT_TEXT_MAX: raise ValueError(f'Use at most {CHAT_TEXT_MAX} characters.')
    # Hardware UzeSpy shows printable ASCII only; keep every client's view identical.
    if any(not 32 <= ord(c) <= 126 for c in text):
        raise ValueError('Use plain ASCII letters, digits and punctuation.')
    return text


def encode_request(request):
    """Turn one page request into Room bytes. Raises ValueError for anything else."""
    if not isinstance(request, dict): raise ValueError('Invalid request')
    op = request.get('op')
    if op == 'chat':
        chan = request.get('chan', 0)
        if not isinstance(chan, int) or isinstance(chan, bool) or not 0 <= chan < CHANNELS:
            raise ValueError('Unknown chat channel')
        text = clean_text(request.get('text')).encode('ascii')
        return frame(TUNNEL_CHAT, bytes((CHAT_SEND, chan, len(text))) + text)
    if op == 'rooms':
        # Ask for both kinds of waiting match: classic RSVP rooms and relay matches.
        return (frame(TUNNEL_MATCHMAKING, bytes((MM_LIST,))) +
                frame(TUNNEL_MATCHMAKING, bytes((UB_LIST, UB_VERSION, 0))))
    raise ValueError('Unsupported request')


def decode_chat(payload, name_for):
    if len(payload) < 5 or payload[0] != CHAT_LINE: return None
    size = payload[4]
    if len(payload) < 5 + size: return None
    uid = payload[2] | payload[3] << 8
    text = ''.join(chr(b) if 32 <= b <= 126 else ' ' for b in payload[5:5 + size])
    return {'type': 'chat', 'chan': payload[1], 'uid': uid, 'name': name_for(uid), 'text': text}


def rom_text(rom):
    return ''.join(chr(b) if 32 <= b <= 126 else '?' for b in rom).rstrip()


class RoomList:
    """Collect multi-part matchmaking replies into one page event per list.

    Classic RSVP rooms (MM_R_LIST) and relay matches (UB_LIST_REPLY) arrive as
    separate replies; each becomes {'type': 'rooms', 'source': ..., 'rooms': [...]}.
    """

    def __init__(self):
        self.parts = {'classic': [], 'relay': []}

    def feed(self, payload):
        if len(payload) >= 5 and payload[0] == MM_R_LIST:
            status, seq, more, count = payload[1:5]
            return self._collect('classic', status, MM_ST_DENIED, seq, more, payload[5:5 + 14 * count], 14, self._classic)
        if len(payload) >= 7 and payload[0] == UB_LIST_REPLY and payload[1] == UB_VERSION:
            status, seq, more, count = payload[3:7]
            return self._collect('relay', status, UB_DENIED, seq, more, payload[7:7 + UB_RECORD * count], UB_RECORD, self._relay)
        return None

    def _collect(self, source, status, denied, seq, more, records, size, decode):
        if status:
            self.parts[source] = []
            return {'type': 'rooms_error', 'source': source, 'status': 'denied' if status == denied else status}
        if seq == 0: self.parts[source] = []
        for at in range(0, len(records) - size + 1, size):
            self.parts[source].append(decode(records[at:at + size]))
        if more: return None
        rooms, self.parts[source] = self.parts[source], []
        return {'type': 'rooms', 'source': source, 'rooms': rooms}

    @staticmethod
    def _classic(rec):
        rom = bytes(rec[6:14])
        return {'id': f'r{rec[0]}', 'kind': 'classic',
                'state': STATES[rec[1]] if rec[1] < len(STATES) else 'unknown',
                'slots': rec[2], 'min': rec[3], 'players': rec[4], 'bots': 0,
                'flags': [name for bit, name in ROOM_FLAGS.items() if rec[5] & bit],
                'rom_hex': rom.hex(), 'rom': rom_text(rom)}

    @staticmethod
    def _relay(rec):
        rom = bytes(rec[8:16])
        return {'id': 'm' + bytes(rec[:8]).hex(), 'kind': 'relay',
                'state': RELAY_STATES[rec[16]] if rec[16] < len(RELAY_STATES) else 'unknown',
                'players': rec[17], 'slots': rec[18], 'bots': rec[19], 'min': 0, 'flags': [],
                'rom_hex': rom.hex(), 'rom': rom_text(rom)}


def permission_denied(payload):
    """Room answers a tunnel the account may not use with 'S',1,'PERMISSION DENIED'."""
    return len(payload) >= 2 and payload[0] == ord('S') and payload[1] == 1

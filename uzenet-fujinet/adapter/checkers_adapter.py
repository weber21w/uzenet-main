"""English draughts for bounded UzeNet tables (FujiNet Checkers adaptation)."""
import struct
import time
from reversi_adapter import ReversiAdapter


class Table:
    def __init__(self):
        self.players = [None, None]
        self.board = [0] * 64
        self.turn = 1
        self.phase = self.result = self.revision = self.ready = 0
        self.forced = 255
        self.quiet = 0
        self.history = {}

    def start(self):
        self.board = [(1 if y < 3 else 2 if y > 4 else 0) if (x+y) % 2 else 0
                      for y in range(8) for x in range(8)]
        self.turn = 1
        self.phase, self.result, self.ready, self.forced = 1, 0, 0, 255
        self.quiet = 0
        self.revision = (self.revision+1) % 256
        self.history = {(tuple(self.board), self.turn): 1}

    @staticmethod
    def owner(piece):
        return (piece-1) % 2+1 if piece else 0

    def moves(self, player, capture_only=False):
        captures, steps = [], []
        for src, piece in enumerate(self.board):
            if self.owner(piece) != player or (self.forced != 255 and src != self.forced): continue
            x, y = src % 8, src // 8
            for dy in ((-1, 1) if piece > 2 else ((1,) if player == 1 else (-1,))):
                for dx in (-1, 1):
                    nx, ny = x+dx, y+dy
                    if not (0 <= nx < 8 and 0 <= ny < 8): continue
                    near = ny*8+nx
                    if not self.board[near]: steps.append((src, near))
                    elif self.owner(self.board[near]) != player:
                        nx, ny = x+2*dx, y+2*dy
                        if 0 <= nx < 8 and 0 <= ny < 8 and not self.board[ny*8+nx]:
                            captures.append((src, ny*8+nx))
        return captures if captures or capture_only or self.forced != 255 else steps

    def drop(self, player, src, dst, revision):
        if self.phase != 1 or player != self.turn or revision != self.revision:
            raise ValueError('Turn changed')
        if (src, dst) not in self.moves(player): raise ValueError('Illegal move')
        piece = self.board[src]
        capture = abs(src//8-dst//8) == 2
        self.board[src], self.board[dst] = 0, piece
        if capture: self.board[((src//8+dst//8)//2)*8+(src%8+dst%8)//2] = 0
        crowned = piece <= 2 and dst//8 == (7 if player == 1 else 0)
        if crowned: self.board[dst] += 2
        self.revision = (self.revision+1) % 256
        self.quiet = 0 if capture or piece <= 2 else self.quiet+1
        self.forced = dst
        if capture and not crowned and self.moves(player, True): return
        self.forced = 255
        self.turn = 3-player
        if not self.moves(self.turn):
            self.phase, self.result = 2, player
            return
        position = (tuple(self.board), self.turn)
        self.history[position] = self.history.get(position, 0)+1
        if self.quiet >= 80 or self.history[position] >= 3:
            self.phase, self.result = 2, 3
        if capture or piece <= 2: self.history = {position: 1}


class CheckersAdapter(ReversiAdapter):
    def __init__(self, clock=time.monotonic):
        super().__init__(clock)
        self.tables = [Table() for _ in range(16)]

    def remove(self, key):
        self.seen.pop(key, None)
        for n, table in enumerate(self.tables):
            if key not in table.players: continue
            table.players[table.players.index(key)] = None
            table.ready = 0
            table.revision = (table.revision+1) % 256
            if not any(table.players): self.tables[n] = Table()
            elif table.phase != 0: table.phase, table.result = 2, 4

    def handle(self, uid, request):
        if len(request) != 8 or request[0] != 8 or request[2] > 3: return []
        _, seq, seat, op, number, src, dst, revision = request
        now, key = self.clock(), (uid, seat)
        for old, seen in list(self.seen.items()):
            if now-seen > 60: self.remove(old)
        self.clients = {k:v for k,v in self.clients.items() if now-v[0] < 60}
        prior = self.clients.get(key)
        if prior and prior[1] == request: return prior[2]
        status, data = 0, b''
        try:
            if number >= 16 or op not in (1, 2, 3, 5): raise ValueError('Invalid operation')
            if prior and now-prior[0] < .2: raise ValueError('Rate limit')
            if key not in self.clients and len(self.clients) >= 128: raise ValueError('Capacity')
            table = self.tables[number]
            current = next((i for i,t in enumerate(self.tables) if key in t.players), None)
            if current is not None and current != number: raise ValueError('Leave first')
            if op == 5: self.remove(key)
            else:
                if key not in table.players:
                    if op != 1 or table.phase != 0 or None not in table.players: raise ValueError('Table unavailable')
                    table.players[table.players.index(None)] = key
                    if all(table.players): table.start()
                player = table.players.index(key)+1
                self.seen[key] = now
                if op == 2: table.drop(player, src, dst, revision)
                elif op == 3:
                    if table.phase != 2 or table.result == 4 or revision != table.revision: raise ValueError('Rematch unavailable')
                    table.ready |= 1 << (player-1)
                    if table.ready == 3: table.start()
                counts = [sum(Table.owner(p) == i for p in table.board) for i in (1, 2)]
                data = bytes([table.phase, player, table.turn, table.result, table.revision, table.ready,
                              sum(1 << i for i,p in enumerate(table.players) if p), table.forced]+table.board+counts)
        except ValueError: status = 1
        frames = [bytes([8, seq, seat, status])+struct.pack('<HH', 0, len(data))+data]
        if key in self.clients or len(self.clients) < 128: self.clients[key] = (now, request, frames)
        return frames

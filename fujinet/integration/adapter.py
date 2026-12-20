"""Bounded Fujitzee Room sidecar, for the local compatibility lab."""
import argparse
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"uzenet-api"))
sys.path.insert(0,"/opt/uzenet/uzenet-api")
import audit_client as audit
audit.install_network_hook("fujinet")
import http.client
import socket
import struct
import time
from urllib.parse import urlencode
from urllib.request import build_opener, ProxyHandler, HTTPRedirectHandler

from player_names import player_name

TUNNEL = 8
TABLES = ('bar', 'kit', 'ai2', 'ai4')


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        raise ValueError('Redirect rejected')


class Adapter:
    def __init__(self, port=8088):
        self.base = 'http://127.0.0.1:'+str(port)
        self.http = build_opener(ProxyHandler({}), NoRedirect())
        self.clients = {}
        self.names = {}

    def player_name(self, uid, seat):
        self.names = {k:v for k,v in self.names.items() if k in self.clients}
        key = (uid, seat)
        if key not in self.names:
            self.names[key] = player_name(uid, seat)
        return self.names[key]


    def handle(self, uid, request):
        if len(request) != 6 or request[0] != 1 or request[2] > 3:
            return []
        _, seq, seat, command, table, arg = request
        key = (uid, seat)
        now = time.monotonic()
        self.clients = {k:v for k,v in self.clients.items() if now-v[0] < 120}
        prior = self.clients.get(key)
        if prior and prior[1] == request:
            return prior[2]
        status, data = 0, b''
        try:
            if table >= len(TABLES) or command not in range(1,6):
                raise ValueError('Invalid operation')
            if prior and now-prior[0] < .25:
                raise ValueError('Too many requests')
            if not prior and len(self.clients) >= 128:
                raise ValueError('Adapter full')
            path = {1:'state',2:'ready',3:'roll/',4:'score/',5:'leave'}[command]
            if command == 3:
                if arg > 31: raise ValueError('Invalid dice mask')
                path += ''.join('1' if arg & (1<<i) else '0' for i in range(5))
            if command == 4:
                if arg >= 15: raise ValueError('Invalid score category')
                path += str(arg)
            query = urlencode({'table':TABLES[table], 'player':self.player_name(uid, seat), 'bin':1})
            with self.http.open(self.base+'/'+path+'?'+query, timeout=2) as response:
                data = response.read(432)
            if command != 5 and (not data or not 1 <= data[0] <= 8 or len(data) != 95+42*data[0]):
                raise ValueError('Invalid upstream state')
            if command == 5: data = b''
        except (OSError, ValueError, http.client.HTTPException):
            status, data = 1, b''
        frames = [bytes([1,seq,seat,status])+struct.pack('<HH',offset,len(data))+data[offset:offset+240]
                  for offset in range(0,max(1,len(data)),240)]
        if len(self.clients) < 128 or key in self.clients:
            self.clients[key] = (now,request,frames)
        return frames


def read_exact(sock, count):
    data = bytearray()
    while len(data) < count:
        chunk = sock.recv(count-len(data))
        if not chunk: raise EOFError()
        data.extend(chunk)
    return bytes(data)


def serve(sock, adapter):
    while True:
        uid, tunnel, length = struct.unpack('!HBH',read_exact(sock,5))
        if length > 4096: raise ValueError('Oversize Room frame')
        data = read_exact(sock,length)
        if tunnel != TUNNEL: continue
        token=audit.CONTEXT.set(dict(component="fujinet",request_id=audit.new_id(),user_id=uid,tunnel=tunnel,operation=data[3] if len(data)>3 else -1))
        audit.emit("fujinet.request",bytes_in=length)
        try:
            for frame in adapter.handle(uid,data):
                sock.sendall(struct.pack('!HBH',uid,TUNNEL,len(frame))+frame)
            audit.emit("fujinet.complete")
        finally:audit.CONTEXT.reset(token)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--room-socket',required=True)
    parser.add_argument('--game-port',type=int,default=8088)
    parser.add_argument('--battleship-port',type=int,help='Enable Battleships at this loopback port')
    parser.add_argument('--stud-port',type=int,help='Enable 5 Card Stud at this loopback port')
    parser.add_argument('--farkle-port',type=int,help='Enable Fujirkle at this loopback port')
    parser.add_argument('--holdem-port',type=int,help='Enable Texas Holdem at this loopback port')
    parser.add_argument('--connect-four',action='store_true',help='Enable UzeNet Connect Four tables')
    parser.add_argument('--reversi',action='store_true',help='Enable UzeNet Reversi tables')
    parser.add_argument('--reversi-server',help='Opt-in Atari lobby TCP endpoint HOST:PORT for table 17')
    parser.add_argument('--checkers',action='store_true',help='Enable UzeNet Checkers tables')
    parser.add_argument('--backgammon',action='store_true',help='Enable UzeNet Backgammon tables')
    parser.add_argument('--backgammon-port',type=int,default=8093,help='Shared Backgammon HTTP service loopback port')
    args = parser.parse_args()
    if not 1024 <= args.game_port <= 65535: parser.error('Invalid game port')
    games = {1: Adapter(args.game_port)}
    if args.battleship_port is not None:
        if not 1024 <= args.battleship_port <= 65535: parser.error('Invalid Battleships port')
        from battleship_adapter import BattleshipAdapter
        games[2] = BattleshipAdapter(args.battleship_port)
    if args.stud_port is not None:
        if not 1024 <= args.stud_port <= 65535: parser.error('Invalid Stud port')
        from stud_adapter import StudAdapter
        games[3] = StudAdapter(args.stud_port)
    if args.farkle_port is not None:
        if not 1024 <= args.farkle_port <= 65535: parser.error('Invalid Fujirkle port')
        from farkle_adapter import FarkleAdapter
        games[4] = FarkleAdapter(args.farkle_port)
    if args.holdem_port is not None:
        if not 1024 <= args.holdem_port <= 65535: parser.error('Invalid Holdem port')
        from holdem_adapter import HoldemAdapter
        games[5] = HoldemAdapter(args.holdem_port)
    if args.connect_four:
        from connect_four_adapter import ConnectFourAdapter
        games[6] = ConnectFourAdapter()
    if args.reversi:
        from reversi_adapter import ReversiAdapter
        games[7] = ReversiAdapter()
    if args.checkers:
        from checkers_adapter import CheckersAdapter
        games[8] = CheckersAdapter()
    if args.backgammon:
        from backgammon_adapter import BackgammonAdapter
        games[9] = BackgammonAdapter(args.backgammon_port)
    if args.reversi_server:
        from reversi_tcp import ReversiGateway
        try:
            host,port=args.reversi_server.rsplit(':',1)
            port=int(port)
            if not host or not 1<=port<=65535:raise ValueError()
        except ValueError:parser.error('Reversi server must be HOST:PORT')
        games[7] = ReversiGateway(host,port)
    class Games:
        def handle(self, uid, request):
            game = games.get(request[0]) if request else None
            return game.handle(uid, request) if game else []
    adapter = Games()
    with socket.socket(socket.AF_UNIX) as sock:
        sock.connect(args.room_socket)
        try: serve(sock,adapter)
        except EOFError: pass

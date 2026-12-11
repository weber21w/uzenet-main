"""Exercise the real Fujitzee HTTP protocol using only a loopback child server."""
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import time
from urllib.parse import urlencode
from urllib.request import build_opener, ProxyHandler, HTTPRedirectHandler

ROOT = Path(__file__).resolve().parents[2]


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        raise ValueError('Redirects are not allowed in the local lab')


def decode_state(data):
    if not data or not 1 <= data[0] <= 8 or len(data) != 95+42*data[0]:
        raise ValueError('Invalid binary state length/player count')
    players = []
    for offset in range(95, len(data), 42):
        players.append({'name': data[offset:offset+9].split(b'\0')[0].decode('ascii'),
                        'scores': list(struct.unpack_from('<16h', data, offset+10))})
    return {'round': data[63], 'rolls': data[64],
            'active': struct.unpack_from('b', data, 65)[0],
            'valid_scores': list(struct.unpack_from('15b', data, 80)), 'players': players}


def main():
    binary = ROOT/'build/fujinet/fujitzee/fujitzee-local'
    if not binary.exists():
        raise SystemExit('Run prepare.py first.')
    with socket.socket() as listener:
        listener.bind(('127.0.0.1', 0))
        port = listener.getsockname()[1]
    opener = build_opener(ProxyHandler({}), NoRedirect())
    env = {**os.environ, 'PORT': str(port), 'GO_PROD': '0'}
    log_path = binary.parent/'local-test.log'
    with log_path.open('w') as log:
        process = subprocess.Popen([str(binary)], env=env, stdout=log, stderr=log)
        def request(path, player=None, binary=False):
            params = {'table':'bar'}
            if player: params['player'] = player
            if binary: params['bin'] = '1'
            with opener.open(f'http://127.0.0.1:{port}/{path}?'+urlencode(params), timeout=3) as response:
                raw = response.read(8193)
            assert len(raw) <= 8192
            return raw if binary else json.loads(raw)
        try:
            deadline = time.monotonic()+15
            while True:
                if process.poll() is not None: raise RuntimeError('Server exited; see '+str(log_path))
                try: tables = request('tables'); break
                except OSError:
                    if time.monotonic() >= deadline: raise
                    time.sleep(.2)
            assert any(t['t']=='bar' for t in tables)
            names = ['UzeA', 'FujiB']
            for name in names: request('state', name)
            assert len(request('state', names[0])['pl']) == 2
            for name in names: request('ready', name)
            deadline = time.monotonic()+20
            while True:
                states = [request('state', name) for name in names]
                if states[0]['r'] == 1: break
                assert time.monotonic() < deadline, 'Game did not start'
                time.sleep(.5)
            active = next(name for name,state in zip(names,states) if state['a']==0)
            state = request('state', active)
            packed = request('state', active, binary=True)
            decoded = decode_state(packed)
            assert decoded['round'] == state['r'] and decoded['rolls'] == state['l']
            assert decoded['valid_scores'] == state['c']
            assert decoded['players'][0]['scores'] == state['pl'][0]['s']
            rolled = request('roll/11111', active)
            assert rolled['l'] == state['l']-1
            score = next(i for i,value in enumerate(rolled['c']) if value >= 0)
            scored = request('score/'+str(score), active)
            assert scored['pl'][0]['s'][score] >= 0
            for name in names: assert request('leave', name) == 'bye'
            for name in names: request('state', name)
            assert len(request('state', names[0])['pl']) == 2
            for name in names: request('leave', name)
            for invalid in (b'', packed[:-1], packed+b'\0'):
                try: decode_state(invalid)
                except ValueError: pass
                else: raise AssertionError('Malformed binary state accepted')
            print('PASS: two clients join, ready, start, binary decode, roll, score, leave and rejoin')
            print(f'Two-player binary state: {len(packed)} bytes; maximum eight-player state: 431 bytes')
        finally:
            process.terminate()
            try: process.wait(timeout=5)
            except subprocess.TimeoutExpired: process.kill(); process.wait()


if __name__ == '__main__':
    main()

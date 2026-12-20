#!/usr/bin/env python3
"""Check the installed browser runtime as its actual unprivileged principal."""
from pathlib import Path
import argparse
import http.server
import socket
import sys
import threading
import tempfile

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--server',required=True,type=Path)
    parser.add_argument('--room-socket')
    parser.add_argument('--public-url',help='Optional public HTTPS navigation check')
    args=parser.parse_args()
    sys.path.insert(0,str(args.server))
    from backends import ChromiumBackend,demo_image
    from server import encode_image
    from connection_log import CompactLog,SessionLog,CURRENT,records
    class Fixture(http.server.BaseHTTPRequestHandler):
        def log_message(self,*_):pass
        def do_GET(self):
            if self.path=='/picture.svg':
                body=b'<svg xmlns="http://www.w3.org/2000/svg" width="120" height="60"><rect width="120" height="60" fill="red"/></svg>';kind='image/svg+xml'
            else:
                body=b'<title>Browser runtime health</title><p id="result">waiting</p><script>document.getElementById("result").textContent="JavaScript runtime ready";</script>';kind='text/html'
            self.send_response(200);self.send_header('Content-Type',kind);self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
    fixture_http=http.server.ThreadingHTTPServer(('127.0.0.1',0),Fixture)
    thread=threading.Thread(target=fixture_http.serve_forever,daemon=True);thread.start()
    backend=None
    temporary=tempfile.TemporaryDirectory(prefix='browser-runtime-log-')
    audit=CompactLog(Path(temporary.name)/'connections',1048576)
    actor=SessionLog(audit,0,b'operator-canary')
    token=CURRENT.set(actor)
    try:
        backend=ChromiumBackend(allow_loopback=True)
        document=backend.load('http://127.0.0.1:%d/'%fixture_http.server_port)
        assert document['title']=='Browser runtime health'
        assert any('JavaScript runtime ready' in block['text'] for block in document['blocks'])
        document=backend.load('http://127.0.0.1:%d/picture.svg'%fixture_http.server_port)
        picture=next(block for block in document['blocks'] if block['kind']=='image')
        assert len(encode_image(backend.image(picture),64,0))==64
        assert len(encode_image(demo_image()))==192
        if args.public_url:
            document=backend.load(args.public_url)
            assert document.get('blocks'),'Public page returned no readable content'
        if args.room_socket:
            with socket.socket(socket.AF_UNIX,socket.SOCK_STREAM) as room:
                room.settimeout(3);room.connect(args.room_socket)
        backend.close();backend=None
        entries=[record for path in (Path(temporary.name)/'connections').glob('*.gz') for record in records(path)]
        attempts=[entry for entry in entries if entry['event']=='connection.attempt']
        assert attempts and all(entry['user_id']==0 and entry['local_port']>0 for entry in attempts)
        assert {entry['connection_id'] for entry in attempts}=={entry['connection_id'] for entry in entries if entry['event']=='connection.finished'}
        print('PASS: durable bounded connection log, Chromium sandbox, JavaScript, standalone SVG and image encoding'+(', Room socket access' if args.room_socket else ''))
    finally:
        if backend:backend.close()
        CURRENT.reset(token);audit.close();temporary.cleanup()
        fixture_http.shutdown();fixture_http.server_close();thread.join()

if __name__=='__main__':main()

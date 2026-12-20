#!/usr/bin/env python3
"""Real socket attribution, durable admission, privacy and bounded recycling."""
from concurrent.futures import ThreadPoolExecutor
import http.server
import json
import contextlib
import io
import queue
import os
from pathlib import Path
import socket
import socketserver
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

from connection_log import CompactLog,SessionLog,LoggingUnavailable,records,CURRENT
from fetch import fetch,connect,GuardedProxy,FetchError
from backends import ChromiumBackend,demo_image

class LogTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='browser-connection-log-')
        self.directory=Path(self.tmp.name)/'log'
        self.log=CompactLog(self.directory,1048576)
        self.actor=SessionLog(self.log,42,b'fixture')
    def tearDown(self):self.log.close();self.tmp.cleanup()
    def rows(self):return [r for f in sorted(self.directory.glob('*.gz')) for r in records(f)]
    def test_private_schema_durable_read_and_partial_gzip_trailer(self):
        self.actor.emit('session.started',password='never-store',url='https://secret.test/private?token=never-store')
        self.assertEqual(self.rows()[-1]['user_id'],42)
        self.assertNotIn('never-store',json.dumps(self.rows()))
        self.assertEqual(self.directory.stat().st_mode&0o777,0o700)
        for f in self.directory.glob('*.gz'):self.assertEqual(f.stat().st_mode&0o777,0o600)
        self.log._finish()
        source=next(self.directory.glob('*.gz'));copy=Path(self.tmp.name)/'partial.gz'
        copy.write_bytes(source.read_bytes()[:-8])
        self.assertEqual(list(records(copy)),self.rows())
        # Start a new stream on the next write; the complete previous trailer
        # is not appended to and a second writer cannot seize the directory.
        with self.assertRaises(LoggingUnavailable):CompactLog(self.directory,1048576)
    def test_configured_cap_recycles_oldest_and_compresses(self):
        def emit(i):self.actor.emit('connection.attempt',host=os.urandom(110).hex(),connection_id=os.urandom(16).hex(),local_port=i)
        started=time.monotonic()
        with ThreadPoolExecutor(max_workers=32) as pool:list(pool.map(emit,range(9000)))
        files=list(self.directory.glob('*.gz'))
        self.assertLessEqual(sum(f.stat().st_blocks*512 for f in files)+8192,1048576)
        rows=self.rows();ports={r['local_port'] for r in rows if 'local_port' in r}
        self.assertIn(8999,ports);self.assertNotIn(0,ports)
        self.assertNotIn('log.started',{r['event'] for r in rows})
        print(json.dumps({'connection_log_events':9000,'seconds':round(time.monotonic()-started,3),'allocated_bytes':sum(f.stat().st_blocks*512 for f in files),'retained_records':len(rows)}))
    def test_quiet_history_expires_by_age(self):
        self.actor.emit('session.started');self.log._finish()
        old=next(self.directory.glob('*.gz'));age=time.time()-62*86400
        os.utime(old,(age,age));self.log._expire();self.assertFalse(old.exists())
        self.actor.emit('session.started');self.assertEqual(self.rows()[-1]['event'],'session.started')

    def fixture(self):
        outer=self
        class Handler(http.server.BaseHTTPRequestHandler):
            requests=[]
            def log_message(self,*_):pass
            def do_GET(self):
                # The durable attempt, including chosen source port, must be
                # visible before this upstream receives even the HTTP request.
                attempts=[r for r in outer.rows() if r['event']=='connection.attempt']
                assert any(r.get('local_port')==self.client_address[1] for r in attempts)
                self.requests.append(self.path)
                if self.path.startswith('/redirect'):
                    self.send_response(302);self.send_header('Location','/page?token=FAKE-QUERY');self.end_headers();return
                body=demo_image() if self.path.startswith('/image') else b'<title>Audit fixture</title><img src="/image?token=FAKE-IMAGE"><p>FAKE-PAGE-BODY</p>'
                self.send_response(200);self.send_header('Content-Type','image/png' if self.path.startswith('/image') else 'text/html')
                self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
        server=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        self.addCleanup(lambda:(server.shutdown(),server.server_close(),thread.join()))
        return f'http://127.0.0.1:{server.server_port}',Handler
    def test_static_redirects_real_source_ports_and_log_failure_blocks_egress(self):
        base,handler=self.fixture();fetch(base+'/redirect',True,audit=self.actor)
        rows=self.rows();attempts=[r for r in rows if r['event']=='connection.attempt']
        self.assertEqual(len(attempts),2)
        for row in attempts:
            self.assertEqual(row['user_id'],42);self.assertEqual(row['ip'],'127.0.0.1');self.assertGreater(row['local_port'],0)
        self.assertEqual(len([r for r in rows if r['event']=='connection.finished']),2)
        self.assertNotIn('FAKE-',json.dumps(rows))
        self.log.error='test_storage_failure'
        before=len(handler.requests)
        with self.assertRaises(LoggingUnavailable):fetch(base,True,audit=self.actor)
        self.assertEqual(len(handler.requests),before)
    def test_storage_error_and_full_queue_refuse_actual_network(self):
        base,handler=self.fixture()
        with patch.object(self.log.queue,'put_nowait',side_effect=queue.Full):
            with self.assertRaises(LoggingUnavailable):fetch(base,True,audit=self.actor)
        self.assertFalse(handler.requests)
        with contextlib.redirect_stderr(io.StringIO()),patch.object(self.log,'_append',side_effect=OSError('fixture disk failure')):
            with self.assertRaises(LoggingUnavailable):fetch(base,True,audit=self.actor)
        self.assertFalse(handler.requests);self.assertIsNotNone(self.log.error)

    def test_connect_tunnel_counts_and_closes_before_logger_shutdown(self):
        class Echo(socketserver.BaseRequestHandler):
            def handle(self):
                while chunk:=self.request.recv(1024):self.request.sendall(chunk)
        echo=socketserver.ThreadingTCPServer(('127.0.0.1',0),Echo)
        thread=threading.Thread(target=echo.serve_forever,daemon=True);thread.start()
        proxy=GuardedProxy(True,self.actor)
        try:
            port=int(proxy.url.rsplit(':',1)[1]);client=socket.create_connection(('127.0.0.1',port));client.settimeout(3)
            client.sendall(f'CONNECT 127.0.0.1:{echo.server_address[1]} HTTP/1.1\r\nHost: fixture\r\n\r\n'.encode())
            header=b''
            while not header.endswith(b'\r\n\r\n'):header+=client.recv(1)
            self.assertIn(b'200',header)
            client.sendall(b'FAKE-TLS-PAYLOAD');self.assertEqual(client.recv(1024),b'FAKE-TLS-PAYLOAD')
            proxy.close();client.close()
            rows=self.rows();closed=next(r for r in rows if r['event']=='connection.finished')
            self.assertEqual(closed['bytes_in'],16);self.assertEqual(closed['bytes_out'],16)
            self.assertNotIn('FAKE-TLS',json.dumps(rows))
        finally:
            if not proxy.closing.is_set():proxy.close()
            echo.shutdown();echo.server_close();thread.join()
    def test_failed_tcp_and_denied_destination_are_distinguished(self):
        with socket.socket() as reserved:
            reserved.bind(('127.0.0.1',0));url=f'http://127.0.0.1:{reserved.getsockname()[1]}'
            with self.assertRaises(OSError):connect(url,True,self.actor)
        with self.assertRaises(FetchError):connect('http://127.0.0.1',False,self.actor)
        events=self.rows()
        self.assertTrue(any(r.get('outcome')=='failed' for r in events))
        self.assertTrue(any(r['event']=='connection.denied' for r in events))
    def test_worker_pool_keeps_two_registered_accounts_separate(self):
        from server import Service
        from backends import StaticBackend
        import protocol as p
        base,_=self.fixture()
        service=Service(lambda:StaticBackend(allow_loopback=True),home=base,audit=self.log,max_sessions=2)
        try:
            for uid in (7,9):service.handle(uid,p.header(p.HELLO,1,0,b'client'))
            deadline=time.monotonic()+5
            while any(s.future for s in service.sessions.values()):
                service.tick();self.assertLess(time.monotonic(),deadline);time.sleep(.001)
        finally:service.close()
        attempts=[r for r in self.rows() if r['event']=='connection.attempt']
        self.assertEqual({r['user_id'] for r in attempts},{7,9})
        groups={uid:{r['session_id'] for r in attempts if r['user_id']==uid} for uid in (7,9)}
        self.assertEqual(len(groups[7]),1);self.assertEqual(len(groups[9]),1)
        self.assertTrue(groups[7].isdisjoint(groups[9]))

    def test_chromium_subresources_keep_authenticated_actor(self):
        base,_=self.fixture();token=CURRENT.set(self.actor)
        try:backend=ChromiumBackend(allow_loopback=True)
        finally:CURRENT.reset(token)
        try:self.assertEqual(backend.load(base+'/page')['title'],'Audit fixture')
        finally:backend.close()
        rows=self.rows();attempts=[r for r in rows if r['event']=='connection.attempt']
        self.assertGreaterEqual(len(attempts),2)
        self.assertTrue(all(r['user_id']==42 and r['session_id']==self.actor.fields['session_id'] for r in attempts))
        self.assertEqual({r['connection_id'] for r in attempts},{r['connection_id'] for r in rows if r['event']=='connection.finished'})
        self.assertNotIn('FAKE-',json.dumps(rows))

if __name__=='__main__':unittest.main(verbosity=2)

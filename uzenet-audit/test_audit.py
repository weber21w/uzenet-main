import importlib.util
import json
import os
from pathlib import Path
import socket
import tempfile
import time
import unittest
from unittest.mock import patch
from collector import Collector,DEFAULTS

spec=importlib.util.spec_from_file_location('audit_client',Path(__file__).resolve().parents[1]/'uzenet-api/audit_client.py')
client=importlib.util.module_from_spec(spec);spec.loader.exec_module(client)

class AuditTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.root=Path(self.tmp.name)
        self.c=Collector({**DEFAULTS,'storage_directory':str(self.root),'queue_records':2})
    def tearDown(self):
        if self.c.stream:self.c.stream.close()
        self.tmp.cleanup()
    def test_filter_credentials_and_overflow(self):
        for _ in range(4):self.c.accept(b'{"event":"test","password":"secret","pid":999,"producer_lost":3}',(10,20,30))
        self.assertEqual(self.c.stats['queue_dropped'],2)
        item=self.c.queue.get();self.assertNotIn('password',item);self.assertEqual(item['pid'],10)
        self.assertEqual(self.c.stats['producer_lost'],12)
    def test_retention_only_own_closed_segments(self):
        old=self.root/('audit-20000101T000000-'+'a'*32+'.jsonl');old.write_text('old')
        other=self.root/'keep.jsonl';other.write_text('keep')
        os.utime(old,(0,0));os.utime(other,(0,0))
        self.c.write({'event':'new'});self.c.expire()
        self.assertFalse(old.exists());self.assertTrue(other.exists());self.assertTrue(self.c.current_path.exists())
    def test_absent_and_full_collector_do_not_block(self):
        path=str(self.root/'events.sock')
        with patch.dict(os.environ,UZENET_AUDIT_SOCKET=path):
            start=time.monotonic()
            for _ in range(1000):client.emit('test')
            self.assertLess(time.monotonic()-start,1)
            with socket.socket(socket.AF_UNIX,socket.SOCK_DGRAM) as server:
                server.bind(path)
                start=time.monotonic()
                for _ in range(10000):client.emit('test')
                elapsed=time.monotonic()-start
                self.assertLess(elapsed,2)
                print('Full collector: 10000 emits in %.3fs'%elapsed)
                self.assertGreater(client.LOCAL.lost,0)
                server.setblocking(False)
                while True:
                    try:server.recv(4096)
                    except BlockingIOError:break
                client.emit('recovered')
                item=json.loads(server.recv(4096));self.assertGreater(item['producer_lost'],0)
    def test_proxy_spoofing(self):
        self.assertEqual(client.peer_ip('8.8.8.8','1.2.3.4'),'8.8.8.8')
        self.assertEqual(client.peer_ip('127.0.0.1','1.2.3.4, 8.8.4.4'),'8.8.4.4')
    def test_disk_failure_counted(self):
        self.c.queue.put({'event':'test'});self.c.stop.set()
        with patch.object(self.c,'write',side_effect=OSError(28,'full')):self.c.writer()
        self.assertEqual(self.c.stats['storage_dropped'],1)
        self.assertIsNotNone(self.c.stats['storage_error'])
    def test_destination_strips_secrets(self):
        self.assertEqual(client.destination('https://user:secret@example.org/secret?token=abc')['destination'],'example.org')

if __name__=='__main__':unittest.main()

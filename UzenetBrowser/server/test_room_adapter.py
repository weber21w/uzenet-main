#!/usr/bin/env python3
"""Exercise the production UNIX adapter against a temporary fake Room socket."""
from pathlib import Path
import socket
import json
import subprocess
import sys
import tempfile
import unittest

import protocol as p
from server import arguments

MAC=b'\x02\x11\x22\x33\x44\x55'

class CliTests(unittest.TestCase):
    def test_default_is_authenticated_room_and_tcp_is_explicit(self):
        options=arguments([])
        self.assertIsNone(options.tcp)
        self.assertEqual(options.room_socket,'/run/uzenet/room.sock')
        self.assertEqual(arguments(['--tcp','8769']).tcp,8769)
        self.assertEqual(arguments(['--room-socket','/tmp/fixture.sock']).room_socket,'/tmp/fixture.sock')
        self.assertEqual(p.TUNNEL,11,'the browser must use its own channel, not UNOS')

class RoomAdapterTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory(prefix='uzebrowser-room-')
        self.path=Path(self.tmp.name)/'room.sock'
        self.listener=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM)
        self.listener.bind(str(self.path));self.listener.listen(2);self.listener.settimeout(8)
        config=Path(self.tmp.name)/'log.json';config.write_text(json.dumps({'directory':str(Path(self.tmp.name)/'connections'),'max_bytes':1048576}))
        self.process=subprocess.Popen([sys.executable,str(Path(__file__).with_name('server.py')),
                                       '--backend','static','--room-socket',str(self.path),'--log-config',str(config)],
                                      stdout=subprocess.DEVNULL,stderr=subprocess.PIPE)
        self.connection,_=self.listener.accept();self.connection.settimeout(3)
    def tearDown(self):
        self.connection.close();self.listener.close()
        self.process.terminate()
        try:self.process.wait(timeout=5)
        except subprocess.TimeoutExpired:self.process.kill();self.process.wait()
        error=self.process.stderr.read().decode();self.process.stderr.close();self.tmp.cleanup()
        self.assertEqual(error,'',error)
    @staticmethod
    def frame(uid,payload,tunnel=None):
        return p.ENVELOPE.pack(uid,p.TUNNEL if tunnel is None else tunnel,len(payload))+payload
    def exact(self,count):
        result=bytearray()
        while len(result)<count:
            data=self.connection.recv(count-len(result))
            self.assertTrue(data,'Room adapter disconnected unexpectedly');result.extend(data)
        return bytes(result)
    def receive(self):
        uid,tunnel,size=p.ENVELOPE.unpack(self.exact(5))
        self.assertEqual(tunnel,p.TUNNEL);self.assertLessEqual(size,p.MAX_REPLY)
        return uid,self.exact(size)
    def quiet(self):
        self.connection.settimeout(.12)
        try:
            with self.assertRaises(socket.timeout):self.connection.recv(1)
        finally:self.connection.settimeout(3)
    def exchange(self,uid,payload):
        self.connection.sendall(self.frame(uid,payload))
        got,reply=self.receive();self.assertEqual(got,uid);return reply
    def hello(self,uid,sequence=1,token=0):
        reply=self.exchange(uid,p.header(p.HELLO,sequence,token,MAC))
        self.assertEqual(reply[1],p.SESSION);self.assertEqual(reply[8:],MAC)
        return p.HEADER.unpack_from(reply)[3]
    def test_partial_records_channel_filter_uid_isolation_and_stale_request(self):
        hello=p.header(p.HELLO,1,0,MAC)
        ignored=b''.join((self.frame(0,hello),self.frame(65535,hello),
                          self.frame(7,hello,1),self.frame(7,hello,9),
                          self.frame(7,bytes((99,))+hello[1:]),
                          self.frame(7,bytes(25))))
        self.connection.sendall(ignored);self.quiet()
        raw=self.frame(7,hello)
        self.connection.sendall(raw[:2]);self.quiet()
        self.connection.sendall(raw[2:8]);self.quiet()
        self.connection.sendall(raw[8:])
        uid,reply=self.receive();self.assertEqual(uid,7);self.assertEqual(reply[1],p.SESSION)
        token=p.HEADER.unpack_from(reply)[3]
        other=self.hello(8);self.assertNotEqual(token,other)
        wrong=self.exchange(8,p.header(p.POLL,2,token,bytes(3)))
        self.assertEqual((wrong[1],wrong[8]),(p.ERROR,2))
        request=p.header(p.POLL,2,token,bytes(3))
        first=self.exchange(7,request);self.assertEqual(first[8:],bytes((p.CLEAR,)))
        self.assertEqual(self.exchange(7,request),first)
        stale=self.exchange(7,p.header(p.POLL,4,token,bytes(3)))
        self.assertEqual((stale[1],stale[8]),(p.ERROR,4))
        self.connection.sendall(self.frame(7,hello,9)+self.frame(7,p.header(p.POLL,3,token,bytes(3))))
        got,reply=self.receive();self.assertEqual(got,7);self.assertEqual(reply[1],p.COMMAND)
        self.quiet()
    def test_reconnect_retains_cached_reply_and_resume_repairs_display(self):
        token=self.hello(7)
        request=p.header(p.POLL,2,token,bytes(3));reply=self.exchange(7,request)
        self.connection.close();self.connection,_=self.listener.accept();self.connection.settimeout(3)
        self.assertEqual(self.exchange(7,request),reply)
        # Oversized envelope is rejected before its advertised payload arrives.
        self.connection.sendall(p.ENVELOPE.pack(7,p.TUNNEL,4097))
        self.assertEqual(self.connection.recv(1),b'')
        self.connection.close();self.connection,_=self.listener.accept();self.connection.settimeout(3)
        self.assertEqual(self.exchange(7,request),reply)
        self.assertEqual(self.hello(7,100,token),token)
        repaired=self.exchange(7,p.header(p.POLL,101,token,bytes(3)))
        self.assertEqual(repaired[8:],bytes((p.CLEAR,)))

if __name__=='__main__':unittest.main(verbosity=2)

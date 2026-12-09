#!/usr/bin/env python3
import argparse
import importlib.util
from pathlib import Path
import socket
import struct
import subprocess
import tempfile
import time
import unittest
import server

def request(kind,seq,token=0,body=b'\0'):
    return server.HEADER.pack(1,kind,seq,token)+body

class Tests(unittest.TestCase):
    def setUp(self):self.service=server.Service()
    def tearDown(self):self.service.close()
    def hello(self,uid=42,device=b'ABCDEF',seq=1,token=0):
        q=request(1,seq,token,bytes((60,14,2))+device)
        reply=self.service.handle(uid,q)
        self.assertEqual(reply[:4],server.HEADER.pack(1,server.SESSION,seq,0)[:4])
        self.assertEqual(reply[8:],device)
        return int.from_bytes(reply[4:8],'little'),q,reply
    def test_retry_keys_and_resume(self):
        token,q,reply=self.hello()
        self.assertEqual(self.service.handle(42,q),reply)
        q=request(2,2,token,b'A');r=self.service.handle(42,q)
        self.assertEqual(self.service.handle(42,q),r)
        self.assertEqual(self.service.sessions[token].line,b'A')
        self.assertEqual(self.service.handle(42,request(2,2,token,b'B'))[8],4)
        resumed,_,_=self.hello(seq=3,token=token)
        self.assertEqual(resumed,token)
        self.assertEqual(self.service.sessions[token].line,b'A')
    def test_user_device_isolation(self):
        a,_,_=self.hello();b,_,_=self.hello(device=b'UVWXYZ')
        c,_,_=self.hello(uid=43)
        self.assertEqual(len({a,b,c}),3)
        self.assertEqual(self.service.handle(43,request(2,2,a))[8],2)
        wrong=request(1,2,a,bytes((60,14,2))+b'UVWXYZ')
        self.assertEqual(self.service.handle(42,wrong)[8],2)
    def test_remote_calculation(self):
        token,_,_=self.hello();seq=1
        for c in b'CALC (12345 * 6789) // 3\r':
            seq+=1;r=self.service.handle(42,request(2,seq,token,bytes((c,))))
            self.assertLessEqual(len(r),69)
        self.assertIn(b'27936735',b'\n'.join(self.service.sessions[token].screen.lines))
        for bad in ['__import__("os")','9**999999','[1]*9999']:
            with self.assertRaises(ValueError):server.calculate(bad)
    def test_bounds_wrap_and_expiry(self):
        self.service.limit=1
        token,_,_=self.hello(seq=65535)
        self.assertEqual(self.service.handle(42,request(2,0,token))[1],server.ROW)
        for n in (0,1,7,25,255):self.assertIsNone(self.service.handle(42,b'X'*n))
        self.assertEqual(self.service.handle(42,request(1,1,0,bytes((60,14,2))+b'UVWXYZ'))[8],3)
        self.service.sessions[token].last-=301;self.service.tick()
        self.assertFalse(self.service.sessions)
    def test_scroll_and_terminal_controls(self):
        screen=server.Screen();screen.feed(b'A\x1b[2;3HB\x1b[K')
        self.assertEqual(screen.lines[0][0],65);self.assertEqual(screen.lines[1][2],66)
        screen.feed(b'\x1b[2J');self.assertTrue(all(row==b' '*60 for row in screen.lines))
        screen.feed(b'\r\n'*1000)
        self.assertEqual(len(screen.history),256)
        self.assertEqual(len(screen.escape),0)
    def test_pty_application(self):
        self.service.close()
        self.service=server.Service(['/usr/bin/python3','-u','-c',
            'import sys; print("REMOTE APP READY",flush=True); [print("RESULT "+s.strip(),flush=True) for s in sys.stdin]'])
        token,_,_=self.hello()
        for c in b'42\n':self.service.sessions[token].key(c)
        deadline=time.monotonic()+3
        while time.monotonic()<deadline:
            self.service.tick()
            if b'RESULT 42' in b'\n'.join(self.service.sessions[token].screen.lines):break
            time.sleep(.01)
        else:self.fail('PTY application did not receive/return input')

def exact(sock,n):
    out=bytearray()
    while len(out)<n:
        part=sock.recv(n-len(out))
        if not part:raise AssertionError('unexpected EOF')
        out.extend(part)
    return bytes(out)

def sidecar_test():
    """Actual server process, actual Unix envelope, deliberately split records."""
    with tempfile.TemporaryDirectory() as d:
        path=str(Path(d)/'room.sock')
        listener=socket.socket(socket.AF_UNIX,socket.SOCK_STREAM);listener.bind(path);listener.listen(1);listener.settimeout(4)
        proc=subprocess.Popen(['python3',str(Path(__file__).with_name('server.py')),'--room-socket',path])
        try:
            connection,_=listener.accept();connection.settimeout(3)
            with connection:
                q=request(1,1,0,bytes((60,14,2))+b'ABCDEF')
                packet=server.ENVELOPE.pack(42,9,len(q))+q
                for b in packet:connection.sendall(bytes((b,)))
                uid,tid,n=server.ENVELOPE.unpack(exact(connection,5));reply=exact(connection,n)
                assert (uid,tid,n)==(42,9,14)
                token=int.from_bytes(reply[4:8],'little')
                q=request(2,2,token,b'A');packet=server.ENVELOPE.pack(42,9,len(q))+q
                connection.sendall(packet*2)
                responses=[]
                for _ in range(2):
                    _,_,n=server.ENVELOPE.unpack(exact(connection,5));responses.append(exact(connection,n))
                assert responses[0]==responses[1]
            print('PASS: actual sidecar process, split Unix frames, bounded replies, duplicate requests')
        finally:
            proc.terminate();proc.wait(timeout=3);listener.close()

if __name__=='__main__':
    result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(Tests))
    if not result.wasSuccessful():raise SystemExit(1)
    sidecar_test()

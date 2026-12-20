#!/usr/bin/env python3
"""Actual C client parser/display driven by the server and a real HTTP fixture."""
import ctypes
import http.server
import importlib.util
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import threading
import time
import unittest

import protocol as p
from backends import StaticBackend,demo_image
from server import Service

ROOT=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('browser_display_test',ROOT/'tests/test_display.py')
display_test=importlib.util.module_from_spec(spec);spec.loader.exec_module(display_test)
FONT=[bytes(int(value,16) for value in re.findall(r'0x([0-9a-fA-F]{2})',row))
      for row in re.findall(r'\{([^{}]+)\}, /\* ASCII', (ROOT/'firmware/font6x8.inc').read_text())]

class Fixture(http.server.BaseHTTPRequestHandler):
    submissions=[]
    def log_message(self,*args):pass
    def do_GET(self):
        if self.path=='/picture':body=demo_image();kind='image/png'
        elif self.path.startswith('/result'):
            self.submissions.append(self.path)
            body=('<title>Submitted result</title><p>'+self.path+'</p>').encode();kind='text/html'
        elif self.path=='/next':body=b'<title>Linked document</title><p>Real link followed.</p>';kind='text/html'
        else:
            body=b'''<title>Real C integration</title><h1>Readable mixed display</h1>
            <p>Text stays dense while images use eight colors.</p><img src="/picture" alt="Mountain picture">
            <a href="/next">Follow a real link</a><form action="/result"><input name="q" value="old"><input name="other" value=""><button>Submit</button></form>'''
            kind='text/html'
        self.send_response(200);self.send_header('Content-Type',kind);self.send_header('Content-Length',str(len(body)))
        self.end_headers();self.wfile.write(body)

class ServerClientTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tmp=tempfile.TemporaryDirectory(prefix='uzebrowser-server-c-');directory=Path(cls.tmp.name)
        for name,source in display_test.HEADERS.items():
            path=directory/name;path.parent.mkdir(parents=True,exist_ok=True);path.write_text(source)
        library=directory/'client.so'
        subprocess.run([shutil.which('cc') or 'cc','-std=c11','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
                        '-I',str(directory),'-I',str(ROOT/'firmware'),str(Path(__file__).with_name('test_client_bridge.c')),
                        '-o',str(library)],check=True,capture_output=True,text=True)
        cls.c=ctypes.CDLL(str(library))
        cls.c.bridge_ram.restype=ctypes.POINTER(ctypes.c_uint8)
        cls.c.bridge_palette.restype=ctypes.POINTER(ctypes.c_uint8)
        cls.c.bridge_receive.argtypes=[ctypes.c_void_p,ctypes.c_uint]
        cls.c.bridge_request.argtypes=[ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_void_p]
        cls.c.bridge_retry.argtypes=[ctypes.c_void_p]
        cls.http=http.server.ThreadingHTTPServer(('127.0.0.1',0),Fixture)
        cls.thread=threading.Thread(target=cls.http.serve_forever,daemon=True);cls.thread.start()
        cls.base='http://127.0.0.1:%d'%cls.http.server_port
    @classmethod
    def tearDownClass(cls):
        cls.http.shutdown();cls.http.server_close();cls.thread.join();cls.tmp.cleanup()
    def setUp(self):
        Fixture.submissions=[]
        self.c.bridge_init();self.service=Service(factory=lambda:StaticBackend(allow_loopback=True),home=self.base)
        self.exchange(kind=p.HELLO);self.drain()
    def tearDown(self):self.service.close()
    @property
    def session(self):return next(iter(self.service.sessions.values()))
    def request(self,event=0,arg=0,kind=p.POLL):
        output=ctypes.create_string_buffer(24)
        length=self.c.bridge_request(kind,event,arg,output)
        self.assertGreater(length,0,'client still waiting for a previous response')
        raw=output.raw[:length];self.assertEqual(raw[0],0xf0|p.TUNNEL);self.assertEqual(raw[1],length-2)
        return raw
    def feed(self,reply):
        raw=bytes((0xf0|p.TUNNEL,len(reply)))+reply
        # The actual C decoder must accept framing split at every byte boundary.
        self.assertEqual(self.c.bridge_receive(raw[:1],1),0)
        self.assertEqual(self.c.bridge_receive(raw[1:4],3),0)
        return self.c.bridge_receive(raw[4:],len(raw)-4)
    def exchange(self,event=0,arg=0,kind=p.POLL):
        request=self.request(event,arg,kind);reply=self.service.handle(7,request[2:])
        deadline=time.monotonic()+5
        while reply is None and time.monotonic()<deadline:
            self.service.tick();time.sleep(.001);reply=self.service.handle(7,request[2:])
        self.assertIsNotNone(reply);self.assertEqual(self.feed(reply),reply[1]);return request,reply
    def drain(self):
        deadline=time.monotonic()+8
        while time.monotonic()<deadline:
            _,reply=self.exchange()
            if reply[1]==p.IDLE and not self.session.future:return
            if self.session.future:time.sleep(.001)
        self.fail('server/client did not converge')
    def assert_converged(self):
        memory=ctypes.string_at(self.c.bridge_ram(),128*1024)
        self.assertEqual(bytes(self.c.bridge_palette()[:8]),p.PORT_PALETTE)
        for row,mode in enumerate(self.session.screen.want_modes):
            self.assertEqual(self.c.bridge_mode(row),mode)
            if mode!=7:continue
            line,inverse=self.session.screen.want_lines[row]
            expected=bytearray(384)
            for col,char in enumerate(line):
                glyph=FONT[ord(char)-32]
                for y in range(8):
                    for x in range(6):
                        ink=bool(glyph[y]&(32>>x)) ^ inverse
                        if ink:
                            pixel=col*6+x;expected[y*48+pixel//8]|=128>>(pixel%8)
            self.assertEqual(memory[row*384:(row+1)*384],expected,'text row %d'%row)
        for y,want in self.session.screen.want_pixels.items():self.assertEqual(memory[0x4000+y*72:0x4000+(y+1)*72],want)
        self.assertEqual(memory[0x2a00:0x4000],b'\xa5'*(0x4000-0x2a00))
        self.assertEqual(memory[0x7f00:],b'\xa5'*(len(memory)-0x7f00))
    def test_http_text_picture_link_form_and_retry_converge(self):
        self.assertEqual(self.session.document['title'],'Real C integration');self.assert_converged()
        request,reply=self.exchange(p.ACTIVATE) # first action is the real HTTP picture
        retry=ctypes.create_string_buffer(24)
        self.assertEqual(self.c.bridge_retry(retry),len(request))
        self.assertEqual(retry.raw[:len(request)],request)
        before=self.c.bridge_applied();self.assertEqual(self.service.handle(7,request[2:]),reply)
        self.assertEqual(self.feed(reply),0);self.assertEqual(self.c.bridge_applied(),before)
        self.drain();self.assertEqual([self.c.bridge_mode(i) for i in range(28)],[7]+[5]*24+[7]*3);self.assert_converged()
        self.exchange(p.BACK);self.drain();self.assert_converged()
        self.exchange(p.NEXT);self.exchange(p.ACTIVATE);self.drain()
        self.assertEqual(self.session.document['title'],'Linked document');self.assert_converged()
        self.exchange(p.BACK);self.drain()
        self.exchange(p.NEXT);self.exchange(p.NEXT);self.exchange(p.ACTIVATE)
        for _ in range(3):self.exchange(p.BACKSPACE)
        for ch in 'uzebox':self.exchange(p.TYPE,ord(ch))
        self.exchange(p.SUBMIT);self.drain()
        self.assertEqual(self.session.document['title'],'Real C integration')
        self.assertEqual(Fixture.submissions,[]);self.assert_converged()
        for _ in range(3):self.exchange(p.NEXT)
        self.exchange(p.ACTIVATE)
        for ch in 'second':self.exchange(p.TYPE,ord(ch))
        self.exchange(p.SUBMIT);self.drain()
        self.assertEqual(self.session.document['title'],'Real C integration')
        self.assertEqual(Fixture.submissions,[]);self.assert_converged()
        self.exchange(p.PREV)
        request,reply=self.exchange(p.ACTIVATE)
        self.assertEqual(self.service.handle(7,request[2:]),reply)
        self.assertEqual(self.feed(reply),0)
        self.drain()
        self.assertEqual(self.session.document['title'],'Submitted result')
        from urllib.parse import parse_qs,urlsplit
        self.assertEqual(len(Fixture.submissions),1)
        self.assertEqual(parse_qs(urlsplit(self.session.document['url']).query),{'q':['uzebox'],'other':['second']})
        self.assert_converged()
    def test_malformed_and_wrong_session_reply_do_not_mutate_display(self):
        request=self.request();reply=self.service.handle(7,request[2:])
        version,kind,seq,token=p.HEADER.unpack_from(reply)
        before=ctypes.string_at(self.c.bridge_ram(),128*1024);applied=self.c.bridge_applied()
        malformed=p.header(p.COMMAND,seq,token,bytes((p.TEXT,0,0,0,2,65,0)))
        self.assertEqual(self.feed(malformed),0);self.assertEqual(self.c.bridge_rejected(),1);self.assertEqual(self.c.bridge_waiting(),1)
        self.assertEqual(self.feed(p.header(p.COMMAND,seq,token^1,bytes((p.CLEAR,)))),0)
        self.assertEqual(ctypes.string_at(self.c.bridge_ram(),128*1024),before);self.assertEqual(self.c.bridge_applied(),applied)
        self.assertEqual(self.feed(reply),reply[1]);self.assertEqual(self.c.bridge_waiting(),0)

if __name__=='__main__':unittest.main(verbosity=2)

#!/usr/bin/env python3
"""Protocol tests; --integration also exercises a real HTTP server and Chromium."""
import argparse
from concurrent.futures import Future
import http.server
import io
import tempfile
import json
from pathlib import Path
import socket
import subprocess
import sys
import threading
import time
import unittest
from unittest.mock import patch

import protocol as p
from backends import ChromiumBackend,StaticBackend,home_document,demo_image
from fetch import FetchError,destination,fetch
from server import Service,Screen,encode_image

INTEGRATION='--integration' in sys.argv
if INTEGRATION:sys.argv.remove('--integration')

def unpack_pixels(raw):
    result=[]
    for a,b,c in zip(raw[0::3],raw[1::3],raw[2::3]):
        result.extend(((a>>4)&7,a&7,(b>>4)&7,b&7,(c>>4)&7,c&7,
                       ((a>>5)&4)|((a>>2)&2)|(b>>7),((b>>1)&4)|((c>>6)&2)|((c>>3)&1)))
    return bytes(result)

class FakeBackend(StaticBackend):
    name='Test backend'
    def load(self,url):self.doc=home_document();return self.doc

class ProtocolTests(unittest.TestCase):
    def setUp(self):
        self.service=Service(factory=FakeBackend,max_sessions=2)
        self.seq=65534;self.mac=b'\x02\x11\x22\x33\x44\x55'
        hello=p.header(p.HELLO,self.seq,0,self.mac)
        self.reply=self.service.handle(7,hello)
        self.token=p.HEADER.unpack_from(self.reply)[3]
        self.assertEqual(self.reply,p.header(p.SESSION,self.seq,self.token,self.mac))
        deadline=time.monotonic()+3
        while self.session.future and time.monotonic()<deadline:self.service.tick();time.sleep(.001)
    @property
    def session(self):return self.service.sessions[(7,self.mac)]
    def tearDown(self):self.service.close()
    def poll(self,event=p.NONE,arg=0):
        self.seq=(self.seq+1)&65535
        request=p.header(p.POLL,self.seq,self.token,bytes((event,))+arg.to_bytes(2,'little'))
        reply=self.service.handle(7,request)
        if reply is not None:self.assertLessEqual(len(reply),80)
        return request,reply
    def test_retry_does_not_apply_input_twice(self):
        request,reply=self.poll(p.NEXT)
        self.assertEqual(self.session.selected,1)
        self.assertEqual(self.service.handle(7,request),reply)
        self.assertEqual(self.session.selected,1)
        changed=request[:8]+bytes((p.PREV,0,0))
        self.assertEqual(self.service.handle(7,changed)[8],4)
        self.poll(p.NEXT)
        self.assertEqual(self.seq,0)
        self.assertEqual(self.session.selected,0)
    def test_wrong_account_and_token_are_rejected(self):
        request,_=self.poll()
        self.assertEqual(self.service.handle(8,request)[8],2)
        wrong=p.header(p.POLL,(self.seq+1)&65535,self.token^1,bytes(3))
        self.assertEqual(self.service.handle(7,wrong)[8],2)
    def test_keyboard_and_mouse_share_the_joypad_session(self):
        self.poll(p.KEY,31)
        for value in 'example.com':self.poll(p.KEY,ord(value))
        self.assertEqual(self.session.edit_value,'example.com')
        self.poll(p.KEY,8);self.assertEqual(self.session.edit_value,'example.co')
        self.poll(p.KEY,27);self.assertIsNone(self.session.edit)
        self.poll(p.NEXT);self.assertEqual(self.session.selected,1)
        row=next(i for i,(_,action) in enumerate(self.session.lines) if action==0)+1
        self.poll(p.POINTER,(row<<6)|8);self.assertEqual(self.session.selected,0)
        self.poll(p.CLICK,(row<<6)|8)
        deadline=time.monotonic()+3
        while self.session.future and time.monotonic()<deadline:self.service.tick();time.sleep(.001)
        self.assertIsNotNone(self.session.picture)
        self.poll(p.KEY,27);self.assertIsNone(self.session.picture)
        _,reply=self.poll(p.KEY,255);self.assertEqual(reply[1],p.ERROR)
        _,reply=self.poll(p.CLICK,64*28);self.assertEqual(reply[1],p.ERROR)
    def test_commands_converge_and_image_switch_is_mixed(self):
        seen=[]
        for _ in range(100):
            _,reply=self.poll()
            if reply[1]==p.IDLE:break
            seen.append(reply[8:])
        self.assertEqual(seen[0],bytes((p.CLEAR,)))
        self.assertIn(bytes((p.PALETTE,))+p.PORT_PALETTE,seen)
        self.assertTrue(any(command[0]==p.TEXT and b'Uzenet Browser' in command for command in seen))
        self.poll(p.ACTIVATE)
        deadline=time.monotonic()+5
        while self.session.future and time.monotonic()<deadline:self.service.tick();time.sleep(.001)
        self.assertIsNotNone(self.session.picture)
        image_commands=0
        for _ in range(1000):
            _,reply=self.poll()
            if reply[1]==p.IDLE:break
            image_commands+=reply[8]==p.IMAGE
        self.assertGreater(image_commands,100)
        self.assertEqual(self.session.screen.modes,[7]+[5]*24+[7]*3)
        self.poll(p.BACK)
        for _ in range(100):
            if self.poll()[1][1]==p.IDLE:break
        self.assertEqual(self.session.screen.modes,self.session.screen.want_modes)
        self.assertIn(5,self.session.screen.modes)
    def test_url_entry_is_staged_and_ascii_only(self):
        self.poll(p.URL)
        for character in 'example.com':self.poll(p.TYPE,ord(character))
        self.assertEqual(self.session.edit_value,'example.com')
        before=self.session.edit_value
        _,reply=self.poll(p.TYPE,255)
        self.assertEqual(reply[1],p.ERROR)
        self.assertEqual(self.session.edit_value,before)
    def test_busy_input_queue_withholds_credit_without_losing_event(self):
        self.session.future=Future()
        for _ in range(16):self.poll(p.NEXT)
        request,reply=self.poll(p.NEXT)
        self.assertIsNone(reply)
        self.assertEqual(len(self.session.events),16)
        self.session.future.set_result(('doc',home_document()))
        self.service.tick()
        retried=self.service.handle(7,request)
        self.assertIsNotNone(retried)
        while self.session.events:self.service.tick()
        self.assertEqual(self.session.selected,1)
    def test_field_commits_do_not_submit_until_explicit_button(self):
        form={'fields':{'first':'','second':''}}
        blocks=[{'kind':'input','id':name,'name':name,'text':name,'value':'','form':form} for name in ('first','second')]
        blocks.append({'kind':'button','id':'send','text':'Send','form':form})
        document={'url':'https://fixture.test/','title':'Two fields','blocks':blocks}
        self.session.document=self.session.backend.doc=document;self.session.reflow()
        def settled():
            deadline=time.monotonic()+3
            while self.session.future and time.monotonic()<deadline:self.service.tick();time.sleep(.001)
            self.assertIsNone(self.session.future)
        with patch.object(self.session.backend,'submit',return_value=document) as submit:
            for index,value in enumerate(('alpha','beta')):
                if index:self.poll(p.NEXT)
                self.poll(p.ACTIVATE)
                self.assertIn('save field',self.session.screen.want_lines[26][0])
                for character in value:self.poll(p.TYPE,ord(character))
                self.poll(p.SUBMIT);settled()
                self.assertEqual(submit.call_count,0)
                self.assertEqual(self.session.document['url'],'https://fixture.test/')
            self.assertEqual(form['fields'],{'first':'alpha','second':'beta'})
            self.poll(p.PREV);self.poll(p.ACTIVATE);settled()
            self.assertEqual(submit.call_count,1)
    def test_url_submit_still_navigates(self):
        with patch.object(self.session.backend,'load',wraps=self.session.backend.load) as load:
            self.poll(p.URL)
            self.assertIn('open URL',self.session.screen.want_lines[26][0])
            for character in 'example.com':self.poll(p.TYPE,ord(character))
            self.poll(p.SUBMIT)
            deadline=time.monotonic()+3
            while self.session.future and time.monotonic()<deadline:self.service.tick();time.sleep(.001)
            load.assert_called_once_with('https://example.com')

class EncoderTests(unittest.TestCase):
    def test_all_pixel_positions_and_values_roundtrip(self):
        for position in range(8):
            for color in range(8):
                pixels=[0]*8;pixels[position]=color
                self.assertEqual(unpack_pixels(p.pack_pixels(pixels)),bytes(pixels))
    def test_image_dimensions_and_palette(self):
        pixels=encode_image(demo_image())
        self.assertEqual(list(pixels),list(range(8,200)))
        self.assertTrue(all(len(row)==72 for row in pixels.values()))
        self.assertLess(max(unpack_pixels(b''.join(pixels.values()))),8)
    def test_private_and_mixed_dns_answers_rejected(self):
        for addresses in [('127.0.0.1',),('10.0.0.1',),('93.184.216.34','127.0.0.1'),('::ffff:127.0.0.1',)]:
            answers=[(socket.AF_INET,socket.SOCK_STREAM,6,'',(address,80)) for address in addresses]
            with patch('socket.getaddrinfo',return_value=answers),self.assertRaises(FetchError):destination('http://example.test/')
        for url in ('file:///etc/passwd','http://user:pass@example.com','http://example.com:22/'):
            with self.assertRaises(FetchError):destination(url)

class Fixture(http.server.BaseHTTPRequestHandler):
    submissions=[]
    def log_message(self,*args):pass
    def do_GET(self):
        if self.path.startswith('/standalone.svg'):
            data=b'<svg xmlns="http://www.w3.org/2000/svg" width="240" height="80"><rect width="240" height="80" fill="red"/><text x="10" y="45">SVG picture</text></svg>';kind='image/svg+xml'
        elif self.path.startswith('/bodyless'):
            data=b'<title>No HTML body</title><body><script>document.body.remove()</script>';kind='text/html'
        elif self.path.startswith('/inline-svg'):
            data=b'<title>Inline SVG</title><p>Above SVG</p><a href="/next"><svg xmlns="http://www.w3.org/2000/svg" aria-label="Vector logo" width="120" height="60"><rect width="120" height="60" fill="green"/></svg></a><p>Below SVG</p>';kind='text/html'
        elif self.path.startswith('/picture'):
            data=demo_image();kind='image/png'
        elif self.path.startswith('/next'):
            data=b'<title>Next page</title><p>You followed a real link.</p>';kind='text/html'
        elif self.path.startswith('/result'):
            self.submissions.append(self.path)
            data=('<title>Form result</title><p>Submitted '+self.path+'</p>').encode();kind='text/html'
        elif self.path.startswith('/redirect-private'):
            self.send_response(302);self.send_header('Location','http://10.0.0.1/');self.end_headers();return
        else:
            data=b'''<title>Fixture</title><h1>Readable fixture</h1><p id="dynamic">Initial text</p>
            <a href="/next">Next page</a><form action="/result"><input name="q" value="old"><input name="other" value="">
            <button>Search</button></form><img src="/picture" alt="Color mountain">
            <a href="/next"> <img src="/picture" alt="Linked mountain"><span hidden><img src="/picture" alt="Hidden mountain"></span> </a>
            <a href="/next">Shared caption<img src="/picture" alt="Shared caption"></a>
            <script>document.getElementById('dynamic').textContent='JavaScript executed';</script>''';kind='text/html'
        self.send_response(200);self.send_header('Content-Type',kind);self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)

@unittest.skipUnless(INTEGRATION,'pass --integration for local HTTP and real Chromium')
class HttpTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.http=http.server.ThreadingHTTPServer(('127.0.0.1',0),Fixture)
        cls.thread=threading.Thread(target=cls.http.serve_forever,daemon=True);cls.thread.start()
        cls.base='http://127.0.0.1:%d'%cls.http.server_port
    @classmethod
    def tearDownClass(cls):cls.http.shutdown();cls.http.server_close();cls.thread.join()
    def exercise(self,backend,js=False):
        try:
            doc=backend.load(self.base)
            self.assertEqual(doc['title'],'Fixture')
            self.assertTrue(any(('JavaScript executed' if js else 'Initial text') in block['text'] for block in doc['blocks']))
            picture=next(block for block in doc['blocks'] if block['kind']=='image')
            self.assertGreater(len(backend.image(picture)),100)
            link=next(block for block in doc['blocks'] if block['kind']=='link')
            self.assertEqual(backend.activate(link)['title'],'Next page')
            doc=backend.load(self.base)
            field=next(block for block in doc['blocks'] if block['kind']=='input')
            backend.fill(field,'uzebox test')
            result=backend.submit(field)
            self.assertEqual(result['title'],'Form result')
            self.assertIn('q=uzebox',result['url'])
        finally:backend.close()
    def test_static_fetch_links_forms_images(self):self.exercise(StaticBackend(allow_loopback=True))
    def test_chromium_javascript_links_forms_images(self):self.exercise(ChromiumBackend(allow_loopback=True),True)
    def test_chromium_standalone_svg_and_bodyless_document(self):
        backend=ChromiumBackend(allow_loopback=True)
        try:
            doc=backend.load(self.base+'/standalone.svg')
            picture=next(block for block in doc['blocks'] if block['kind']=='image')
            self.assertGreater(len(backend.image(picture)),100)
            self.assertEqual(backend.load(self.base+'/bodyless')['title'],'No HTML body')
        finally:backend.close()
    def test_chromium_linked_inline_svg_and_snapshot_ids(self):
        backend=ChromiumBackend(allow_loopback=True)
        try:
            first=backend.load(self.base+'/inline-svg')
            second=backend.load(self.base+'/inline-svg')
            self.assertTrue(set(b['id'] for b in first['blocks'] if 'id' in b).isdisjoint(b['id'] for b in second['blocks'] if 'id' in b))
            picture=next(block for block in second['blocks'] if block['kind']=='image')
            self.assertEqual(picture['text'],'Vector logo')
            self.assertGreater(len(backend.image(picture)),100)
            link=next(block for block in second['blocks'] if block['kind']=='link')
            self.assertEqual(backend.activate(link)['title'],'Next page')
        finally:backend.close()
    def test_chromium_linked_picture_keeps_both_actions(self):
        backend=ChromiumBackend(allow_loopback=True)
        try:
            document=backend.load(self.base)
            linked=next(block for block in document['blocks'] if block['kind']=='image' and block['text']=='Linked mountain')
            parent=next(block for block in document['blocks'] if block['kind']=='link' and block['text']=='Open picture link')
            self.assertNotEqual(linked['id'],parent['id'])
            self.assertEqual(sum(block['kind']=='image' for block in document['blocks']),3)
            self.assertFalse(any(block['text']=='Hidden mountain' for block in document['blocks']))
            self.assertEqual(sum(block['text']=='Shared caption' for block in document['blocks']),1)
            self.assertTrue(any(block['kind']=='image' and block['text']=='Linked picture' for block in document['blocks']))
            self.assertGreater(len(backend.image(linked)),100)
            self.assertEqual(backend.activate(parent)['title'],'Next page')
        finally:backend.close()
    def test_chromium_ui_commits_fields_before_one_explicit_submit(self):
        Fixture.submissions=[]
        service=Service(factory=lambda:ChromiumBackend(allow_loopback=True),home=self.base)
        try:
            service.handle(7,p.header(p.HELLO,1,0,b'\x02\x11\x22\x33\x44\x55'))
            session=next(iter(service.sessions.values()))
            def settled():
                deadline=time.monotonic()+15
                while session.future and time.monotonic()<deadline:service.tick();time.sleep(.005)
                self.assertIsNone(session.future)
                self.assertNotIn('Error:',session.status)
            settled()
            for field_name,value in (('q','uzebox'),('other','second field')):
                session.selected=next(index for index,item in enumerate(session.actions) if item['kind']=='input' and item['text']==field_name)
                session.event(p.ACTIVATE,0)
                for _ in range(len(session.edit_value)):session.event(p.BACKSPACE,0)
                for character in value:session.event(p.TYPE,ord(character))
                session.event(p.SUBMIT,0);settled()
                self.assertEqual(session.document['title'],'Fixture')
                self.assertEqual(Fixture.submissions,[])
            session.selected=next(index for index,item in enumerate(session.actions) if item['kind']=='button')
            session.event(p.ACTIVATE,0);settled()
            self.assertEqual(session.document['title'],'Form result')
            self.assertEqual(len(Fixture.submissions),1)
            from urllib.parse import parse_qs,urlsplit
            self.assertEqual(parse_qs(urlsplit(Fixture.submissions[0]).query),{'q':['uzebox'],'other':['second field']})
        finally:service.close()
    def test_actual_loopback_rejection_and_redirect_guard(self):
        with self.assertRaises(FetchError):fetch(self.base)
        with self.assertRaises(FetchError):fetch(self.base+'/redirect-private',True)
    def test_tcp_adapter_fragmented_frames_and_retries(self):
        from pathlib import Path
        temporary=tempfile.TemporaryDirectory(prefix='browser-tcp-log-');self.addCleanup(temporary.cleanup)
        config=Path(temporary.name)/'log.json';config.write_text(json.dumps({'directory':str(Path(temporary.name)/'connections'),'max_bytes':1048576}))
        process=subprocess.Popen([sys.executable,str(Path(__file__).with_name('server.py')),
                                  '--backend','static','--tcp','0','--log-config',str(config)],stdout=subprocess.PIPE,text=True)
        try:
            ready=process.stdout.readline().strip()
            port=int(ready.rsplit(':',1)[1])
            with socket.create_connection(('127.0.0.1',port),timeout=3) as sock:
                def exchange(payload):
                    raw=bytes((len(payload),))+payload;sock.sendall(raw[:3]);sock.sendall(raw[3:])
                    length=sock.recv(1)[0];result=bytearray()
                    while len(result)<length:result.extend(sock.recv(length-len(result)))
                    return bytes(result)
                hello=p.header(p.HELLO,1,0,b'\x02\x11\x22\x33\x44\x55')
                reply=exchange(hello);token=p.HEADER.unpack_from(reply)[3]
                self.assertEqual(reply[1],p.SESSION)
                request=p.header(p.POLL,2,token,bytes(3))
                first=exchange(request)
                self.assertEqual(first[8:],bytes((p.CLEAR,)))
                self.assertEqual(exchange(request),first)
        finally:
            process.terminate();process.wait(timeout=10);process.stdout.close()

if __name__=='__main__':unittest.main(verbosity=2)

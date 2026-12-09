#!/usr/bin/env python3
"""Admission, public-page parsing, bounded curl, cache and actual C UNFS hook."""
import ctypes
import gzip
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import importlib.util
import json
import os
from pathlib import Path
import socket
import sqlite3
import struct
import sys
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

BASE=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(BASE))
from external_cache import Cache, Server
from external_sources import CurlHTTP, FetchError, ModuleLinks, modarchive, vgmrips
from index_catalog import build
from player_formats import Incompatible, validate
import test_service


def module():
    data=bytearray(2110)
    data[:20]=b'HTTP FIXTURE'.ljust(20,b'\0')
    data[42:44]=b'\0\1';data[45]=64;data[950]=1;data[1080:1084]=b'M.K.'
    data[-2:]=b'\x7f\x80'
    return bytes(data)


def vgm(chip='sn',commands=None,dual=False):
    offsets={'sn':0xc,'ay':0x74,'gb':0x80,'nes':0x84,'pokey':0xb0,'ws':0xc0,'vb':0xc4}
    writes={'sn':b'\x50\x90','ay':b'\xa0\x08\x0f','gb':b'\xb3\x02\xf0',
            'nes':b'\xb4\x00\x3f','pokey':b'\xbb\x00\x20','ws':b'\xbc\x00\x20',
            'vb':b'\xc7\0\0\x20'}
    data=bytearray(256)+(commands if commands is not None else writes[chip]+b'\x62\x66')
    data[:4]=b'Vgm '
    struct.pack_into('<I',data,4,len(data)-4);struct.pack_into('<I',data,8,0x171)
    struct.pack_into('<I',data,0x34,256-0x34)
    struct.pack_into('<I',data,offsets[chip],3579545|(0x40000000 if dual else 0))
    return bytes(data)


class Formats(unittest.TestCase):
    def test_all_profiles(self):
        self.assertEqual(validate(module(),'mod',131072),module())
        for chip,profile in [('sn','psg'),('ay','psg'),('gb','gb'),('nes','nes'),('pokey','pokey'),('ws','ws'),('vb','vb')]:
            self.assertEqual(validate(vgm(chip),profile,131072),vgm(chip))
        self.assertEqual(validate(gzip.compress(vgm()),'psg',131072),vgm())

    def test_mod_rejects_disguised_multichannel_and_bad_bounds(self):
        for signature in [b'8CHN',b'4CHN',b'FLT4',b'6CHN',b'IMPM']:
            data=bytearray(module());data[1080:1084]=signature
            with self.assertRaises(Incompatible):validate(data,'mod',131072)
        for offset,value in [(950,0),(952,128),(45,65),(44,16),(1084,0xf0)]:
            data=bytearray(module());data[offset]=value
            with self.assertRaises(Incompatible):validate(data,'mod',131072)
        with self.assertRaises(Incompatible):validate(module()[:-1],'mod',131072)
        with self.assertRaises(Incompatible):validate(gzip.compress(module()),'mod',131072)
        data=bytearray(module());data[1080:1084]=b'M!K!'
        self.assertEqual(validate(data,'mod',131072),module())

    def test_vgm_chip_commands_and_loops(self):
        for chip in ['gb','nes','ws','vb']:
            with self.assertRaises(Incompatible):validate(vgm(chip),'psg',131072)
            with self.assertRaises(Incompatible):validate(vgm(chip,dual=True),chip,131072)
        self.assertEqual(validate(vgm('pokey',dual=True),'pokey',131072),vgm('pokey',dual=True))
        for commands in [b'\x52\0\0\x62\x66',b'\x50',b'\x50\x90\x62',b'\x50\x90\x66',b'\x62\x66',b'\x80\x66']:
            with self.assertRaises(Incompatible):validate(vgm(commands=commands),'psg',131072)
        data=bytearray(vgm());struct.pack_into('<I',data,0x74,1789772)
        with self.assertRaises(Incompatible):validate(data,'psg',131072)
        data=bytearray(vgm());struct.pack_into('<I',data,0x1c,257-0x1c)
        with self.assertRaises(Incompatible):validate(data,'psg',131072)
        struct.pack_into('<I',data,0x1c,256-0x1c)
        self.assertEqual(validate(data,'psg',131072),data)
        struct.pack_into('<I',data,0x1c,259-0x1c)
        with self.assertRaises(Incompatible):validate(data,'psg',131072)
        with self.assertRaises(Incompatible):validate(vgm('nes',b'\xb4\x15\x1f\x62\x66'),'nes',131072)
        with self.assertRaises(Incompatible):validate(vgm('nes',b'\xb4\x20\x3f\x62\x66'),'nes',131072)
        data=bytearray(vgm('nes'));struct.pack_into('<I',data,0x84,0x80000000|1789772)
        with self.assertRaises(Incompatible):validate(data,'nes',131072)
        with self.assertRaises(Incompatible):validate(vgm('nes',b'\x67\x66\xc2\x02\0\0\0\0\xc0\x62\x66'),'nes',131072)

    def test_compression_and_metadata_bounds(self):
        with self.assertRaises(Incompatible):validate(gzip.compress(b'X'*100000),'psg',1024)
        with self.assertRaises(Incompatible):validate(gzip.compress(vgm())[:-3],'psg',131072)
        data=bytearray(vgm());struct.pack_into('<I',data,0x14,10)
        with self.assertRaises(Incompatible):validate(data,'psg',131072)
        data=bytearray(vgm('nes'));struct.pack_into('<I',data,4,0)
        with self.assertRaises(Incompatible):validate(data,'nes',131072)
        with self.assertRaises(Incompatible):validate(vgm(),'psg',len(vgm())-1)


class HTTPFixture(BaseHTTPRequestHandler):
    hits=[]
    def log_message(self,*args):pass
    def do_GET(self):
        self.hits.append(self.path)
        if self.path=='/redirect':
            self.send_response(302);self.send_header('Location','http://localhost:9/private');self.end_headers();return
        if self.path=='/large':
            self.send_response(200);self.end_headers();self.wfile.write(b'X'*20000);return
        if self.path=='/slow':
            time.sleep(.4)
        if self.headers.get('If-None-Match')=='"fixture"':
            self.send_response(304);self.end_headers();return
        self.send_response(200);self.send_header('ETag','"fixture"');self.end_headers()
        try:self.wfile.write(b'HTTP PUBLIC FIXTURE')
        except BrokenPipeError:pass


class HTTP(unittest.TestCase):
    def test_curl_bounds_cache_conditional_and_redirect(self):
        server=ThreadingHTTPServer(('127.0.0.1',0),HTTPFixture)
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        HTTPFixture.hits=[]
        try:
            with tempfile.TemporaryDirectory()as td:
                http=CurlHTTP(td,hosts={'127.0.0.1'},allow_local=True)
                base='http://127.0.0.1:'+str(server.server_port)
                self.assertEqual(http.get(base+'/ok',100,time.monotonic()+2),b'HTTP PUBLIC FIXTURE')
                self.assertEqual(http.get(base+'/ok',100,time.monotonic()+2),b'HTTP PUBLIC FIXTURE')
                self.assertEqual(len(HTTPFixture.hits),1)
                for path in Path(td).glob('*.json'):
                    meta=json.loads(path.read_text());meta['expires']=0;path.write_text(json.dumps(meta))
                self.assertEqual(http.get(base+'/ok',100,time.monotonic()+2),b'HTTP PUBLIC FIXTURE')
                self.assertEqual(len(HTTPFixture.hits),2)
                with self.assertRaises(FetchError):http.get(base+'/large',100,time.monotonic()+2)
                with self.assertRaises(FetchError):http.get(base+'/redirect',100,time.monotonic()+2)
                with self.assertRaises(FetchError):http.get(base+'/slow',100,time.monotonic()+.1)
                private=CurlHTTP(td,hosts={'127.0.0.1'})
                with self.assertRaises(FetchError):private.get(base+'/private',100,time.monotonic()+2)
        finally:server.shutdown();server.server_close();thread.join()


class Providers(unittest.TestCase):
    def test_public_mod_search(self):
        page='''<a href="index.php?request=view_by_moduleid&amp;query=42" title="A Song">song.mod</a>
        <a href="index.php?request=view_by_moduleid&amp;query=43">bad.xm</a>'''
        class Fake:
            def get(self,*args,**kwargs):return page.encode()
        result=list(modarchive(Fake(),'title:song',131072,time.monotonic()+1))
        self.assertEqual([r['id']for r in result],['42']);self.assertEqual(result[0]['author'],'')

    def test_public_artist_roster_and_module_short_links(self):
        class Fake:
            def get(self,url,*args,**kwargs):
                if 'modules.php' in url:
                    return b'<a href="module.php?42">track.mod</a>'
                return b'<a class="search-result-link" href="member.php?7">Real Artist</a>'
        result=list(modarchive(Fake(),'composer:Real',131072,time.monotonic()+1))
        self.assertEqual(len(result),1)
        self.assertEqual(result[0]['id'],'42')
        self.assertEqual(result[0]['author'],'Real Artist')

    def test_public_vgm_query_and_filename(self):
        calls=[]
        class Fake:
            def get(self,url,*args,**kwargs):
                calls.append(url)
                return json.dumps({'results':[{'url':'some-pack','title':'Game','songs':[
                    {'id':'1','filename':'01 Song','track_name_en':'Song'},
                    {'id':'2','filename':'../../private'}]}]}).encode()
        result=list(vgmrips(Fake(),'Game',131072,time.monotonic()+1))
        self.assertEqual(len(result),1);self.assertTrue(result[0]['url'].endswith('/01%20Song'))
        self.assertNotIn('key=',calls[0])


class CacheIntegration(unittest.TestCase):
    @classmethod
    def setUpClass(cls):test_service.Service.setUpClass()
    @classmethod
    def tearDownClass(cls):test_service.Service.tearDownClass()
    def setUp(self):
        self.fixture=test_service.Service();self.fixture.setUp()
        self.state=Path(self.fixture.case.name)/'cache'
        self.worker=Cache(dict(state=str(self.state),catalog=str(self.fixture.db),providers={'modarchive':False}))
    def tearDown(self):self.fixture.tearDown()
    def test_indexer_ignores_private_cache(self):
        hidden=self.fixture.root/'.unfs-external';hidden.mkdir();(hidden/'secret.mod').write_bytes(module())
        build(self.fixture.config,self.fixture.db)
        with readonly_test(self.fixture.db)as db:
            self.assertEqual(db.execute('SELECT count(*) FROM entries WHERE path LIKE ?',(r'.unfs-external%',)).fetchone()[0],0)
    def test_real_c_mount_search_open_read_and_revocation(self):
        item=dict(provider='modarchive',id='42',filename='external.mod',title='HTTP FIXTURE',author='Verified Artist',collection='Archive',tags='test')
        self.worker.store('mod',item,module(),self.fixture.root)
        socket_path=str(Path(self.fixture.case.name)/'external.sock')
        with Server(socket_path,self.worker)as server:
            thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
            try:
                with patch.dict(os.environ,{'UZENET_UNFS_EXTERNAL_SOCKET':socket_path}):
                    self.assertEqual(self.fixture.call(2,b'/music/mod',guest=1)[0],4)
                    self.fixture.mount_ok()
                    next,total,entry=self.fixture.listing('author:verified')
                    self.assertEqual(total,1);self.assertEqual(entry[3:5],('HTTP FIXTURE','Verified Artist'))
                    code,opened=self.fixture.call(4,struct.pack('<I',entry[0]));self.assertEqual(code,0)
                    file,size,crc=struct.unpack('<HII',opened);self.assertEqual(size,len(module()))
                    code,body=self.fixture.call(5,struct.pack('<HIB',file,0,64));self.assertEqual(code,0);self.assertEqual(body[7:],module()[:64])
                    # Master ACL revocation remains authoritative over worker snapshots.
                    self.fixture.config['exports'][0]['members']=False;build(self.fixture.config,self.fixture.db)
                    self.assertEqual(self.fixture.call(5,struct.pack('<HIB',file,0,64))[0],4)
            finally:server.shutdown();thread.join()
    def test_capacity_snapshots_immutable_and_symlinks(self):
        item=dict(provider='modarchive',id='42',filename='external.mod',title='HTTP FIXTURE',author='',collection='',tags='')
        self.worker.store('mod',item,module(),self.fixture.root)
        old=self.worker.search('/music/mod','',131072)
        small=self.worker.search('/music/mod','',100)
        with readonly_test(old)as db:self.assertEqual(db.execute('SELECT count(*) FROM entries WHERE path LIKE ?',(r'.unfs-external%',)).fetchone()[0],1)
        with readonly_test(small)as db:self.assertEqual(db.execute('SELECT count(*) FROM entries WHERE path LIKE ?',(r'.unfs-external%',)).fetchone()[0],0)
        with self.assertRaises(ValueError):self.worker.search('/etc/passwd','',131072)
        with self.assertRaises(ValueError):self.worker.search('/music/mod','x'*41,131072)
        item['id']='43';item['filename']='second.mod';self.worker.store('mod',item,module()+b'extra',self.fixture.root)
        with readonly_test(old)as db:self.assertEqual(db.execute('SELECT count(*) FROM entries WHERE path LIKE ?',(r'.unfs-external%',)).fetchone()[0],1)
    def test_cold_and_warm_cache_avoid_refetch_and_keep_credits(self):
        from urllib.parse import urlsplit
        class Fake:
            calls=[]
            def get(self,url,*args,**kwargs):
                self.calls.append(url)
                if 'downloads.php' in url:return module()
                if 'view_by_moduleid' in url:
                    return b'<h2>Registered Artist(s):</h2><a href="member.php?7">Real Artist</a><h2>Comments</h2><a href="member.php?8">Commenter</a>'
                return b'<a href="index.php?request=view_by_moduleid&amp;query=42" title="HTTP FIXTURE">external.mod</a>'
        fake=Fake()
        self.worker.http=fake
        self.worker.config['providers']['modarchive']=True
        one=self.worker.search('/music/mod','name:external',131072)
        before=len(fake.calls)
        two=self.worker.search('/music/mod','name:external',131072)
        self.assertEqual(len(fake.calls),before)
        self.assertEqual(one,two)
        with readonly_test(two)as db:
            self.assertEqual(db.execute('SELECT author FROM entries WHERE path LIKE ?',('.unfs-external%',)).fetchone()[0],'Real Artist')
        with self.worker.connect()as db:db.execute('DELETE FROM queries')
        self.worker.search('/music/mod','name:external',131072)
        self.assertEqual(sum('downloads.php' in url for url in fake.calls),1)

    def test_partial_search_can_retry_missing_options_soon(self):
        class Fake:
            def get(self,url,*args,**kwargs):
                if 'moduleid=43' in url:raise FetchError('source temporarily unavailable')
                if 'downloads.php' in url:return module()
                if 'view_by_moduleid' in url:return b''
                return b'<a href="module.php?42">one.mod</a><a href="module.php?43">two.mod</a>'
        self.worker.http=Fake();self.worker.config['providers']['modarchive']=True
        self.worker.search('/music/mod','music',131072)
        with self.worker.connect()as db:
            expiry=db.execute('SELECT expires FROM queries').fetchone()[0]
            self.assertLessEqual(expiry,time.time()+61)
            self.assertEqual(db.execute('SELECT count(*) FROM files').fetchone()[0],1)

    def test_byte_identical_local_audio_is_enriched_only_in_snapshot(self):
        original=self.fixture.root/'known.mod'
        original.write_bytes(module())
        build(self.fixture.config,self.fixture.db)
        item=dict(provider='modarchive',id='42',filename='external.mod',title='HTTP FIXTURE',author='Real Artist',collection='',tags='')
        self.worker.store('mod',item,module(),self.fixture.root)
        snapshot=self.worker.search('/music/mod','author:real',131072)
        with readonly_test(snapshot)as db:
            self.assertEqual(db.execute('SELECT author FROM entries WHERE path=?',('known.mod',)).fetchone()[0],'Real Artist')
            self.assertEqual(db.execute('SELECT count(*) FROM entries WHERE path LIKE ?',('.unfs-external%',)).fetchone()[0],0)
        with readonly_test(self.fixture.db)as db:
            self.assertEqual(db.execute('SELECT author FROM entries WHERE path=?',('known.mod',)).fetchone()[0],'')
        self.assertEqual(original.read_bytes(),module())

    def test_worker_absent_preserves_local_search(self):
        with patch.dict(os.environ,{'UZENET_UNFS_EXTERNAL_SOCKET':'/tmp/no-such-unfs-worker.sock'}):
            self.fixture.mount_ok();self.assertEqual(self.fixture.listing('author:alice')[1],1)


def readonly_test(path):return sqlite3.connect(Path(path).as_uri()+'?mode=ro',uri=True)

if __name__=='__main__':unittest.main()

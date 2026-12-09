#!/usr/bin/env python3
import binascii,ctypes,csv,importlib.util,json,os,shutil,sqlite3,struct,subprocess,tempfile,unittest,zlib
from pathlib import Path
BASE=Path(__file__).resolve().parents[1]
spec=importlib.util.spec_from_file_location('indexer',BASE/'index_catalog.py');indexer=importlib.util.module_from_spec(spec);spec.loader.exec_module(indexer)
class Service(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.temp=tempfile.TemporaryDirectory(prefix='unfs-tests-');cls.d=Path(cls.temp.name)
  lib=cls.d/'unfs.so'
  subprocess.run(['cc','-std=gnu11','-Wall','-Wextra','-Werror','-fPIC','-shared',str(BASE/'unfs_service.c'),str(BASE/'tests/ffi.c'),str(BASE.parent/'uzenet-uzebox-client/unfs_client.c'),'-lsqlite3','-o',str(lib)],check=True)
  cls.lib=ctypes.CDLL(str(lib));l=cls.lib
  l.session_new.restype=ctypes.c_void_p;l.session_free.argtypes=[ctypes.c_void_p]
  l.request.argtypes=[ctypes.c_void_p,ctypes.c_uint,ctypes.c_uint,ctypes.c_uint,ctypes.c_char_p,ctypes.c_char_p,ctypes.c_uint,ctypes.c_void_p]
  l.client_new.restype=ctypes.c_void_p;l.client_free.argtypes=[ctypes.c_void_p];l.roundtrip.argtypes=[ctypes.c_void_p,ctypes.c_void_p,ctypes.c_char_p,ctypes.c_uint,ctypes.c_char_p,ctypes.c_uint,ctypes.c_void_p,ctypes.c_uint]
 @classmethod
 def tearDownClass(cls):cls.temp.cleanup()
 def setUp(self):
  self.case=tempfile.TemporaryDirectory(dir=self.d);self.root=Path(self.case.name)/'root';self.root.mkdir();(self.root/'demo').mkdir()
  self.music=bytearray(1600);self.music[:20]=b'DREAM OFF'.ljust(20,b'\0');self.music[1080:1084]=b'M.K.';self.music[20:42]=b'Guitar hints'.ljust(22,b'\0')
  (self.root/'dream_off.mod').write_bytes(self.music);(self.root/'demo'/'other.mod').write_bytes(self.music)
  (self.root/'secret-link.mod').symlink_to('/etc/passwd');(self.root/'dir-link').symlink_to('/etc',target_is_directory=True)
  meta=Path(self.case.name)/'metadata.csv'
  meta.write_text('path,title,author,collection,tags\ndream_off.mod,Dreaming at Night,Alice,Demo 1994,amiga chill\n')
  self.config={'exports':[{'mount':'/music/mod','root':str(self.root),'members':True,'guests':False,'metadata_csv':str(meta),'extensions':['.mod']}]}
  self.db=Path(self.case.name)/'catalog.db';indexer.build(self.config,self.db)
  self.s=self.lib.session_new();self.seq=0;self.mount=0
 def tearDown(self):self.lib.session_free(self.s);self.case.cleanup()
 def call(self,op,body=b'',guest=0,uid=42,trusted=1,mount=None,corrupt=False):
  self.seq+=1
  packet=struct.pack('<BBHBBH',op,1,self.seq,0,0,self.mount if mount is None else mount)+body
  packet+=struct.pack('<H',binascii.crc_hqx(packet,0));packet=bytearray(packet)
  if corrupt:packet[-1]^=1
  out=ctypes.create_string_buffer(96)
  n=self.lib.request(self.s,uid,guest,trusted,str(self.db).encode(),bytes(packet),len(packet),out)
  data=out.raw[:n];self.assertLessEqual(n,96);self.assertEqual(binascii.crc_hqx(data[:-2],0),struct.unpack('<H',data[-2:])[0]);self.assertEqual(data[2:4],packet[2:4])
  if op==2 and not data[4]:self.mount=struct.unpack_from('<H',data,6)[0]
  return data[4],data[8:-2]
 def mount_ok(self):self.assertEqual(self.call(2,b'/music/mod')[0],0)
 def listing(self,q='',directory=0,offset=0):
  status,b=self.call(3,struct.pack('<IIB',directory,offset,len(q))+q.encode());self.assertEqual(status,0)
  next,total=struct.unpack_from('<II',b)
  if len(b)==8:return next,total,None
  ident,size,kind,n=struct.unpack_from('<IIBB',b,8);label=b[18:18+n].decode();a=b[18+n];author=b[19+n:19+n+a].decode()
  return next,total,(ident,size,kind,label,author)
 def test_catalog_search_and_pagination(self):
  self.mount_ok();next,total,entry=self.listing('author:ali');self.assertEqual(total,1);self.assertEqual(entry[3:5],('Dreaming at Night','Alice'))
  self.assertEqual(self.listing('tag:chi')[1],1);self.assertEqual(self.listing('collection:199')[1],1)
  self.assertEqual(self.listing('dream off')[1],2);self.assertEqual(self.listing('guitar')[1],2)
  self.assertEqual(self.listing('" OR NOT *')[1],0)
  _,total,first=self.listing();self.assertEqual(total,2);self.assertEqual(first[2],1)
  self.assertEqual(self.listing(directory=first[0])[1],1)
  self.assertEqual(self.listing(offset=2),(2,2,None))
 def test_read_retry_eof_crc_and_stale(self):
  self.mount_ok();entry=self.listing('author:alice')[2];status,opened=self.call(4,struct.pack('<I',entry[0]));self.assertEqual(status,0)
  file,size,crc=struct.unpack('<HII',opened);self.assertEqual(size,len(self.music));self.assertEqual(crc,zlib.crc32(self.music))
  a=self.call(5,struct.pack('<HIB',file,0,64));b=self.call(5,struct.pack('<HIB',file,0,64));self.assertEqual(a,b);self.assertEqual(a[1][7:],self.music[:64])
  self.assertEqual(self.call(5,struct.pack('<HIB',file,size,64)),(0,struct.pack('<HIB',file,size,0)))
  self.assertEqual(self.call(5,struct.pack('<HIB',file,0xffffffff,64))[0],6)
  self.assertEqual(self.call(5,struct.pack('<HIB',file,0,65))[0],6)
  self.assertEqual(self.call(5,struct.pack('<HIB',file,0,64),corrupt=True)[0],11)
  (self.root/'dream_off.mod').write_bytes(bytes(len(self.music)))
  self.assertEqual(self.call(5,struct.pack('<HIB',file,0,64))[0],5)
 def test_guest_grants_revocation_and_principal(self):
  self.assertEqual(self.call(2,b'/music/mod',guest=1)[0],4)
  self.config['exports'][0].update(members=False,users=[42]);indexer.build(self.config,self.db)
  self.assertEqual(self.call(2,b'/music/mod',uid=43)[0],4);self.mount_ok()
  self.assertEqual(self.call(3,struct.pack('<IIB',0,0,0),guest=1)[0],4)
  self.mount_ok();self.config['exports'][0]['users']=[];indexer.build(self.config,self.db)
  self.assertEqual(self.call(3,struct.pack('<IIB',0,0,0))[0],4)
  self.config['exports'][0]['guests']=True;indexer.build(self.config,self.db)
  self.assertEqual(self.call(2,b'/music/mod',uid=65535,guest=1)[0],0)
 def test_connection_handles_and_symlink_races(self):
  self.mount_ok();old=self.mount;self.lib.session_free(self.s);self.s=self.lib.session_new()
  self.assertEqual(self.call(3,struct.pack('<IIB',0,0,0),mount=old)[0],5)
  self.mount_ok();entry=self.listing('author:alice')[2]
  p=self.root/'dream_off.mod';p.unlink();p.symlink_to('/etc/passwd')
  self.assertEqual(self.call(4,struct.pack('<I',entry[0]))[0],5)
  self.assertEqual(self.call(2,b'/music/mod/../../etc')[0],3)
 def test_snapshot_and_unavailable_service(self):
  self.mount_ok();self.assertEqual(self.listing()[1],2)
  (self.root/'added.mod').write_bytes(self.music);indexer.build(self.config,self.db)
  self.assertEqual(self.listing()[1],2)
  self.assertEqual(self.call(7)[0],0);self.mount_ok();self.assertEqual(self.listing()[1],3)
  self.assertEqual(self.call(1,trusted=0)[0],4)
  self.db.unlink();self.assertEqual(self.call(1)[0],2)
 def test_large_catalog_id_collisions(self):
  from unittest.mock import patch
  class SameDigest:
   def digest(self):return bytes(32)
  with patch.object(indexer.hashlib,'sha256',return_value=SameDigest()):indexer.build(self.config,self.db)
  with sqlite3.connect(self.db) as db:
   ids=[r[0] for r in db.execute('SELECT id FROM entries')]
  self.assertEqual(len(ids),len(set(ids)));self.assertNotIn(0,ids)
  self.mount_ok();self.assertEqual(self.listing('dream')[1],2)
 def test_malformed_packet_bounds(self):
  import random
  generator=random.Random(1)
  for n in range(256):
   packet=bytes(generator.randrange(256) for _ in range(n));out=ctypes.create_string_buffer(96)
   count=self.lib.request(self.s,42,0,1,str(self.db).encode(),packet,n,out)
   self.assertGreaterEqual(count,10);self.assertLessEqual(count,96)
   self.assertEqual(binascii.crc_hqx(out.raw[:count-2],0),struct.unpack_from('<H',out.raw,count-2)[0])
 def test_capacity_filtered_listing_and_search(self):
  self.mount_ok()
  def limited(maximum, query=''):
   raw=query.encode();status,body=self.call(3,struct.pack('<IIB',0,0,len(raw))+raw+struct.pack('<I',maximum))
   self.assertEqual(status,0);return struct.unpack_from('<II',body)
  self.assertEqual(limited(1599),(1,1))  # Directories remain navigable.
  self.assertEqual(limited(1599,'guitar'),(0,0))
  self.assertEqual(limited(1600,'guitar'),(1,2))
  self.assertEqual(limited(0xffffffff,'guitar'),(1,2))
  self.assertEqual(limited(1599,'guitar'),(0,0))  # Cached count keys include capacity.
  self.assertEqual(self.listing('guitar')[1],2)  # Legacy wire shape is unchanged.
 def test_gd3_nsf_sid_sap_metadata_and_field_aliases(self):
  fields=['GD3 Tune','','Tested Game','','Game Boy','','Ada Composer','','1994','Creator','']
  raw=('\0'.join(fields)+'\0').encode('utf-16le');vgm=bytearray(256)
  vgm[:4]=b'Vgm ';struct.pack_into('<I',vgm,0x14,256-0x14)
  vgm+=b'Gd3 '+struct.pack('<II',0x100,len(raw))+raw
  (self.root/'tagged.vgm').write_bytes(vgm)
  sid=bytearray(128);sid[:4]=b'PSID';sid[0x16:0x16+8]=b'SID Tune';sid[0x36:0x36+11]=b'SID Creator';(self.root/'other.sid').write_bytes(sid)
  nsf=bytearray(128);nsf[:5]=b'NESM\x1a';nsf[0x0e:0x0e+8]=b'NSF Tune';nsf[0x2e:0x2e+11]=b'NSF Creator';(self.root/'other.nsf').write_bytes(nsf)
  (self.root/'other.sap').write_bytes(b'SAP\r\nNAME "SAP Tune"\r\nAUTHOR "SAP Creator"\r\nDATE "1985"\r\n\xff\xff')
  self.config['exports'][0]['extensions']=['.mod','.vgm','.sid','.nsf','.sap']
  indexer.build(self.config,self.db);self.mount_ok()
  self.assertEqual(self.listing('composer:ada')[2][3:5],('GD3 Tune','Ada Composer'))
  self.assertEqual(self.listing('game:tested')[1],1)
  self.assertEqual(self.listing('system:boy')[1],1)
  for title,author in [('SID Tune','SID Creator'),('NSF Tune','NSF Creator'),('SAP Tune','SAP Creator')]:
   entry=self.listing('title:'+title.split()[0])[2];self.assertEqual(entry[3:5],(title,author))
  struct.pack_into('<I',vgm,0x14,0xffffffff);(self.root/'broken.vgm').write_bytes(vgm)
  self.assertEqual(indexer.read_metadata(self.root/'broken.vgm')['title'],'')
 def test_unchanged_crc_reuse_and_changed_file_rehash(self):
  from unittest.mock import patch
  with patch.object(indexer.zlib,'crc32',wraps=zlib.crc32) as crc:
   indexer.build(self.config,self.db);self.assertEqual(crc.call_count,0)
  (self.root/'dream_off.mod').write_bytes(bytes(self.music))
  with patch.object(indexer.zlib,'crc32',wraps=zlib.crc32) as crc:
   indexer.build(self.config,self.db);self.assertGreater(crc.call_count,0)
 def test_cached_access_revalidates_export_root(self):
  self.mount_ok();self.listing()
  other=Path(self.case.name)/'new-root';other.mkdir();(other/'dream_off.mod').write_bytes(self.music)
  self.config['exports'][0]['root']=str(other);indexer.build(self.config,self.db)
  self.assertEqual(self.call(3,struct.pack('<IIB',0,0,0))[0],4)
 def test_client_sdk_and_crc_rejection(self):
  c=self.lib.client_new();out=ctypes.create_string_buffer(96)
  try:
   self.assertEqual(self.lib.roundtrip(c,self.s,str(self.db).encode(),2,b'/music/mod',10,out,0),0)
   body=struct.pack('<IIB',0,0,0)
   self.assertEqual(self.lib.roundtrip(c,self.s,str(self.db).encode(),3,body,len(body),out,0),0)
   self.assertEqual(self.lib.roundtrip(c,self.s,str(self.db).encode(),3,body,len(body),out,1),11)
  finally:
   self.lib.client_free(c)
if __name__=='__main__':unittest.main()

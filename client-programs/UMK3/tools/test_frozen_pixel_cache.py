"""Actual cache C: palette bytes, slot bounds, chunk guards and native keys."""
import ctypes,re,shutil,subprocess,tempfile,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]

class FrozenPixelCache(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  from native_picture import asset_dir
  out=asset_dir();header=(out/'runtime_assets.h').read_text()
  offset=int(re.search(r'MK_RUNTIME_FRONT (\d+)',header)[1])+int(re.search(r'MK_RULE_ICE (\d+)',header)[1])
  cls.ice=list((out/'FRONT.DAT').read_bytes()[offset:offset+16]);assert len(cls.ice)==16
  text=(ROOT/'actor_video/sequence.inc').read_text();start=text.index('static __attribute__((noinline)) void IcePicture(');brace=text.index('{',start);depth=1;end=brace+1
  while depth:
   depth+=(text[end]=='{')-(text[end]=='}');end+=1
  function=text[start:end]
  start=text.index('static __attribute__((noinline)) void Bank63Copy(');brace=text.index('{',start);depth=1;end=brace+1
  while depth:
   depth+=(text[end]=='{')-(text[end]=='}');end+=1
  copy=text[start:end]
  writer=(ROOT/'actor_video/pause.inc').read_text();start=writer.index('static __attribute__((noinline)) void PauseWrite(');brace=writer.index('{',start);depth=1;end=brace+1
  while depth:
   depth+=(writer[end]=='{')-(writer[end]=='}');end+=1
  writer=writer[start:end]
  combo=(ROOT/'actor_video/mechanics.inc').read_text();start=combo.index('static __attribute__((noinline)) const PsxComboNode *PsxComboAt(');brace=combo.index('{',start);end=combo.index('}',brace)+1;combo=combo[start:end]
  ice_define=re.search(r'^#define ice_keys .*$',(ROOT/'actor_video/main.c').read_text(),re.M)[0]
  cls.cache_offset=int(re.search(r'walk_cache\+(\d+)',ice_define)[1])
  cls.tmp=tempfile.TemporaryDirectory(prefix='umk3-ice-cache-');p=Path(cls.tmp.name)
  prefix=r'''
#include <stdint.h>
#include <string.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t SpiAddress;
typedef struct __attribute__((packed)){uint32_t offset;u8 width;int8_t x;u8 height;int8_t y;} MkCombatPose;
typedef struct {u8 bytes[42];} FATFS;
u8 walk_cache[256],runtime_rules[16],walk_busy,row[80],memory[4194304];
#define ice_keys ((u16 *)(walk_cache+14))
#define MK_RULE_ICE 0
u16 expected_base,expected_bytes;unsigned services,reads,writes,errors,waits;u8 wait_size;
static void AudioService(void){services++;}
static void AudioBusWait(u16 n){wait_size=n;waits++;}
static void Read(SpiAddress a,void *p,u16 n){if(!n||n>64||a+n>sizeof memory){errors|=1;return;}reads++;memcpy(p,memory+a,n);}
static void SpiRamWriteFrom(u8 bank,u16 address,void *p,u16 n){
 if(bank!=63||!n||n>64||address<expected_base||address+n>expected_base+expected_bytes||wait_size!=n||waits!=writes+1){errors|=2;return;}
 writes++;memcpy(memory+((uint32_t)bank<<16)+address,p,n);
}
'''
  prefix=prefix.replace('#define ice_keys ((u16 *)(walk_cache+14))',ice_define)
  prefix+='\n#define PSX_COMBO_TABLE 0x180000UL\ntypedef struct {u8 bytes[23];} PsxComboNode;\nstatic const u8 psx_combo_starts[8]={0,1,2,3,4,5,6,7};\nstatic u8 PsxOwnSlot(u8 i){return i;}\n'
  suffix=r'''
void reset(void){memset(walk_cache,0x6d,sizeof walk_cache);memset(ice_keys,0,8);memset(memory+0x3f0000,0xa5,65536);walk_busy=services=reads=writes=errors=waits=0;for(u8 n=0;n<16;n++)runtime_rules[n]=n==0?0:n==1?1:n==15?15:3;}
uint32_t exercise(u8 slot,uint32_t source,u16 bytes){expected_base=0x8000+((u16)slot<<12);expected_bytes=(bytes+63)&~63;u8 width=2,height=bytes;if(bytes==256){width=4;height=128;}else if(bytes==2204){width=38;height=116;}else if(bytes==4096){width=128;height=64;}MkCombatPose p={source,width,0,height,0};IcePicture(slot,&p);return p.offset;}
uint32_t native_image(u8 slot,uint32_t source,u8 width,u8 height){expected_base=0x8000+((u16)slot<<12);expected_bytes=((u16)(width/2)*height+63)&~63;MkCombatPose p={source,width,0,height,0};IcePicture(slot,&p);return p.offset;}
void raw_copy(uint32_t source,u16 dst,u16 bytes){expected_base=dst;expected_bytes=bytes;Bank63Copy(source,dst,(bytes+63)/64);}
void read_combo(u8 i,u8 node){PsxComboAt(i,node);}
unsigned counter(unsigned n){return n==0?services:n==1?reads:n==2?writes:errors;}
u16 key_at(u8 n){return ice_keys[n];}
'''
  (p/'probe.c').write_text(prefix+writer+copy+function+combo+suffix)
  cc=shutil.which('cc');assert cc
  r=subprocess.run([cc,'-shared','-fPIC','-O2','-fno-strict-aliasing',str(p/'probe.c'),'-o',str(p/'probe.so')],capture_output=True,text=True);assert r.returncode==0,r.stderr
  cls.lib=ctypes.CDLL(str(p/'probe.so'));cls.lib.exercise.argtypes=[ctypes.c_uint8,ctypes.c_uint32,ctypes.c_uint16];cls.lib.exercise.restype=ctypes.c_uint32;cls.lib.counter.argtypes=[ctypes.c_uint];cls.lib.counter.restype=ctypes.c_uint;cls.lib.key_at.argtypes=[ctypes.c_uint8];cls.lib.key_at.restype=ctypes.c_uint16
  cls.lib.raw_copy.argtypes=[ctypes.c_uint32,ctypes.c_uint16,ctypes.c_uint16]
  cls.lib.native_image.argtypes=[ctypes.c_uint8,ctypes.c_uint32,ctypes.c_uint8,ctypes.c_uint8];cls.lib.native_image.restype=ctypes.c_uint32
  cls.memory=(ctypes.c_uint8*4194304).in_dll(cls.lib,'memory');cls.cache=(ctypes.c_uint8*256).in_dll(cls.lib,'walk_cache')
 @classmethod
 def tearDownClass(cls):cls.tmp.cleanup()
 def test_every_byte_chunk_boundary_and_slot_matches_the_original_ice_palette(self):
  ice=self.ice
  for slot in range(4):
   for size in (0,1,63,64,65,256,2204,4096):
    self.lib.reset();source=0x1fffe0;data=bytes((n*37+slot)&255 for n in range(size));ctypes.memmove(ctypes.addressof(self.memory)+source,data,size)
    address=self.lib.exercise(slot,source,size);expected=bytes((ice[b>>4]<<4)|ice[b&15] for b in data)
    self.assertEqual(address,0x3f8000+(slot<<12));self.assertEqual(bytes(self.memory[address:address+size]),expected)
    rounded=(size+63)&~63;self.assertEqual(self.memory[address-1],0xa5);self.assertEqual(self.memory[address+rounded],0xa5)
    chunks=(size+63)//64;self.assertEqual([self.lib.counter(n) for n in range(4)],[2*chunks,chunks,chunks,0])
    self.assertEqual(bytes(self.cache[:self.cache_offset]),bytes([0x6d])*self.cache_offset);self.assertEqual(bytes(self.cache[self.cache_offset+8:]),bytes([0x6d])*(256-self.cache_offset-8))
    self.assertEqual(ctypes.c_uint8.in_dll(self.lib,'walk_busy').value,0)
 def test_every_native_start_page_is_unique_and_caches_the_exact_original_pixels(self):
  import json,struct
  from native_picture import asset_dir
  out=asset_dir();bank=(out/'MK.DAT').read_bytes();meta=json.loads((out/'psx.json').read_text());self.lib.reset();ctypes.memmove(ctypes.addressof(self.memory),bank,len(bank));seen=set();count=0
  ice=self.ice
  for fighter in meta['fighters']:
   for picture in range(fighter['native_frames']):
    source,width,_,height,_=struct.unpack_from('<IBbBb',bank,fighter['directory']+picture*8);key=source>>8;self.assertNotIn(key,seen);self.assertNotEqual(key,0);seen.add(key);slot=count%4;size=width//2*height
    address=self.lib.native_image(slot,source,width,height);self.assertEqual(self.lib.key_at(slot),key)
    expected=bytes((ice[b>>4]<<4)|ice[b&15] for b in bank[source:source+size]);self.assertEqual(bytes(self.memory[address:address+size]),expected)
    rounded=(size+63)&~63;self.assertLessEqual(rounded,4096);self.assertLessEqual(source+rounded,len(bank))
    writes=self.lib.counter(2);self.lib.native_image(slot,source,width,height);self.assertEqual(self.lib.counter(2),writes);count+=1
  self.assertEqual(count,1757);self.assertEqual(self.lib.counter(3),0)
 def test_raw_pause_plane_copy_preserves_all_pixels_and_the_frozen_slots(self):
  self.lib.reset();source=0x220000;data=bytes((n*37+17)&255 for n in range(10240));ctypes.memmove(ctypes.addressof(self.memory)+source,data,len(data))
  self.lib.raw_copy(source,0,len(data));self.assertEqual(bytes(self.memory[0x3f0000:0x3f0000+len(data)]),data)
  self.assertEqual(bytes(self.memory[0x3f8000:0x3fc000]),bytes([0xa5])*16384)
  self.assertEqual(self.memory[0x3f0000+len(data)],0xa5);self.assertEqual([self.lib.counter(n) for n in range(4)],[320,160,160,0])
 def test_real_combo_rule_reads_preserve_all_four_cached_picture_identities(self):
  self.lib.reset()
  for slot in range(4):
   self.memory[0x210000+slot*256]=0x72
   self.lib.exercise(slot,0x210000+slot*256,1)
  expected=bytes(self.cache[self.cache_offset:self.cache_offset+8]);writes=self.lib.counter(2)
  # Exercise the real PsxComboAt read, including bytes14..21 that previously
  # overlapped cache keys. A subsequent identical picture must stay a hit.
  for fighter in range(8):
   for node in range(8):
    address=0x180000+(fighter+node)*23;data=bytes((fighter*37+node*11+j)&255 for j in range(23))
    ctypes.memmove(ctypes.addressof(self.memory)+address,data,23)
    self.lib.read_combo(fighter,node);self.assertEqual(bytes(self.cache[:23]),data)
    self.assertEqual(bytes(self.cache[self.cache_offset:self.cache_offset+8]),expected)
    for slot in range(4):self.lib.exercise(slot,0x210000+slot*256,1)
  self.assertEqual(self.lib.counter(2),writes);self.assertEqual(self.lib.counter(3),0)
 def test_captured_pixels_survive_source_changes_until_the_native_picture_changes(self):
  self.lib.reset();source=0x220000;self.memory[source]=0x72
  address=self.lib.exercise(2,source,1);self.assertEqual(self.memory[address],0x33)
  self.memory[source]=0xf1;writes=self.lib.counter(2);self.lib.exercise(2,source,1)
  self.assertEqual(self.lib.counter(2),writes);self.assertEqual(self.memory[address],0x33)
  self.memory[source+256]=0xf1;self.lib.exercise(2,source+256,1);self.assertEqual(self.memory[address],0xf1);self.assertEqual(self.lib.counter(2),writes+1)

if __name__=='__main__':unittest.main()

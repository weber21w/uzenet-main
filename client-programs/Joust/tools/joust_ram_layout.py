"""Test-side semantic decoding for old and packed gameplay snapshots."""
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
FIELDS=((0xf3,10,0,1),(0x2272,25,1,1),(0x14a,10,2,1),(0x233a,25,3,3),(0x202e,10,5,3))
class RamLayout:
 @classmethod
 def from_symbols(cls,symbols):
  size=symbols.get('JoustNativePackedRamBytes')
  if size is None:
   # Historical ELFs predate the explicit layout marker.
   return cls('JoustReadPackedRam' in symbols or 'JoustWritePackedRam' in symbols)
  layout=cls(True)
  if layout.size!=size:
   raise ValueError(f'Unsupported native packed RAM size: {size}')
  return layout
 def __init__(self,packed,trimmed=True,revision=None):
  self.packed=packed
  self.trimmed=packed and trimmed
  path=ROOT/'include'/(('joust7800_native_ram_layout.h' if trimmed else 'joust7800_packed_ram_layout.h') if packed else 'joust7800_ram_layout.h')
  if revision==146:path=ROOT/'include/joust7800_native146_ram_layout.h'
  if revision==145:path=ROOT/'include/joust7800_native145_ram_layout.h'
  if revision==144:path=ROOT/'include/joust7800_native144_ram_layout.h'
  if revision==142:path=ROOT/'include/joust7800_native142_ram_layout.h'
  if revision==132:path=ROOT/'include/joust7800_native132_ram_layout.h'
  text=path.read_text()
  self.compact=packed and 'JOUST_NATIVE_COMPACT_HUD' in text
  self.wave_offset=int(re.search(r'#define JOUST_WAVE_FLAGS_OFFSET (\d+)u',text)[1]) if 'JOUST_NATIVE_COMPACT_WAVE_FLAGS' in text else None
  self.foot_index='JOUST_NATIVE_COMPACT_FOOT_INDEX' in text
  self.message_rows={}
  self.regions=[tuple(int(v,0) for v in row) for row in re.findall(r'X\((0x[\dA-F]+)u, (0x[\dA-F]+)u, (\d+)u\)',path.read_text())]
  self.size=sum(n for _,n,_ in self.regions)
  self.flags_offset=int(re.search(r'#define JOUST_PACKED_FLAGS_OFFSET (\d+)u',text)[1]) if packed else None
  if self.compact:
   source=(ROOT/'src/hud_messages.c').read_text()
   body=re.search(r'static const u8 GameMessages\[19\]\[16\].*?= \{(.*?)\};',source,re.S)[1]
   vals=[int(v,16) for v in re.findall(r'0x([0-9a-fA-F]+)',body)]
   self.messages=[bytes(vals[i:i+16]) for i in range(0,len(vals),16)]
 def field(self,addr):
  if self.foot_index and 0x1ff2<=addr<0x1ffc:return self.flags_offset+15+addr-0x1ff2,5,7
  if self.wave_offset is not None:
   if 0x98<=addr<=0x9c:return self.wave_offset,addr-0x98,1
   if 0x26c1<=addr<=0x26c3:return self.wave_offset,5+addr-0x26c1,1
  if self.packed:
   for base,n,shift,mask in FIELDS:
    if base<=addr<base+n:return self.flags_offset+addr-base,shift,mask
  return None
 def offset(self,addr):
  return next(o+addr-b for b,n,o in self.regions if b<=addr<b+n)
 def read(self,data,addr):
  if self.compact:
   if 0x2659<=addr<0x2671:
    i=addr-0x2659;v=(data[self.offset(0x2659)+i//2]>>(4*(i&1)))&15
    return v+11 if i>=13 and v else v
   if 0x2671<=addr<0x26c1:
    line,col=divmod(addr-0x2671,20);base=self.offset(0x27f0);msg=data[base+line]
    if col>=16 or not msg:return 0
    if msg==1 and col in (11,12):return data[base+4+col-11]
    return self.messages[msg-1][col]
  f=self.field(addr)
  if f:
   off,shift,mask=f;v=(data[off]>>shift)&mask
   return 255 if mask==3 and v==3 else v
  return data[self.offset(addr)]
 def write(self,data,addr,value):
  if self.compact:
   if 0x2659<=addr<0x2671:
    i=addr-0x2659;off=self.offset(0x2659)+i//2;shift=4*(i&1);v=value-11 if value>=12 else value
    assert 0<=v<=15,(addr,value)
    data[off]=(data[off]&~(15<<shift))|(v<<shift);return
   if 0x2671<=addr<0x26c1:
    line,col=divmod(addr-0x2671,20)
    if col>=16:return
    if col==0:self.message_rows[line]=bytearray(16)
    row=self.message_rows[line];row[col]=value
    if col==15:
     base=self.offset(0x27f0)
     if not any(row):data[base+line]=0;return
     for msg,text in enumerate(self.messages):
      if all(row[c]==text[c] for c in range(16) if not (msg==0 and c in (11,12))):
       data[base+line]=msg+1
       if msg==0:data[base+4:base+6]=row[11:13]
       return
     raise AssertionError(('Not a ROM message',line,list(row)))
    return
  f=self.field(addr)
  if f:
   off,shift,mask=f;v=3 if value==255 and mask==3 else value
   data[off]=(data[off]&~(mask<<shift))|((v&mask)<<shift)
  else:data[self.offset(addr)]=value
 def supports(self,addr):
  if self.compact and 0x2659<=addr<0x26c1:return True
  return self.field(addr) is not None or any(b<=addr<b+n for b,n,_ in self.regions)
 def canonical(self,data):
  old=RamLayout(False)
  return bytes(self.read(data,b+k) for b,n,_ in old.regions for k in range(n) if self.supports(b+k))

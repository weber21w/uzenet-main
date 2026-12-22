"""Replace the remaining 7800 clips with original arcade-ROM ADPCM captures."""
import argparse,hashlib,importlib.util,json,struct,wave,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--base',type=Path,default=ROOT/'default/audio-complete-v3')
 p.add_argument('--captures',type=Path,default=ROOT/'default/arcade-complete')
 p.add_argument('--out',type=Path,default=ROOT/'default/audio-complete')
 a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 spec=importlib.util.spec_from_file_location('codec',ROOT/'audio/megabomber-reference/adpcm_codec.py');codec=importlib.util.module_from_spec(spec);spec.loader.exec_module(codec)
 base=(a.base/'JOUST.SFX').read_bytes();assert base[:8]==b'JOUST4\0\3'
 old=json.loads((a.base/'manifest.json').read_text());capture=json.loads((a.captures/'manifest.json').read_text());refs={r['name']:r for r in capture['captures']}
 replacements={3:'player-fade',8:'platform-dissolve',13:'rider-mount'}
 entries=[];payload=bytearray();rows=[];offset=336
 for index in range(19):
  begin,size,count,flags,crc=struct.unpack_from('<IIHHI',base,32+index*16);packed=base[begin:begin+size]
  assert not flags and zlib.crc32(packed)==crc
  row=dict(old['samples'][index])
  if index in replacements:
   name=replacements[index];r=refs[name];source=a.captures/r['file']
   assert hashlib.sha256(source.read_bytes()).hexdigest()==r['wav_sha256']
   with wave.open(str(source),'rb') as w:assert w.getframerate()==15180 and w.getsampwidth()==1;pcm=w.readframes(w.getnframes())
   packed=codec.encode_adpcm4_fast16(pcm);count=len(pcm);decoded=codec.decode_adpcm4_fast16(packed,count)
   row=dict(index=index,name='arcade-'+name,source='original arcade sound ROM via MAME 6800 core',sound_rom_sha256=capture['rom_sha256'],source_sha256=r['wav_sha256'],command_events=r['events'],loop_verified=False,rms_error=(sum((x-y)**2 for x,y in zip(pcm,decoded))/count)**.5)
   with wave.open(str(a.out/(row['name']+'.wav')),'wb') as w:w.setparams((1,1,15180,count,'NONE','uncompressed'));w.writeframes(decoded)
  elif index==11:
   # Remove only the existing game-start recording's quiet tail, retaining
   # a 30 ms margin. Preserve the original encoded prefix byte-for-byte.
   decoded=codec.decode_adpcm4_fast16(packed,count)
   end=max(i for i,v in enumerate(decoded) if abs(v-128)>3)+1+round(.03*15180)
   end=min(count,(end+1)&~1);packed=packed[:end//2];count=end
   row['quiet_tail_trimmed_samples']=old['samples'][index]['samples']-count
  assert count==len(packed)*2 and count<=65534
  checksum=zlib.crc32(packed);entries.append(struct.pack('<IIHHI',offset,len(packed),count,0,checksum));payload.extend(packed)
  row.update(offset=offset,bytes=len(packed),samples=count,duration_seconds=count/15180,crc32=f'{checksum:08x}');rows.append(row);offset+=len(packed)
 body=b''.join(entries)+payload;pack=struct.pack('<8sHHII12s',b'JOUST4\0\3',15180,19,offset,zlib.crc32(body),bytes(12))+body
 assert len(pack)==offset<=131072,offset
 (a.out/'JOUST.SFX').write_bytes(pack)
 report=dict(format_version=3,codec='megabomber-adpcm4-fast16',sample_rate=15180,capacity=131072,bytes=len(pack),spare_bytes=131072-len(pack),sha256=hashlib.sha256(pack).hexdigest(),samples=rows,note='No 7800 recordings remain. Arcade player transporter fade replaces invulnerability; cliff destroyer replaces platform dissolve; rider mount replaces cheep. Fade capture stops at 2.8 seconds; cliff capture follows its original 90-tick allocation. Original 7800 scheduling remains; these are finite recordings, not soundboard emulation.')
 (a.out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(len(pack),'bytes,',131072-len(pack),'spare')
if __name__=='__main__':main()

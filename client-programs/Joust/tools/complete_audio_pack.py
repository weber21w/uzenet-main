"""Fill three unmapped effects with captures of the actual 7800 ROM.

Keep all used arcade recordings. Replace unused catalog slots 3, 8, 13;
version 2 distinguishes the changed catalog from existing version 1 packs.
"""
import argparse,array,hashlib,importlib.util,json,struct,subprocess,wave,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
RATE=15180

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--base',type=Path,default=ROOT/'default/audio-preview')
 p.add_argument('--captures',type=Path,default=ROOT/'default/rom-audio')
 p.add_argument('--out',type=Path,default=ROOT/'default/audio-complete')
 a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 spec=importlib.util.spec_from_file_location('codec',ROOT/'audio/megabomber-reference/adpcm_codec.py')
 codec=importlib.util.module_from_spec(spec);spec.loader.exec_module(codec)
 base=(a.base/'JOUST.SFX').read_bytes();assert base[:8]==b'JOUST4\0\1'
 original=json.loads((a.base/'manifest.json').read_text())
 captured=json.loads((a.captures/'manifest.json').read_text())
 effects={v['id']:v for v in captured['effects']}
 replacements={3:10,8:14,13:17};entries=[];payload=bytearray();catalog=[];offset=336
 for index in range(19):
  begin,size,count,flags,crc=struct.unpack_from('<IIHHI',base,32+index*16)
  packed=base[begin:begin+size];assert not flags and zlib.crc32(packed)==crc
  row=dict(original['samples'][index])
  if index in replacements:
   effect=replacements[index];ref=effects[effect];source=a.captures/ref['file']
   assert ref['ended'] and hashlib.sha256(source.read_bytes()).hexdigest()==ref['sha256']
   # DC removal and one fixed gain preserve relative volume between effects.
   raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(source),'-af','highpass=f=20,volume=2','-ac','1','-ar',str(RATE),'-f','f32le','pipe:1'])
   samples=array.array('f',raw);clipped=sum(abs(v)>=1 for v in samples)
   assert not clipped,(effect,clipped)
   pcm=bytes(max(0,min(255,round(128+v*127))) for v in samples)
   if len(pcm)&1:pcm+=pcm[-1:]
   packed=codec.encode_adpcm4_fast16(pcm);count=len(pcm)
   decoded=codec.decode_adpcm4_fast16(packed,count)
   row=dict(index=index,name='7800-'+ref['name'],source='original ROM via ProSystem',sound_id=effect,source_sha256=ref['sha256'],rom_sha256=captured['rom_sha256'],core_sha256=captured['core_sha256'],loop_verified=False,rms_error=(sum((x-y)**2 for x,y in zip(pcm,decoded))/count)**.5,clipped_samples=clipped)
   with wave.open(str(a.out/(row['name']+'.wav')),'wb') as w:w.setparams((1,1,RATE,count,'NONE','not compressed'));w.writeframes(decoded)
  size=len(packed);crc=zlib.crc32(packed)
  assert count==size*2 and count<=65534
  entries.append(struct.pack('<IIHHI',offset,size,count,0,crc));payload.extend(packed)
  row.update(offset=offset,bytes=size,samples=count,duration_seconds=count/RATE,crc32=f'{crc:08x}');catalog.append(row);offset+=size
 body=b''.join(entries)+payload
 pack=struct.pack('<8sHHII12s',b'JOUST4\0\2',RATE,19,offset,zlib.crc32(body),bytes(12))+body
 assert len(pack)==offset<=131072,len(pack)
 (a.out/'JOUST.SFX').write_bytes(pack)
 report=dict(format_version=2,codec='megabomber-adpcm4-fast16',sample_rate=RATE,capacity=131072,bytes=len(pack),spare_bytes=131072-len(pack),sha256=hashlib.sha256(pack).hexdigest(),samples=catalog,note='Arcade samples retained; three missing effects captured from the original 7800 ROM. Skid remains the previous audition crop; continuous looping is not yet implemented.')
 (a.out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n');print(len(pack),'bytes;',131072-len(pack),'spare')

if __name__=='__main__':main()

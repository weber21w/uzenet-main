"""Re-encode an existing JOUST.SFX at the mixer's 262-samples-per-field rate.

Packs built for 253 samples per field (15,180 Hz) would play 3.6% sharp and
fast. Each clip is decoded, resampled with FFmpeg and encoded again; catalog
order and metadata are kept. Prefer the original build tools when their
captures are available.
"""
import argparse,hashlib,importlib.util,json,struct,subprocess,wave,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
RATE=15720

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('directory',type=Path,nargs='?',default=ROOT/'default/audio-complete')
 a=p.parse_args()
 spec=importlib.util.spec_from_file_location('codec',ROOT/'audio/megabomber-reference/adpcm_codec.py')
 codec=importlib.util.module_from_spec(spec);spec.loader.exec_module(codec)
 base=(a.directory/'JOUST.SFX').read_bytes();manifest=json.loads((a.directory/'manifest.json').read_text())
 magic,old,number,length,crc,reserved=struct.unpack_from('<8sHHII12s',base)
 assert magic[:7]==b'JOUST4\0' and number==19 and length==len(base) and zlib.crc32(base[32:])==crc
 if old==RATE:raise SystemExit(f'Pack is already encoded at {RATE} Hz.')
 entries=[];payload=bytearray();offset=336
 for index,row in enumerate(manifest['samples']):
  begin,size,count,flags,check=struct.unpack_from('<IIHHI',base,32+index*16);packed=base[begin:begin+size]
  assert not flags and zlib.crc32(packed)==check
  pcm=codec.decode_adpcm4_fast16(packed,count)
  pcm=subprocess.run(['ffmpeg','-v','error','-f','u8','-ar',str(old),'-ac','1','-i','pipe:0','-ar',str(RATE),'-f','u8','pipe:1'],input=bytes(pcm),check=True,capture_output=True).stdout
  if len(pcm)&1:pcm+=pcm[-1:]
  count=len(pcm);assert count<=65534
  packed=codec.encode_adpcm4_fast16(pcm);decoded=codec.decode_adpcm4_fast16(packed,count);check=zlib.crc32(packed)
  if (a.directory/(row['name']+'.wav')).exists():
   with wave.open(str(a.directory/(row['name']+'.wav')),'wb') as w:w.setparams((1,1,RATE,count,'NONE','not compressed'));w.writeframes(bytes(decoded))
  entries.append(struct.pack('<IIHHI',offset,len(packed),count,0,check));payload.extend(packed)
  row.update(offset=offset,bytes=len(packed),samples=count,duration_seconds=count/RATE,crc32=f'{check:08x}',resampled_from=old,resample_rms_error=(sum((x-y)**2 for x,y in zip(pcm,decoded))/count)**.5)
  offset+=len(packed)
 body=b''.join(entries)+payload;pack=struct.pack('<8sHHII12s',magic,RATE,19,offset,zlib.crc32(body),reserved)+body
 assert len(pack)==offset<=131072,offset
 (a.directory/'JOUST.SFX').write_bytes(pack)
 manifest.update(sample_rate=RATE,bytes=len(pack),spare_bytes=131072-len(pack),sha256=hashlib.sha256(pack).hexdigest())
 (a.directory/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');print(len(pack),'bytes;',131072-len(pack),'spare')

if __name__=='__main__':main()

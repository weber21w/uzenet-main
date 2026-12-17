"""Convert isolated NES driver traces to fixed DDS frames, with lossless RLE.

The synthesis matches Contra's small four-voice mixer, not a full NES APU.
Original software envelopes, note sequencing, duty and DAC changes are retained.
"""
import csv,hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port';CAP=ROOT/'assets/nes-audio'
NOISE=[1,1,1,1,1,1,1,1,2,2,3,4,7,9,18,36]
def hot(r):
 active=r[24];v=bytearray(16)
 for ch in range(2):
  off=4*ch;t=r[off+2]|((r[off+3]&7)<<8)
  step=round(465928/(t+1))if t>=8 else 0
  struct.pack_into('<H',v,off,step);v[off+2]=2*(r[off]&15);v[off+3]=[32,64,128,192][r[off]>>6]
  if not(active&((1<<ch)|(1<<(ch+5)))):v[off+2]=255
 t=r[10]|((r[11]&7)<<8);struct.pack_into('<H',v,8,round(232964/(t+1))if t>=2 else 0)
 v[10]=(255 if active&4 and r[8]&127 else 0)
 # Tri gate 255 is audible. 254 denotes a channel not claimed by this cue.
 if not(active&4):v[10]=254
 v[11]=r[12]&15 if active&(8|128)else 255;v[12]=NOISE[r[14]&15];v[13]=r[14]&128
 v[14]=96+(r[17]>>1)if active&16 else 255
 v[15]=r[25]
 return bytes(v)
def compress(frames):
 data=bytearray();events=[];last=None;count=0;start=0
 for i,v in enumerate(frames):
  # Reset strobes only occur on the first frame of a run.
  if last is not None and v[:15]==last[:15]and v[15]==0 and count<255:
   count+=1;data[start]=count
  else:
   start=len(data);mask=sum(1<<n for n in range(16)if last is None or(n==15 and v[n])or(n<15 and v[n]!=last[n]))
   data+=bytes([1])+struct.pack('<H',mask)+bytes(v[n]for n in range(16)if mask&(1<<n))
   events.append((i,start));last=v;count=1
 data+=bytes([0]);return data,events
def generate():
 table=bytearray(39*4);payload=bytearray();report=[];intern={}
 for info in csv.DictReader((CAP/'cues.csv').open()):
  cue=int(info['cue'])
  if cue in(16,31,32):continue # Reserved pointers to $e17f, not real sounds.
  raw=(CAP/f'cue-{cue}.bin').read_bytes();frames=[hot(raw[i:i+26])for i in range(0,len(raw),26)]
  loop=int(info['loop_start']);prefix=[]
  if loop>=0:
   # Separate at the exact repeated driver-state boundary. The repeated final
   # frame duplicates loop_start and is excluded from the loop body.
   prefix,events=compress(frames[:loop]);body,bod_ev=compress(frames[loop:-1]);data=prefix[:-1]+body
   repeat=len(prefix)-1
  else:data,events=compress(frames);repeat=0xffff
  key=bytes(data)
  if key in intern:offset=intern[key]
  else:offset=len(payload);intern[key]=offset;payload+=data
  struct.pack_into('<HH',table,cue*4,offset,offset+repeat if repeat!=0xffff else 0xffff)
  report.append({'nes_cue':cue,'frames':len(frames),'loop_start_frame':loop,'offset':offset,'bytes':len(data)})
 assert len(payload)<24576,len(payload)
 payload+=bytes((-len(payload))%64)
 (OUT/'AUDIO.DAT').write_bytes(payload)
 (OUT/'audio_data.s').write_text('.section .progmem.data\n.global wolf_audio_table\nwolf_audio_table:\n'+''.join(' .byte '+','.join(map(str,table[i:i+16]))+'\n'for i in range(0,len(table),16)))
 (OUT/'audio_assets.h').write_text('#pragma once\n#define OW_AUDIO_BYTES '+str(len(payload))+'u\n')
 record={'source':json.loads((CAP/'source.json').read_text()),'payload_bytes':len(payload),'sha256':hashlib.sha256(payload).hexdigest(),'frame_hz':60,'format':'RLE delta: duration,16-bit mask,changed DDS bytes; zero=end; table holds start/loop offsets','cues':report,'synthesis_limitations':'Contra DDS pulse/triangle and HSYNC-rate noise; not cycle-accurate 2A03'}
 (OUT/'audio-assets.json').write_text(json.dumps(record,indent=2)+'\n')
 return record
if __name__=='__main__':print(json.dumps(generate(),indent=2))

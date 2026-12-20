"""Lossless cue/decode fixtures and audible AVR playback; not game simulation."""
import hashlib,json,struct,wave
from build_audio import CAP,hot
from check import Emulator,OUT

def normalize(v):
 v=bytearray(v)
 for gate in (2,6,11):
  if v[gate]==255:v[gate]=0
 if v[10]==254:v[10]=0
 if v[14]==255:v[14]=96
 return bytes(v)
def main():
 meta=json.loads((OUT/'audio-assets.json').read_text());data=(OUT/'AUDIO.DAT').read_bytes();host=0;avr=0
 # Every extracted frame must survive delta/RLE storage, including reset strobes.
 for cue in meta['cues']:
  raw=(CAP/f"cue-{cue['nes_cue']}.bin").read_bytes();expected=[hot(raw[i:i+26])for i in range(0,len(raw),26)]
  if cue['loop_start_frame']>=0:expected=expected[:-1]
  pos=cue['offset'];state=bytearray(16);decoded=[]
  while data[pos]:
   hold=data[pos];mask=struct.unpack_from('<H',data,pos+1)[0];pos+=3;state[15]=0
   for n in range(16):
    if mask&(1<<n):state[n]=data[pos];pos+=1
   decoded.append(bytes(state));state[15]=0;decoded.extend([bytes(state)]*(hold-1))
  assert decoded==expected,('RLE cue',cue['nes_cue'])
  host+=len(expected)
 e=Emulator(OUT/'audio-check');a=e.api
 try:
  a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(180)
  assert not e.read('wolf_error')and e.read('wolf_audio_loaded')
  assert e.read('ApuNoiseLfsr',2)!=0,'Noise oscillator was not seeded'
  # Real 60Hz title playback supplies the exported audio sample, not the fixture.
  audio=bytearray();under=e.read('wolf_audio_underruns');f0=e.read('wolf_audio_frames',2)
  for i in range(180):
   a.frames(1);scope=a.command('AUDIO_SCOPE SOURCE 262');audio.extend(scope['samples'])
   assert scope['rail_low']==scope['rail_high']==0,scope
  with wave.open(str(OUT/'nes-title-avr.wav'),'wb')as wav:
   wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(15734);wav.writeframes(audio)
  assert e.read('wolf_audio_underruns')==under
  assert 179<=(e.read('wolf_audio_frames',2)-f0)&65535<=181
  assert max(audio)-min(audio)>20
  # Isolate the production decoder at its actual caller and compare all frames.
  def enter():
   a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfAudioPump"]//2}');a.wait()
  enter();e.write('video_ready',0);e.write('audio_head',0);e.write('audio_tail',0)
  # The decoder is stepped independently of real fields below. Keep a
  # neutral, indefinite presentation fixture so title-idle transitions cannot
  # stop the cue under test. The real title playback above remains unchanged.
  a.command(f'WRITE_MEM SRAM {e.sym["old_dirty"]&4095} 33 33 0 0 0 0 0 255')
  for cue in meta['cues']:
   raw=(CAP/f"cue-{cue['nes_cue']}.bin").read_bytes();expected=[hot(raw[i:i+26])for i in range(0,len(raw),26)]
   loop=cue['loop_start_frame'];count=len(expected)+64 if loop>=0 else len(expected)+2
   e.write('audio_music',cue['nes_cue']+1)
   e.write('audio_streams',bytes(44));e.write('audio_result',0)
   for frame in range(count):
    e.write('wolf_audio_ready',0)
    a.command('STEP_OUT');a.wait()
    actual=a.memory('SRAM',e.sym['wolf_audio_frame'],16)
    index=frame if frame<len(expected)-(1 if loop>=0 else 0) else(loop+(frame-loop)%(len(expected)-1-loop)if loop>=0 else len(expected)-1)
    wanted=bytearray(normalize(expected[index]))
    if frame>=len(expected)and loop<0:wanted[15]=0
    assert actual==wanted,('AVR cue',cue['nes_cue'],frame,list(actual),list(wanted))
    avr+=1;enter()
   print('NES cue',cue['nes_cue'],'AVR frames',count,'matched',flush=True)
  report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),'captured_driver_frames_losslessly_decoded':host,'actual_avr_decoder_frames':avr,'cue_count':len(meta['cues']),'title_playback_fields':180,'title_underruns':0,'pwm_sample_range':[min(audio),max(audio)],'playback_wav':'nes-title-avr.wav','scope':'Isolated NES audio asset/decoder fixtures plus real-time AVR title playback; no claim of full 2A03 waveform accuracy'}
  (OUT/'audio-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
 finally:e.close()
if __name__=='__main__':main()

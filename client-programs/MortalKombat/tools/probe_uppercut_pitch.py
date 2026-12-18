"""Native audio of P2's uppercut on each male fighter, to measure the scream's pitch."""
import ctypes as C,hashlib,json,struct
from pathlib import Path
import numpy as np
from capture_reference import capture,EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';rows=[]
IDS={'johnny-cage':81,'kano':84,'sub-zero':81,'raiden':85,'scorpion':82}
rom=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(rom).hexdigest()==EXPECTED
for name,ident in IDS.items():
 cue=[]
 def experiment(core,advance,saved,device):
  core.retro_get_memory_data.argtypes=[C.c_uint];core.retro_get_memory_data.restype=C.c_void_p;mem=core.retro_get_memory_data(2)
  def word(a):return int.from_bytes(C.string_at(mem+a,2),'little')
  def put(a,v):C.memmove(mem+a,struct.pack('<H',v&65535),2)
  for _ in range(180):advance([])
  for port in (0,1):core.retro_set_controller_port_device(port,1)
  for a,v in ((0xcab6,120),(0xcbb6,120),(0xcb48,442),(0xcb4a,0),(0xcc48,482),(0xcc4a,0)):put(a,v)
  for t in range(140):
   keys=[5] if 10<=t<45 else []
   if 20<=t<24:keys=[5,1]
   advance([],keys)
   if word(0xfa32)==ident:cue.append(180+t)
 a,n,period=struct.unpack_from('>IHH',rom,0x281c50+ident*8);a&=0xffffff;sound=[]
 for mute in (0,1):
  folder=f'uppercut-pitch-{name}-{mute}';cue.clear()
  capture(end=0,start=0,output=folder,resume=R/f'build/strikes-{name}/final.state',audio=True,experiment=experiment,rom_patches=[dict(offset=a,expected=rom[a:a+n].hex(),replacement='00'*n)] if mute else None)
  D=R/'build'/folder;meta=json.loads((D/'audio.json').read_text());rate=meta['sample_rate'];sound.append(np.frombuffer((D/'audio.pcm').read_bytes(),'<i2').reshape(-1,2).astype(float).mean(1))
 # Only the voice differs between the captures.
 y=sound[0]-sound[1];offsets=np.r_[0,np.cumsum([n for f,n in meta['frames']])];start=int(np.flatnonzero(abs(y)>0)[0]);stop=int(np.flatnonzero(abs(y)>0)[-1]);y=y[start:stop]
 use=3500;pcm=np.frombuffer(rom[a:a+n],np.int8).astype(float);best=(0,)
 for r in np.arange(6500,14000,10):
  x=np.interp(np.arange(0,use,r/rate),np.arange(n),pcm);x=x-x.mean()
  for lag in (0,):
   z=y[:len(x)+400];size=1<<(len(x)+len(z)).bit_length();dot=np.fft.irfft(np.fft.rfft(z,size)*np.conj(np.fft.rfft(x,size)),size)[:400];e=np.sqrt((z[:len(x)]**2).sum()*(x*x).sum());best=max(best,(float(dot.max()/e),float(r)))
 rows.append(dict(fighter=name,native_id=ident,native_address=a,native_bytes=n,period=period,measured_rate_hz=best[1],correlation=best[0],isolated_samples=stop-start,cue_fields=len(cue)));print(rows[-1],flush=True)
(O/'native-uppercut-pitch.json').write_text(json.dumps(dict(source_sha256=EXPECTED,method=__doc__,cases=rows),indent=2))

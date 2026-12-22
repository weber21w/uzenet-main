"""Execute the checksum-matching arcade sound ROM and capture arcade effects.

Requires Macroassembler AS (asl and p2bin); the pinned host CPU core is fetched
into the output reference folder, never built into the AVR game.
"""
import argparse,array,hashlib,json,shutil,subprocess,urllib.request,wave,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
CPU_REV='993403d0332946b8aa6abab56fbd9864498790a1'
SOUND_REV='87e22aab945709fa107df609c0efcb839a17c1f9'
CLOCK=3579545/4
RATE=15180
CASES={
 'ptero-intro':[(0,0x24),(.5,0x25)],
 'ptero-attack':[(0,0x24),(2,0)],
 'skid-start':[(0,0x26)],
 'skid-release':[(0,0x27)],
 'footstep':[(0,0x22)],
 'player-fade':[(0,0x14),(2.8,0)],
 'platform-dissolve':[(0,0x19),(1.5,0)],
 'rider-mount':[(0,0x0c)],
 'extra-life':[(0,0x0b)],
}
def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--assembler-dir',type=Path,required=True)
 p.add_argument('--out',type=Path,default=ROOT/'default/arcade-complete')
 a=p.parse_args();out=a.out.resolve();ref=out/'reference';ref.mkdir(parents=True,exist_ok=True)
 urls={'VSNDRM4.ASM':f'https://raw.githubusercontent.com/synamaxmusic/joust/{SOUND_REV}/VSNDRM4.ASM'}
 urls.update({name:f'https://raw.githubusercontent.com/libretro/mame2003-plus-libretro/{CPU_REV}/src/cpu/m6800/{name}' for name in ['m6800.c','m6800.h','6800ops.c','6800tbl.c']})
 for name,url in urls.items():
  path=ref/name
  if not path.exists():path.write_bytes(urllib.request.urlopen(url).read())
 for name in ['osd_cpu.h','cpuintrf.h','state.h','memory.h','mamedbg.h']:
  shutil.copyfile(ROOT/'tools/arcade_sound_core_shims'/name,ref/name)
 subprocess.run([str(a.assembler_dir.resolve()/'asl'),'VSNDRM4.ASM','-o','sound.p','-L'],cwd=ref,check=True,stdout=subprocess.DEVNULL)
 subprocess.run([str(a.assembler_dir.resolve()/'p2bin'),'sound.p','sound.bin','-l','00','-r','$F000-$FFFF'],cwd=ref,check=True,stdout=subprocess.DEVNULL)
 rom=(ref/'sound.bin').read_bytes();assert len(rom)==4096 and zlib.crc32(rom)==0xf1835bdd
 runner=ref/'capture'
 subprocess.run(['gcc','-O2','-I'+str(ref),str(ROOT/'tools/arcade_sound_capture.c'),str(ref/'m6800.c'),'-o',str(runner)],check=True)
 report=dict(sound_source_revision=SOUND_REV,cpu_core_revision=CPU_REV,cpu_family='MAME 6800/6808',cpu_clock_hz=CLOCK,rom_crc32='f1835bdd',rom_sha256=hashlib.sha256(rom).hexdigest(),sample_rate=RATE,filter='highpass=f=20,lowpass=f=6500',gain=.32,tail_seconds=.03,ffmpeg=subprocess.check_output(['ffmpeg','-version'],text=True).splitlines()[0],source_files={name:dict(url=url,sha256=hashlib.sha256((ref/name).read_bytes()).hexdigest()) for name,url in urls.items()},captures=[])
 for name,events in CASES.items():
  raw=out/(name+'.u8')
  args=[str(runner),str(ref/'sound.bin'),str(raw),str(round(CLOCK*5))]+[f'{round(t*CLOCK)}:{code}' for t,code in events]
  stats=json.loads(subprocess.check_output(args,text=True))
  floats=array.array('f',subprocess.check_output(['ffmpeg','-v','error','-f','u8','-ar',str(round(CLOCK)),'-ac','1','-i',str(raw),'-af',report['filter'],'-ar',str(RATE),'-f','f32le','pipe:1']))
  assert stats['dac_writes'] and any(abs(v)>.01 for v in floats)
  # Keep onset timing and a 30 ms quiet tail after the last meaningful DAC audio.
  end=max(i for i,v in enumerate(floats) if abs(v)>.002)+1+round(.03*RATE)
  assert end<len(floats)-RATE//2,('Capture did not settle',name)
  floats=floats[:end];peak=max(abs(v*.32) for v in floats);assert peak<1
  pcm=bytes(max(0,min(255,round(128+v*.32*127))) for v in floats)
  if len(pcm)&1:pcm+=pcm[-1:]
  path=out/(name+'.wav')
  with wave.open(str(path),'wb') as w:w.setparams((1,1,RATE,len(pcm),'NONE','uncompressed'));w.writeframes(pcm)
  row=dict(name=name,events=[dict(seconds=t,command=code) for t,code in events],stats=stats,raw_sha256=hashlib.sha256(raw.read_bytes()).hexdigest(),wav_sha256=hashlib.sha256(path.read_bytes()).hexdigest(),samples=len(pcm),duration_seconds=len(pcm)/RATE,filtered_peak_after_gain=peak,file=path.name)
  report['captures'].append(row);print(name,row['duration_seconds'],stats['dac_writes'],flush=True)
 (out/'manifest.json').write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()

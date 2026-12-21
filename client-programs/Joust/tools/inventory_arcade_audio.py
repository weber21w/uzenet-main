"""Inventory the existing arcade WAV masters without modifying/extracting them."""
import argparse,hashlib,json,wave,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--archive',type=Path,default=ROOT.parent/'demos/joust-full-quality.zip');args=p.parse_args()
entries=[]
with zipfile.ZipFile(args.archive) as archive:
 for item in archive.infolist():
  if not item.filename.lower().endswith('.wav'):continue
  with archive.open(item) as stream,wave.open(stream,'rb') as wav:
   entries.append(dict(name=item.filename,bytes=item.file_size,channels=wav.getnchannels(),sample_rate=wav.getframerate(),bits=wav.getsampwidth()*8,frames=wav.getnframes(),duration_seconds=round(wav.getnframes()/wav.getframerate(),4)))
report=dict(archive=str(args.archive.resolve()),sha256=hashlib.sha256(args.archive.read_bytes()).hexdigest(),wav_count=len(entries),samples=entries,existing_pcm_directory=str(ROOT/'data/pcm'),note='Original masters retained in place. No encoding, trimming or production audio backend enabled.')
(ROOT/'generated/arcade-audio-inventory.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))

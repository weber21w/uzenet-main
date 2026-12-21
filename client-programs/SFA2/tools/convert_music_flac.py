"""Mono listening copies, averaging both source channels before FLAC encoding."""
import json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];source=R/'assets/music';out=source/'flac';out.mkdir(exist_ok=True)
def info(p):
 return json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','a:0','-show_entries','stream=sample_rate,channels','-of','json',str(p)],text=True))['streams'][0]
def pcm_hash(p,filters=()):
 return subprocess.check_output(['ffmpeg','-v','error','-i',str(p),'-map','0:a:0',*filters,'-c:a','pcm_s16le','-f','hash','-hash','sha256','-'],text=True).strip()
records=[]
sources=sorted(source.glob('*.genh'))
if not sources:raise SystemExit('No GENH sources present; existing mono FLAC tracks are the build inputs. Conversion records were left unchanged.')
for i,p in enumerate(sources):
 target=out/(p.stem+'.flac');temp=out/(p.stem+'.tmp.flac')
 original=info(p)
 assert original['channels'] in (1,2),('Unexpected channel layout',p,original)
 filters=['-af','pan=mono|c0=0.5*c0+0.5*c1,aformat=sample_fmts=s16'] if original['channels']==2 else ['-af','aformat=sample_fmts=s16']
 expected=dict(original,channels=1);before=pcm_hash(p,filters)
 if not (target.exists() and info(target)==expected and pcm_hash(target)==before):
  subprocess.run(['ffmpeg','-v','error','-y','-i',str(p),'-map','0:a:0',*filters,'-c:a','flac','-sample_fmt','s16','-compression_level','8',str(temp)],check=True)
  assert info(temp)==expected and pcm_hash(temp)==before,('Conversion differs',p)
  temp.replace(target)
 records.append(dict(source=p.name,output=target.name,**expected,source_channels=original['channels'],decoded_pcm_sha256=before.split('=')[1],bytes=target.stat().st_size))
 print(f'{i+1}: {target.name} verified',flush=True)
report=dict(passed=True,mix='mono = 0.5 * left + 0.5 * right',tracks=len(records),total_bytes=sum(r['bytes'] for r in records),files=records)
(out/'conversion-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='files'}))

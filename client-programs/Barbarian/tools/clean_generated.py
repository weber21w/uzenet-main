"""Remove reproducible intermediates; retain ROMs, symbols, artwork and evidence."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--history-copies',action='store_true',help='Remove byte-identical downloaded verification copies')
p.add_argument('--report',type=Path,default=R/'build/clean-generated.json')
args=p.parse_args();targets={}
def add(path,reason):
    assert not path.is_symlink(),path
    resolved=path.resolve(strict=True)
    assert resolved.is_relative_to(R) and resolved!=R,(path,resolved)
    targets[resolved]=reason
default=R/'default'
for base in (default,default/'sfa'):
    if base.is_dir():
        for path in base.iterdir():
            if path.is_file() and (path.suffix=='.o' or re.fullmatch(r'\d+-fixed\.s',path.name)):
                add(path,'generated object or preprocessed assembly')
for name in ('Barbarian.eep','sfa/probe.elf'):
    path=default/name
    if path.is_file():add(path,'obsolete generated build output')
dep=default/'dep'
if dep.is_dir():
    for path in dep.iterdir():
        if path.is_file() and path.name.endswith('.o.d'):add(path,'legacy generated dependency')
for directory,dirs,files in os.walk(R,followlinks=False):
    base=Path(directory)
    dirs[:]=[d for d in dirs if d not in {'.git','.codex-remote-attachments','reference'}
             and not d.startswith('publication-') and not (base/d).is_symlink()]
    if '__pycache__' in dirs:
        cache=base/'__pycache__'
        if not any(path.is_symlink() for path in cache.rglob('*')):add(cache,'reproducible Python cache')
        dirs.remove('__pycache__')
duplicates=[]
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
if args.history_copies:
    for stage in (R/'build').glob('publication-*'):
        if not stage.is_dir() or stage.is_symlink():continue
        originals=[path for path in stage.iterdir() if path.is_file() and not path.name.startswith('downloaded-')]
        for path in stage.glob('downloaded-*'):
            if not path.is_file() or path.is_symlink():continue
            match=next((candidate for candidate in originals if candidate.stat().st_size==path.stat().st_size
                        and candidate.suffix.lower()==path.suffix.lower() and sha(candidate)==sha(path)),None)
            if match:
                add(path,'byte-identical verification download')
                duplicates.append({'removed':str(path.relative_to(R)),'retained':str(match.relative_to(R)),'sha256':sha(match)})
removed=[];total=0
for path,reason in sorted(targets.items(),key=lambda item:str(item[0])):
    # Recheck the absolute target immediately before each mutation.
    assert path.resolve(strict=True)==path and path.is_relative_to(R) and not path.is_symlink(),path
    count=sum(p.stat().st_size for p in path.rglob('*') if p.is_file()) if path.is_dir() else path.stat().st_size
    if path.is_dir():shutil.rmtree(path)
    else:path.unlink()
    removed.append({'path':str(path.relative_to(R)),'bytes':count,'reason':reason});total+=count
report={'removed_targets':len(removed),'removed_bytes':total,'removed':removed,'verified_duplicates':duplicates}
report_path=args.report.resolve();assert report_path.is_relative_to(R),report_path
report_path.parent.mkdir(parents=True,exist_ok=True)
report_path.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({'removed_targets':len(removed),'removed_MiB':round(total/1048576,2),
                  'verified_duplicate_downloads':len(duplicates),'report':str(report_path)}))

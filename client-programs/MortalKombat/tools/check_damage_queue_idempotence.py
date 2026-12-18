"""Rebuild twice in an isolated tree; never rewrite a ROM used by fixtures."""
import hashlib,json,shutil,subprocess,sys,tempfile
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
names=('MORTALK1.UZE','MK.bin','MK.ALL','MK.DAT','FRONT.DAT','AUDIO.DAT',
       'WORLD.DAT','WORLD_FAST.DAT','REPTILE.DAT','assets.json',
       'recovery_assets.h','combat_assets.h','damage_queue_assets.h','network_compat.h')
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
expected={n:digest(O/n) for n in names}
with tempfile.TemporaryDirectory(prefix='damage-queues-rebuild-',dir=R/'build') as folder:
    root=Path(folder);out=root/'build/actors';out.mkdir(parents=True)
    shutil.copytree(R/'actor_video',root/'actor_video',ignore=shutil.ignore_patterns('__pycache__'))
    shutil.copytree(R/'tools',root/'tools',ignore=shutil.ignore_patterns('__pycache__','vendor'))
    for p in O.iterdir():
        if p.is_file():shutil.copy2(p,out/p.name)
    logs=[]
    for run in range(2):
        result=subprocess.run([sys.executable,str(root/'tools/build_actors.py')],cwd=root,capture_output=True,text=True)
        logs.append(result.stdout+result.stderr)
        (O/'damage-queues-idempotence-build.log').write_text('\n'.join(logs))
        assert result.returncode==0,logs[-1][-6000:]
        actual={n:digest(out/n) for n in names}
        assert actual==expected,('Rebuild differs',run,{n:(expected[n],actual[n]) for n in names if expected[n]!=actual[n]})
        print('Isolated complete rebuild',run+1,'byte-identical',flush=True)
assert all(digest(O/n)==sha for n,sha in expected.items()),'Original candidate changed during isolated builds'
report=dict(passed=True,rom_sha256=expected['MORTALK1.UZE'],full_rebuild_byte_identical=True,
            isolated_full_rebuilds=2,files=expected)
(O/'damage-queues-idempotence-checks.json').write_text(json.dumps(report,indent=2))

#!/usr/bin/env python3
"""Build an isolated pinned Lix reference with unpacked Ubuntu tool packages.

No system installation or administrator privileges are used. The compiler,
libraries and reference checkout live under the supplied work directory.
"""
import argparse,hashlib,json,os,subprocess
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('work',type=Path);p.add_argument('--compiler',type=Path)
a=p.parse_args();work=a.work.resolve();prefix=work/'sysroot'
compiler=a.compiler.resolve() if a.compiler else prefix/'usr/bin/ldc2'
conf=(prefix/'etc/ldc2.conf').read_text()
conf=conf.replace('/usr/lib',str(prefix/'usr/lib')).replace('/usr/include',str(prefix/'usr/include'))
conf=conf.replace('"-link-defaultlib-shared",','"-link-defaultlib-shared", "-preview=shortenedMethods",')
(prefix/'usr/bin/ldc2.conf').write_text(conf)
env=os.environ.copy();libs=str(prefix/'usr/lib/x86_64-linux-gnu')
env['LD_LIBRARY_PATH']=libs+':'+env.get('LD_LIBRARY_PATH','')
env['LIBRARY_PATH']=libs+':'+env.get('LIBRARY_PATH','')
env['PATH']=str(compiler.parent)+':'+str(prefix/'usr/bin')+':'+env['PATH']
env['DUB_HOME']=str(work/'dub-cache')
recipe=work/'LixD/dub.json'
old_recipe=recipe.read_text()
recipe_text=old_recipe.replace(' // isolated Ubuntu link','')
if '"libs-posix": [\n        "allegro_audio",' not in recipe_text:
    recipe_text=recipe_text.replace('"libs-posix": [','"libs-posix": [\n        "allegro_audio",\n        "allegro_font",\n        "allegro",')
if recipe_text!=old_recipe: recipe.write_text(recipe_text)
# Lix names these libraries with Allegro's upstream -5 suffix. Ubuntu's
# extracted packages omit that suffix; supply aliases inside our sysroot.
for name in ('acodec','image','primitives','ttf'):
    directory=prefix/'usr/lib/x86_64-linux-gnu'
    alias=directory/('liballegro_'+name+'-5.so')
    if not alias.exists(): alias.symlink_to('liballegro_'+name+'.so')
subprocess.run([str(compiler),'--version'],env=env,check=True)
subprocess.run([str(prefix/'usr/bin/dub'),'build','--compiler='+str(compiler),'-b','release'],
               cwd=work/'LixD',env=env,check=True)
report=dict(source_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=work/'LixD',text=True).strip(),
            replay_commit=subprocess.check_output(['git','rev-parse','HEAD'],cwd=work/'replays',text=True).strip(),
            binary=str(work/'LixD/bin/lix'),library_path=libs,
            compiler=str(compiler),compiler_version=subprocess.check_output([str(compiler),'--version'],env=env,text=True).splitlines()[0],
            binary_sha256=hashlib.sha256((work/'LixD/bin/lix').read_bytes()).hexdigest(),
            dependencies=json.loads((work/'LixD/dub.selections.json').read_text()),
            verifier_sha256=hashlib.sha256((work/'LixD/src/game/nurse/verify.d').read_bytes()).hexdigest())
(work/'reference.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

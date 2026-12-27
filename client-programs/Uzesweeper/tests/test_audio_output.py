#!/usr/bin/env python3
"""Check that the actual AVR DAC produces non-silent native/copro audio."""
import ast,json,hashlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
tree=ast.parse((ROOT/'tests/test_title_menu.py').read_text());nodes=[]
for n in tree.body:
    if isinstance(n,ast.Try):break
    nodes.append(n)
ns={'__file__':str(ROOT/'tests/test_title_menu.py')};exec(compile(ast.Module(body=nodes,type_ignores=[]),'audio-fixture','exec'),ns)
a=ns['a'];cases=[]
for route in [0,7]:
    g=ns['Game'](f'output-{route}',route)
    try:
        g.run(100);g.cmd('AUDIO_SCOPE ENABLE');g.cmd('AUDIO_SCOPE CLEAR');g.run(90)
        data=g.cmd('AUDIO_SCOPE SOURCE 4096')
        assert data['count']>1000 and data['max']>data['min']+8,data
        mode=g.byte('pce_mix_mode');assert mode==(0 if route==0 else 1)
        assert (10000<data['rate']<20000) if route==0 else data['rate']>30000
        result={k:v for k,v in data.items() if k!='samples' and k!='values'}
        cases.append({'route':route,'mode':mode,'measurement':result});print('PASS',route,{k:data[k] for k in ['rate','count','min','max']},flush=True)
    finally:g.close()
(a.output/'result.json').write_text(json.dumps({'passed':True,'rom_sha256':hashlib.sha256((ROOT/'default/uzesweeper.uze').read_bytes()).hexdigest(),'cases':cases},indent=2)+'\n')

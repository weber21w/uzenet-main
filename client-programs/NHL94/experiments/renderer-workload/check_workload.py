#!/usr/bin/env python3
"""Check numeric draw requests and a continuously maintained sprite cache."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import zlib

HERE = Path(__file__).resolve().parent

def sha(data):
    return hashlib.sha256(data).hexdigest()

def table_header(t):
    rows = ','.join('{%u,%u,{%u,%u}}' % tuple(r) for r in t['sprite_headers'])
    arrays = ['bench_base', 'arrow_delta', 'marker_frame', 'button_char']
    draw = ','.join('{' + ','.join(map(str,t[k])) + '}' for k in arrays)
    return ('static const nhl_sprite_header numeric_sprite_headers[976]={' + rows + '};\n'
            'static const nhl_draw_tables numeric_draw_tables={' + draw + '};\n')

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--build', type=Path, required=True)
    p.add_argument('--sanitize', action='store_true')
    p.add_argument('--negative-controls', action='store_true')
    a = p.parse_args()
    out = a.build.resolve()
    out.mkdir(parents=True, exist_ok=True)
    manifest = json.loads((HERE/'reference.json').read_text())
    numeric = (HERE/'numeric-tables.json').read_bytes()
    assert sha(numeric) == manifest['numeric_tables_sha256']
    (out/'numeric_tables.h').write_text(table_header(json.loads(numeric)))
    flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-pie', '-no-pie'] if a.sanitize else []
    binary = out/'check_workload'
    def compile_to(binary, sprite, draw):
        subprocess.run(['cc','-std=c11','-O1','-g','-Wall','-Wextra','-Werror',*flags,
                        '-I'+str(out),'-I'+str(HERE),str(HERE/'check_workload.c'),
                        str(sprite),str(draw),'-o',str(binary)],check=True)
    compile_to(binary,HERE/'sprite_workload.c',HERE/'draw_requests.c')
    environment = dict(os.environ)
    if a.sanitize:
        # LeakSanitizer cannot enumerate threads under the sandbox's ptrace.
        # Address/undefined checks remain enabled and stop on their first error.
        options = environment.get('ASAN_OPTIONS','')
        environment['ASAN_OPTIONS'] = options + (':' if options else '') + 'detect_leaks=0:halt_on_error=1'
        options = environment.get('UBSAN_OPTIONS','')
        environment['UBSAN_OPTIONS'] = options + (':' if options else '') + 'halt_on_error=1'
    results = {}
    for name, fixture in manifest['fixtures'].items():
        packed = (HERE/fixture['file']).read_bytes()
        assert sha(packed) == fixture['sha256']
        raw = zlib.decompress(packed)
        assert sha(raw) == fixture['uncompressed_sha256']
        path = out/(name+'.bin')
        path.write_bytes(raw)
        r = subprocess.run([str(binary),str(path)],capture_output=True,text=True,env=environment)
        if r.returncode:
            raise RuntimeError(f'{name}: workload check exited {r.returncode}: {r.stderr}')
        results[name] = json.loads(r.stdout)
        assert results[name]['renderer_updates'] == fixture['renderer_updates']
    controls = {}
    if a.negative_controls:
        mutants = [
            ('omit-button-label','draw_requests.c','if(!v->shootout&&pos){','if(0){','ordered draw request differs'),
            ('old-24-entry-limit','sprite_workload.c','if(c->count==128){','if(c->count==24){','upload row count differs'),
            ('merge-upload-rows','sprite_workload.c','out->count=2;','out->lengths[0]=(uint16_t)(out->lengths[0]+h->row[1]);out->count=1;','upload row count differs'),
        ]
        for name, file, old, new, reason in mutants:
            source = (HERE/file).read_text()
            assert source.count(old)==1
            path = out/(name+'.c')
            path.write_text(source.replace(old,new))
            target = out/name
            compile_to(target,path if file=='sprite_workload.c' else HERE/'sprite_workload.c',
                       path if file=='draw_requests.c' else HERE/'draw_requests.c')
            r = subprocess.run([str(target),str(out/'active.bin')],capture_output=True,text=True,env=environment)
            assert r.returncode==1 and reason in r.stderr, (name,r.returncode,r.stderr)
            controls[name] = dict(rejected=True,diagnostic=r.stderr.strip())
    result = dict(passed=True,sanitized=a.sanitize,leak_detection_enabled=False if a.sanitize else None,
                  cases=results,negative_controls=controls,
                  source_sha256={n:sha((HERE/n).read_bytes()) for n in
                                 ['sprite_workload.c','sprite_workload.h','draw_requests.c','draw_requests.h','check_workload.c']},
                  numeric_tables_sha256=sha(numeric),
                  scope='Per-update original numeric renderer views supply request-generator inputs. '
                        'The cache is initialized once per corpus and consumes those requests continuously; '
                        'expected cache/rows are compared, never injected. No full gameplay-clock or hardware claim.')
    (out/'workload-check.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))

if __name__ == '__main__':
    main()

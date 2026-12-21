"""AVR lookup/reaction vectors and poisoned combat scratch equivalence (WSL).

Optional --baseline points to a preserved fifo_display directory to additionally
compare the complete simulation against the pre-optimization source.
"""
from pathlib import Path
import argparse, hashlib, json, re, subprocess

R=Path(__file__).resolve().parents[1]
O=R/'build/stack-optimization'

def run(*args):
    return subprocess.check_output(list(map(str,args)),cwd=R,text=True,stderr=subprocess.STDOUT)

def native(name,source,extra=()):
    exe=O/name
    run('gcc','-O2','-fpack-struct=1','-I'+str(R/'fifo_display'),
        '-DGAME_SOURCE="'+str(source)+'"',*extra,'tools/test_flash_equivalence.c','-o',exe)
    result=run(exe);(O/(name+'.txt')).write_text(result)
    assert len(result.splitlines())==324
    return result

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--baseline',type=Path)
    args=parser.parse_args();O.mkdir(parents=True,exist_ok=True)
    elf=O/'lookup-test.elf'
    run('avr-gcc','-mmcu=atmega644','-Os','-g','-std=gnu99','-Wall','-Wextra','-Werror',
        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections,--relax',
        'tools/test_combat_lookup_avr.c','fifo_display/combat.S','-o',elf)
    log=run('avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done',
            '-ex','run','-ex','print passed','-ex','print failure','-ex','print comparisons')
    (O/'lookup-test.log').write_text(log)
    assert '$1 = 1' in log and '$2 = 0' in log,log
    count=int(re.search(r'\$3 = (\d+)',log)[1]);assert count==134068
    source=R/'fifo_display/game.c'
    expected=native('native-current',source)
    # Activate just the AVR scratch aliases, while keeping native assets
    # and arithmetic. Production AVR paths are also exercised in CUzeBox.
    scratch=source.read_text()
    for marker in ('    NormalShape *attack','    /* NormalConnect may run',
                   '#define melee ','#define tick_scratch ','#define shot_scratch '):
        old='#ifdef __AVR__\n'+marker
        assert scratch.count(old)==1,marker
        scratch=scratch.replace(old,'#if 1\n'+marker)
    scratch='#include <stdint.h>\nstatic uint8_t walk_cache[256];\n'+scratch
    copy=O/'scratch-game.c';copy.write_text(scratch)
    assert native('native-scratch',copy,['-DCOMBAT_SCRATCH_POISON'])==expected
    if args.baseline:
        assert native('native-baseline',args.baseline.resolve()/'game.c')==expected
    paths=['fifo_display/game.c','fifo_display/main.c','fifo_display/audio.c','fifo_display/combat.S','fifo_display/sequence_moves.h',
           'fifo_display/reactions.h','fifo_display/interactions.h','fifo_display/combat_scratch.h',
           'fifo_display/air_moves.h','fifo_display/normal_impact.h','fifo_display/special_moves.h','fifo_display/fighter_registry.h',
           'tools/test_combat_lookup_avr.c','tools/test_flash_equivalence.c']
    report=dict(passed=True,avr_comparisons=count,matchups=324,ticks_per_matchup=1800,
                poisoned_scratch_matches=True,baseline_matches=True if args.baseline else None,
                source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in paths})
    (O/'helper-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='source_sha256'},indent=2))

if __name__=='__main__':main()

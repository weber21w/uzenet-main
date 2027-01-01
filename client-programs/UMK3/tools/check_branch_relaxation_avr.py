"""Execute each shortened linked branch under every modeled flag combination."""
import argparse,hashlib,json
from pathlib import Path
from check_outlining_avr import Program
from check_artifact_binding import identify_program

ALIASES={'brcs':'brlo','brcc':'brsh'}
PREDICATE={'breq':lambda c:c.z,'brne':lambda c:not c.z,'brlo':lambda c:c.c,'brsh':lambda c:not c.c,'brlt':lambda c:c.s,'brge':lambda c:not c.s,'brmi':lambda c:c.n,'brpl':lambda c:not c.n}

def main():
    p=argparse.ArgumentParser();p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args();out=a.artifacts.resolve();binding=identify_program(out)
    info=json.loads((out/'branch-relaxation.json').read_text());old=Program(out/'branch-reference');new=Program(out);count=0;cycles=[]
    assert info['marked_program_byte_identical']
    assert hashlib.sha256((out/'branch-reference/MK.bin').read_bytes()).hexdigest()==info['reference_program_sha256']
    for site in info['sites']:
        start=old.s[site['start']][0];end=old.s[site['end']][0];target=old.s[site['target']][0];newstart=new.s[site['start']][0];newend=new.s[site['end']][0];newtarget=new.s[site['target']][0]
        assert ALIASES.get(old.c.code[start][1],old.c.code[start][1])==site['condition'] and old.c.code[start][3]==end
        assert end-start==4 and old.c.code[start+2][1]=='rjmp' and old.c.code[start+2][3]==target
        assert newend-newstart==2 and ALIASES.get(new.c.code[newstart][1],new.c.code[newstart][1])==site['inverse'] and new.c.code[newstart][3]==newtarget
        for flags in range(32):
            old.setup(flags);new.setup(flags);fall=bool(PREDICATE[site['condition']](old.c))
            old.c.run(start,end if fall else target);new.c.run(newstart,newend if fall else newtarget)
            assert old.state(False)==new.state(False),(site['start'],flags,'register/flags/memory/stack state changed')
            saved=old.c.cycles-new.c.cycles;assert saved==1,(site['start'],flags,saved);cycles.append(saved);count+=1
    report=dict(passed=True,**binding,cases=count,shortened_branches=len(info['sites']),flag_combinations=32,cycle_savings_min=min(cycles),cycle_savings_max=max(cycles),reference_program_byte_identical_before_shortening=True,reference_program_sha256=info['reference_program_sha256'],branch_report_sha256=hashlib.sha256((out/'branch-relaxation.json').read_bytes()).hexdigest(),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Every linked shortened conditional pair at all32 modeled C/Z/N/S/T flag combinations: correct fallthrough/taken targets, identical registers/flags/SRAM/SP/call state, exactly one cycle saved. No IRQ, numeric-branch ingress or whole-game proof; source exclusions and real-ROM checks remain required.')
    a.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()

"""Attribute linked executable sections to the actual selected build sources."""
import argparse, json, subprocess
from pathlib import Path
from check_fixed_raster import ROOT, sections


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--firmware',type=Path,default=ROOT/'default')
    parser.add_argument('--uzenet-fw',required=True,type=Path)
    parser.add_argument('--asm-runtime',choices=('0','1'),default='1')
    parser.add_argument('--out',type=Path,required=True)
    args = parser.parse_args()
    sources = subprocess.check_output(['make','-s','--no-print-directory','-C',str(ROOT/'default'),
        'UZENET_FW='+str(args.uzenet_fw),'ASM_RUNTIME='+args.asm_runtime,'runtime-sources'],text=True).splitlines()
    owners = {Path(s).stem+'.o':s for s in sources}
    linked = sections(args.firmware/'Gauntlet.map')
    c_units = []
    for owner,source in owners.items():
        if not source.endswith('.c'):
            continue
        code = [dict(section=section,bytes=size,address=address)
                for (obj,section),(address,size) in linked.items()
                if obj==owner and section.startswith(('.text','.init','.fini'))]
        c_units.append(dict(source=source,bytes=sum(v['bytes'] for v in code),sections=code))
    report = dict(project_c_translation_units=len(c_units),
                  linked_c_executable_bytes=sum(v['bytes'] for v in c_units),
                  linked_c_text_routines=sum(sum(s['section'].startswith('.text') for s in u['sections']) for u in c_units),
                  selected_sources=sources,c_units=c_units,
                  scope='Project C compilation in the selected normal build; includes C startup sections. AVR startup/libgcc/libc assembly helpers remain linked.')
    args.out.parent.mkdir(parents=True,exist_ok=True)
    args.out.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('selected_sources','c_units')},indent=2))


if __name__=='__main__':
    main()

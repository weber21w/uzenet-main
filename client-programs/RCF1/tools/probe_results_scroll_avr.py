"""Check the first checker tile against the scrolling background geometry."""
from pathlib import Path
import json
from PIL import Image

def check_results_scroll(api,symbols,directory,pump,require_correct=True):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    name='RcpAnalysisDraw' if 'RcpAnalysisDraw' in symbols else next(n for n in symbols if n.startswith('RcpAnalysisDraw.constprop.'))
    entry=symbols[name]//2
    # GCC's inspected LTO clone removes the constant results pointer.
    phase_reg,first_reg=(24,22) if '.constprop.' in name else (22,20)
    api.command('RUN_TO '+str(entry));api.wait()
    def tick():return int.from_bytes(api.memory('SRAM',symbols['vsync_counter'],2),'little')
    previous=tick();cases=[]
    for repeats in (1,):
        for phase in range(64):
            for _ in range(repeats):
                api.command(f'WRITE_REG R{phase_reg} {phase}');api.command(f'WRITE_REG R{first_reg} 0')
                api.command('STEP_INTO');api.wait()
                api.commands(['RUN_TO '+str(entry),'RUN_FRAMES 1']);api.wait()
                for part in range(6):
                    current=tick();elapsed=(current-previous)&65535
                    if elapsed:pump(elapsed)
                    previous=current
                    path=directory/f'{phase:02}-{part}.bmp';api.command('SCREENSHOT '+str(path))
                    with Image.open(path) as frame:
                        frame=frame.convert('RGB')
                        samples=[[frame.getpixel((round(73+(x+.5)*2.6),37+y))[0] for x in range(8)] for y in range(192)]
                        candidates=[[[255 if (((x-p)//32)^(y//32))&1 else 0 for x in range(8)] for y in range(192)] for p in ((phase-1)&63,phase)]
                        # A field may still show the previous complete phase.
                        # Mixed edge/cache phases must never appear.
                        # This debugger can stop at a native frame-buffer clear
                        # before any Uzebox pixels were captured. Only compare
                        # completed/nonblank pictures; require each phase below.
                        checked=frame.crop((73,37,630,229)).getbbox() is not None
                        passed=any(samples==expected for expected in candidates)
                        cases.append(dict(phase=phase,part=part,checked=checked,passed=passed,
                            differences=[sum(a!=b for r,s in zip(samples,want) for a,b in zip(r,s)) for want in candidates]))
                    pc=api.command('READ_REGS')['pc']
                    if pc==entry:break
                    api.frames(1)
                else:raise AssertionError('Analysis draw took more than six fields')
    report=dict(passed=all(c['passed'] for c in cases if c['checked']) and
        len({c['phase'] for c in cases if c['checked']})==64,cases=cases)
    (directory/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('RESULTS_SCROLL',json.dumps(dict(passed=report['passed'],cases=len(cases),
        checked_frames=sum(c['checked'] for c in cases),
        failed_frames=sum(c['checked'] and not c['passed'] for c in cases))),flush=True)
    if require_correct:assert report['passed'],'Left checker tile differs from background; see results-scroll/results.json'
    return report

"""Recover normal flash through relocation only; preserve gameplay call widths.

All experiments stay in build/. Production layout is installed separately
only after fixed raster and gameplay checks. No compiler/asset limits change.
"""
import argparse,json,random,re,shlex,struct,subprocess
from pathlib import Path
from check_fixed_raster import sections
from emulator_calls import ROOT


def instructions(data):
    result=[];offset=0
    while offset<len(data):
        word=struct.unpack_from('<H',data,offset)[0]
        control=word&0xfe0e
        if control in (0x940c,0x940e):kind='jump' if control==0x940c else 'call';width=4
        elif word&0xf000 in (0xc000,0xd000):kind='jump' if word&0xf000==0xc000 else 'call';width=2
        else:kind=None;width=4 if word&0xfe0f in (0x9000,0x9200) else 2
        result.append((kind,width));offset+=width
    assert offset==len(data)
    return result


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--trials',type=int,default=1800);parser.add_argument('--allow-cold',action='store_true');parser.add_argument('--relocate-spi',action='store_true');parser.add_argument('--spi-all',action='store_true');parser.add_argument('--out',type=Path);parser.add_argument('--seed-current',action='store_true');args=parser.parse_args()
    game=ROOT/'default';out=args.out or ROOT/('build/128k-worst-case-headroom/layout-spi-all' if args.spi_all else 'build/128k-worst-case-headroom/layout-spi' if args.relocate_spi else 'build/128k-worst-case-headroom/layout-cold' if args.allow_cold else 'build/128k-worst-case-headroom/layout');out=out.resolve();out.mkdir(parents=True,exist_ok=True)
    lines=(game/'foreground-layout.ld').read_text().splitlines(keepends=True)
    plan=subprocess.check_output(['make','-s','-n','INCLUDE_DEPS=0','UZENET_FW=/home/datastream/dev/uzenet-master/custom-firmware','-W','player-draw.o','Gauntlet.elf'],cwd=game,text=True)
    commands=[shlex.split(line) for line in plan.splitlines() if line.startswith('"avr-gcc"') and '-Wl,--relax' in line];assert len(commands)==1
    command=commands[0];command[command.index('-o')+1]=str(out/'trial.elf')
    command=[f'-Wl,-Map={out}/trial.map' if arg.startswith('-Wl,-Map=') else f'-Wl,-T,{out}/trial.ld' if arg=='-Wl,-T,foreground-layout.ld' else arg for arg in command]
    baseline_image=(game/'Gauntlet.bin').read_bytes();baseline_map=sections(game/'Gauntlet.map')
    code_keys=[key for key in baseline_map if key[1].startswith('.text.')]
    original={key:instructions(baseline_image[address:address+size]) for key in code_keys for address,size in [baseline_map[key]]}
    def evaluate(layout,check=False):
        (out/'trial.ld').write_text(''.join(layout))
        proc=subprocess.run(command,cwd=game,text=True,capture_output=True)
        if proc.returncode:return None
        subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(out/'trial.elf'),str(out/'trial.bin')],check=True,stdout=subprocess.DEVNULL)
        image=(out/'trial.bin').read_bytes()
        if check:assert image==baseline_image,'Control link differs from canonical binary'
        return image
    assert evaluate(lines,True)==baseline_image
    # Preserve the leading raster/mixer/SPI object order. Only move live
    # foreground placement directives after the fixed NesCacheAccess block.
    cold={'menu.o','bootfs.o','bootfs-io.o','bootstrap.o','front-loader.o','front-menu.o','scene-loader.o','route-loader.o','save-menu.o','save-players.o','error-screen.o','world-loader.o','hero-loader.o','packed-level.o','loader-helpers.o','pause-loader.o'}
    if args.allow_cold and not args.seed_current:
        seed=ROOT/'build/128k-worst-case-headroom/layout/best.ld'
        if seed.exists():lines=seed.read_text().splitlines(keepends=True)
    if args.relocate_spi:
        seed=ROOT/'build/128k-worst-case-headroom/layout-cold/best.ld'
        if seed.exists():lines=seed.read_text().splitlines(keepends=True)
        directive='    *spiram.o(.text.SpiRamReadU8)\n'
        assert lines.count(directive)==1
        lines.remove(directive)
        anchor=next(i for i,line in enumerate(lines) if '*actor-probes.o(.text.MoveMask)' in line)
        lines.insert(anchor,directive)
    if args.spi_all:
        seed=ROOT/'build/128k-worst-case-headroom/layout-spi/best.ld'
        if seed.exists():lines=seed.read_text().splitlines(keepends=True)
        placements={'SpiRamWriteU8':'PlaceContents','SpiRamWriteU16':'Remove','SpiRamReadU16':'FloorVisibleMask','SpiRamReadInto':'FloorVisibleMask','SpiRamWriteFrom':'FloorVisibleMask'}
        for function,target in placements.items():
            directive=f'    *spiram.o(.text.{function})\n'
            assert lines.count(directive)==1
            lines.remove(directive)
            anchor=next(i for i,line in enumerate(lines) if f'(.text.{target})' in line)
            lines.insert(anchor,directive)
    if args.spi_all:
        # Repair near-limit gameplay calls after moving the SPI bodies.
        for function,target in (('QueueDraw','Remove'),('Get','ObjectInsert'),('DragonTail','LevelObject')):
            index=next(i for i,line in enumerate(lines) if f'(.text.{function})' in line)
            directive=lines.pop(index)
            anchor=next(i for i,line in enumerate(lines) if f'(.text.{target})' in line)
            lines.insert(anchor,directive)
    start=next(i for i,line in enumerate(lines) if '*nes-cache.o(.text.NesCacheAccess)' in line)+1
    stop=next(i for i,line in enumerate(lines) if '*(.text.*)' in line)
    slots=[]
    for i in range(start,stop):
        match=re.match(r'\s+\*([^ (]*)\((\.text\.[^)]*)\)\s*$',lines[i])
        if match and any(section==match[2] and (not match[1] or owner==match[1]) for owner,section in code_keys):slots.append(i)
    order=[lines[i] for i in slots];rng=random.Random(20261104+int(args.allow_cold));best_size=len(evaluate(lines));changes=[];valid=0;regressions=0
    (out/'best.ld').write_text(''.join(lines))
    for suffix in ('elf','map','bin'):(out/f'best.{suffix}').write_bytes((out/f'trial.{suffix}').read_bytes())
    for trial in range(args.trials):
        candidate=list(order);a=rng.randrange(len(candidate))
        if trial%4:b=max(0,min(len(candidate)-1,a+rng.choice((-1,1))*rng.randrange(1,45)))
        else:b=rng.randrange(len(candidate))
        if a==b:continue
        candidate.insert(b,candidate.pop(a));layout=list(lines)
        for slot,value in zip(slots,candidate):layout[slot]=value
        image=evaluate(layout)
        if image is None:continue
        valid+=1
        if len(image)>=best_size:continue
        current=sections(out/'trial.map');shortened=0;allowed=True
        for key,old in original.items():
            if key not in current:allowed=False;break
            address,size=current[key];new=instructions(image[address:address+size])
            if len(old)!=len(new):allowed=False;break
            for before,after in zip(old,new):
                if before[0]!=after[0] or (after[1]>before[1] and not (args.allow_cold and key[0] in cold)):allowed=False;break
                shortened+=before[0] is not None and after[1]<before[1]
            if not allowed:break
        if not allowed:regressions+=1;continue
        order=candidate;best_size=len(image)
        record=dict(trial=trial,flash=best_size,saved=len(baseline_image)-best_size,shortened_call_jumps=shortened)
        changes.append(record);print(json.dumps(record),flush=True)
        (out/'best.ld').write_text(''.join(layout))
        for suffix in ('elf','map','bin'):(out/f'best.{suffix}').write_bytes((out/f'trial.{suffix}').read_bytes())
    best_map=sections(out/'best.map');best_image=(out/'best.bin').read_bytes();longer=[];shortened_sites=0
    for key,old in original.items():
        address,size=best_map[key];new=instructions(best_image[address:address+size])
        assert len(old)==len(new),(key,len(old),len(new))
        for index,(before,after) in enumerate(zip(old,new)):
            assert before[0]==after[0],(key,index,before,after)
            if after[1]>before[1]:longer.append(dict(object=key[0],section=key[1],instruction=index))
            if before[0] is not None and after[1]<before[1]:shortened_sites+=1
    assert all(args.allow_cold and row['object'] in cold for row in longer),longer
    report=dict(passed=True,relocated_spi_reader=args.relocate_spi,shortened_sites=shortened_sites,longer_cold_sites=longer,trials=args.trials,valid_links=valid,rejected_call_regressions=regressions,baseline_flash=len(baseline_image),candidate_flash=best_size,saved_bytes=len(baseline_image)-best_size,changes=changes,
        cold_call_growth_allowed=sorted(cold) if args.allow_cold else [],scope='All decoded linked input-section instruction streams retain instruction count and control-transfer kind. No CALL/RCALL or JMP/RJMP gets wider relative to baseline outside explicitly listed cold objects. Fixed raster/mixer instruction widths unchanged; selected foreground SPI reader may relocate without changing its instructions; final opcode-mask and runtime validation still required.')
    (out/'search.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()

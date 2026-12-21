"""Link-only size experiment outside default/. Never packages an oversized ROM."""
import hashlib,json,shlex,subprocess
from pathlib import Path
from emulator_calls import ROOT


def main():
    out=ROOT/'build/128k-hero-art-boundary-study/link';out.mkdir(parents=True,exist_ok=True)
    game=ROOT/'default'
    base=['make','-s','-n','INCLUDE_DEPS=0','UZENET_FW=/home/datastream/dev/uzenet-master/custom-firmware']
    def command_for(arguments,marker):
        output=subprocess.check_output(base+arguments,cwd=game,text=True)
        commands=[shlex.split(line) for line in output.splitlines() if line.startswith('"avr-gcc"') and marker in line]
        assert len(commands)==1,(marker,commands)
        return commands[0]
    compile_cmd=command_for(['-W','../player-draw.S','player-draw.o'],'-c ../player-draw.S')
    link_cmd=command_for(['-W','player-draw.o','Gauntlet.elf'],'-Wl,--relax')
    def link(command,stem):
        command=list(command);command[command.index('-o')+1]=str(out/f'{stem}.elf')
        command=[f'-Wl,-Map={out/stem}.map' if arg.startswith('-Wl,-Map=') else arg for arg in command]
        result=subprocess.run(command,cwd=game,text=True,capture_output=True)
        (out/f'{stem}.log').write_text(result.stdout+result.stderr);result.check_returncode()
        subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(out/f'{stem}.elf'),str(out/f'{stem}.bin')],check=True)
        sizes=subprocess.check_output(['avr-size',str(out/f'{stem}.elf')],text=True).splitlines()[1].split()
        return dict(flash=int(sizes[0])+int(sizes[1]),sram=int(sizes[1])+int(sizes[2]))
    baseline=link(link_cmd,'baseline')
    assert (out/'baseline.bin').read_bytes()==(game/'Gauntlet.bin').read_bytes(),'Control link differs from canonical image'
    source=(ROOT/'player-draw.S').read_text()
    anchor='.Ldraw_visible:\n';assert source.count(anchor)==1
    source=source.replace(anchor,anchor+'    /* r24 is low(py+15), r22 is low(viewport upper boundary). */\n    sub r24,r22\n    subi r24,lo8(-177)\n    std Y+1,r24\n',1)
    anchor='    ldi r20,128\n    call SpiReadSmall1';assert source.count(anchor)==1
    source=source.replace(anchor,'    ldd r20,Y+1\n    call HeroArtReadBoundary')
    source+='\n'+(ROOT/'experiments/normal-128k/hero-art-boundary.S').read_text()
    (out/'player-draw.S').write_text(source)
    compile_cmd[compile_cmd.index('../player-draw.S')]=str(out/'player-draw.S')
    compile_cmd[compile_cmd.index('-o')+1]=str(out/'player-draw.o')
    subprocess.run(compile_cmd,cwd=game,check=True)
    layout=(game/'foreground-layout.ld').read_text();anchor='    *player-draw.o(.text.PlayerSpritesDraw)';assert layout.count(anchor)==1
    layout=layout.replace(anchor,anchor+'\n    *player-draw.o(.text.HeroArtReadBoundary)')
    (out/'foreground-layout.ld').write_text(layout)
    candidate_cmd=[str(out/'player-draw.o') if arg=='player-draw.o' else
        f'-Wl,-T,{out}/foreground-layout.ld' if arg=='-Wl,-T,foreground-layout.ld' else arg for arg in link_cmd]
    candidate=link(candidate_cmd,'candidate')
    # Verify the byte-sized caller shortcut over every accepted in-world top.
    positions=0
    for cached_y in range(36):
        upper=(cached_y+25)*8
        for relative in range(-15,192):
            py=(cached_y+1)*8+relative
            if not 0<=py<480:continue
            assert (((py+15)&255)-(upper&255)+177)&255==relative&255
            positions+=1
    report=dict(passed=True,link_only=True,baseline_control_identical=True,baseline=baseline,candidate=candidate,
        flash_delta=candidate['flash']-baseline['flash'],flash_over_budget=candidate['flash']-61440,
        caller_coordinate_cases=positions,timer_setup_extra_cycles=3,
        canonical_sha256=hashlib.sha256((game/'GAUNT128.UZE').read_bytes()).hexdigest(),
        scope='Relaxed link only; candidate exceeds the application boundary and is not packaged or boot-tested. Canonical products and sources unchanged.')
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()

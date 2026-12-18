"""Resident size link with per-object relaxation protection.

This does not qualify execution of the relaxed gameplay or its SPI callers.
Raster/mixer/platform/SPI/packet and repeat objects keep their instruction forms.
"""
from hashlib import sha256
from pathlib import Path
import subprocess
from rom import ROOT,write_if_changed


def build(args,name,sources,flags,package=True):
    directory=ROOT/'data/tests'/name;obj=directory/'obj';obj.mkdir(parents=True,exist_ok=True)
    compiler=[v for v in flags if not v.startswith(('-Wl,','-T'))]
    linker=[v for v in flags if v.startswith(('-Wl,','-T'))]
    protected={'uzeboxVideoEngineCore.s','spiram.s','packed_mixer.S','platform.S','sparse_packet.S','repeat_packet.S','spi_pipeline.S','repeat_view.S','sparse_prefetch.S','sparse_repeat.S','row_queue.S','row_queue_fill.S'}
    records=[];objects=[]
    for number,source in enumerate(sources):
        path=(ROOT/source).resolve();target=obj/f'{number:02d}-{path.stem}.o'
        fixed=path.name in protected
        subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections',
            '-DSPY_SD_CONTEXT=spy_sd_context','-DSPY_SD_BUFFER=spy_sd_buffer',*compiler,
            *(['-Wa,-mno-link-relax'] if fixed else []),'-x','assembler-with-cpp','-c',str(path),'-o',str(target)],cwd=ROOT/'default',check=True)
        data=target.read_bytes();elf_flags=int.from_bytes(data[36:40],'little')
        assert bool(elf_flags&0x80)!=fixed
        records.append(dict(source=str(path),source_sha256=sha256(path.read_bytes()).hexdigest(),object=str(target),
            object_sha256=sha256(data).hexdigest(),relaxation_disabled=fixed,elf_flags=elf_flags))
        objects.append(str(target))
    # Keep interrupt-vector JMP latency and startup instruction widths intact.
    crt_path=Path(subprocess.check_output([args.avr_prefix+'gcc','-mmcu=atmega644','-print-file-name=crtatmega644.o'],text=True).strip()).resolve()
    original=crt_path.read_bytes();assert original[:6]==b'\x7fELF\x01\x01'
    crt=bytearray(original);value=int.from_bytes(crt[36:40],'little');assert value&0x80
    crt[36:40]=(value&~0x80).to_bytes(4,'little');crt_target=obj/'crt-fixed.o';write_if_changed(crt_target,bytes(crt))
    elf=directory/(name+'.elf')
    subprocess.run([args.avr_prefix+'gcc','-mmcu=atmega644','-nostartfiles','-Wl,--relax,--gc-sections,--undefined=__do_clear_bss',
        *linker,str(crt_target),*objects,'-o',str(elf)],check=True)
    if package:
        subprocess.run([args.avr_prefix+'objcopy','-O','ihex',str(elf),str(elf.with_suffix('.hex'))],check=True)
        subprocess.run([str(Path(args.packrom).resolve()),str(elf.with_suffix('.hex')),str(elf.with_suffix('.uze')),'../gameinfo.properties'],cwd=ROOT/'default',check=True,stdout=subprocess.DEVNULL)
    symbols={p[2]:int(p[0],16) for line in subprocess.check_output([args.avr_prefix+'nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
    proof=dict(objects=records,compile_flags=compiler,link_flags=['--relax',*linker],
        crt_source=str(crt_path),crt_original_sha256=sha256(original).hexdigest(),
        crt_fixed=str(crt_target),crt_fixed_sha256=sha256(crt).hexdigest(),crt_old_flags=value,crt_new_flags=value&~0x80,
        timed_objects_not_relaxed=True,relaxed_gameplay_execution_qualified=False)
    return elf,symbols,proof
